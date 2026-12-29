// tests/test_settings_autosaver.cpp
#include <JuceHeader.h>
#include <gtest/gtest.h>
#include "Control/SettingsAutosaver.h"
#include "UI/PresetManager.h"
#include "UI/LogPanel.h"
#include "Audio/AudioEngine.h"
#include "Platform/WindowsMicLevelKeeper.h"

#if JUCE_WINDOWS
#include <windows.h>
#endif

using namespace directpipe;

namespace {

class AutosaveMicBackend final : public WindowsMicLevelKeeper::Backend {
public:
    explicit AutosaveMicBackend(int& writes) : writes_(writes) {}
    WindowsMicLevelKeeper::Resolution resolve(const WindowsMicLevelKeeper::InputContext& context) override
    { return {WindowsMicLevelKeeper::State::ready, {context.endpointId, "Owned fake microphone"}, {}}; }
    bool attach(const juce::String&, Callback, juce::String&) override { return true; }
    bool readScalar(float& value, juce::String&) override { value = 0.45f; return true; }
    bool setScalar100(juce::String&) override { ++writes_; return true; }
    void detach() noexcept override {}
private:
    int& writes_;
};

class CapturingLogger final : public juce::Logger {
public:
    void logMessage(const juce::String& message) override
    {
        messages.add(message);
    }

    int countContaining(const juce::String& text) const
    {
        int count = 0;
        for (const auto& message : messages)
            if (message.contains(text))
                ++count;
        return count;
    }

private:
    juce::StringArray messages;
};

class ScopedCurrentLogger final {
public:
    explicit ScopedCurrentLogger(juce::Logger& logger)
        : previous_(juce::Logger::getCurrentLogger())
    {
        juce::Logger::setCurrentLogger(&logger);
    }

    ~ScopedCurrentLogger()
    {
        juce::Logger::setCurrentLogger(previous_);
    }

private:
    juce::Logger* previous_;
};

} // namespace

class SettingsAutosaverTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Enable portable mode BEFORE constructing any objects
        auto exeDir = juce::File::getSpecialLocation(
            juce::File::currentExecutableFile).getParentDirectory();
        portableFlag_ = exeDir.getChildFile("portable.flag");
        portableFlag_.create();

        configDir_ = exeDir.getChildFile("config");
        configDir_.createDirectory();

        engine_ = std::make_unique<AudioEngine>();
        // Prepare VSTChain so isStable() returns true (mirrors real runtime state)
        engine_->getVSTChain().prepareToPlay(48000.0, 512);
        presetMgr_ = std::make_unique<PresetManager>(*engine_);
        autosaver_ = std::make_unique<SettingsAutosaver>(
            *presetMgr_, *engine_, loadingSlot_, partialLoad_);
    }

    void TearDown() override {
        autosaver_.reset();
        presetMgr_.reset();
        engine_.reset();
        configDir_.deleteRecursively();
        portableFlag_.deleteFile();
    }

    juce::File getAutoSaveFile() {
        return PresetManager::getAutoSaveFile();
    }

    juce::File portableFlag_;
    juce::File configDir_;
    std::atomic<bool> loadingSlot_{false};
    std::atomic<bool> partialLoad_{false};
    std::unique_ptr<AudioEngine> engine_;
    std::unique_ptr<PresetManager> presetMgr_;
    std::unique_ptr<SettingsAutosaver> autosaver_;
};

TEST_F(SettingsAutosaverTest, MonoInputCapturePersistsWithoutChangingLegacyChannelMode)
{
    engine_->setMonoInputEnabled(true);
    engine_->setChannelMode(2);
    ASSERT_TRUE(autosaver_->saveNow());
    const auto saved = juce::JSON::parse(getAutoSaveFile().loadFileAsString());
    ASSERT_TRUE(saved.hasProperty("monoInputEnabled"));
    EXPECT_TRUE(static_cast<bool>(saved["monoInputEnabled"]));
    EXPECT_EQ(static_cast<int>(saved["channelMode"]), 2);

    engine_->setMonoInputEnabled(false);
    ASSERT_TRUE(presetMgr_->importFromJSON(juce::JSON::toString(saved)));
    EXPECT_TRUE(engine_->isMonoInputEnabled());
    EXPECT_EQ(engine_->getChannelMode(), 2);
}

TEST_F(SettingsAutosaverTest, MicEndpointPreferencesRoundTripAndLegacyDefaultsThroughAppHooks)
{
    juce::MessageManager::getInstance();
    int writes = 0;
    WindowsMicLevelKeeper keeper(std::make_unique<AutosaveMicBackend>(writes), false);
    keeper.updateInputContext({"Windows Audio", "Owned fake microphone", true, "capture-a"});
    struct ResetHooks {
        PresetManager& manager;
        ~ResetHooks() { manager.onExportAppSettings = {}; manager.onImportAppSettings = {}; }
    } reset{*presetMgr_};
    int imports = 0;
    presetMgr_->onExportAppSettings = [&](juce::DynamicObject& root) {
        root.setProperty("windowsMicLevelHold", WindowsMicLevelKeeper::serializePreferences(keeper.getPreferences()));
    };
    presetMgr_->onImportAppSettings = [&](const juce::DynamicObject& root) {
        if (root.getProperty("type").toString() == "chain") return true;
        ++imports; keeper.setStartupReady(false);
        WindowsMicLevelKeeper::Preferences parsed; juce::String error;
        if (root.hasProperty("windowsMicLevelHold")
            && !WindowsMicLevelKeeper::parsePreferences(root.getProperty("windowsMicLevelHold"), parsed, error)) return false;
        return keeper.setPreferences(parsed, error);
    };
    WindowsMicLevelKeeper::Preferences expected;
    expected.enabledEndpointIds = {"capture-a", "capture-b"};
    juce::String error;
    ASSERT_TRUE(keeper.setPreferences(expected, error));
    ASSERT_TRUE(autosaver_->saveNow());
    const auto saved = juce::JSON::parse(getAutoSaveFile().loadFileAsString());
    WindowsMicLevelKeeper::Preferences persisted;
    ASSERT_TRUE(WindowsMicLevelKeeper::parsePreferences(saved["windowsMicLevelHold"], persisted, error)) << error;
    EXPECT_EQ(expected.enabledEndpointIds, persisted.enabledEndpointIds);

    ASSERT_TRUE(keeper.setPreferences({}, error));
    keeper.setStartupReady(true);
    autosaver_->loadFromFile();
    EXPECT_GT(imports, 0);
    EXPECT_EQ(expected.enabledEndpointIds, keeper.getPreferences().enabledEndpointIds);
    WindowsMicLevelKeeperTestAccess::drain(keeper, 0);
    WindowsMicLevelKeeperTestAccess::drain(keeper, 100);
    EXPECT_EQ(0, writes); // Import stages preferences until the outer ready boundary.

    auto legacy = juce::JSON::parse(juce::JSON::toString(saved));
    ASSERT_NE(nullptr, legacy.getDynamicObject());
    legacy.getDynamicObject()->removeProperty("windowsMicLevelHold");
    ASSERT_TRUE(getAutoSaveFile().replaceWithText(juce::JSON::toString(legacy)));
    keeper.setStartupReady(true);
    autosaver_->loadFromFile();
    EXPECT_TRUE(keeper.getPreferences().enabledEndpointIds.isEmpty());
    WindowsMicLevelKeeperTestAccess::drain(keeper, 1000);
    EXPECT_EQ(0, writes);
}

