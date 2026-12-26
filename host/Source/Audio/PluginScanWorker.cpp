// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginScanWorker.h"
#include "FullPluginScan.h"
#include "PluginDiscovery.h"
#include "../Control/ControlMapping.h"
#include <algorithm>
#include <filesystem>
#include <map>
#include <set>

namespace directpipe::plugin_scan {
namespace {
constexpr int parallelThreshold = 32;

bool canEnumerate(const juce::String& path)
{
    std::error_code error;
    const std::filesystem::directory_iterator directory(std::filesystem::u8path(path.toRawUTF8()), error);
    return !error;
}

// UI scans use a private XML list so semicolons, Unicode and long lists of
// paths survive the process boundary. Keep the existing --scan CLI syntax.
bool readRoots(const juce::String& argument, juce::StringArray& paths)
{
    if (!argument.startsWithChar('@')) {
        paths = juce::StringArray::fromTokens(argument, ";", "");
        paths.removeEmptyStrings();
        return true;
    }
    const auto file = argument.substring(1);
    if (!juce::File::isAbsolutePath(file)) return false;
    const auto xml = juce::parseXML(juce::File(file));
    if (!xml || !xml->hasTagName("SCANFOLDERS")) return false;
    for (const auto* entry : xml->getChildIterator()) {
        const auto path = entry->getStringAttribute("path");
        if (!entry->hasTagName("FOLDER") || !juce::File::isAbsolutePath(path)) return false;
        paths.addIfNotAlreadyThere(path);
    }
    return true;
}

// Keep every format and shell class from one module in the same process.
juce::XmlElement makePlan(const std::vector<DiscoveryFormat>& formats, const juce::StringArray& blocked)
{
    juce::XmlElement plan("SCANPLAN");
    std::map<juce::String, int> workersByPath;
    std::set<std::pair<juce::String, juce::String>> seen;
    int eligible = 0;
    for (const auto& format : formats) {
        for (const auto& path : format.candidates) {
            auto module = path;
           #if JUCE_WINDOWS
            if (juce::File::isAbsolutePath(path)) module = juce::File(path).getFullPathName().toLowerCase();
           #endif
            if (!seen.emplace(format.name, module).second) continue;
            auto [it, added] = workersByPath.try_emplace(module, eligible % 2);
            if (added && !blocked.contains(path)) ++eligible;
            auto* entry = plan.createNewChildElement("MODULE");
            entry->setAttribute("format", format.name);
            entry->setAttribute("path", path);
            entry->setAttribute("worker", it->second);
        }
    }
    const int workers = eligible >= parallelThreshold ? 2 : 1;
    plan.setAttribute("workers", workers);
    if (workers == 1)
        for (auto* entry : plan.getChildIterator()) entry->setAttribute("worker", 0);
    return plan;
}

bool selectPartition(std::vector<DiscoveryFormat>& formats, const juce::XmlElement& plan, int worker)
{
    const int workers = plan.getIntAttribute("workers");
    if (!plan.hasTagName("SCANPLAN") || (workers != 1 && workers != 2) || worker >= workers) return false;
    std::map<juce::String, juce::StringArray*> candidates;
    for (auto& format : formats) {
        format.candidates.clear();
        candidates[format.name] = &format.candidates;
    }
    for (const auto* entry : plan.getChildIterator()) {
        if (entry->hasTagName("UNAVAILABLE") || entry->hasTagName("READABLE")) continue;
        const int owner = entry->getIntAttribute("worker", -1);
        const auto format = candidates.find(entry->getStringAttribute("format"));
        const auto path = entry->getStringAttribute("path");
        if (!entry->hasTagName("MODULE") || format == candidates.end() || path.isEmpty()
            || owner < 0 || owner >= workers) return false;
        if (owner == worker) format->second->add(path);
    }
    return true;
}
} // namespace

int runScanCommand(const juce::StringArray& args)
{
    // --scan <roots> <output> <marker> [<blacklist> [<mode> [<argument>]]]
    if (args.size() < 4) return 1;
    const auto roots = args[1].unquoted();
    const juce::File output(args[2].unquoted()), marker(args[3].unquoted());
    juce::StringArray blocked;
    if (args.size() > 4 && args[4].unquoted().isNotEmpty()) {
        blocked = juce::StringArray::fromLines(juce::File(args[4].unquoted()).loadFileAsString());
        blocked.trim();
        blocked.removeEmptyStrings();
    }
    const auto mode = args.size() > 5 ? args[5].unquoted() : juce::String("full");
    const auto argument = args.size() > 6 ? args[6].unquoted() : juce::String();
    const bool partition = mode == "plan" || mode == "shard0" || mode == "shard1";
    const bool singleFile = mode == "file" || mode == "preset";
    // A child does not inherit the parent process's isolated configuration.
    // Never rotate the user's normal scanner log from a recovery session.
    const bool recovery = args[0] == "--scan-recovery";
    if (recovery && mode != "directory" && mode != "incremental" && mode != "file") return 1;
    const bool writeLog = !recovery && !partition && mode != "preset";
    if (mode != "directory" && mode != "full"
        && ((!singleFile && mode != "incremental" && !partition) || argument.isEmpty())) return 1;

    juce::File log;
    if (writeLog) {
        const auto config = ControlMappingStore::getConfigDirectory();
        config.createDirectory();
        log = config.getChildFile("scanner-log.txt");
        log.replaceWithText("Scanner started: " + mode + "\nSearch paths: " + roots + "\n");
    }
    if (mode == "full") {
        juce::StringArray skipped;
        const auto self = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        const auto started = juce::Time::getMillisecondCounterHiRes();
        const auto result = runFullScan(self, roots, output, blocked, skipped);
        const auto elapsed = juce::Time::getMillisecondCounterHiRes() - started;
        if (result.wasOk()) {
            if (auto xml = juce::XmlDocument(output).getDocumentElement(true))
                log.appendText("Scan complete: " + xml->getStringAttribute("probed") + " probed, "
                    + xml->getStringAttribute("reused") + " reused, "
                    + xml->getStringAttribute("workers") + " worker(s). coordinatorElapsedMs="
                    + juce::String(elapsed, 3) + "\n");
        } else {
            log.appendText("ERROR: " + result.getErrorMessage() + "\n");
        }
        return result.wasOk() ? 0 : 1;
    }

    juce::AudioPluginFormatManager manager;
    manager.addDefaultFormats();
    juce::FileSearchPath search;
    juce::StringArray unavailable;
    const bool enumerate = mode == "plan" || mode == "directory" || mode == "incremental";
    if (enumerate) {
        juce::StringArray paths;
        if (!readRoots(roots, paths)) return 1;
        for (const auto& path : paths) {
            const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(path);
            if (canEnumerate(folder.getFullPathName())) search.add(folder);
            else unavailable.addIfNotAlreadyThere(folder.getFullPathName());
        }
    }
    search.removeRedundantPaths();

    std::vector<DiscoveryFormat> formats;
    for (int i = 0; i < manager.getNumFormats(); ++i) {
        auto* format = manager.getFormat(i);
        juce::StringArray candidates;
        if (singleFile) {
            if (format->fileMightContainThisPluginType(argument)) candidates.add(argument);
        } else if (enumerate) {
            candidates = format->searchPathsForPlugins(search, true, false);
        }
        formats.push_back({ format->getName(), std::move(candidates),
            [format](juce::OwnedArray<juce::PluginDescription>& types, const juce::String& path) {
                format->findAllTypesForFile(types, path);
            } });
    }
    if (partition) {
        const juce::File planFile(argument);
        if (mode == "plan") {
            auto plan = makePlan(formats, blocked);
            plan.setAttribute("available", search.getNumPaths());
            for (int i = 0; i < search.getNumPaths(); ++i)
                plan.createNewChildElement("READABLE")->setAttribute("path", search[i].getFullPathName());
            for (const auto& path : unavailable)
                plan.createNewChildElement("UNAVAILABLE")->setAttribute("path", path);
            if (!plan.writeTo(planFile) || !selectPartition(formats, plan, 0)) return 1;
        } else {
            const auto plan = juce::parseXML(planFile);
            if (!plan || !selectPartition(formats, *plan, mode == "shard1" ? 1 : 0)) return 1;
            for (const auto* entry : plan->getChildWithTagNameIterator("READABLE"))
                search.add(juce::File(entry->getStringAttribute("path")));
        }
    }

    if (enumerate && search.getNumPaths() == 0
        && std::none_of(formats.begin(), formats.end(), [](const auto& format) { return !format.candidates.isEmpty(); })) {
        if (writeLog) log.appendText("ERROR: No readable scan folders.\n");
        return 1;
    }

    DiscoveryStats stats;
    const auto seed = mode == "incremental" ? juce::File(argument) : juce::File();
    auto result = discover(formats, output, marker, blocked, seed, &stats, unavailable);
    // A drive lost between enumeration and the last probe must not turn into
    // a list of deleted or failed plugins. The supervisor only publishes a
    // successful worker's private results, including after a crash restart.
    for (int i = 0; result.wasOk() && i < search.getNumPaths(); ++i)
        if (!canEnumerate(search[i].getFullPathName()))
            result = juce::Result::fail("A scan folder became unavailable");
    if (writeLog) {
        log.appendText(result.failed() ? "ERROR: " + result.getErrorMessage() + "\n"
            : "Scan complete: " + juce::String(stats.probed) + " probed, "
                    + juce::String(stats.reused) + " reused.\n");
    }
    return result.wasOk() ? 0 : 1;
}
} // namespace directpipe::plugin_scan
