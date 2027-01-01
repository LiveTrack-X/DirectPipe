#include <JuceHeader.h>
#include <gtest/gtest.h>
#include "UI/LegacyDpwim.h"
#include "Audio/BundledVst3.h"
#include "UI/PluginScanner.h"
#include "Audio/PluginDiscovery.h"
#include <stdexcept>
namespace {
const juce::String module = "DirectPipe Windows Input Mixer.vst3";
const juce::String binary = module + "/Contents/x86_64-win/DirectPipe Windows Input Mixer.vst3";
class PluginScannerTest : public ::testing::Test {
protected:
    void SetUp() override {
        juce::MessageManager::getInstance();
        root = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("dpwi-" + juce::Uuid().toString());
        ASSERT_TRUE(root.createDirectory());
    }
    void TearDown() override { root.deleteRecursively(); }
    juce::File root;
};
}

#if JUCE_WINDOWS
TEST_F(PluginScannerTest, LegacyDpwimManifestIsReadOnlyAndSeparateFromBundledCopy)
{
    using namespace directpipe;
    const auto managed = root.getChildFile("DirectPipe-DPWIM");
    const auto dir = managed.getChildFile("v0.3.5-012345abcdef");
    ASSERT_TRUE(dir.createDirectory());
    juce::File original;
    ASSERT_TRUE(bundled::prepareForTest(PluginSlot::Type::BuiltinDpwim,
                                         root.getChildFile("private"), original).wasOk());
    const auto old = dir.getChildFile(module);
    ASSERT_TRUE(original.copyDirectoryTo(old));
    auto* manifest = new juce::DynamicObject();
    juce::var record(manifest);
    manifest->setProperty("version", "0.3.5");
    manifest->setProperty("directory", dir.getFileName());
    manifest->setProperty("binarySha256", "77fd5e9c1ae904db0e2b18b722a5e623b54751d79cc21fd30b104ced98223a60");
    const auto file = managed.getChildFile("installed.json");
    ASSERT_TRUE(file.replaceWithText(juce::JSON::toString(record)));
    const auto when = file.getLastModificationTime();
    EXPECT_EQ(dpwim::installedBundle(managed), old);
    EXPECT_NE(old, original);
    EXPECT_EQ(when, file.getLastModificationTime());
    manifest->setProperty("binarySha256", juce::String::repeatedString("0", 64));
    ASSERT_TRUE(file.replaceWithText(juce::JSON::toString(record)));
    EXPECT_EQ(dpwim::installedBundle(managed), juce::File());
    EXPECT_TRUE(dir.getChildFile(binary).existsAsFile());
    EXPECT_TRUE(original.isDirectory());
}
#endif