TEST_F(SettingsAutosaverTest, IncompleteStartupUsesTheValidBackupBeforeRotatingIt) {
    const auto primary = getAutoSaveFile();
    const auto backup = primary.getSiblingFile(primary.getFileName() + ".bak");
    ASSERT_TRUE(primary.replaceWithText(R"({"version":4,"activeSlot":-1,"outputMuted":true})"));
    ASSERT_TRUE(backup.replaceWithText(R"({"version":4,"plugins":[{"type":"builtin_filter","name":"Filter"}]})"));
    autosaver_->loadFromFile();
    EXPECT_FALSE(partialLoad_.load());
    EXPECT_EQ(1, engine_->getVSTChain().getPluginCount());
    ASSERT_TRUE(autosaver_->flushForShutdown());
    for (const auto& file : {primary, backup})
        EXPECT_TRUE(file.loadFileAsString().contains("builtin_filter"));
}

TEST_F(SettingsAutosaverTest, LocalInputMuteSurvivesRestartAndIgnoresExternalUnmute) {
    engine_->setInputMuted(true);
    ASSERT_TRUE(autosaver_->flushForShutdown());
    engine_->setInputMuted(false);
    autosaver_->loadFromFile();
    EXPECT_TRUE(engine_->isInputMuted());
    ASSERT_TRUE(presetMgr_->importFromJSON(R"({"version":4,"inputMuted":false})"));
    EXPECT_TRUE(engine_->isInputMuted());
}

TEST_F(SettingsAutosaverTest, DirtyFlagReset) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i) autosaver_->tick();

    EXPECT_TRUE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, CooldownResetOnReDirty) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    autosaver_->markDirty();
    for (int i = 0; i < 15; ++i) autosaver_->tick();
    EXPECT_FALSE(file.existsAsFile());

    autosaver_->markDirty();
    for (int i = 0; i < 15; ++i) autosaver_->tick();
    EXPECT_FALSE(file.existsAsFile());

    for (int i = 0; i < 15; ++i) autosaver_->tick();
    EXPECT_TRUE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, DeferDuringLoading) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    loadingSlot_ = true;
    autosaver_->markDirty();

    for (int i = 0; i < 40; ++i) autosaver_->tick();
    EXPECT_FALSE(file.existsAsFile());

    loadingSlot_ = false;
    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i) autosaver_->tick();
    EXPECT_TRUE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, ForceAfterMaxDefer) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    loadingSlot_ = true;
    autosaver_->markDirty();

    for (int i = 0; i < 600; ++i) autosaver_->tick();

    loadingSlot_ = false;
    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i) autosaver_->tick();
    EXPECT_TRUE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, DeferredAutosaveRemainsPendingAfterMaxDefer) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    loadingSlot_ = true;
    autosaver_->markDirty();

    // Initial debounce plus all prolonged-defer retries.
    for (int i = 0; i < 600; ++i) autosaver_->tick();
    EXPECT_FALSE(file.existsAsFile());

    // Stabilizing the chain must be enough. The caller should not have to
    // generate another setting change to recover the discarded dirty flag.
    loadingSlot_ = false;
    for (int i = 0; i < 10; ++i) autosaver_->tick();

    EXPECT_TRUE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, SaveNowSkipsDuringLoading) {
    auto file = getAutoSaveFile();
    const juce::String original =
        R"({"version":4,"deviceType":"Windows Audio","plugins":[{"name":"LoadingPlugin"}]})";
    ASSERT_TRUE(file.replaceWithText(original));

    loadingSlot_ = true;
    EXPECT_FALSE(autosaver_->saveNow());
    EXPECT_EQ(file.loadFileAsString(), original);
}

TEST_F(SettingsAutosaverTest, IdleUnpreparedAudioSavesControlsAndPreservesCompletePlugins) {
    const auto file = getAutoSaveFile();
    const juce::String original = R"json({"version":4,"inputGain":1.0,
        "plugins":[{"name":"PreservedPlugin","path":"C:/plugins/preserved.vst3","bypassed":false}]})json";
    ASSERT_TRUE(file.replaceWithText(original));
    const auto originalOnDisk = file.loadFileAsString();
    engine_->getVSTChain().releaseResources();
    ASSERT_FALSE(engine_->isRunning());
    ASSERT_FALSE(engine_->getVSTChain().isStable());
    partialLoad_ = true;
    engine_->setInputGain(0.75f);
    presetMgr_->onExportAppSettings = [](juce::DynamicObject& root) {
        root.setProperty("startMinimizedToTray", true);
    };

    // An actual load transition must still defer even without an audio device.
    loadingSlot_ = true;
    autosaver_->markDirty();
    for (int i = 0; i < 40; ++i) autosaver_->tick();
    EXPECT_EQ(file.loadFileAsString(), originalOnDisk);
    loadingSlot_ = false;
    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i) autosaver_->tick();

    const auto saved = juce::JSON::parse(file.loadFileAsString());
    ASSERT_TRUE(saved.isObject());
    EXPECT_DOUBLE_EQ(static_cast<double>(saved["inputGain"]), 0.75);
    EXPECT_TRUE(static_cast<bool>(saved["startMinimizedToTray"]));
    EXPECT_EQ(juce::JSON::toString(saved["plugins"]),
              juce::JSON::toString(juce::JSON::parse(original)["plugins"]));
    EXPECT_FALSE(SettingsAutosaver::getShutdownRecoveryFile().existsAsFile());
}

