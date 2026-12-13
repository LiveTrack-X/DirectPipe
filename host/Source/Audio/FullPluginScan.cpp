// SPDX-License-Identifier: GPL-3.0-or-later
#include "FullPluginScan.h"
#include "PluginDiscovery.h"
#include "PresetPluginResolution.h"
#include <array>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#if !JUCE_WINDOWS
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#if JUCE_MAC
#include <crt_externs.h>
#else
extern char** environ;
#endif
#endif

namespace directpipe::plugin_scan {
namespace {
using Key = std::pair<juce::String, juce::String>; // format, discovery path
using Clock = juce::Time;

juce::String pathKey(const juce::String& path)
{
   #if JUCE_WINDOWS
    if (juce::File::isAbsolutePath(path)) return juce::File(path).getFullPathName().toLowerCase();
   #endif
    return path;
}

// On POSIX JUCE 7 reaps a signalled child in isRunning() without retaining
// its signal status. Reap our own PID once so crashes cannot look successful.
class ScanProcess {
public:
    bool start(const juce::StringArray& args)
    {
       #if JUCE_WINDOWS
        running = child.start(args, 0);
       #else
        std::vector<std::string> strings;
        for (const auto& arg : args) strings.push_back(arg.toStdString());
        std::vector<char*> argv;
        for (auto& arg : strings) argv.push_back(arg.data());
        argv.push_back(nullptr);
        posix_spawn_file_actions_t actions;
        if (posix_spawn_file_actions_init(&actions) != 0) return false;
        const bool redirected = posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0) == 0
                             && posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0) == 0;
       #if JUCE_MAC
        auto env = *_NSGetEnviron();
       #else
        auto env = environ;
       #endif
        running = redirected && posix_spawn(&pid, argv.front(), &actions, nullptr, argv.data(), env) == 0;
        posix_spawn_file_actions_destroy(&actions);
       #endif
        return running;
    }

    std::optional<bool> poll()
    {
       #if JUCE_WINDOWS
        if (child.isRunning()) return {};
        const bool ok = child.getExitCode() == 0;
       #else
        int status = 0;
        const auto reaped = waitpid(pid, &status, WNOHANG);
        if (reaped == 0 || (reaped < 0 && errno == EINTR)) return {};
        const bool ok = reaped == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
       #endif
        running = false;
        return ok;
    }

    ~ScanProcess()
    {
        if (!running) return;
       #if JUCE_WINDOWS
        child.kill();
        child.waitForProcessToFinish(-1);
       #else
        ::kill(pid, SIGKILL);
        while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
       #endif
    }
    bool running = false;
private:
   #if JUCE_WINDOWS
    juce::ChildProcess child;
   #else
    pid_t pid = -1;
   #endif
};

struct Plan {
    int workers = 0;
    juce::StringArray unavailable;
    std::array<std::set<Key>, 2> modules;
    std::map<juce::String, int> owners;

    bool read(const juce::File& file)
    {
        const auto xml = juce::parseXML(file);
        if (!xml || !xml->hasTagName("SCANPLAN")) return false;
        const auto count = xml->getStringAttribute("workers");
        if (count != "1" && count != "2") return false;
        workers = count.getIntValue();
        for (const auto* entry : xml->getChildIterator()) {
            if (entry->hasTagName("UNAVAILABLE") || entry->hasTagName("READABLE")) {
                const auto path = entry->getStringAttribute("path");
                if (!juce::File::isAbsolutePath(path)) return false;
                if (entry->hasTagName("UNAVAILABLE")) unavailable.addIfNotAlreadyThere(path);
                continue;
            }
            const auto worker = entry->getStringAttribute("worker");
            const Key key{entry->getStringAttribute("format"), pathKey(entry->getStringAttribute("path"))};
            if (!entry->hasTagName("MODULE") || key.first.isEmpty() || key.second.isEmpty()
                || (worker != "0" && (workers != 2 || worker != "1"))) return false;
            const auto index = worker.getIntValue();
            if (!modules[index].insert(key).second || owners.emplace(key.second, index).first->second != index)
                return false;
        }
        return xml->getIntAttribute("available", 1) > 0 || !owners.empty();
    }
};