TEST_F(PluginScannerTest, TargetedScanRetainsExternalCacheAndRetiresOnlySameManagedIdentity)
{
    const auto makeDescription = [](const juce::String& path, const juce::String& name, int identity) {
        juce::PluginDescription description;
        description.name = name;
        description.manufacturerName = "LiveTrack";
        description.pluginFormatName = "VST3";
        description.fileOrIdentifier = path;
        description.uniqueId = identity;
        description.deprecatedUid = identity;
        return description;
    };
    const auto name = juce::String("DirectPipe Windows Input Mixer");
    const auto old = makeDescription(root.getChildFile("v0.3.3-old").getChildFile(module).getFullPathName(), name, 123);
    const auto fresh = makeDescription(root.getChildFile("v0.3.4-new").getChildFile(module).getFullPathName(), name, 123);
    const auto newerCached = makeDescription(root.getChildFile("v0.3.5-cached").getChildFile(module).getFullPathName(), name, 123);
    const auto external = makeDescription(root.getParentDirectory().getChildFile("external-dpwim.vst3").getFullPathName(), name, 123);
    const auto unrelated = makeDescription(root.getChildFile("some-other-plugin.vst3").getFullPathName(), "External EQ", 456);
    const auto otherIdentity = makeDescription(root.getChildFile("v0.2.0-other").getChildFile(module).getFullPathName(), name, 789);
    juce::KnownPluginList cached, discovered;
    for (const auto& description : {old, external, unrelated, otherIdentity, newerCached}) cached.addType(description);
    cached.addToBlacklist("keep-existing-blacklist");
    discovered.addType(fresh);
    const auto resultXml = discovered.createXml();
    ASSERT_NE(resultXml, nullptr);

    // Intermediate targeted output cannot erase either existing cache or old versions.
    directpipe::plugin_scan::applyResults(cached, *resultXml, true);
    EXPECT_EQ(cached.getNumTypes(), 6);
    EXPECT_TRUE(cached.getTypeForFile(old.fileOrIdentifier));
    // Successful final output prunes the matching managed cache entry only.
    directpipe::plugin_scan::applyResults(cached, *resultXml, true, root);
    EXPECT_EQ(cached.getNumTypes(), 5);
    EXPECT_FALSE(cached.getTypeForFile(old.fileOrIdentifier));
    EXPECT_TRUE(cached.getTypeForFile(fresh.fileOrIdentifier));
    EXPECT_TRUE(cached.getTypeForFile(external.fileOrIdentifier));
    EXPECT_TRUE(cached.getTypeForFile(unrelated.fileOrIdentifier));
    EXPECT_TRUE(cached.getTypeForFile(otherIdentity.fileOrIdentifier));
    EXPECT_TRUE(cached.getTypeForFile(newerCached.fileOrIdentifier));
    EXPECT_TRUE(cached.getBlacklistedFiles().contains("keep-existing-blacklist"));
    juce::KnownPluginList reloaded;
    const auto saved = cached.createXml();
    reloaded.recreateFromXml(*saved);
    EXPECT_EQ(reloaded.getNumTypes(), 5);
    EXPECT_TRUE(reloaded.getTypeForFile(external.fileOrIdentifier));
    // An explicit full rescan keeps the original replacement behavior.
    directpipe::plugin_scan::applyResults(reloaded, *resultXml, false);
    EXPECT_EQ(reloaded.getNumTypes(), 1);
    EXPECT_TRUE(reloaded.getTypeForFile(fresh.fileOrIdentifier));
}

TEST_F(PluginScannerTest, TargetedDpwimUpdateMatchesBundleAndWindowsBinaryWithoutChangingLoadPath)
{
    const auto makeType = [](const juce::File& file, int identity = 123) {
        juce::PluginDescription type;
        type.name = "DirectPipe Windows Input Mixer";
        type.pluginFormatName = "VST3";
        type.manufacturerName = "LiveTrack";
        type.uniqueId = type.deprecatedUid = identity;
        type.fileOrIdentifier = file.getFullPathName();
        return type;
    };
    const auto managed = root.getChildFile("managed");
    const auto oldDir = managed.getChildFile("v0.3.4-old");
    const auto newDir = managed.getChildFile("v0.3.5-new");
    const auto external = makeType(root.getChildFile("v0.3.4-external").getChildFile(binary));
    const auto newer = makeType(managed.getChildFile("v0.3.6-newer").getChildFile(binary));
    const auto otherClass = makeType(managed.getChildFile("v0.3.4-other").getChildFile(binary), 456);
    const auto wrongBundle = makeType(oldDir.getChildFile("Other.vst3/Contents/x86_64-win").getChildFile(module));
    for (const auto& oldPath : {module, binary}) {
        for (const auto& newPath : {module, binary}) {
            SCOPED_TRACE((oldPath + " -> " + newPath).toStdString());
            const auto previous = makeType(oldDir.getChildFile(oldPath));
            const auto current = makeType(newDir.getChildFile(newPath));
            juce::KnownPluginList cached, discovered;
            for (const auto& type : {previous, external, newer, otherClass, wrongBundle})
                cached.addType(type);
            discovered.addType(current);
            directpipe::plugin_scan::applyResults(cached, *discovered.createXml(), true, managed);
            EXPECT_FALSE(cached.getTypeForFile(previous.fileOrIdentifier));
            for (const auto& type : {current, external, newer, otherClass, wrongBundle})
                EXPECT_TRUE(cached.getTypeForFile(type.fileOrIdentifier)) << type.fileOrIdentifier;
            EXPECT_EQ(cached.getNumTypes(), 5);
        }
    }
}

