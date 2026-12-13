#include <JuceHeader.h>
#include <gtest/gtest.h>
#include "UI/DpwimInstaller.h"
#include "UI/PluginScanner.h"
#include "Audio/PluginDiscovery.h"
#include <atomic>
#include <cstring>
#include <stdexcept>
#include <thread>
#if JUCE_WINDOWS
#include <windows.h>
#endif

using namespace directpipe::dpwim;
namespace {
const juce::String module = "DirectPipe Windows Input Mixer.vst3";
const juce::String binary = module + "/Contents/x86_64-win/DirectPipe Windows Input Mixer.vst3";
constexpr auto published034Sha256 = "b695f2af9625beca43f83e25c4496c575b76c85dc4c0c85cb3a855b9a9531e6c";
const BundleInspector fixtureInspector = [](const juce::File& bundle, const juce::String&) {
    return bundle.getChildFile("Contents/x86_64-win/DirectPipe Windows Input Mixer.vst3").existsAsFile()
        ? juce::Result::ok() : juce::Result::fail("missing binary");
};
juce::MemoryBlock zipOf(const std::vector<std::pair<juce::String, juce::String>>& files)
{
    juce::ZipFile::Builder builder;
    for (const auto& item : files) {
        const auto utf8 = item.second.toRawUTF8();
        builder.addEntry(new juce::MemoryInputStream(utf8, item.second.getNumBytesAsUTF8(), true), 6, item.first, juce::Time::getCurrentTime());
    }
    juce::MemoryOutputStream stream;
    EXPECT_TRUE(builder.writeToStream(stream, nullptr));
    return stream.getMemoryBlock();
}
Release releaseFor(const juce::MemoryBlock& zip, const juce::String& version = "0.3.4")
{
    Release r; r.version = version; r.assetName = "DPWIM-v" + version + "-Windows-x64-VST3.zip";
    r.url = "https://github.com/LiveTrack-X/DPWIM/releases/download/v" + version + "/" + r.assetName;
    r.sha256 = juce::SHA256(zip).toHexString(); return r;
}
juce::var releaseJson(const Release& r, int size = 100)
{
    auto root = new juce::DynamicObject(); root->setProperty("tag_name", "v" + r.version);
    root->setProperty("draft", false); root->setProperty("prerelease", false);
    auto asset = new juce::DynamicObject(); asset->setProperty("name", r.assetName);
    asset->setProperty("browser_download_url", r.url); asset->setProperty("digest", "sha256:" + r.sha256);
    asset->setProperty("size", size); juce::Array<juce::var> assets{juce::var(asset)};
    root->setProperty("assets", assets); return juce::var(root);
}
class DpwimInstallerTest : public ::testing::Test {
protected:
    void SetUp() override {
        juce::MessageManager::getInstance();
        root = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("dpwi-" + juce::Uuid().toString());
        ASSERT_TRUE(root.createDirectory());
    }
    void TearDown() override { root.deleteRecursively(); }
    juce::File root;
    std::atomic<bool> cancel{false};
};
}

TEST_F(DpwimInstallerTest, StableReleaseRequiresExactWindowsAssetAndDigest)
{
    const auto zip = zipOf({{binary, "one"}}); const auto expected = releaseFor(zip);
    Release parsed; EXPECT_TRUE(parseRelease(releaseJson(expected), parsed));
    EXPECT_EQ(parsed.url, expected.url); EXPECT_EQ(parsed.sha256, expected.sha256);
    for (const auto& badVersion : {"../0.3.4", "0.3.4-beta", "00.3.4", "0.3", "0.3.70000"}) EXPECT_FALSE(validVersion(badVersion));
    EXPECT_LT(compareVersions("0.9.9", "0.10.0"), 0);
    auto bad = releaseJson(expected); bad.getDynamicObject()->setProperty("prerelease", true);
    EXPECT_FALSE(parseRelease(bad, parsed));
    for (const auto& url : {"http://github.com/a.zip", "https://example.org/a.zip", "https://github.com/Other/DPWIM/a.zip"}) {
        auto r = expected; r.url = url; EXPECT_FALSE(parseRelease(releaseJson(r), parsed));
    }
    auto r = expected; r.sha256 = "bad"; EXPECT_FALSE(parseRelease(releaseJson(r), parsed));
    EXPECT_FALSE(parseRelease(releaseJson(expected, 40 * 1024 * 1024), parsed));
}