TEST_F(SettingsAutosaverTest, IdleUnpreparedAudioUsesSidecarAndRetriesFullSaveAfterPrepare) {
    const auto file = getAutoSaveFile();
    ASSERT_TRUE(file.deleteFile());
    engine_->getVSTChain().releaseResources();
    engine_->setInputGain(0.65f);
    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i) autosaver_->tick();
    EXPECT_FALSE(file.existsAsFile());
    const auto recovery = SettingsAutosaver::getShutdownRecoveryFile();
    ASSERT_TRUE(recovery.existsAsFile());
    const auto pending = juce::JSON::parse(recovery.loadFileAsString());
    ASSERT_TRUE(pending.isObject());
    EXPECT_NEAR(static_cast<double>(pending["inputGain"]), 0.65, 0.0001);
    EXPECT_FALSE(pending.hasProperty("plugins"));

    // No further user edit is needed to resume the complete save.
    engine_->getVSTChain().prepareToPlay(48000.0, 512);
    for (int i = 0; i < 160; ++i) autosaver_->tick();
    ASSERT_TRUE(file.existsAsFile());
    EXPECT_NEAR(static_cast<double>(juce::JSON::parse(file.loadFileAsString())["inputGain"]), 0.65, 0.0001);
    EXPECT_FALSE(recovery.existsAsFile());
}

TEST_F(SettingsAutosaverTest, ShutdownFlushMergesSettingsWithoutReplacingCompletePlugins) {
    auto file = getAutoSaveFile();
    const juce::String original = R"json({
        "version": 4,
        "deviceType": "Windows Audio",
        "inputDevice": "Old Input",
        "outputDevice": "Old Output",
        "plugins": [
            {
                "name": "PreservedPlugin",
                "path": "C:/plugins/preserved.vst3",
                "bypassed": false
            }
        ]
    })json";
    ASSERT_TRUE(file.replaceWithText(original));

    presetMgr_->onExportAppSettings = [](juce::DynamicObject& root) {
        root.setProperty("startMinimizedToTray", true);
    };
    engine_->rememberRestoredDeviceTargets(
        "ASIO", "Recovery ASIO", "Recovery ASIO");
    engine_->setInputGain(0.75f);
    loadingSlot_ = true;

    ASSERT_TRUE(autosaver_->flushForShutdown());

    auto saved = juce::JSON::parse(file.loadFileAsString());
    auto* root = saved.getDynamicObject();
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(root->getProperty("deviceType").toString(), "ASIO");
    EXPECT_EQ(root->getProperty("inputDevice").toString(), "Recovery ASIO");
    EXPECT_EQ(root->getProperty("outputDevice").toString(), "Recovery ASIO");
    EXPECT_DOUBLE_EQ(static_cast<double>(root->getProperty("inputGain")), 0.75);
    EXPECT_TRUE(static_cast<bool>(
        root->getProperty("startMinimizedToTray")));

    auto* plugins = root->getProperty("plugins").getArray();
    ASSERT_NE(plugins, nullptr);
    ASSERT_EQ(plugins->size(), 1);
    auto* plugin = plugins->getReference(0).getDynamicObject();
    ASSERT_NE(plugin, nullptr);
    EXPECT_EQ(plugin->getProperty("name").toString(), "PreservedPlugin");
    EXPECT_EQ(plugin->getProperty("path").toString(),
              "C:/plugins/preserved.vst3");
    EXPECT_FALSE(SettingsAutosaver::getShutdownRecoveryFile().existsAsFile());
}

TEST_F(SettingsAutosaverTest, ShutdownFlushUsesSidecarUntilCompleteChainReturns) {
    auto file = getAutoSaveFile();
    file.deleteFile();
    file.getSiblingFile(file.getFileName() + ".bak").deleteFile();
    file.withFileExtension(file.getFileExtension() + ".backup").deleteFile();
    auto recoveryFile = SettingsAutosaver::getShutdownRecoveryFile();
    recoveryFile.deleteFile();

    presetMgr_->onExportAppSettings = [](juce::DynamicObject& root) {
        root.setProperty("startMinimizedToTray", true);
    };
    engine_->rememberRestoredDeviceTargets(
        "ASIO", "Recovery ASIO", "Recovery ASIO");
    loadingSlot_ = true;

    ASSERT_TRUE(autosaver_->flushForShutdown());
    EXPECT_FALSE(file.existsAsFile());
    ASSERT_TRUE(recoveryFile.existsAsFile());

    auto pending = juce::JSON::parse(recoveryFile.loadFileAsString());
    auto* pendingRoot = pending.getDynamicObject();
    ASSERT_NE(pendingRoot, nullptr);
    EXPECT_FALSE(pendingRoot->hasProperty("plugins"));
    EXPECT_EQ(pendingRoot->getProperty("deviceType").toString(), "ASIO");
    EXPECT_TRUE(static_cast<bool>(
        pendingRoot->getProperty("startMinimizedToTray")));

    ASSERT_TRUE(file.replaceWithText(R"json({
        "version": 4,
        "deviceType": "Windows Audio",
        "plugins": [
            {
                "name": "RecoveredPlugin",
                "path": "C:/plugins/recovered.vst3",
                "bypassed": false
            }
        ]
    })json"));

    bool restoredStartMinimized = false;
    presetMgr_->onImportAppSettings =
        [&restoredStartMinimized](const juce::DynamicObject& root) {
            restoredStartMinimized =
                root.hasProperty("startMinimizedToTray")
                && static_cast<bool>(
                    root.getProperty("startMinimizedToTray"));
            return true;
        };
    loadingSlot_ = false;

    autosaver_->loadFromFile();

    EXPECT_TRUE(restoredStartMinimized);
    EXPECT_FALSE(recoveryFile.existsAsFile());
    auto merged = juce::JSON::parse(file.loadFileAsString());
    auto* mergedRoot = merged.getDynamicObject();
    ASSERT_NE(mergedRoot, nullptr);
    auto* plugins = mergedRoot->getProperty("plugins").getArray();
    ASSERT_NE(plugins, nullptr);
    ASSERT_EQ(plugins->size(), 1);
    EXPECT_EQ(plugins->getReference(0).getDynamicObject()
                  ->getProperty("name").toString(),
              "RecoveredPlugin");
    EXPECT_TRUE(static_cast<bool>(
        mergedRoot->getProperty("startMinimizedToTray")));
}