TEST_F(PluginScannerTest, IncrementalScanReusesMatchingModulesAndReplacesAllChangedShellClasses)
{
    using namespace directpipe::plugin_scan;
    const auto oldDll = root.getChildFile("EQ.dll");
    const auto removed = root.getChildFile("removed.dll");
    const auto added = root.getChildFile("added.dll");
    const auto bad = root.getChildFile("unreadable.dll");
    const auto bundle = root.getChildFile("Shell.vst3");
    const auto executable = bundle.getChildFile("Contents/x86_64-win/Shell.vst3");
    const auto metadata = bundle.getChildFile("Contents/Resources/moduleinfo.json");
    for (const auto& file : {oldDll, removed, bad, executable, metadata}) {
        ASSERT_TRUE(file.getParentDirectory().createDirectory());
        ASSERT_TRUE(file.replaceWithText("first"));
    }

    int shellClasses = 2;
    bool badNowLoads = false;
    juce::StringArray probed;
    const auto probe = [&](juce::OwnedArray<juce::PluginDescription>& found, const juce::String& path) {
        probed.add(path);
        if (path == bad.getFullPathName() && !badNowLoads) return;
        const bool shell = path == bundle.getFullPathName();
        for (int i = 0; i < (shell ? shellClasses : 1); ++i) {
            auto* type = found.add(new juce::PluginDescription());
            type->name = "Class " + juce::String(i);
            type->uniqueId = i + 1;
            type->fileOrIdentifier = shell ? executable.getFullPathName() : path;
            type->pluginFormatName = shell ? "VST3" : "VST";
        }
    };
    std::vector<DiscoveryFormat> formats{
        {"VST", {oldDll.getFullPathName(), removed.getFullPathName(), bad.getFullPathName()}, probe},
        {"VST3", {bundle.getFullPathName()}, probe}};
    const auto pedal = root.getChildFile("pedal");
    const auto output = root.getChildFile("discover.xml");
    const auto library = root.getChildFile("library.xml");
    Library cache;
    auto publish = [&](bool targeted = false) {
        auto results = juce::parseXML(output);
        return commitScan(cache, cache.revision, library, juce::Result::ok(), results.get(), targeted);
    };
    // A pre-incremental cache has descriptions but no trustworthy module stamps.
    ASSERT_TRUE(cache.createXml()->writeTo(library));
    ASSERT_TRUE(discover(formats, output, pedal, {}, library).wasOk());
    EXPECT_EQ(probed.size(), 4);
    ASSERT_TRUE(publish().wasOk());
    EXPECT_EQ(cache.getNumTypes(), 4);

    probed.clear();
    ASSERT_TRUE(discover(formats, output, pedal, {}, library).wasOk());
    EXPECT_EQ(probed, juce::StringArray{bad.getFullPathName()});
    const auto warm = juce::parseXML(output);
    ASSERT_TRUE(warm);
    EXPECT_EQ(warm->getIntAttribute("reused"), 3);

    // The inner Windows binary is JUCE's load identifier, while both classes
    // belong to the same outer bundle for fingerprinting and checkpoint reuse.
    int shellTypes = 0;
    for (const auto* type : warm->getChildWithTagNameIterator("PLUGIN")) {
        if (type->getStringAttribute("format") != "VST3") continue;
        EXPECT_EQ(type->getStringAttribute("file"), executable.getFullPathName());
        EXPECT_EQ(type->getStringAttribute("scanModule"), bundle.getFullPathName());
        ++shellTypes;
    }
    EXPECT_EQ(shellTypes, 2);
    const auto legacy = juce::parseXML(library);
    ASSERT_TRUE(legacy);
    for (auto* type : legacy->getChildWithTagNameIterator("PLUGIN"))
        type->removeAttribute("scanModule");
    ASSERT_TRUE(legacy->writeTo(library));
    probed.clear();
    ASSERT_TRUE(discover(formats, output, pedal, {}, library).wasOk());
    EXPECT_EQ(probed, (juce::StringArray{bad.getFullPathName(), bundle.getFullPathName()}));
    ASSERT_TRUE(publish().wasOk());
    probed.clear();

    const auto outerTime = bundle.getLastModificationTime();
    ASSERT_TRUE(executable.replaceWithText("replacement binary"));
    EXPECT_EQ(bundle.getLastModificationTime(), outerTime);
    ASSERT_TRUE(oldDll.replaceWithText("updated VST2"));
    ASSERT_TRUE(added.replaceWithText("new"));
    // An existing module outside the new search roots must leave a full result too.
    formats[0].candidates = {oldDll.getFullPathName(), added.getFullPathName(), bad.getFullPathName()};
    shellClasses = 1;
    ASSERT_TRUE(discover(formats, output, pedal, {}, library).wasOk());
    EXPECT_EQ(probed.size(), 4);
    EXPECT_TRUE(probed.contains(bundle.getFullPathName()));
    ASSERT_TRUE(publish().wasOk());
    EXPECT_FALSE(cache.getTypeForFile(removed.getFullPathName()));
    EXPECT_EQ(cache.getNumTypes(), 3);
    probed.clear();
    ASSERT_TRUE(metadata.replaceWithText("replacement metadata"));
    EXPECT_EQ(bundle.getLastModificationTime(), outerTime);
    ASSERT_TRUE(discover(formats, output, pedal, {}, library).wasOk());
    EXPECT_EQ(probed, (juce::StringArray{bad.getFullPathName(), bundle.getFullPathName()}));
    ASSERT_TRUE(publish().wasOk());

    // A single-file retry merges only that one result.
    badNowLoads = true;
    probed.clear();
    ASSERT_TRUE(discover({{"VST", {bad.getFullPathName()}, probe}}, output, pedal, {}).wasOk());
    EXPECT_EQ(probed, juce::StringArray{bad.getFullPathName()});
    ASSERT_TRUE(publish(true).wasOk());
    EXPECT_EQ(cache.getNumTypes(), 4);
    const auto saved = juce::parseXML(library);
    ASSERT_TRUE(saved);
    EXPECT_EQ(saved->getChildByName("FAILED_FILE"), nullptr);
    probed.clear();
    ASSERT_TRUE(discover(formats, output, pedal, {}, library).wasOk());
    EXPECT_TRUE(probed.isEmpty()); // The targeted merge retained unrelated fingerprints.

    probed.clear();
    ASSERT_TRUE(discover(formats, output, pedal, {}).wasOk()); // Explicit fresh full scan.
    EXPECT_EQ(probed.size(), 4);
}