struct Worker {
    juce::TemporaryFile output{".xml"}, marker{".txt"}, blacklist{".txt"};
    juce::StringArray blocked;
    int attempts = 0;
    int checked = 0;
    juce::uint32 lastProgress = 0, lastCheck = 0;
    juce::Time lastWrite;
    juce::int64 lastSize = -1;
    std::unique_ptr<juce::XmlElement> completed;
    ScanProcess process; // destroyed before the worker's scratch files

    juce::Result launch(const juce::File& exe, const juce::String& roots, const juce::File& argument,
                        const juce::String& mode)
    {
        if (!marker.getFile().deleteFile() || (!blocked.isEmpty() && !blacklist.getFile().replaceWithText(blocked.joinIntoString("\n"))))
            return juce::Result::fail("Could not prepare scanner recovery files");
        juce::StringArray args{exe.getFullPathName(), "--scan", roots.isEmpty() ? ";" : roots,
            output.getFile().getFullPathName(), marker.getFile().getFullPathName(),
            blacklist.getFile().getFullPathName(), mode, argument.getFullPathName()};
        ++attempts;
        lastCheck = lastProgress = Clock::getMillisecondCounter();
        if (!process.start(args)) return juce::Result::fail("Could not launch the plugin scanner");
        return juce::Result::ok();
    }

    bool stalled(juce::uint32 now, bool trackProgress)
    {
        if (now - lastCheck < 250) return false;
        lastCheck = now;
        const auto write = output.getFile().getLastModificationTime();
        const auto size = output.getFile().getSize();
        if (write != lastWrite || size != lastSize) {
            lastWrite = write;
            lastSize = size;
            lastProgress = now;
            if (trackProgress && size > 0) {
                if (auto header = juce::XmlDocument(output.getFile()).getDocumentElement(true))
                    checked = header->getIntAttribute("probed") + header->getIntAttribute("reused");
            }
        }
        return now - lastProgress >= 5u * 60u * 1000u;
    }
};

bool validResults(const juce::XmlElement& xml, const std::set<Key>& assigned, const juce::StringArray& blocked)
{
    if (!xml.hasTagName("KNOWNPLUGINS") || !xml.getBoolAttribute("scanComplete")
        || xml.getIntAttribute("discoveryVersion") != 1) return false;
    const int probed = xml.getIntAttribute("probed", -1), reused = xml.getIntAttribute("reused", -1);
    if (probed < 0 || reused < 0 || size_t(probed) + size_t(reused) > assigned.size()) return false;
    std::map<Key, int> expected, actual;
    std::set<std::tuple<Key, juce::String, int, int>> classes;
    // A path can belong to multiple formats in one worker. Each empty module
    // has one failure record and each crashed module one blacklist record.
    std::map<juce::String, int> failures, blacklist;
    int blockedModules = 0;
    for (const auto* module : xml.getChildWithTagNameIterator("MODULE")) {
        const auto path = module->getStringAttribute("path");
        const Key key{module->getStringAttribute("format"), pathKey(path)};
        const int count = module->getIntAttribute("types", -1);
        if (count < 0 || assigned.count(key) == 0 || !expected.emplace(key, count).second) return false;
        const bool crashed = module->getBoolAttribute("crashed");
        if (crashed != blocked.contains(path) || (crashed && count != 0)) return false;
        if (count == 0) ++failures[key.second];
        if (crashed) {
            ++blacklist[key.second];
            ++blockedModules;
        }
    }
    if (expected.size() != assigned.size() || size_t(probed) + size_t(reused) + size_t(blockedModules) != assigned.size())
        return false;
    for (const auto* entry : xml.getChildIterator()) {
        if (entry->hasTagName("PLUGIN")) {
            const auto file = entry->getStringAttribute("file");
            const Key key{entry->getStringAttribute("format"), pathKey(entry->getStringAttribute("scanModule", file))};
            if (file.isEmpty() || assigned.count(key) == 0) return false;
            if (!classes.emplace(key, pathKey(file), entry->getStringAttribute("uniqueId").getHexValue32(),
                                 entry->getStringAttribute("uid").getHexValue32()).second) return false;
            ++actual[key];
        } else if (entry->hasTagName("FAILED_FILE") || entry->hasTagName("BLACKLISTED")) {
            const bool failed = entry->hasTagName("FAILED_FILE");
            const auto path = pathKey(entry->getStringAttribute(failed ? "path" : "id"));
            auto& remaining = failed ? failures[path] : blacklist[path];
            if (--remaining < 0) return false;
        } else if (!entry->hasTagName("MODULE")) return false;
    }
    for (const auto& [key, count] : expected)
        if (actual[key] != count) return false;
    for (const auto& [path, remaining] : failures) if (remaining != 0) return false;
    for (const auto& [path, remaining] : blacklist) if (remaining != 0) return false;
    return true;
}
} // namespace