TEST_F(SettingsAutosaverTest, ShutdownSidecarRestoresImmediatelyWithoutMainPreset) {
    auto file = getAutoSaveFile();
    file.deleteFile();
    file.getSiblingFile(file.getFileName() + ".bak").deleteFile();
    file.withFileExtension(file.getFileExtension() + ".backup").deleteFile();
    auto recoveryFile = SettingsAutosaver::getShutdownRecoveryFile();
    recoveryFile.deleteFile();

    presetMgr_->onExportAppSettings = [](juce::DynamicObject& root) {
        root.setProperty("startMinimizedToTray", true);
    };
    loadingSlot_ = true;
    ASSERT_TRUE(autosaver_->flushForShutdown());
    ASSERT_FALSE(file.existsAsFile());
    ASSERT_TRUE(recoveryFile.existsAsFile());

    bool restoredStartMinimized = false;
    presetMgr_->onImportAppSettings =
        [&restoredStartMinimized](const juce::DynamicObject& root) {
            restoredStartMinimized =
                root.hasProperty("startMinimizedToTray")
                && static_cast<bool>(
                    root.getProperty("startMinimizedToTray"));
            return true;
        };
    loadingSlot_ = false;

    autosaver_->loadFromFile();

    EXPECT_TRUE(restoredStartMinimized);
    EXPECT_FALSE(partialLoad_.load());
    EXPECT_FALSE(file.existsAsFile());
    EXPECT_TRUE(recoveryFile.existsAsFile());
}

TEST_F(SettingsAutosaverTest, RecoverySidecarSurvivesLockedMainMergeFailure) {
#if JUCE_WINDOWS
    auto file = getAutoSaveFile();
    ASSERT_TRUE(file.replaceWithText(R"json({
        "version": 4,
        "plugins": [
            {
                "name": "PreservedPlugin",
                "path": "C:/plugins/preserved.vst3"
            }
        ]
    })json"));
    auto recoveryFile = SettingsAutosaver::getShutdownRecoveryFile();
    ASSERT_TRUE(recoveryFile.replaceWithText(R"json({
        "version": 4,
        "startMinimizedToTray": true
    })json"));

    bool restoredStartMinimized = false;
    presetMgr_->onImportAppSettings =
        [&restoredStartMinimized](const juce::DynamicObject& root) {
            restoredStartMinimized =
                root.hasProperty("startMinimizedToTray")
                && static_cast<bool>(
                    root.getProperty("startMinimizedToTray"));
            return true;
        };

    auto lockedPrimary = CreateFileW(
        file.getFullPathName().toWideCharPointer(),
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    ASSERT_NE(lockedPrimary, INVALID_HANDLE_VALUE) << GetLastError();

    autosaver_->loadFromFile();

    EXPECT_TRUE(restoredStartMinimized);
    EXPECT_TRUE(recoveryFile.existsAsFile());
    EXPECT_FALSE(file.loadFileAsString().contains(
        "startMinimizedToTray"));
    CloseHandle(lockedPrimary);
#else
    GTEST_SKIP() << "Windows file-share semantics are required";
#endif
}

TEST_F(SettingsAutosaverTest, FactoryResetDeletesShutdownRecoveryFamily) {
    const auto recoveryFile =
        SettingsAutosaver::getShutdownRecoveryFile();
    const juce::File recoveryFamily[] {
        recoveryFile,
        recoveryFile.getSiblingFile(
            recoveryFile.getFileName() + ".bak"),
        recoveryFile.withFileExtension(
            recoveryFile.getFileExtension() + ".backup"),
        recoveryFile.getSiblingFile(
            recoveryFile.getFileName() + ".tmp")
    };
    for (const auto& file : recoveryFamily)
        ASSERT_TRUE(file.replaceWithText("{}"));

    ASSERT_TRUE(SettingsAutosaver::deleteShutdownRecoveryFiles());

    for (const auto& file : recoveryFamily)
        EXPECT_FALSE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, SaveNowPreservesSettingsFileDuringPartialLoad) {
    auto file = getAutoSaveFile();
    const juce::String original = R"json({
        "version": 4,
        "deviceType": "Windows Audio",
        "inputDevice": "Old Input",
        "outputDevice": "CABLE Input(VB-Audio Virtual Cable)",
        "plugins": [
            {
                "name": "MissingPlugin",
                "path": "C:/missing/plugin.vst3",
                "bypassed": false
            }
        ]
    })json";
    ASSERT_TRUE(file.replaceWithText(original));

    const auto slotFile = PresetManager::getSlotFile(presetMgr_->getActiveSlot());
    const juce::String originalSlot =
        R"({"version":4,"type":"chain","plugins":[{"name":"SlotPlugin"}]})";
    ASSERT_TRUE(slotFile.replaceWithText(originalSlot));

    engine_->rememberRestoredDeviceTargets(
        "ASIO", "Recovery ASIO", "Recovery ASIO");
    partialLoad_ = true;
    ASSERT_TRUE(autosaver_->saveNow());

    auto saved = juce::JSON::parse(file.loadFileAsString());
    auto* root = saved.getDynamicObject();
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(root->getProperty("deviceType").toString(), "ASIO");
    EXPECT_EQ(root->getProperty("inputDevice").toString(), "Recovery ASIO");
    EXPECT_EQ(root->getProperty("outputDevice").toString(), "Recovery ASIO");

    auto* plugins = root->getProperty("plugins").getArray();
    ASSERT_NE(plugins, nullptr);
    ASSERT_EQ(plugins->size(), 1);
    auto* plugin = plugins->getReference(0).getDynamicObject();
    ASSERT_NE(plugin, nullptr);
    EXPECT_EQ(plugin->getProperty("name").toString(), "MissingPlugin");
    EXPECT_EQ(plugin->getProperty("path").toString(), "C:/missing/plugin.vst3");
    EXPECT_FALSE(static_cast<bool>(plugin->getProperty("bypassed")));
    EXPECT_EQ(slotFile.loadFileAsString(), originalSlot);
}

TEST_F(SettingsAutosaverTest, PartialLoadAutosavePersistsDeviceSettingsWithoutReplacingPlugins) {
    auto file = getAutoSaveFile();
    ASSERT_TRUE(file.replaceWithText(R"({
        "version": 4,
        "deviceType": "Windows Audio",
        "plugins": [{"name":"MissingPlugin","path":"C:/missing/plugin.vst3"}]
    })"));

    engine_->rememberRestoredDeviceTargets(
        "ASIO", "Recovery ASIO", "Recovery ASIO");
    partialLoad_ = true;
    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i)
        autosaver_->tick();

    auto saved = juce::JSON::parse(file.loadFileAsString());
    auto* root = saved.getDynamicObject();
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(root->getProperty("deviceType").toString(), "ASIO");
    auto* plugins = root->getProperty("plugins").getArray();
    ASSERT_NE(plugins, nullptr);
    ASSERT_EQ(plugins->size(), 1);
    auto* plugin = plugins->getReference(0).getDynamicObject();
    ASSERT_NE(plugin, nullptr);
    EXPECT_EQ(plugin->getProperty("name").toString(), "MissingPlugin");
}