TEST_F(PluginScannerTest, ScannerRemembersOverridesAndRecoversLegacyBundleRoots)
{
    using namespace directpipe::plugin_scan;
    const auto prefs = root.getChildFile("plugin-folders.xml");
    const auto cache = root.getChildFile("plugin-cache.xml");
    const auto custom = root.getChildFile(juce::String::fromUTF8("My;VST & 음악"));
    const auto original = root.getChildFile("default").getFullPathName();
    const auto current = root.getChildFile("new-default").getFullPathName();
    juce::XmlElement legacy("KNOWNPLUGINS");
    legacy.createNewChildElement("PLUGIN")->setAttribute("file",
        custom.getChildFile("Fx.vst3/Contents/x86_64-win/Fx.vst3").getFullPathName());
    legacy.createNewChildElement("PLUGIN")->setAttribute("file",
        juce::File(original).getChildFile("vendor/plugin.dll").getFullPathName());
    legacy.createNewChildElement("PLUGIN")->setAttribute("file", "AudioUnit:Effects/identifier");
    ASSERT_TRUE(legacy.writeTo(cache));
    EXPECT_EQ(loadScanFolders(prefs, {original}, cache),
              (juce::StringArray{original, custom.getFullPathName()}));
    ASSERT_TRUE(saveScanFolders(prefs, {custom.getFullPathName()}, {original}));
    EXPECT_EQ(loadScanFolders(prefs, {original, current}, cache),
              (juce::StringArray{current, custom.getFullPathName()}));
    ASSERT_TRUE(saveScanFolders(prefs, {original}, {original}));
    EXPECT_EQ(loadScanFolders(prefs, {original}, cache), juce::StringArray{original});
}

