// SPDX-License-Identifier: GPL-3.0-or-later
#include "Audio/FullPluginScan.h"
#include "Audio/VSTChain.h"
#include "UI/PluginScanner.h"
#include <gtest/gtest.h>
#include <windows.h>
#include <chrono>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace {
using directpipe::plugin_scan::runFullScan;

class FullPluginScanTest : public ::testing::Test {
protected:
    juce::File root = juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getChildFile("DirectPipe full scan " + juce::Uuid().toString());
    juce::File host = root.getChildFile("DirectPipeScanTestHost.exe");
    juce::File modules = root.getChildFile("modules");
    juce::File traces = root.getChildFile("traces");
    juce::File output = root.getChildFile("published.xml");

    void SetUp() override
    {
        ASSERT_TRUE(modules.createDirectory().wasOk());
        ASSERT_TRUE(traces.createDirectory().wasOk());
        ASSERT_TRUE(juce::File(DIRECTPIPE_TEST_HOST_PATH).copyFileTo(host));
        ASSERT_TRUE(root.getChildFile("portable.flag").create().wasOk());
        ASSERT_TRUE(root.getChildFile("allow-scan-fixture").create().wasOk());
    }

    void TearDown() override
    {
        // Windows can briefly retain the executable image after both process
        // handles are signalled. Keep the worker-exit assertions instantaneous.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!root.deleteRecursively() && std::chrono::steady_clock::now() < deadline)
            juce::Thread::sleep(25);
        EXPECT_FALSE(root.exists()) << root.getFullPathName();
    }

    juce::File module(int index) const
    {
        return modules.getChildFile("fixture-" + juce::String(index).paddedLeft('0', 2) + ".dll");
    }

    juce::File trace(int index) const { return traces.getChildFile(module(index).getFileName() + ".pids"); }

    void addModules(int count)
    {
        const juce::File source(DIRECTPIPE_SCAN_FIXTURE_PATH);
        for (int i = 0; i < count; ++i)
            ASSERT_TRUE(source.copyFileTo(module(i))) << i;
    }

    std::vector<DWORD> probes(int index) const
    {
        juce::MemoryBlock bytes;
        std::vector<DWORD> result;
        if (trace(index).loadFileAsData(bytes)) {
            result.resize(bytes.getSize() / sizeof(DWORD));
            if (!result.empty()) std::memcpy(result.data(), bytes.getData(), result.size() * sizeof(DWORD));
        }
        return result;
    }

    void expectInventory(int count, int workers, int crashed = -1) const
    {
        const auto xml = juce::parseXML(output);
        ASSERT_TRUE(xml && xml->hasTagName("KNOWNPLUGINS"));
        EXPECT_TRUE(xml->getBoolAttribute("scanComplete"));
        EXPECT_EQ(xml->getIntAttribute("workers"), workers);
        EXPECT_EQ(xml->getIntAttribute("probed") + xml->getIntAttribute("reused"), count - (crashed >= 0));
        std::set<juce::String> all, healthy, failed;
        for (int i = 0; i < count; ++i) {
            const auto path = module(i).getFullPathName();
            all.insert(path);
            (i == crashed ? failed : healthy).insert(path);
        }
        std::set<juce::String> indexed, types, blocked, reportedFailures;
        for (const auto* item : xml->getChildWithTagNameIterator("MODULE")) {
            const auto path = item->getStringAttribute("path");
            EXPECT_TRUE(indexed.insert(path).second);
            EXPECT_EQ(item->getStringAttribute("format"), "VST");
            EXPECT_EQ(item->getBoolAttribute("crashed"), failed.count(path) != 0);
            EXPECT_EQ(item->getIntAttribute("types", -1), healthy.count(path));
        }
        for (const auto* item : xml->getChildWithTagNameIterator("PLUGIN"))
            EXPECT_TRUE(types.insert(item->getStringAttribute("file")).second);
        for (const auto* item : xml->getChildWithTagNameIterator("BLACKLISTED"))
            EXPECT_TRUE(blocked.insert(item->getStringAttribute("id")).second);
        for (const auto* item : xml->getChildWithTagNameIterator("FAILED_FILE"))
            EXPECT_TRUE(reportedFailures.insert(item->getStringAttribute("path")).second);
        EXPECT_EQ(indexed, all);
        EXPECT_EQ(types, healthy);
        EXPECT_EQ(blocked, failed);
        EXPECT_EQ(reportedFailures, failed);
    }
};