TEST_F(DpwimInstallerTest, InstallAndUpdateKeepOldFilesAndPublishManifestLast)
{
    auto zip = zipOf({{binary, "old"}, {"LICENSE", "license"}}); auto r = releaseFor(zip);
    const auto old = installArchive(root, r, zip, cancel, fixtureInspector);
    ASSERT_TRUE(old.success) << old.message; EXPECT_TRUE(old.bundle.isDirectory());
    ASSERT_TRUE(installedCopy(root, fixtureInspector).success);
    const auto oldManifest = root.getChildFile("installed.json").loadFileAsString();
    zip = zipOf({{binary, "new"}}); r = releaseFor(zip, "0.3.5");
    const auto rejecting = [](const juce::File&, const juce::String&) { return juce::Result::fail("version mismatch"); };
    EXPECT_FALSE(installArchive(root, r, zip, cancel, rejecting).success);
    EXPECT_EQ(root.getChildFile("installed.json").loadFileAsString(), oldManifest);
    const auto newer = installArchive(root, r, zip, cancel, fixtureInspector);
    ASSERT_TRUE(newer.success) << newer.message; EXPECT_NE(newer.bundle, old.bundle);
    EXPECT_EQ(old.bundle.getChildFile("Contents/x86_64-win/DirectPipe Windows Input Mixer.vst3").loadFileAsString(), "old");
    EXPECT_EQ(installedCopy(root, fixtureInspector).version, "0.3.5");
}

TEST_F(DpwimInstallerTest, BadChecksumTraversalAndCaseDuplicatesCannotChangePreviousInstall)
{
    const auto good = zipOf({{binary, "good"}});
    ASSERT_TRUE(installArchive(root, releaseFor(good), good, cancel, fixtureInspector).success);
    const auto before = root.getChildFile("installed.json").loadFileAsString();
    auto wrong = releaseFor(good); wrong.sha256 = juce::String::repeatedString("0", 64);
    EXPECT_FALSE(installArchive(root, wrong, good, cancel, fixtureInspector).success);
    for (const auto& entry : {"../escape.dll", "C:/escape.dll", "DirectPipe Windows Input Mixer.vst3/../escape", "DirectPipe Windows Input Mixer.vst3/CON", "DirectPipe Windows Input Mixer.vst3/name:ads", "DirectPipe Windows Input Mixer.vst3/name. "}) {
        const auto zip = zipOf({{binary, "evil"}, {entry, "bad"}});
        EXPECT_FALSE(installArchive(root, releaseFor(zip), zip, cancel, fixtureInspector).success) << entry;
    }
    const auto duplicate = zipOf({{binary, "one"}, {binary.toUpperCase(), "two"}});
    EXPECT_FALSE(installArchive(root, releaseFor(duplicate), duplicate, cancel, fixtureInspector).success);
    EXPECT_EQ(root.getChildFile("installed.json").loadFileAsString(), before);
    EXPECT_FALSE(root.getSiblingFile("escape.dll").exists());
    cancel.store(true);
    EXPECT_FALSE(installArchive(root, releaseFor(good), good, cancel, fixtureInspector).success);
    EXPECT_EQ(root.getChildFile("installed.json").loadFileAsString(), before);
}

TEST_F(DpwimInstallerTest, EqualAndNewerInstallAvoidDownloadsAndDowngrades)
{
    const auto zip = zipOf({{binary, "current"}}); const auto r = releaseFor(zip, "0.3.5");
    ASSERT_TRUE(installArchive(root, r, zip, cancel, fixtureInspector).success);
    const auto before = root.getChildFile("installed.json").loadFileAsString();
    for (const auto& offered : {"0.3.5", "0.3.4"}) {
        int calls = 0; auto latest = releaseFor(zip, offered);
        Fetch fetch = [&](const juce::String& url, juce::MemoryBlock& bytes, int64_t, const std::atomic<bool>&) {
            ++calls; EXPECT_TRUE(url.endsWith("/releases/latest"));
            const auto json = juce::JSON::toString(releaseJson(latest));
            bytes.replaceAll(json.toRawUTF8(), json.getNumBytesAsUTF8()); return juce::Result::ok();
        };
        const auto result = installLatest(root, fetch, cancel, fixtureInspector);
        EXPECT_TRUE(result.success); EXPECT_TRUE(result.unchanged); EXPECT_EQ(calls, 1);
        EXPECT_EQ(root.getChildFile("installed.json").loadFileAsString(), before);
    }
}