TEST_F(PluginScannerTest, ScannerRetriesTransientFailuresRetainsUnavailableRootsAndHonoursRemoval)
{
    using namespace directpipe::plugin_scan;
    const auto a = root.getChildFile("a");
    const auto b = root.getChildFile("b");
    const auto left = a.getChildFile("retry.dll");
    const auto right = b.getChildFile("old.dll");
    const auto crashed = b.getChildFile("crashed.dll");
    for (const auto& file : {left, right, crashed}) {
        ASSERT_TRUE(file.getParentDirectory().createDirectory());
        ASSERT_TRUE(file.replaceWithText("unchanged binary"));
    }
    const auto cacheFilePath = root.getChildFile("published.xml");
    const auto output = root.getChildFile("scan.xml");
    const auto marker = root.getChildFile("marker");
    Library library;
    bool ready = false;
    juce::StringArray probed;
    DiscoveryFormat vst{"VST", {left.getFullPathName(), right.getFullPathName(), crashed.getFullPathName()},
        [&](juce::OwnedArray<juce::PluginDescription>& found, const juce::String& path) {
            probed.add(path);
            if (path == left.getFullPathName() && !ready) return;
            auto* type = found.add(new juce::PluginDescription());
            type->name = juce::File(path).getFileName();
            type->fileOrIdentifier = path;
            type->pluginFormatName = "VST";
            type->uniqueId = 42;
        }};
    const auto publish = [&](const juce::StringArray& blocked, const juce::StringArray& offline) {
        probed.clear();
        ASSERT_TRUE(discover({vst}, output, marker, blocked, cacheFilePath, nullptr, offline).wasOk());
        const auto result = juce::parseXML(output);
        ASSERT_TRUE(result);
        ASSERT_TRUE(commitScan(library, library.revision, cacheFilePath, juce::Result::ok(), result.get(), false).wasOk());
    };
    ASSERT_NO_FATAL_FAILURE(publish({crashed.getFullPathName()}, {}));
    EXPECT_EQ(library.getNumTypes(), 1);
    ready = true;
    vst.candidates = juce::StringArray{left.getFullPathName()};
    ASSERT_NO_FATAL_FAILURE(publish({}, {b.getFullPathName()}));
    EXPECT_EQ(probed, juce::StringArray{left.getFullPathName()});
    EXPECT_EQ(library.getNumTypes(), 2);
    EXPECT_TRUE(library.getBlacklistedFiles().contains(crashed.getFullPathName()));
    const auto result = juce::parseXML(output);
    ASSERT_TRUE(result);
    EXPECT_EQ(result->getIntAttribute("offline"), 1);
    vst.candidates.add(right.getFullPathName());
    vst.candidates.add(crashed.getFullPathName());
    ASSERT_NO_FATAL_FAILURE(publish({}, {}));
    EXPECT_TRUE(probed.isEmpty());
    EXPECT_EQ(library.getNumTypes(), 2);
    EXPECT_TRUE(library.getBlacklistedFiles().contains(crashed.getFullPathName()));
    vst.candidates = juce::StringArray{left.getFullPathName()};
    ASSERT_NO_FATAL_FAILURE(publish({}, {}));
    EXPECT_EQ(library.getNumTypes(), 1);
    EXPECT_TRUE(library.getBlacklistedFiles().isEmpty());
}