TEST_F(FullPluginScanTest, PresetProbeResolvesOnlyRequestedFileWithoutOverwritingScanLog)
{
    ASSERT_NO_FATAL_FAILURE(addModules(2));
    const auto log = root.getChildFile("config/scanner-log.txt");
    ASSERT_TRUE(log.getParentDirectory().createDirectory().wasOk());
    const char previous[] = "Previous full scan\r\n";
    ASSERT_TRUE(log.replaceWithData(previous, sizeof(previous) - 1));
    const auto path = module(0).getFullPathName();
    juce::PluginDescription resolved;
    const auto result = directpipe::plugin_scan::probePresetFile(host, path, {}, resolved);
    ASSERT_TRUE(result.wasOk()) << result.getErrorMessage();
    EXPECT_EQ(resolved.fileOrIdentifier, path);
    EXPECT_EQ(resolved.pluginFormatName, "VST");
    EXPECT_EQ(resolved.uniqueId, 0x44505446);
    EXPECT_TRUE(resolved.name.isNotEmpty());
    const auto pids = probes(0);
    ASSERT_EQ(pids.size(), 1u);
    EXPECT_NE(pids.front(), GetCurrentProcessId());
    EXPECT_TRUE(probes(1).empty());
    juce::MemoryBlock bytes;
    ASSERT_TRUE(log.loadFileAsData(bytes));
    ASSERT_EQ(bytes.getSize(), sizeof(previous) - 1);
    EXPECT_EQ(std::memcmp(bytes.getData(), previous, sizeof(previous) - 1), 0);
}

TEST_F(FullPluginScanTest, PresetProbeRejectsWorkerExitWithoutAResultEvenWithExitCodeZero)
{
    ASSERT_NO_FATAL_FAILURE(addModules(1));
    ASSERT_TRUE(root.getChildFile(module(0).getFileName() + ".exit-zero").create().wasOk());
    juce::PluginDescription resolved;
    const auto result = directpipe::plugin_scan::probePresetFile(host, module(0).getFullPathName(), {}, resolved);
    EXPECT_TRUE(result.failed());
    const auto pids = probes(0);
    ASSERT_EQ(pids.size(), 1u);
    EXPECT_NE(pids.front(), GetCurrentProcessId());
}

TEST_F(FullPluginScanTest, PresetProbeCancellationReapsWorkerWhileModuleIsHeld)
{
    ASSERT_NO_FATAL_FAILURE(addModules(1));
    const auto hold = root.getChildFile("hold-workers");
    ASSERT_TRUE(hold.create().wasOk());
    std::unique_ptr<void, decltype(&CloseHandle)> worker(nullptr, CloseHandle);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    juce::PluginDescription resolved;
    const auto result = directpipe::plugin_scan::probePresetFile(host, module(0).getFullPathName(), {}, resolved, [&] {
        const auto ids = probes(0);
        if (!ids.empty() && !worker) {
            worker.reset(OpenProcess(SYNCHRONIZE, FALSE, ids.front()));
            if (worker && WaitForSingleObject(worker.get(), 0) != WAIT_TIMEOUT) worker.reset();
        }
        return worker != nullptr || std::chrono::steady_clock::now() >= deadline;
    });
    EXPECT_TRUE(result.failed());
    ASSERT_TRUE(worker);
    EXPECT_EQ(WaitForSingleObject(worker.get(), 0), WAIT_OBJECT_0);
    EXPECT_TRUE(hold.deleteFile());
}

TEST_F(FullPluginScanTest, PresetProbeStopsHeldScannerOnChainDestruction)
{
    juce::MessageManager::getInstance();
    ASSERT_NO_FATAL_FAILURE(addModules(1));
    ASSERT_TRUE(root.getChildFile("hold-workers").create().wasOk());
    auto chain = std::make_unique<directpipe::VSTChain>();
    chain->prepareToPlay(48000, 128);
    chain->presetScannerForTest = host;
    directpipe::VSTChain::PluginLoadRequest request;
    request.path = module(0).getFullPathName();
    request.pendingDescription = std::make_shared<juce::PluginDescription>();
    chain->prepareChainAsync({request}, [](auto, bool) { FAIL() << "Callback after chain destruction"; });
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (probes(0).empty() && std::chrono::steady_clock::now() < deadline) juce::Thread::sleep(10);
    const auto ids = probes(0);
    ASSERT_EQ(ids.size(), 1u);
    std::unique_ptr<void, decltype(&CloseHandle)> worker(OpenProcess(SYNCHRONIZE, FALSE, ids.front()), CloseHandle);
    ASSERT_TRUE(worker);
    ASSERT_EQ(WaitForSingleObject(worker.get(), 0), WAIT_TIMEOUT);
    const auto started = std::chrono::steady_clock::now();
    chain.reset();
    EXPECT_LT(std::chrono::steady_clock::now() - started, std::chrono::seconds(5));
    EXPECT_EQ(WaitForSingleObject(worker.get(), 0), WAIT_OBJECT_0);
    EXPECT_TRUE(request.pendingDescription->fileOrIdentifier.isEmpty());
}