TEST_F(SettingsAutosaverTest, PartialLoadSaveUsesCompleteBackupPluginChain) {
    auto file = getAutoSaveFile();
    auto backup = file.getSiblingFile(file.getFileName() + ".bak");
    ASSERT_TRUE(file.replaceWithText(
        R"({"version":4,"deviceType":"Windows Audio"})"));
    ASSERT_TRUE(backup.replaceWithText(R"({
        "version": 4,
        "deviceType": "Windows Audio",
        "plugins": [{"name":"BackupPlugin","path":"C:/backup/plugin.vst3"}]
    })"));

    engine_->rememberRestoredDeviceTargets(
        "ASIO", "Recovery ASIO", "Recovery ASIO");
    partialLoad_ = true;
    ASSERT_TRUE(autosaver_->saveNow());

    auto saved = juce::JSON::parse(file.loadFileAsString());
    auto* root = saved.getDynamicObject();
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(root->getProperty("deviceType").toString(), "ASIO");
    auto* plugins = root->getProperty("plugins").getArray();
    ASSERT_NE(plugins, nullptr);
    ASSERT_EQ(plugins->size(), 1);
    auto* plugin = plugins->getReference(0).getDynamicObject();
    ASSERT_NE(plugin, nullptr);
    EXPECT_EQ(plugin->getProperty("name").toString(), "BackupPlugin");
}

TEST_F(SettingsAutosaverTest, MissingCompleteChainRetriesQuietlyWithBoundedBackoff) {
    auto file = getAutoSaveFile();
    file.deleteFile();
    file.getSiblingFile(file.getFileName() + ".bak").deleteFile();
    file.withFileExtension(file.getFileExtension() + ".backup").deleteFile();

    engine_->rememberRestoredDeviceTargets(
        "ASIO", "Recovery ASIO", "Recovery ASIO");
    partialLoad_ = true;

    CapturingLogger logger;
    ScopedCurrentLogger loggerScope(logger);

    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i)
        autosaver_->tick();

    EXPECT_EQ(logger.countContaining(
                  "complete persisted plugin chain unavailable"),
              1);
    EXPECT_EQ(logger.countContaining(
                  "Autosave failed; keeping changes pending"),
              0);

    // Exercise every backoff step while no complete chain is available:
    // 5s, 10s, 20s, then the bounded 30s maximum twice.
    for (int ticks : { 150, 300, 600, 900 })
        for (int i = 0; i < ticks; ++i)
            autosaver_->tick();

    EXPECT_EQ(logger.countContaining(
                  "complete persisted plugin chain unavailable"),
              1);

    ASSERT_TRUE(file.replaceWithText(R"({
        "version": 4,
        "deviceType": "Windows Audio",
        "plugins": [{"name":"RecoveredPlugin","path":"C:/recovered/plugin.vst3"}]
    })"));

    for (int i = 0; i < 899; ++i)
        autosaver_->tick();

    auto beforeRetry = juce::JSON::parse(file.loadFileAsString());
    ASSERT_NE(beforeRetry.getDynamicObject(), nullptr);
    EXPECT_EQ(beforeRetry.getDynamicObject()
                  ->getProperty("deviceType").toString(),
              "Windows Audio");

    autosaver_->tick();

    auto afterRetry = juce::JSON::parse(file.loadFileAsString());
    auto* root = afterRetry.getDynamicObject();
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(root->getProperty("deviceType").toString(), "ASIO");
    auto* plugins = root->getProperty("plugins").getArray();
    ASSERT_NE(plugins, nullptr);
    ASSERT_EQ(plugins->size(), 1);
    auto* plugin = plugins->getReference(0).getDynamicObject();
    ASSERT_NE(plugin, nullptr);
    EXPECT_EQ(plugin->getProperty("name").toString(), "RecoveredPlugin");
    EXPECT_EQ(logger.countContaining(
                  "complete persisted plugin chain unavailable"),
              1);
}

TEST_F(SettingsAutosaverTest, FailedAutosaveRemainsDirtyAndRetriesWithoutAnotherEdit) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    auto blockedTemp = file.getSiblingFile(file.getFileName() + ".tmp");
    ASSERT_TRUE(blockedTemp.createDirectory());
    ASSERT_TRUE(blockedTemp.getChildFile("write-blocker").replaceWithText("blocked"));

    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i) autosaver_->tick();
    EXPECT_FALSE(file.existsAsFile());

    ASSERT_TRUE(blockedTemp.deleteRecursively());
    for (int i = 0; i < 10; ++i) autosaver_->tick();
    EXPECT_TRUE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, DebounceTiming) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    autosaver_->markDirty();

    for (int i = 0; i < 29; ++i) autosaver_->tick();
    EXPECT_FALSE(file.existsAsFile());

    autosaver_->tick();
    EXPECT_TRUE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, DeferAndForce) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    loadingSlot_ = true;
    autosaver_->markDirty();

    for (int i = 0; i < 30; ++i) autosaver_->tick();
    EXPECT_FALSE(file.existsAsFile());

    for (int i = 0; i < 50 * 10; ++i) autosaver_->tick();

    loadingSlot_ = false;
    autosaver_->markDirty();
    for (int i = 0; i < 30; ++i) autosaver_->tick();
    EXPECT_TRUE(file.existsAsFile());
}

TEST_F(SettingsAutosaverTest, PresetManagerRoundtripSupportsCustomAppSettings) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    bool exportHookCalled = false;
    bool importHookCalled = false;
    bool restoredStartMinimizedToTray = false;

    presetMgr_->onExportAppSettings = [&](juce::DynamicObject& root) {
        exportHookCalled = true;
        root.setProperty("startMinimizedToTray", true);
    };
    presetMgr_->onImportAppSettings = [&](const juce::DynamicObject& root) {
        importHookCalled = true;
        if (root.hasProperty("startMinimizedToTray"))
            restoredStartMinimizedToTray = static_cast<bool>(root.getProperty("startMinimizedToTray"));
        return true;
    };

    autosaver_->saveNow();
    EXPECT_TRUE(file.existsAsFile());
    EXPECT_TRUE(exportHookCalled);

    autosaver_->loadFromFile();
    EXPECT_TRUE(importHookCalled);
    EXPECT_TRUE(restoredStartMinimizedToTray);
}