TEST_F(PluginScannerTest, ScannerCrashResumesFromBoundedCheckpointWithoutPublishingIt)
{
    using namespace directpipe::plugin_scan;
    juce::StringArray files;
    for (int i = 0; i < 10; ++i) {
        const auto file = root.getChildFile(juce::String(i) + ".dll");
        ASSERT_TRUE(file.replaceWithText("test"));
        files.add(file.getFullPathName());
    }
    const auto output = root.getChildFile("checkpoint.xml");
    const auto pedal = root.getChildFile("pedal");
    int probes = 0;
    const auto probe = [&](juce::OwnedArray<juce::PluginDescription>&, const juce::String& path) {
        ++probes;
        if (path == files[8]) throw std::runtime_error("fixture scan interrupted");
    };
    const std::vector<DiscoveryFormat> formats{{"VST", files, probe}};
    EXPECT_THROW(discover(formats, output, pedal, {}), std::runtime_error);
    EXPECT_EQ(readCrashMarker(pedal), files[8]);
    const auto checkpoint = juce::parseXML(output);
    ASSERT_TRUE(checkpoint);
    EXPECT_FALSE(checkpoint->getBoolAttribute("scanComplete"));
    EXPECT_EQ(checkpoint->getIntAttribute("probed"), 8);
    probes = 0;
    ASSERT_TRUE(discover(formats, output, pedal, {files[8]}).wasOk());
    EXPECT_EQ(probes, 1);
    const auto completed = juce::parseXML(output);
    ASSERT_TRUE(completed);
    EXPECT_EQ(completed->getIntAttribute("reused"), 8);
    EXPECT_TRUE(completed->getBoolAttribute("scanComplete"));
    EXPECT_TRUE(readCrashMarker(pedal).isEmpty());
}

TEST_F(PluginScannerTest, ScannerCrashMarkerPreservesUnicodeAndRejectsMalformedRecords)
{
    using namespace directpipe::plugin_scan;
    const auto marker = root.getChildFile("crash-marker");
    const auto output = root.getChildFile("results.xml");
    const auto path = root.getChildFile(juce::String::fromUTF8(u8"\uC74C\uC131-\U0001F3A4.vst3")).getFullPathName();
    const auto probe = [&](juce::OwnedArray<juce::PluginDescription>&, const juce::String& id) {
        if (id == path) throw std::runtime_error("interrupted fixture probe");
    };
    // An empty scan never needs to create a mapped file.
    ASSERT_TRUE(discover({}, output, root.getChildFile("absent/marker"), {}).wasOk());
    EXPECT_FALSE(root.getChildFile("absent").exists());
    const std::vector<DiscoveryFormat> formats{{"VST3", {"earlier successful module", path}, probe}};
    EXPECT_THROW(discover(formats, output, marker, {}), std::runtime_error);
    EXPECT_EQ(readCrashMarker(marker), path);

    juce::MemoryBlock record;
    ASSERT_TRUE(marker.loadFileAsData(record));
    ASSERT_GT(record.getSize(), 16u);
    const auto* original = static_cast<const char*>(record.getData());
    ASSERT_TRUE(marker.replaceWithData(original, record.getSize() - 1));
    EXPECT_TRUE(readCrashMarker(marker).isEmpty());
    auto badLength = record;
    std::memset(static_cast<char*>(badLength.getData()) + 4, 0xff, 4);
    ASSERT_TRUE(marker.replaceWithData(badLength.getData(), badLength.getSize()));
    EXPECT_TRUE(readCrashMarker(marker).isEmpty());
    auto badPayload = record;
    static_cast<char*>(badPayload.getData())[8] = static_cast<char>(0xc0);  // Invalid overlong UTF-8.
    ASSERT_TRUE(marker.replaceWithData(badPayload.getData(), badPayload.getSize()));
    EXPECT_TRUE(readCrashMarker(marker).isEmpty());

    ASSERT_TRUE(discover({}, output, marker, {}).wasOk());
    EXPECT_FALSE(marker.exists());
}