TEST_F(FullPluginScanTest, UsesOneWorkerFor31AndTwoAt32)
{
    ASSERT_NO_FATAL_FAILURE(addModules(31));
    for (const auto count : {31, 32}) {
        if (count == 32)
            ASSERT_TRUE(juce::File(DIRECTPIPE_SCAN_FIXTURE_PATH).copyFileTo(module(31)));
        juce::StringArray skipped;
        const auto result = runFullScan(host, modules.getFullPathName(), output, {}, skipped);
        ASSERT_TRUE(result.wasOk()) << result.getErrorMessage();
        EXPECT_TRUE(skipped.isEmpty());
        const int workers = count == 32 ? 2 : 1;
        ASSERT_NO_FATAL_FAILURE(expectInventory(count, workers));
        std::set<DWORD> pids;
        for (int i = 0; i < count; ++i) {
            const auto ids = probes(i);
            ASSERT_EQ(ids.size(), 1u) << i;
            pids.insert(ids.front());
            ASSERT_TRUE(trace(i).deleteFile());
        }
        EXPECT_EQ(pids.size(), workers);
    }
}

TEST_F(FullPluginScanTest, OfflineFolderKeepsOnlyItsEntriesAndTotalOutagePreservesPreviousBytes)
{
    ASSERT_NO_FATAL_FAILURE(addModules(1));
    const auto other = root.getChildFile(juce::String::fromUTF8("외장;VST"));
    const auto paths = root.getChildFile("folders.xml");
    const auto old = other.getChildFile("old.dll");
    const auto directoryArgument = "@" + paths.getFullPathName();
    ASSERT_TRUE(directpipe::plugin_scan::saveScanFolders(paths,
        {modules.getFullPathName(), other.getFullPathName()}, {}));
    juce::KnownPluginList previous;
    for (const auto& file : {old, module(10)}) {
        juce::PluginDescription type;
        type.name = file.getFileName();
        type.fileOrIdentifier = file.getFullPathName();
        type.pluginFormatName = "VST";
        previous.addType(type);
    }
    const auto cache = root.getChildFile("legacy-cache.xml");
    ASSERT_TRUE(previous.createXml()->writeTo(cache));
    juce::StringArray skipped;
    int completed = -1, count = -1;
    const auto result = runFullScan(host, directoryArgument, output, {}, skipped, {}, cache,
        [&](int current, int total) { completed = current; count = total; });
    ASSERT_TRUE(result.wasOk()) << result.getErrorMessage();
    EXPECT_EQ(completed, 1);
    EXPECT_EQ(count, 1);
    auto xml = juce::parseXML(output);
    ASSERT_TRUE(xml);
    EXPECT_EQ(xml->getIntAttribute("offline"), 1);
    juce::KnownPluginList next;
    next.recreateFromXml(*xml);
    EXPECT_EQ(next.getNumTypes(), 2);
    EXPECT_TRUE(next.getTypeForFile(old.getFullPathName()));
    EXPECT_TRUE(next.getTypeForFile(module(0).getFullPathName()));
    EXPECT_FALSE(next.getTypeForFile(module(10).getFullPathName()));

    const auto saved = output.loadFileAsString();
    ASSERT_TRUE(directpipe::plugin_scan::saveScanFolders(paths, {other.getFullPathName()}, {}));
    EXPECT_TRUE(runFullScan(host, directoryArgument, output, {}, skipped).failed());
    EXPECT_EQ(output.loadFileAsString(), saved);
    ASSERT_TRUE(other.createDirectory());
    ASSERT_TRUE(runFullScan(host, directoryArgument, output, {}, skipped).wasOk());
    xml = juce::parseXML(output);
    ASSERT_TRUE(xml);
    EXPECT_TRUE(xml->getBoolAttribute("scanComplete"));
    EXPECT_EQ(xml->getChildByName("PLUGIN"), nullptr); // Readable and truly empty.
}

TEST_F(FullPluginScanTest, LosingAReadableRootDuringProbingKeepsPreviousLibrary)
{
    ASSERT_NO_FATAL_FAILURE(addModules(1));
    const auto external = root.getChildFile("removable");
    const auto hold = root.getChildFile("hold-workers");
    ASSERT_TRUE(external.createDirectory().wasOk());
    ASSERT_TRUE(hold.create().wasOk());
    ASSERT_TRUE(output.replaceWithText("<KNOWNPLUGINS scanComplete=\"1\"/>"));
    const auto saved = output.loadFileAsString();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(12);
    juce::StringArray skipped;
    const auto result = runFullScan(host, modules.getFullPathName() + ";" + external.getFullPathName(),
                                    output, {}, skipped, [&] {
        if (hold.existsAsFile() && trace(0).getSize() > 0) {
            EXPECT_TRUE(external.deleteFile());
            EXPECT_TRUE(hold.deleteFile());
        }
        return std::chrono::steady_clock::now() > deadline;
    });
    EXPECT_FALSE(hold.existsAsFile());
    EXPECT_TRUE(result.failed());
    EXPECT_TRUE(skipped.isEmpty());
    EXPECT_EQ(output.loadFileAsString(), saved);
}