TEST_F(SettingsAutosaverTest, LoadFromFileMarksPartialLoadWhenPresetChainIncomplete) {
    auto file = getAutoSaveFile();
    file.replaceWithText(R"({
        "version": 4,
        "activeSlot": 0,
        "plugins": [
            {
                "name": "MissingPlugin",
                "path": "/tmp/directpipe-missing-plugin.vst3",
                "bypassed": false
            }
        ],
        "outputMuted": false
    })");

    partialLoad_ = false;
    autosaver_->loadFromFile();

    EXPECT_TRUE(partialLoad_.load());
    EXPECT_FALSE(loadingSlot_.load());
    EXPECT_EQ(engine_->getVSTChain().getPluginCount(), 0);
}

TEST_F(SettingsAutosaverTest, MissingPluginDoesNotAdoptOrOverwriteHealthySlot) {
    const auto settings = getAutoSaveFile();
    const auto slot = PresetManager::getSlotFile(0);
    const auto good = settings.getSiblingFile("settings.last-good.dppreset");
    ASSERT_TRUE(settings.replaceWithText(R"({"version":4,"activeSlot":0,"outputMuted":false,"plugins":[
        {"type":"vst","name":"Missing A","path":"C:/DirectPipe-Test-Missing/a.vst3"},
        {"type":"builtin_filter","name":"Filter"}]})"));
    ASSERT_TRUE(slot.replaceWithText(R"({"version":4,"plugins":[{"type":"builtin_filter","name":"Filter"}]})"));
    ASSERT_TRUE(good.replaceWithText("previous snapshot"));
    const auto original = settings.loadFileAsString();
    const auto before = slot.loadFileAsString();
    presetMgr_->refreshSlotOccupancy();
    autosaver_->loadFromFile();
    EXPECT_TRUE(partialLoad_);
    EXPECT_TRUE(engine_->isOutputManuallyMuted());
    EXPECT_EQ(-1, presetMgr_->getActiveSlot());
    EXPECT_EQ(0, engine_->getVSTChain().getPluginCount());
    autosaver_->markDirty();
    for (int i = 0; i < 90; ++i) autosaver_->tick();
    EXPECT_TRUE(autosaver_->flushForShutdown());
    EXPECT_EQ(original, settings.loadFileAsString());
    EXPECT_EQ(before, slot.loadFileAsString());
    EXPECT_EQ(juce::String("previous snapshot"), good.loadFileAsString());
    ASSERT_TRUE(presetMgr_->loadSlot(0));
    partialLoad_ = false;
    EXPECT_TRUE(autosaver_->saveNow());
    EXPECT_FALSE(settings.loadFileAsString().contains("Missing A"));
}

TEST_F(SettingsAutosaverTest, LastGoodSnapshotIncludesInheritedSlotWhenRestoredIndependently) {
    const auto file = getAutoSaveFile();
    const auto slot = PresetManager::getSlotFile(0);
    const auto good = file.getSiblingFile("settings.last-good.dppreset");
    ASSERT_TRUE(file.replaceWithText(R"({"version":4,"activeSlot":0,"outputMuted":true,"plugins":[]})"));
    ASSERT_TRUE(slot.replaceWithText(R"({"version":4,"name":"Voice","plugins":[
        {"type":"builtin_filter","name":"Filter","bypassed":true}]})"));
    const auto original = file.loadFileAsString();
    const auto slotText = slot.loadFileAsString();
    presetMgr_->refreshSlotOccupancy();
    autosaver_->loadFromFile();
    ASSERT_FALSE(partialLoad_);
    ASSERT_EQ(1, engine_->getVSTChain().getPluginCount());
    EXPECT_EQ(original, file.loadFileAsString());
    EXPECT_EQ(slotText, slot.loadFileAsString());
    const auto snapshot = juce::JSON::parse(good.loadFileAsString());
    ASSERT_TRUE(snapshot["plugins"].isArray());
    ASSERT_EQ(1, snapshot["plugins"].size());
    EXPECT_TRUE(static_cast<bool>(snapshot["plugins"][0]["bypassed"]));
    EXPECT_TRUE(static_cast<bool>(snapshot["outputMuted"]));
    EXPECT_FALSE(snapshot.hasProperty("name"));

    // Emulate Recovery after the user has saved a different chain to the same slot.
    ASSERT_TRUE(slot.replaceWithText(R"({"version":4,"plugins":[]})"));
    const auto changedSlot = slot.loadFileAsString();
    ASSERT_TRUE(file.replaceWithText(good.loadFileAsString()));
    ASSERT_TRUE(file.getSiblingFile("settings.restored.sha256").replaceWithText(juce::SHA256(file).toHexString()));
    autosaver_->loadFromFile();
    EXPECT_FALSE(partialLoad_);
    EXPECT_EQ(-1, presetMgr_->getActiveSlot());
    ASSERT_EQ(1, engine_->getVSTChain().getPluginCount());
    EXPECT_TRUE(engine_->getVSTChain().getPluginSlot(0)->bypassed);
    ASSERT_TRUE(autosaver_->flushForShutdown());
    EXPECT_EQ(changedSlot, slot.loadFileAsString());
}

TEST_F(SettingsAutosaverTest, RestoredSettingsDoNotOverwriteReferencedSlot) {
    const auto file = getAutoSaveFile();
    const auto slot = PresetManager::getSlotFile(0);
    ASSERT_TRUE(file.replaceWithText(R"({"version":4,"activeSlot":0,"plugins":[],"outputMuted":true})"));
    ASSERT_TRUE(slot.replaceWithText(R"({"version":4,"plugins":[{"type":"builtin_filter","name":"Filter"}]})"));
    const auto before = slot.loadFileAsString();
    presetMgr_->refreshSlotOccupancy();
    const auto marker = file.getSiblingFile("settings.restored.sha256");
    ASSERT_TRUE(marker.replaceWithText(juce::SHA256(file).toHexString().toUpperCase()));
    autosaver_->loadFromFile();
    EXPECT_FALSE(partialLoad_);
    EXPECT_EQ(-1, presetMgr_->getActiveSlot());
    EXPECT_EQ(0, engine_->getVSTChain().getPluginCount());
    ASSERT_TRUE(autosaver_->flushForShutdown());
    EXPECT_EQ(before, slot.loadFileAsString());
    ASSERT_TRUE(SettingsAutosaver::deleteShutdownRecoveryFiles());
    EXPECT_FALSE(marker.existsAsFile());
}

TEST_F(SettingsAutosaverTest, InvalidStartupFamilyCannotBeOverwrittenOnExit) {
    auto file = getAutoSaveFile();
    ASSERT_TRUE(file.replaceWithText("{invalid"));
    autosaver_->loadFromFile();
    EXPECT_TRUE(partialLoad_);
    EXPECT_TRUE(engine_->isOutputManuallyMuted());
    EXPECT_TRUE(autosaver_->flushForShutdown());
    EXPECT_EQ(juce::String("{invalid"), file.loadFileAsString());
}