TEST_F(PluginScannerTest, ChainLibraryRestoresPublishedCacheAndTracksOnlyCommittedScans)
{
    using namespace directpipe::plugin_scan;
    const auto file = root.getChildFile("plugin-cache.xml");
    juce::PluginDescription saved;
    saved.name = "Installed EQ";
    saved.pluginFormatName = "VST3";
    saved.fileOrIdentifier = root.getChildFile("Eq.vst3").getFullPathName();
    juce::KnownPluginList list;
    list.addType(saved);
    auto xml = list.createXml();
    xml->createNewChildElement("FAILED_FILE")->setAttribute("path", "Rejected.dll");
    ASSERT_TRUE(xml->writeTo(file)); // Historical cache with no completion marker.
    directpipe::VSTChain chain;
    auto library = chain.getPluginLibrary();
    library->loadOnce(file);
    EXPECT_TRUE(chain.getKnownPlugins().getTypeForFile(saved.fileOrIdentifier));
    EXPECT_TRUE(library->skippedFiles.contains("Rejected.dll"));
    juce::PluginDescription direct = saved;
    direct.name = "Runtime discovery";
    direct.fileOrIdentifier = root.getChildFile("Direct.vst3").getFullPathName();
    library->addType(direct); // Same list used by VSTChain::scanForPlugins.

    juce::PluginDescription found = saved;
    found.name = "Retry result";
    found.fileOrIdentifier = root.getChildFile("Retry.vst3").getFullPathName();
    juce::KnownPluginList discovered;
    discovered.addType(found);
    auto result = discovered.createXml();
    result->setAttribute("scanComplete", false);
    const auto firstScan = library->revision;
    EXPECT_TRUE(commitScan(*library, firstScan, file, juce::Result::ok(), result.get(), true).failed());
    EXPECT_EQ(library->revision, firstScan);
    EXPECT_FALSE(chain.getKnownPlugins().getTypeForFile(found.fileOrIdentifier));
    const auto checkpoint = root.getChildFile("partial.xml");
    ASSERT_TRUE(result->writeTo(checkpoint));
    Library partial;
    partial.loadOnce(checkpoint);
    EXPECT_EQ(partial.getNumTypes(), 0);

    result->setAttribute("scanComplete", true);
    ASSERT_TRUE(commitScan(*library, firstScan, file, juce::Result::ok(), result.get(), true).wasOk());
    EXPECT_TRUE(chain.getKnownPlugins().getTypeForFile(found.fileOrIdentifier));
    EXPECT_TRUE(chain.getKnownPlugins().getTypeForFile(direct.fileOrIdentifier));
    const auto newest = file.loadFileAsString();
    result->getChildByName("PLUGIN")->setAttribute("version", "older retry");
    for (const bool targeted : {false, true}) {
        const auto stale = commitScan(*library, firstScan, file, juce::Result::ok(), result.get(), targeted);
        EXPECT_TRUE(stale.failed());
        EXPECT_TRUE(stale.getErrorMessage().containsIgnoreCase("scan again"));
    }
    EXPECT_EQ(file.loadFileAsString(), newest);
    EXPECT_EQ(chain.getKnownPlugins().getTypeForFile(found.fileOrIdentifier)->version, found.version);
    // The same window can start a new targeted scan against the latest library.
    result->getChildByName("PLUGIN")->setAttribute("version", "new retry");
    ASSERT_TRUE(commitScan(*library, library->revision, file, juce::Result::ok(), result.get(), true).wasOk());
    EXPECT_EQ(chain.getKnownPlugins().getTypeForFile(found.fileOrIdentifier)->version, "new retry");
    directpipe::PluginScannerComponent scanner(chain, root);
    juce::TableListBox* table = nullptr;
    for (auto* child : scanner.getChildren())
        if (auto* listBox = dynamic_cast<juce::TableListBox*>(child)) table = listBox;
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(table->getTableListBoxModel()->getNumRows(), 3);
    const auto generation = library->revision;
    ASSERT_TRUE(file.deleteFile());
    library->clearAfterDeletion();
    EXPECT_TRUE(commitScan(*library, generation, file, juce::Result::ok(), result.get(), true).failed());
    EXPECT_FALSE(file.exists());
    library->dispatchPendingMessages();
    EXPECT_NE(library->revision, generation);
    EXPECT_EQ(table->getTableListBoxModel()->getNumRows(), 0);
    EXPECT_EQ(chain.getKnownPlugins().getNumTypes(), 0);
    EXPECT_TRUE(library->skippedFiles.isEmpty());
}