#if JUCE_WINDOWS
TEST_F(DpwimInstallerTest, PublishRetriesTemporaryDirectoryLockAndPreservesManifestIfStillLocked)
{
    struct StagingLock : juce::Logger {
        StagingLock() : previous(getCurrentLogger()) { setCurrentLogger(this); }
        ~StagingLock() override { setCurrentLogger(previous); release(); }
        void release() {
            if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
            handle = INVALID_HANDLE_VALUE;
        }
        void logMessage(const juce::String& message) override {
            if (handle != INVALID_HANDLE_VALUE && message.startsWith("[DPWIM] Retrying installation publish")) {
                ++retryMessages;
                firstError = message.fromLastOccurrenceOf(" ", false, false).getIntValue();
                if (onFirstRetry) onFirstRetry();
            }
        }
        juce::Logger* previous;
        HANDLE handle = INVALID_HANDLE_VALUE;
        int retryMessages = 0, firstError = 0;
        std::function<void()> onFirstRetry;
    } lock;
    const BundleInspector lockStage = [&](const juce::File& bundle, const juce::String& version) {
        const auto check = fixtureInspector(bundle, version);
        const auto staging = bundle.getParentDirectory();
        if (check.failed() || !staging.getFileName().startsWith(".dpwim-")) return check;
        lock.handle = CreateFileW(staging.getFullPathName().toWideCharPointer(), GENERIC_READ,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        return lock.handle != INVALID_HANDLE_VALUE ? juce::Result::ok()
            : juce::Result::fail("Fixture failed to lock the staging directory");
    };

    // Release only after MoveFileExW has actually encountered the held directory.
    lock.onFirstRetry = [&] { lock.release(); };
    const auto first = zipOf({{binary, "first"}});
    const auto installed = installArchive(root, releaseFor(first), first, cancel, lockStage);
    ASSERT_TRUE(installed.success) << installed.message;
    EXPECT_EQ(lock.retryMessages, 1);
    EXPECT_TRUE(lock.firstError == ERROR_ACCESS_DENIED || lock.firstError == ERROR_SHARING_VIOLATION
                || lock.firstError == ERROR_LOCK_VIOLATION) << lock.firstError;
    const auto manifest = root.getChildFile("installed.json").loadFileAsString();

    lock.onFirstRetry = {};
    const auto next = zipOf({{binary, "next"}});
    const auto release = releaseFor(next, "0.3.5");
    const auto blocked = installArchive(root, release, next, cancel, lockStage);
    EXPECT_FALSE(blocked.success);
    EXPECT_TRUE(blocked.message.contains("Windows error ")) << blocked.message;
    EXPECT_EQ(lock.retryMessages, 2);
    EXPECT_EQ(root.getChildFile("installed.json").loadFileAsString(), manifest);
    lock.release();

    lock.onFirstRetry = [&] { cancel.store(true); lock.release(); };
    const auto cancelled = installArchive(root, release, next, cancel, lockStage);
    EXPECT_FALSE(cancelled.success);
    EXPECT_TRUE(cancelled.message.contains("cancelled")) << cancelled.message;
    EXPECT_EQ(lock.retryMessages, 3);
    EXPECT_EQ(root.getChildFile("installed.json").loadFileAsString(), manifest);
    EXPECT_EQ(installedCopy(root, fixtureInspector).version, "0.3.4");
}
#endif

TEST_F(DpwimInstallerTest, NewerInstallPublishedDuringDownloadCannotBeDowngraded)
{
    const auto originalZip = zipOf({{binary, "original"}});
    const auto original = installArchive(root, releaseFor(originalZip, "0.3.3"), originalZip, cancel, fixtureInspector);
    ASSERT_TRUE(original.success) << original.message;
    const auto offeredZip = zipOf({{binary, "offered"}});
    const auto offered = releaseFor(offeredZip, "0.3.4");
    const auto newerZip = zipOf({{binary, "newer"}});
    juce::String newerManifest;
    int calls = 0;
    Fetch fetch = [&](const juce::String& url, juce::MemoryBlock& bytes, int64_t, const std::atomic<bool>&) {
        ++calls;
        if (url.endsWith("/releases/latest")) {
            const auto json = juce::JSON::toString(releaseJson(offered));
            bytes.replaceAll(json.toRawUTF8(), json.getNumBytesAsUTF8());
        } else {
            EXPECT_EQ(url, offered.url);
            const auto newer = installArchive(root, releaseFor(newerZip, "0.3.5"), newerZip, cancel, fixtureInspector);
            EXPECT_TRUE(newer.success) << newer.message;
            if (!newer.success) return juce::Result::fail("Fixture failed to publish the newer installation");
            newerManifest = root.getChildFile("installed.json").loadFileAsString();
            bytes = offeredZip;
        }
        return juce::Result::ok();
    };
    const auto result = installLatest(root, fetch, cancel, fixtureInspector);
    ASSERT_TRUE(result.success) << result.message;
    EXPECT_TRUE(result.unchanged);
    EXPECT_EQ(result.version, "0.3.5");
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(installedCopy(root, fixtureInspector).version, "0.3.5");
    EXPECT_EQ(root.getChildFile("installed.json").loadFileAsString(), newerManifest);
}

TEST_F(DpwimInstallerTest, TargetedScanRetainsExternalCacheAndRetiresOnlySameManagedIdentity)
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

TEST_F(DpwimInstallerTest, TargetedDpwimUpdateMatchesBundleAndWindowsBinaryWithoutChangingLoadPath)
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

TEST_F(DpwimInstallerTest, IncrementalScanReusesMatchingModulesAndReplacesAllChangedShellClasses)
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

TEST_F(DpwimInstallerTest, ScannerRemembersOverridesAndRecoversLegacyBundleRoots)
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

TEST_F(DpwimInstallerTest, ScannerRetriesTransientFailuresRetainsUnavailableRootsAndHonoursRemoval)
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

TEST_F(DpwimInstallerTest, ScannerCrashResumesFromBoundedCheckpointWithoutPublishingIt)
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

TEST_F(DpwimInstallerTest, ScannerCrashMarkerPreservesUnicodeAndRejectsMalformedRecords)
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

TEST_F(DpwimInstallerTest, ChainLibraryRestoresPublishedCacheAndTracksOnlyCommittedScans)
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

TEST_F(DpwimInstallerTest, InstallerScannerOffersNoGlobalCacheResetWhenItsDirectoriesChange)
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

TEST_F(DpwimInstallerTest, IncompleteFullScanPreservesLastCompleteListInMemoryAndOnDisk)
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

TEST_F(DpwimInstallerTest, FailedNetworkAndInvalidManifestLeaveExistingFilesUntouched)
{
    const auto zip = zipOf({{binary, "good"}});
    ASSERT_TRUE(installArchive(root, releaseFor(zip), zip, cancel, fixtureInspector).success);
    const auto before = root.getChildFile("installed.json").loadFileAsString();
    Fetch noNetwork = [](const juce::String&, juce::MemoryBlock&, int64_t, const std::atomic<bool>&) { return juce::Result::fail("offline"); };
    EXPECT_FALSE(installLatest(root, noNetwork, cancel).success);
    EXPECT_EQ(root.getChildFile("installed.json").loadFileAsString(), before);
    ASSERT_TRUE(root.getChildFile("installed.json").replaceWithText(R"({"version":"0.3.4","directory":"../../outside"})"));
    EXPECT_FALSE(installedCopy(root, fixtureInspector).success);
    EXPECT_FALSE(inspectBundle(root, "0.3.4"));
}

TEST_F(DpwimInstallerTest, DestroyingOwnerCancelsWorkerWithoutCallingDeadUi)
{
    auto finished = std::make_shared<std::atomic<bool>>(false);
    auto started = std::make_shared<std::atomic<bool>>(false);
    std::atomic<int> callbacks{0};
    Fetch fetch = [finished, started](const juce::String&, juce::MemoryBlock&, int64_t, const std::atomic<bool>& cancelled) {
        started->store(true);
        while (!cancelled.load()) std::this_thread::yield();
        finished->store(true); return juce::Result::fail("cancelled");
    };
    {
        Installer installer;
        ASSERT_TRUE(installer.start(root, [&](Outcome) { ++callbacks; }, fetch));
        EXPECT_FALSE(installer.start(root, [](Outcome) {}, fetch));
        const auto deadline = juce::Time::getMillisecondCounterHiRes() + 2000.0;
        while (!started->load() && juce::Time::getMillisecondCounterHiRes() < deadline) std::this_thread::yield();
        ASSERT_TRUE(started->load());
    }
    const auto deadline = juce::Time::getMillisecondCounterHiRes() + 2000.0;
    while (!finished->load() && juce::Time::getMillisecondCounterHiRes() < deadline) std::this_thread::yield();
    EXPECT_TRUE(finished->load()); EXPECT_EQ(callbacks.load(), 0);
}

TEST_F(DpwimInstallerTest, PublishedArchivePassesRealIdentityAndInstallation)
{
    const auto archivePath = juce::SystemStats::getEnvironmentVariable("DIRECTPIPE_DPWIM_TEST_ARCHIVE", {});
    if (archivePath.isEmpty()) GTEST_SKIP() << "Optional published DPWIM ZIP fixture not provided";
    juce::MemoryBlock bytes; ASSERT_TRUE(juce::File(archivePath).loadFileAsData(bytes));
    ASSERT_EQ(juce::SHA256(bytes).toHexString(), published034Sha256);
    const auto result = installArchive(root, releaseFor(bytes), bytes, cancel);
    ASSERT_TRUE(result.success) << result.message;
    const auto installed = installedCopy(root);
    EXPECT_TRUE(installed.success); EXPECT_EQ(installed.version, "0.3.4");
}

TEST_F(DpwimInstallerTest, RealArchivesUpgradeFrom034To035WithSimulatedStableRelease)
{
    const auto published = juce::SystemStats::getEnvironmentVariable("DIRECTPIPE_DPWIM_TEST_ARCHIVE", {});
    const auto candidate = juce::SystemStats::getEnvironmentVariable("DIRECTPIPE_DPWIM_TEST_ARCHIVE_035", {});
    if (published.isEmpty() || candidate.isEmpty())
        GTEST_SKIP() << "Optional DPWIM 0.3.4 and 0.3.5 ZIP fixtures not provided";

    juce::MemoryBlock original, update;
    ASSERT_TRUE(juce::File(published).loadFileAsData(original));
    ASSERT_TRUE(juce::File(candidate).loadFileAsData(update));
    ASSERT_EQ(juce::SHA256(original).toHexString(), published034Sha256);
    const auto old = installArchive(root, releaseFor(original), original, cancel);
    ASSERT_TRUE(old.success) << old.message;
    const auto oldBinary = old.bundle.getParentDirectory().getChildFile(binary);
    const auto oldHash = juce::SHA256(oldBinary).toHexString();

    // Only GitHub is simulated. Use the candidate's actual size and digest,
    // and run the production archive, bundle and installation-record checks.
    const auto offered = releaseFor(update, "0.3.5");
    const auto json = juce::JSON::toString(releaseJson(offered, static_cast<int>(update.getSize())));
    int checks = 0, downloads = 0;
    const Fetch fetch = [&](const juce::String& url, juce::MemoryBlock& bytes, int64_t, const std::atomic<bool>&) {
        if (url == "https://api.github.com/repos/LiveTrack-X/DPWIM/releases/latest") {
            ++checks;
            bytes.replaceAll(json.toRawUTF8(), json.getNumBytesAsUTF8());
        } else if (url == offered.url) {
            ++downloads;
            bytes = update;
        } else {
            return juce::Result::fail("Unexpected URL: " + url);
        }
        return juce::Result::ok();
    };
    const auto upgraded = installLatest(root, fetch, cancel);
    ASSERT_TRUE(upgraded.success) << upgraded.message;
    EXPECT_FALSE(upgraded.unchanged);
    EXPECT_NE(upgraded.bundle, old.bundle);
    const auto current = installedCopy(root);
    ASSERT_TRUE(current.success) << current.message;
    EXPECT_EQ(current.version, "0.3.5");
    EXPECT_EQ(current.bundle, upgraded.bundle);
    EXPECT_EQ(juce::JSON::parse(root.getChildFile("installed.json"))["archiveSha256"].toString(), offered.sha256);
    EXPECT_TRUE(inspectBundle(old.bundle, "0.3.4").wasOk());
    EXPECT_EQ(juce::SHA256(oldBinary).toHexString(), oldHash);

    const auto recheck = installLatest(root, fetch, cancel);
    ASSERT_TRUE(recheck.success) << recheck.message;
    EXPECT_TRUE(recheck.unchanged);
    EXPECT_EQ(recheck.bundle, current.bundle);
    EXPECT_EQ(checks, 2);
    EXPECT_EQ(downloads, 1);
}

TEST_F(DpwimInstallerTest, OnlineStableReleaseInstallsIntoOwnedFixtureOnly)
{
    if (juce::SystemStats::getEnvironmentVariable("DIRECTPIPE_DPWIM_ONLINE_SMOKE", {}) != "1")
        GTEST_SKIP() << "Online installer smoke is explicitly opt-in (enabled in Windows CI)";
    const auto result = installLatest(root, fetchHttps, cancel);
    ASSERT_TRUE(result.success) << result.message;
    EXPECT_TRUE(validVersion(result.version));
    EXPECT_TRUE(installedCopy(root).success);
    EXPECT_TRUE(result.bundle.isAChildOf(root));
}