juce::Result probePresetFile(const juce::File& executable, const juce::String& path,
                             const juce::String& name, juce::PluginDescription& resolved,
                             const std::function<bool()>& cancelled)
{
    if (!executable.existsAsFile() || !juce::File::isAbsolutePath(path) || !juce::File(path).exists())
        return juce::Result::fail("Plugin or scanner unavailable: " + path);
    if (cancelled && cancelled()) return juce::Result::fail("Preset probe cancelled");
    Worker worker;
    auto started = worker.launch(executable, ";", juce::File(path), "preset");
    if (started.failed()) return started;
    for (;;) {
        if (cancelled && cancelled()) return juce::Result::fail("Preset probe cancelled");
        if (const auto done = worker.process.poll()) {
            if (!*done || worker.marker.getFile().exists())
                return juce::Result::fail("Plugin scanner stopped while inspecting " + path);
            break;
        }
        if (Clock::getMillisecondCounter() - worker.lastProgress >= 30000u)
            return juce::Result::fail("Plugin scanner timed out while inspecting " + path);
        juce::Thread::sleep(10);
    }

    // A plugin may exit the process with code zero. Require the completed
    // snapshot, its module counts and an exact, unambiguous class match.
    const auto xml = juce::parseXML(worker.output.getFile());
    const auto invalid = juce::Result::fail("Incomplete plugin inspection: " + path);
    if (!xml) return invalid;
    std::set<Key> modules;
    for (const auto* module : xml->getChildWithTagNameIterator("MODULE"))
        modules.emplace(module->getStringAttribute("format"), pathKey(path));
    if (!validResults(*xml, modules, {}) || xml->getIntAttribute("reused") != 0) return invalid;
    juce::Array<juce::PluginDescription> found;
    for (const auto* entry : xml->getChildWithTagNameIterator("PLUGIN")) {
        juce::PluginDescription type;
        if (!type.loadFromXml(*entry)) return invalid;
        found.add(type);
    }
    const auto match = preset_plugin::resolve(nullptr, path, name, found);
    if (!match) return juce::Result::fail("Cannot identify a unique plugin at " + path + ". Scan its installed location and retry.");
    resolved = *match;
    return juce::Result::ok();
}