class FullPluginScanExitTest : public FullPluginScanTest, public ::testing::WithParamInterface<int> {};

TEST_P(FullPluginScanExitTest, WorkerExitRecoversOnlyItsShard)
{
    constexpr int count = 32, failing = 14;
    ASSERT_NO_FATAL_FAILURE(addModules(count));
    const auto directive = module(failing).getFileName() + (GetParam() == 0 ? ".exit-zero" : ".exit");
    ASSERT_TRUE(root.getChildFile(directive).create().wasOk());
    juce::StringArray skipped;
    const auto result = runFullScan(host, modules.getFullPathName(), output, {}, skipped);
    ASSERT_TRUE(result.wasOk()) << result.getErrorMessage();
    ASSERT_EQ(skipped.size(), 1);
    EXPECT_EQ(skipped[0], module(failing).getFullPathName());
    ASSERT_NO_FATAL_FAILURE(expectInventory(count, 2, failing));

    const auto dead = probes(failing);
    ASSERT_EQ(dead.size(), 1u);
    std::map<DWORD, std::set<int>> byProcess;
    for (int i = 0; i < count; ++i) {
        const auto ids = probes(i);
        ASSERT_FALSE(ids.empty()) << i;
        for (auto pid : ids) byProcess[pid].insert(i);
    }
    EXPECT_EQ(byProcess.size(), 3u); // The two original processes and a single replacement.
    unsigned unaffected = 0;
    for (const auto& [pid, paths] : byProcess) {
        if (pid == dead.front() || paths.size() != count / 2) continue;
        for (int index : paths) EXPECT_EQ(probes(index).size(), 1u) << index;
        ++unaffected;
    }
    EXPECT_EQ(unaffected, 1u);
}

INSTANTIATE_TEST_SUITE_P(ExitCodes, FullPluginScanExitTest, ::testing::Values(0, 86));

TEST_F(FullPluginScanTest, CancellationReapsBothActiveWorkersAndPreservesPublishedBytes)
{
    ASSERT_NO_FATAL_FAILURE(addModules(32));
    const auto hold = root.getChildFile("hold-workers");
    ASSERT_TRUE(hold.create().wasOk());
    const char previous[] = "<KNOWNPLUGINS scanComplete=\"1\"/>\r\n";
    ASSERT_TRUE(output.replaceWithData(previous, sizeof(previous) - 1));

    using ProcessHandle = std::unique_ptr<void, decltype(&CloseHandle)>;
    std::map<DWORD, ProcessHandle> active;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    juce::StringArray skipped;
    const auto result = runFullScan(host, modules.getFullPathName(), output, {}, skipped, [&] {
        for (const auto& file : traces.findChildFiles(juce::File::findFiles, false, "*.pids")) {
            juce::MemoryBlock bytes;
            if (!file.loadFileAsData(bytes) || bytes.getSize() < sizeof(DWORD)) continue;
            DWORD pid = 0;
            std::memcpy(&pid, bytes.getData(), sizeof(pid));
            if (active.count(pid) == 0) {
                ProcessHandle process(OpenProcess(SYNCHRONIZE, FALSE, pid), CloseHandle);
                if (process && WaitForSingleObject(process.get(), 0) == WAIT_TIMEOUT)
                    active.emplace(pid, std::move(process));
            }
        }
        return active.size() == 2 || std::chrono::steady_clock::now() >= deadline;
    });
    EXPECT_TRUE(result.failed());
    EXPECT_TRUE(result.getErrorMessage().containsIgnoreCase("cancel"));
    EXPECT_EQ(active.size(), 2u);
    for (const auto& [pid, process] : active)
        EXPECT_EQ(WaitForSingleObject(process.get(), 0), WAIT_OBJECT_0) << pid;
    EXPECT_TRUE(hold.deleteFile());
    juce::MemoryBlock bytes;
    ASSERT_TRUE(output.loadFileAsData(bytes));
    ASSERT_EQ(bytes.getSize(), sizeof(previous) - 1);
    EXPECT_EQ(std::memcmp(bytes.getData(), previous, sizeof(previous) - 1), 0);
}
} // namespace