#if JUCE_WINDOWS
TEST_F(SettingsAutosaverTest, RecoveryWindowCannotRequestReceiverMaintenance) {
    for (bool recovery : {false, true}) {
        LogPanel panel(recovery);
        juce::TextButton* update = nullptr;
        for (auto* child : panel.getChildren()) {
            if (auto* button = dynamic_cast<juce::TextButton*>(child))
                if (button->getButtonText().startsWith("Update Receiver")) update = button;
        }
        ASSERT_NE(update, nullptr);
        EXPECT_EQ(!recovery, update->isEnabled());
        int requests = 0;
        panel.onReceiverMaintenance = [&] { ++requests; };
        if (update->onClick) update->onClick();
        EXPECT_EQ(recovery ? 0 : 1, requests);
    }
}
#endif

TEST_F(SettingsAutosaverTest, WorkingSnapshotSurvivesAutosavesUntilReset) {
    const auto file = getAutoSaveFile();
    const auto good = file.getSiblingFile("settings.last-good.dppreset");
    ASSERT_TRUE(file.replaceWithText(R"({"version":4,"plugins":[],"outputMuted":true})"));
    auto before = file.loadFileAsString();
    autosaver_->loadFromFile();
    EXPECT_FALSE(partialLoad_);
    ASSERT_TRUE(autosaver_->saveNow());
    EXPECT_EQ(before, good.loadFileAsString());
    ASSERT_TRUE(SettingsAutosaver::deleteShutdownRecoveryFiles());
    EXPECT_FALSE(good.existsAsFile());
}

TEST_F(SettingsAutosaverTest, StartupGuardRestoresMuteWhenNoSettingsFile) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    engine_->setOutputMuted(false);
    autosaver_->loadFromFile();

    EXPECT_FALSE(engine_->isOutputManuallyMuted());
    EXPECT_EQ(0, presetMgr_->getActiveSlot());
}

TEST_F(SettingsAutosaverTest, MissingStartupSettingsNeverAdoptAnExistingSlotOrItsBackups) {
    const auto slot = PresetManager::getSlotFile(0);
    const juce::File files[] = { slot, slot.getSiblingFile(slot.getFileName() + ".bak"),
                                slot.getSiblingFile(slot.getFileName() + ".backup") };
    for (int mask = 1; mask <= 7; ++mask) {
        SCOPED_TRACE(mask);
        autosaver_.reset();
        presetMgr_.reset();
        for (const auto& file : configDir_.findChildFiles(juce::File::findFiles, true, "*.dppreset*"))
            ASSERT_TRUE(file.deleteFile());
        juce::String originals[3];
        for (int i = 0; i < 3; ++i) {
            if ((mask & (1 << i)) == 0) continue;
            originals[i] = R"({"version":4,"plugins":[{"type":"builtin_auto_gain","name":"Auto Gain"}]})"
                + juce::String::repeatedString(" ", i);
            ASSERT_TRUE(files[i].replaceWithText(originals[i]));
        }
        ASSERT_FALSE(getAutoSaveFile().exists());
        // The host discovers slot names before it tries to load settings.
        presetMgr_ = std::make_unique<PresetManager>(*engine_);
        autosaver_ = std::make_unique<SettingsAutosaver>(*presetMgr_, *engine_, loadingSlot_, partialLoad_);
        autosaver_->loadFromFile();
        EXPECT_FALSE(partialLoad_);
        EXPECT_TRUE(presetMgr_->isSlotOccupied(0));
        EXPECT_EQ(-1, presetMgr_->getActiveSlot());
        autosaver_->markDirty();
        for (int i = 0; i < 60; ++i) autosaver_->tick();
        ASSERT_TRUE(autosaver_->flushForShutdown());
        const auto saved = juce::JSON::parse(getAutoSaveFile().loadFileAsString());
        ASSERT_TRUE(saved.hasProperty("activeSlot"));
        EXPECT_EQ(-1, static_cast<int>(saved["activeSlot"]));
        autosaver_->loadFromFile();
        ASSERT_TRUE(autosaver_->flushForShutdown());
        for (int i = 0; i < 3; ++i) {
            EXPECT_EQ(originals[i].isNotEmpty(), files[i].existsAsFile());
            EXPECT_EQ(originals[i], files[i].loadFileAsString());
        }
    }
}

TEST_F(SettingsAutosaverTest, InspectingSlotNamesDoesNotReplaceADamagedPrimary) {
    const auto slot = PresetManager::getSlotFile(0);
    const auto backup = slot.getSiblingFile(slot.getFileName() + ".bak");
    ASSERT_TRUE(slot.replaceWithText("{damaged"));
    ASSERT_TRUE(backup.replaceWithText(R"({"version":4,"name":"Saved","plugins":[
        {"type":"builtin_filter","name":"Filter"}]})"));
    const auto original = backup.loadFileAsString();
    presetMgr_->loadSlotNames();
    EXPECT_EQ(juce::String("Saved"), presetMgr_->getSlotName(0));
    EXPECT_EQ(juce::String("{damaged"), slot.loadFileAsString());
    EXPECT_EQ(original, backup.loadFileAsString());
    ASSERT_TRUE(presetMgr_->loadSlot(0));
    EXPECT_EQ(original, slot.loadFileAsString());
}

TEST_F(SettingsAutosaverTest, StartupGuardKeepsOutputMutedDuringDeviceRestore) {
    engine_->setIpcAllowed(false);
    bool observed = false;
    presetMgr_->configureChannelMaskRestoreForTest(2, 2, juce::BigInteger(3), juce::BigInteger(3),
        [&](const auto&, const juce::String&) {
            observed = true;
            EXPECT_TRUE(engine_->isOutputMuted());
            return ActionResult::ok();
        });
    ASSERT_TRUE(getAutoSaveFile().replaceWithText(R"({"version":4,"plugins":[],"activeSlot":-1,
        "inputChannelMask":[0,1],"outputMuted":true,"ipcEnabled":false,"outputs":{"monitorEnabled":false}})"));
    autosaver_->loadFromFile();
    EXPECT_TRUE(observed);
    EXPECT_FALSE(partialLoad_);
    EXPECT_TRUE(engine_->isOutputMuted());
    EXPECT_TRUE(engine_->isOutputManuallyMuted());
}