juce::Result runFullScan(const juce::File& exe, const juce::String& roots, const juce::File& output,
                         const juce::StringArray& initiallyBlocked, juce::StringArray& skipped,
                         std::function<bool()> cancelled, const juce::File& previousLibrary,
                         std::function<void(int, int)> progress)
{
    const auto wasCancelled = [&] { return cancelled && cancelled(); };
    if (wasCancelled()) return juce::Result::fail("Full scan cancelled");
    juce::TemporaryFile planFile(".xml");
    Plan plan;
    std::array<Worker, 2> workers;
    int reported = -1;
    for (auto& worker : workers) worker.blocked = initiallyBlocked;
    skipped.clear();
    auto started = workers[0].launch(exe, roots, planFile.getFile(), "plan");
    if (started.failed()) return started;
    for (;;) {
        if (wasCancelled()) return juce::Result::fail("Full scan cancelled");
        if (plan.workers == 0 && planFile.getFile().existsAsFile()) {
            if (!plan.read(planFile.getFile())) return juce::Result::fail("No readable scan folders or invalid inventory");
            workers[0].lastProgress = Clock::getMillisecondCounter();
        }
        if (plan.workers == 2 && workers[1].attempts == 0) {
            started = workers[1].launch(exe, ";", planFile.getFile(), "shard1");
            if (started.failed()) return started;
        }
        for (int i = 0; i < 2; ++i) {
            auto& worker = workers[i];
            if (!worker.process.running) continue;
            const auto exit = worker.process.poll();
            if (!exit) {
                if (worker.stalled(Clock::getMillisecondCounter(), bool(progress)))
                    return juce::Result::fail("Full scanner made no checkpoint progress for five minutes");
                continue;
            }
            if (plan.workers == 0 && !plan.read(planFile.getFile()))
                return juce::Result::fail("Scanner stopped before producing a valid inventory");
            // A plug-in may call exit(0) during its probe. A normal worker
            // clears the marker before publishing its complete snapshot.
            const auto path = readCrashMarker(worker.marker.getFile());
            if (*exit && path.isEmpty()) {
                worker.completed = juce::parseXML(worker.output.getFile());
                if (!worker.completed || !validResults(*worker.completed, plan.modules[i], worker.blocked))
                    return juce::Result::fail("Incomplete or inconsistent full scan results");
                worker.checked = static_cast<int>(plan.modules[i].size());
                continue;
            }
            const auto owner = plan.owners.find(pathKey(path));
            if (owner == plan.owners.end() || owner->second != i)
                return juce::Result::fail("Full scanner failed outside an identifiable module");
            skipped.addIfNotAlreadyThere(path);
            if (worker.attempts >= 10 || worker.blocked.contains(path))
                return juce::Result::fail("Full scanner exhausted recovery attempts");
            worker.blocked.add(path);
            started = worker.launch(exe, ";", planFile.getFile(), i == 0 ? "shard0" : "shard1");
            if (started.failed()) return started;
        }
        const int checked = workers[0].checked + workers[1].checked;
        if (progress && plan.workers > 0 && checked > reported) {
            progress(checked, static_cast<int>(plan.modules[0].size() + plan.modules[1].size()));
            reported = checked;
        }
        if (workers[0].completed && (plan.workers == 1 || workers[1].completed)) break;
        juce::Thread::sleep(10);
    }

    juce::XmlElement combined("KNOWNPLUGINS");
    std::vector<const juce::XmlElement*> entries;
    int probed = 0, reused = 0;
    for (int i = 0; i < plan.workers; ++i) {
        const auto& completed = *workers[i].completed;
        probed += completed.getIntAttribute("probed");
        reused += completed.getIntAttribute("reused");
        for (const auto* entry : completed.getChildIterator()) {
            entries.push_back(entry);
            if (entry->hasTagName("FAILED_FILE")) skipped.addIfNotAlreadyThere(entry->getStringAttribute("path"));
        }
    }
    // JUCE child lists are singly linked. Prepend in reverse to merge in linear time.
    for (auto it = entries.rbegin(); it != entries.rend(); ++it)
        combined.prependChildElement(new juce::XmlElement(**it));
    combined.setAttribute("discoveryVersion", 1);
    combined.setAttribute("scanComplete", true);
    combined.setAttribute("workers", plan.workers);
    combined.setAttribute("probed", probed);
    combined.setAttribute("reused", reused);
    retainUnavailablePlugins(combined, previousLibrary == juce::File() ? output : previousLibrary, plan.unavailable);
    juce::TemporaryFile staged(output);
    {
        juce::FileOutputStream stream(staged.getFile());
        if (!stream.openedOk()) return juce::Result::fail("Could not stage full scan results");
        combined.writeTo(stream);
        stream.flush();
        if (stream.getStatus().failed()) return stream.getStatus();
    }
    if (wasCancelled()) return juce::Result::fail("Full scan cancelled");
    return staged.overwriteTargetFileWithTemporary() ? juce::Result::ok()
        : juce::Result::fail("Could not publish full scan results");
}
} // namespace directpipe::plugin_scan