TEST_F(PluginScannerTest, TargetedScannerOffersNoGlobalCacheResetWhenItsDirectoriesChange)
{
    directpipe::VSTChain chain;
    directpipe::PluginScannerComponent normal(chain), targeted(chain, root);
    const auto findButton = [](juce::Component& window, const juce::String& text) -> juce::TextButton* {
        for (auto* child : window.getChildren())
            if (auto* button = dynamic_cast<juce::TextButton*>(child))
                if (button->getButtonText() == text) return button;
        return nullptr;
    };
    ASSERT_NE(findButton(normal, "Clear Cache & Rescan"), nullptr);
    EXPECT_EQ(findButton(targeted, "Clear Cache & Rescan"), nullptr);
    EXPECT_NE(findButton(targeted, "Scan for Plugins"), nullptr);
    juce::ListBox* directories = nullptr;
    for (auto* child : targeted.getChildren())
        if (child->getName() == "Scan Directories")
            directories = dynamic_cast<juce::ListBox*>(child);
    ASSERT_NE(directories, nullptr);
    ASSERT_EQ(directories->getModel()->getNumRows(), 1);
    directories->selectRow(0);
    auto* remove = findButton(targeted, "- Remove");
    ASSERT_NE(remove, nullptr);
    remove->onClick();
    EXPECT_EQ(directories->getModel()->getNumRows(), 0);
    EXPECT_EQ(findButton(targeted, "Clear Cache & Rescan"), nullptr);
}

TEST_F(PluginScannerTest, IncompleteFullScanPreservesLastCompleteListInMemoryAndOnDisk)
{
    directpipe::plugin_scan::Library cached;
    juce::PluginDescription installed;
    installed.name = "Previously discovered EQ";
    installed.fileOrIdentifier = root.getChildFile("eq.vst3").getFullPathName();
    installed.pluginFormatName = "VST3";
    cached.addType(installed);
    cached.addToBlacklist("old-exclusion");
    const auto file = root.getChildFile("plugin-cache.xml");
    ASSERT_TRUE(cached.createXml()->writeTo(file));
    const auto previous = file.loadFileAsString();

    // The child can leave a well-formed checkpoint containing only the first VST.
    juce::KnownPluginList checkpoint;
    juce::PluginDescription found;
    found.name = "New compressor";
    found.fileOrIdentifier = root.getChildFile("compressor.vst3").getFullPathName();
    found.pluginFormatName = "VST3";
    checkpoint.addType(found);
    auto xml = checkpoint.createXml();
    using directpipe::plugin_scan::commitScan;
    EXPECT_TRUE(commitScan(cached, cached.revision, file, juce::Result::fail("Scanner timed out"), xml.get(), false).failed());
    EXPECT_TRUE(commitScan(cached, cached.revision, file, juce::Result::ok(), xml.get(), false).failed());
    EXPECT_TRUE(commitScan(cached, cached.revision, file, juce::Result::ok(), nullptr, false).failed());
    xml->setAttribute("scanComplete", true);
    EXPECT_TRUE(commitScan(cached, cached.revision, file, juce::Result::fail("Scanner exited"), xml.get(), false).failed());
    EXPECT_EQ(file.loadFileAsString(), previous);
    EXPECT_EQ(cached.getNumTypes(), 1);
    EXPECT_TRUE(cached.getTypeForFile(installed.fileOrIdentifier));
    EXPECT_TRUE(cached.getBlacklistedFiles().contains("old-exclusion"));

    // A successful targeted scan preserves entries added on disk since the window opened.
    directpipe::plugin_scan::Library newlyOpened;
    ASSERT_TRUE(commitScan(newlyOpened, newlyOpened.revision, file, juce::Result::ok(), xml.get(), true).wasOk());
    EXPECT_EQ(newlyOpened.getNumTypes(), 2);
    EXPECT_TRUE(newlyOpened.getBlacklistedFiles().contains("old-exclusion"));
    // A successful full scan, even an empty scan, is authoritative.
    ASSERT_TRUE(commitScan(cached, cached.revision, file, juce::Result::ok(), xml.get(), false).wasOk());
    EXPECT_EQ(cached.getNumTypes(), 1);
    EXPECT_TRUE(cached.getTypeForFile(found.fileOrIdentifier));
    EXPECT_TRUE(cached.getBlacklistedFiles().isEmpty());
    juce::XmlElement empty("KNOWNPLUGINS");
    empty.setAttribute("scanComplete", true);
    ASSERT_TRUE(commitScan(cached, cached.revision, file, juce::Result::ok(), &empty, false).wasOk());
    EXPECT_EQ(cached.getNumTypes(), 0);
    const auto saved = juce::parseXML(file);
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getNumChildElements(), 0);
}