TEST_F(SettingsAutosaverTest, StartupGuardDefersUnmuteUntilAllSettingsSucceed) {
    ASSERT_TRUE(getAutoSaveFile().replaceWithText(
        R"({"version":4,"plugins":[],"outputMuted":false,"ipcEnabled":false})"));
    for (bool success : {false, true}) {
        bool observed = false;
        presetMgr_->onImportAppSettings = [&](const juce::DynamicObject&) {
            observed = true;
            EXPECT_TRUE(engine_->isOutputMuted());
            return success;
        };
        autosaver_->loadFromFile();
        presetMgr_->onImportAppSettings = {};
        EXPECT_TRUE(observed);
        EXPECT_EQ(!success, partialLoad_.load());
        EXPECT_EQ(!success, engine_->isOutputMuted());
        EXPECT_EQ(!success, engine_->isOutputManuallyMuted());
    }
}

TEST_F(SettingsAutosaverTest, NoSettingsFileAlwaysReleasesFactoryResetLoadingState) {
    auto file = getAutoSaveFile();
    file.deleteFile();

    loadingSlot_ = true;
    partialLoad_ = true;
    autosaver_->loadFromFile();

    EXPECT_FALSE(loadingSlot_.load());
    EXPECT_FALSE(partialLoad_.load());
}

TEST_F(SettingsAutosaverTest, StartupGuardRestoresMuteForLegacyPresetWithoutOutputMuted) {
    auto file = getAutoSaveFile();
    file.replaceWithText(R"({
        "version": 4,
        "deviceType": "Windows Audio",
        "sampleRate": 48000.0,
        "bufferSize": 512
    })");

    engine_->setOutputMuted(false);
    autosaver_->loadFromFile();

    EXPECT_FALSE(engine_->isOutputManuallyMuted());
}

TEST_F(SettingsAutosaverTest, OnlyAnIsolatedMutedEmptyRecoveryCanStartWithoutAudio) {
    using State = SettingsAutosaver::StartupState;
    engine_->setIpcAllowed(false);
    ASSERT_TRUE(getAutoSaveFile().replaceWithText(R"({"version":4,"plugins":[],"activeSlot":-1,
        "outputMuted":true,"ipcEnabled":false,"outputs":{"monitorEnabled":false},"startMinimizedToTray":false})"));
    autosaver_->loadFromFile();
    EXPECT_EQ(State::ready, autosaver_->startupState(false));
    EXPECT_EQ(State::ready, autosaver_->startupState(true));
    engine_->getVSTChain().releaseResources();
    ASSERT_EQ(nullptr, engine_->getDeviceManager().getCurrentAudioDevice());
    ASSERT_FALSE(engine_->getVSTChain().isStable());
    EXPECT_EQ(State::incomplete, autosaver_->startupState(false));
    EXPECT_EQ(State::recoveryOffline, autosaver_->startupState(true));
    EXPECT_FALSE(autosaver_->saveNow());
    loadingSlot_ = true;
    EXPECT_EQ(State::incomplete, autosaver_->startupState(true));
    loadingSlot_ = false;
    partialLoad_ = true;
    EXPECT_EQ(State::incomplete, autosaver_->startupState(true));
    partialLoad_ = false;
    presetMgr_->setActiveSlot(0);
    EXPECT_EQ(State::incomplete, autosaver_->startupState(true));
    presetMgr_->setActiveSlot(-1);
    engine_->setOutputMuted(false);
    EXPECT_EQ(State::incomplete, autosaver_->startupState(true));
    engine_->setOutputMuted(true);
    engine_->getOutputRouter().setEnabled(OutputRouter::Output::Monitor, true);
    EXPECT_EQ(State::incomplete, autosaver_->startupState(true));
    engine_->getOutputRouter().setEnabled(OutputRouter::Output::Monitor, false);
    EXPECT_EQ(State::recoveryOffline, autosaver_->startupState(true));
    ASSERT_TRUE(presetMgr_->importChainFromJSON(
        R"({"version":4,"plugins":[{"type":"builtin_filter","name":"Filter"}]})"));
    ASSERT_GT(engine_->getVSTChain().getPluginCount(), 0);
    EXPECT_EQ(State::incomplete, autosaver_->startupState(true));
}

TEST_F(SettingsAutosaverTest, StartupGuardKeepsExplicitOutputMutedFromPreset) {
    auto file = getAutoSaveFile();
    file.replaceWithText(R"({
        "version": 4,
        "outputMuted": true
    })");

    engine_->setOutputMuted(false);
    autosaver_->loadFromFile();

    EXPECT_TRUE(engine_->isOutputManuallyMuted());

    // Atomic writes may be interrupted after primary -> .bak rotation. The
    // backup-only family must still restore settings and explicit mute intent.
    auto backup = file.getSiblingFile(file.getFileName() + ".bak");
    ASSERT_TRUE(backup.replaceWithText(R"({
        "version": 4,
        "outputMuted": true
    })"));
    ASSERT_TRUE(file.deleteFile());
    engine_->setOutputMuted(false);

    autosaver_->loadFromFile();

    EXPECT_TRUE(engine_->isOutputManuallyMuted());

#if JUCE_WINDOWS
    // When a corrupt primary cannot be repaired because another process has
    // it open, the loaded backup JSON remains the authority for safety fields.
    ASSERT_TRUE(file.replaceWithText("{corrupt"));
    ASSERT_TRUE(backup.replaceWithText(R"({
        "version": 4,
        "outputMuted": true
    })"));
    auto lockedPrimary = CreateFileW(file.getFullPathName().toWideCharPointer(),
                                     GENERIC_READ,
                                     FILE_SHARE_READ,
                                     nullptr,
                                     OPEN_EXISTING,
                                     FILE_ATTRIBUTE_NORMAL,
                                     nullptr);
    ASSERT_NE(lockedPrimary, INVALID_HANDLE_VALUE) << GetLastError();
    engine_->setOutputMuted(false);

    autosaver_->loadFromFile();

    EXPECT_TRUE(engine_->isOutputManuallyMuted());
    CloseHandle(lockedPrimary);
#endif
}

TEST_F(SettingsAutosaverTest, PartialLoadKeepsExplicitOutputMutedFromPreset) {
    auto file = getAutoSaveFile();
    file.replaceWithText(R"({
        "version": 4,
        "plugins": [
            {
                "name": "MissingPlugin",
                "path": "/tmp/directpipe-missing-plugin.vst3",
                "bypassed": false
            }
        ],
        "outputMuted": true
    })");

    engine_->setOutputMuted(false);
    autosaver_->loadFromFile();

    EXPECT_TRUE(partialLoad_.load());
    EXPECT_TRUE(engine_->isOutputManuallyMuted());
}
