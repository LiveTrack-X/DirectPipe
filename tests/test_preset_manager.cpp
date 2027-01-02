// tests/test_preset_manager.cpp
#include <JuceHeader.h>
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <thread>

#include "UI/PresetManager.h"
#include "Control/SettingsAutosaver.h"
#include "Audio/PluginDiscovery.h"
#include "Audio/BundledVst3.h"
#include "Audio/PresetPluginResolution.h"
#include "UI/PresetSlotBar.h"
#include "Util/AtomicFileIO.h"

#if JUCE_WINDOWS
#include <windows.h>
#endif

using namespace directpipe;

namespace {

juce::MemoryBlock blockFromText(const char* text)
{
    return juce::MemoryBlock(text, std::strlen(text));
}

juce::String blockToString(const juce::MemoryBlock& block)
{
    return juce::String::fromUTF8(static_cast<const char*>(block.getData()),
                                  static_cast<int>(block.getSize()));
}

juce::PluginDescription makeDescription(const juce::String& name,
                                        const juce::String& path,
                                        int uniqueId)
{
    juce::PluginDescription desc;
    desc.name = name;
    desc.fileOrIdentifier = path;
    desc.uniqueId = uniqueId;
    desc.pluginFormatName = "VST3";
    return desc;
}

#if JUCE_WINDOWS
bool pumpMessagesUntil(const std::atomic<bool>& completed,
                       std::chrono::milliseconds timeout = std::chrono::seconds(3))
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!completed.load(std::memory_order_acquire)
           && std::chrono::steady_clock::now() < deadline) {
        MSG message;
        bool dispatched = false;
        while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessage(&message);
            dispatched = true;
        }
        if (!dispatched)
            std::this_thread::yield();
    }
    return completed.load(std::memory_order_acquire);
}
#endif

} // namespace

// Test at JSON/file level — no AudioEngine needed for most tests
class PresetManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        tempDir_ = juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getChildFile("dp_preset_test_" +
                juce::String(juce::Random::getSystemRandom().nextInt()));
        tempDir_.createDirectory();
    }

    void TearDown() override {
        tempDir_.deleteRecursively();
    }

    juce::String makeChainJSON(int numPlugins, const std::vector<bool>& bypassed = {})
    {
        auto root = std::make_unique<juce::DynamicObject>();
        root->setProperty("version", 4);
        root->setProperty("type", "chain");

        juce::Array<juce::var> plugins;
        for (int i = 0; i < numPlugins; ++i) {
            auto p = new juce::DynamicObject();
            p->setProperty("name", "Plugin" + juce::String(i));
            p->setProperty("path", "/fake/path/plugin" + juce::String(i));
            bool bp = (i < static_cast<int>(bypassed.size())) ? bypassed[static_cast<size_t>(i)] : false;
            p->setProperty("bypassed", bp);
            juce::MemoryBlock mb("test_state", 10);
            p->setProperty("state", mb.toBase64Encoding());
            plugins.add(juce::var(p));
        }
        root->setProperty("plugins", plugins);

        return juce::JSON::toString(juce::var(root.release()), true);
    }

    juce::String makeSettingsJSON(const juce::String& chainJSON = {})
    {
        auto root = std::make_unique<juce::DynamicObject>();
        root->setProperty("version", 4);
        root->setProperty("deviceType", "Windows Audio");
        root->setProperty("sampleRate", 48000.0);
        root->setProperty("bufferSize", 480);
        root->setProperty("activeSlot", 0);

        if (chainJSON.isNotEmpty()) {
            auto chainParsed = juce::JSON::parse(chainJSON);
            if (auto* chainObj = chainParsed.getDynamicObject()) {
                if (chainObj->hasProperty("plugins"))
                    root->setProperty("plugins", chainObj->getProperty("plugins"));
            }
        }

        return juce::JSON::toString(juce::var(root.release()), true);
    }

    juce::String makeBuiltinChainJSON()
    {
        auto root = std::make_unique<juce::DynamicObject>();
        root->setProperty("version", 4);
        root->setProperty("type", "chain");

        juce::Array<juce::var> plugins;
        auto p = new juce::DynamicObject();
        p->setProperty("name", "Filter");
        p->setProperty("type", "builtin_filter");
        p->setProperty("bypassed", false);
        plugins.add(juce::var(p));
        root->setProperty("plugins", plugins);

        return juce::JSON::toString(juce::var(root.release()), true);
    }

    juce::File tempDir_;
};

class PresetManagerPortableTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto exeDir = juce::File::getSpecialLocation(
            juce::File::currentExecutableFile).getParentDirectory();
        portableFlag_ = exeDir.getChildFile("portable.flag");
        hadPortableFlag_ = portableFlag_.existsAsFile();
        if (!hadPortableFlag_)
            ASSERT_TRUE(portableFlag_.create());

        configDir_ = exeDir.getChildFile("config");
        clearTestConfig();
        ASSERT_TRUE(configDir_.createDirectory());
    }

    void TearDown() override {
        clearTestConfig();
        if (!hadPortableFlag_)
            portableFlag_.deleteFile();
    }

    void clearTestConfig() {
        // A Windows module may stay mapped until the test process exits.
        // The next test must also be able to remove a deeply nested DLL.
       #if JUCE_WINDOWS
        const auto path = configDir_.getFullPathName();
        if (path.substring(1, 3) == ":\\") {
            juce::File("\\\\?\\" + path).deleteRecursively();
            return;
        }
       #endif
        configDir_.deleteRecursively();
    }

    juce::File portableFlag_;
    juce::File configDir_;
    bool hadPortableFlag_ = false;
};

TEST_F(PresetManagerTest, SaveLoadRoundtrip) {
    auto json = makeSettingsJSON(makeChainJSON(2, {false, true}));
    auto file = tempDir_.getChildFile("test.dppreset");
    EXPECT_TRUE(file.replaceWithText(json));

    auto loaded = file.loadFileAsString();
    auto parsed = juce::JSON::parse(loaded);
    ASSERT_TRUE(parsed.isObject());

    auto* root = parsed.getDynamicObject();
    EXPECT_EQ(static_cast<int>(root->getProperty("version")), 4);
    EXPECT_EQ(static_cast<double>(root->getProperty("sampleRate")), 48000.0);
    EXPECT_EQ(static_cast<int>(root->getProperty("bufferSize")), 480);

    auto* plugins = root->getProperty("plugins").getArray();
    ASSERT_NE(plugins, nullptr);
    EXPECT_EQ(plugins->size(), 2);
}

TEST_F(PresetManagerTest, BypassStateRoundtrip) {
    auto json = makeChainJSON(3, {true, false, true});
    auto file = tempDir_.getChildFile("chain.dppreset");
    file.replaceWithText(json);

    auto loaded = juce::JSON::parse(file.loadFileAsString());
    auto* plugins = loaded.getDynamicObject()->getProperty("plugins").getArray();
    ASSERT_EQ(plugins->size(), 3);

    EXPECT_TRUE(static_cast<bool>((*plugins)[0].getDynamicObject()->getProperty("bypassed")));
    EXPECT_FALSE(static_cast<bool>((*plugins)[1].getDynamicObject()->getProperty("bypassed")));
    EXPECT_TRUE(static_cast<bool>((*plugins)[2].getDynamicObject()->getProperty("bypassed")));
}

TEST_F(PresetManagerTest, BypassAcrossSlotSwitch) {
    auto slotAJson = makeChainJSON(1, {true});
    auto slotBJson = makeChainJSON(1, {false});
    auto slotA = tempDir_.getChildFile("slot_0.dppreset");
    auto slotB = tempDir_.getChildFile("slot_1.dppreset");

    slotA.replaceWithText(slotAJson);
    slotB.replaceWithText(slotBJson);

    auto loadedA1 = juce::JSON::parse(slotA.loadFileAsString());
    auto* pluginsA1 = loadedA1.getDynamicObject()->getProperty("plugins").getArray();
    EXPECT_TRUE(static_cast<bool>((*pluginsA1)[0].getDynamicObject()->getProperty("bypassed")));

    auto loadedB = juce::JSON::parse(slotB.loadFileAsString());
    auto* pluginsB = loadedB.getDynamicObject()->getProperty("plugins").getArray();
    EXPECT_FALSE(static_cast<bool>((*pluginsB)[0].getDynamicObject()->getProperty("bypassed")));

    auto loadedA2 = juce::JSON::parse(slotA.loadFileAsString());
    auto* pluginsA2 = loadedA2.getDynamicObject()->getProperty("plugins").getArray();
    EXPECT_TRUE(static_cast<bool>((*pluginsA2)[0].getDynamicObject()->getProperty("bypassed")));
}

TEST_F(PresetManagerTest, BypassAcrossSlotSwitchAsync) {
    auto slotA = tempDir_.getChildFile("slot_0.dppreset");
    slotA.replaceWithText(makeChainJSON(2, {true, false}));

    for (int i = 0; i < 5; ++i) {
        auto parsed = juce::JSON::parse(slotA.loadFileAsString());
        auto* plugins = parsed.getDynamicObject()->getProperty("plugins").getArray();
        EXPECT_TRUE(static_cast<bool>((*plugins)[0].getDynamicObject()->getProperty("bypassed")));
        EXPECT_FALSE(static_cast<bool>((*plugins)[1].getDynamicObject()->getProperty("bypassed")));
    }
}

TEST_F(PresetManagerTest, SlotOscillationSafety) {
    auto slotA = tempDir_.getChildFile("slot_0.dppreset");
    auto slotB = tempDir_.getChildFile("slot_1.dppreset");
    auto jsonA = makeChainJSON(1, {true});
    auto jsonB = makeChainJSON(1, {false});

    for (int i = 0; i < 10; ++i) {
        slotA.replaceWithText(jsonA);
        slotB.replaceWithText(jsonB);

        auto parsedA = juce::JSON::parse(slotA.loadFileAsString());
        auto parsedB = juce::JSON::parse(slotB.loadFileAsString());
        ASSERT_TRUE(parsedA.isObject()) << "Iteration " << i << ": slot A corrupt";
        ASSERT_TRUE(parsedB.isObject()) << "Iteration " << i << ": slot B corrupt";
    }
}

TEST_F(PresetManagerTest, CacheInvalidationDuringAutosave) {
    auto file = tempDir_.getChildFile("settings.dppreset");
    auto slotFile = tempDir_.getChildFile("slot_0.dppreset");

    slotFile.replaceWithText(makeChainJSON(1));
    slotFile.deleteFile();
    file.replaceWithText(makeSettingsJSON());

    EXPECT_TRUE(file.existsAsFile());
    EXPECT_FALSE(slotFile.existsAsFile());
    auto parsed = juce::JSON::parse(file.loadFileAsString());
    EXPECT_TRUE(parsed.isObject());
}

TEST_F(PresetManagerTest, CacheHitDuplicatePluginsConsumesFreshStateByIndex) {
    constexpr const char* pluginName = "reafir_standalone";
    constexpr const char* pluginPath = "/fake/reafir_standalone.vst3";

    PluginPreloadCache::CachedSlot cached;
    cached.entries.resize(2);
    for (auto& entry : cached.entries) {
        entry.name = pluginName;
        entry.path = pluginPath;
        entry.hasState = true;
        entry.stateData = blockFromText("cached-stale-state");
    }

    std::vector<PresetManager::TargetPlugin> freshTargets(2);
    for (auto& target : freshTargets) {
        target.name = pluginName;
        target.path = pluginPath;
        target.type = PluginSlot::Type::VST;
        target.hasState = true;
    }
    freshTargets[0].bypassed = true;
    freshTargets[0].stateData = blockFromText("fresh-first-state");
    freshTargets[1].bypassed = false;
    freshTargets[1].stateData = blockFromText("fresh-second-state");

    auto preloaded = PresetManager::buildPreloadedPluginsFromCache(cached, freshTargets);

    ASSERT_EQ(preloaded.size(), 2u);
    EXPECT_TRUE(preloaded[0].request.hasState);
    EXPECT_TRUE(preloaded[1].request.hasState);
    EXPECT_EQ(blockToString(preloaded[0].request.stateData), "fresh-first-state");
    EXPECT_EQ(blockToString(preloaded[1].request.stateData), "fresh-second-state");
    EXPECT_EQ(blockToString(freshTargets[0].stateData), "fresh-first-state");
    EXPECT_EQ(blockToString(freshTargets[1].stateData), "fresh-second-state");
    EXPECT_TRUE(preloaded[0].request.bypassed);
    EXPECT_FALSE(preloaded[1].request.bypassed);
}

TEST_F(PresetManagerTest, CacheRejectsSameNamePathWithDifferentDescription) {
    constexpr const char* pluginName = "same_plugin_name";
    constexpr const char* pluginPath = "/fake/shared-plugin.vst3";

    PluginPreloadCache::CachedSlot cached;
    cached.entries.resize(1);
    cached.entries[0].name = pluginName;
    cached.entries[0].path = pluginPath;
    cached.entries[0].desc = makeDescription(pluginName, pluginPath, 1001);

    std::vector<PresetManager::TargetPlugin> freshTargets(1);
    freshTargets[0].name = pluginName;
    freshTargets[0].path = pluginPath;
    freshTargets[0].type = PluginSlot::Type::VST;
    freshTargets[0].hasDesc = true;
    freshTargets[0].desc = makeDescription(pluginName, pluginPath, 2002);

    EXPECT_FALSE(PresetManager::cachedSlotMatchesTargets(cached, freshTargets));
}

TEST_F(PresetManagerTest, PresetClassResolutionRequiresUniqueIdentityWhenFileMoved) {
    const auto original = tempDir_.getChildFile("old.vst3");
    const auto relocated = tempDir_.getChildFile("new.vst3");
    const auto duplicate = tempDir_.getChildFile("another.vst3");
    ASSERT_TRUE(original.create().wasOk());
    ASSERT_TRUE(relocated.create().wasOk());
    ASSERT_TRUE(duplicate.create().wasOk());
    auto saved = makeDescription("EQ", original.getFullPathName(), 123);
    saved.deprecatedUid = 456;
    auto moved = saved, copy = saved;
    moved.fileOrIdentifier = relocated.getFullPathName();
    copy.fileOrIdentifier = duplicate.getFullPathName();
    auto otherClass = moved, otherFormat = moved;
    otherClass.uniqueId = 777;  // Even a shared legacy ID cannot override different modern IDs.
    otherFormat.pluginFormatName = "VST";
    const auto resolve = [&](const juce::Array<juce::PluginDescription>& known) {
        return preset_plugin::resolve(&saved, saved.fileOrIdentifier, saved.name, known);
    };
    const auto exact = resolve({moved, copy, saved});
    ASSERT_TRUE(exact);
    EXPECT_EQ(exact->fileOrIdentifier, saved.fileOrIdentifier);
    ASSERT_TRUE(original.deleteFile());
    EXPECT_FALSE(resolve({saved, otherFormat, otherClass}));
    const auto unique = resolve({saved, otherFormat, otherClass, moved});
    ASSERT_TRUE(unique);
    EXPECT_EQ(unique->fileOrIdentifier, moved.fileOrIdentifier);
    EXPECT_FALSE(resolve({moved, copy}));
    EXPECT_FALSE(preset_plugin::resolve(nullptr, saved.fileOrIdentifier, saved.name, {moved}));
    EXPECT_FALSE(preset_plugin::resolve(nullptr, moved.fileOrIdentifier, moved.name, {otherClass, moved}));
    saved.uniqueId = 0;  // Earlier JUCE presets can contain only the legacy uid.
    ASSERT_TRUE(resolve({moved}));
}

#if defined(DIRECTPIPE_TEST_RECEIVER_VST2_PATH) && JUCE_WINDOWS
class LegacyReceiverPresetTest : public PresetManagerPortableTest, public ::testing::WithParamInterface<bool> {};

TEST_P(LegacyReceiverPresetTest, AsyncRestoreUsesUnindexedOriginalAndPreservesLegacySource) {
    juce::MessageManager::getInstance();
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000.0, 128);
    ASSERT_TRUE(chain.addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);
    PresetManager manager(engine);
    ASSERT_TRUE(manager.saveSlot(0));

    const juce::File receiver(DIRECTPIPE_TEST_RECEIVER_VST2_PATH);
    const auto original = configDir_.getChildFile("old").getChildFile(receiver.getFileName());
    const auto replacement = configDir_.getChildFile("new").getChildFile(receiver.getFileName());
    for (const auto& file : {original, replacement}) {
        ASSERT_TRUE(file.getParentDirectory().createDirectory().wasOk());
        ASSERT_TRUE(receiver.copyFileTo(file));
    }
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* format : chain.getFormatManager().getFormats())
        if (format->getName() == "VST") format->findAllTypesForFile(found, replacement.getFullPathName());
    ASSERT_EQ(found.size(), 1);
    chain.getPluginLibrary()->addType(*found[0]);
    for (const auto& known : chain.getKnownPlugins().getTypes())
        ASSERT_NE(known.fileOrIdentifier, original.getFullPathName());

    const bool activeImport = GetParam();
    const auto tryRestore = [&](const juce::String& savedName, const juce::File& savedPath, bool expected) {
        const int slot = expected ? 1 : 2;
        const auto source = activeImport ? configDir_.getChildFile("legacy.dpchain") : PresetManager::getSlotFile(slot);
        juce::DynamicObject::Ptr entry(new juce::DynamicObject());
        entry->setProperty("name", savedName);
        entry->setProperty("path", savedPath.getFullPathName());
        entry->setProperty("bypassed", true);
        juce::DynamicObject::Ptr root(new juce::DynamicObject());
        root->setProperty("version", 1);
        root->setProperty("type", "chain");
        root->setProperty("plugins", juce::Array<juce::var>{juce::var(entry.get())});
        ASSERT_TRUE(source.replaceWithText(juce::JSON::toString(juce::var(root.get()))));
        juce::MemoryBlock before, after;
        ASSERT_TRUE(source.loadFileAsData(before));
        struct Completion { std::atomic<bool> called{false}; bool result = false; };
        const auto completed = std::make_shared<Completion>();
        const auto done = [completed](bool success) { completed->result = success; completed->called.store(true); };
        if (activeImport) manager.importSlotFromFileAsync(0, source, done);
        else manager.loadSlotAsync(slot, done);
        ASSERT_TRUE(pumpMessagesUntil(completed->called));
        ASSERT_TRUE(source.loadFileAsData(after));
        EXPECT_TRUE(before == after);
        ASSERT_EQ(completed->result, expected);
    };
    // First restore must find the original without a previous probe of that location.
    ASSERT_NO_FATAL_FAILURE(tryRestore(found[0]->name, original, true));
    ASSERT_EQ(chain.getPluginCount(), 1);
    const auto* loaded = chain.getPluginSlot(0);
    ASSERT_NE(loaded, nullptr);
    EXPECT_EQ(loaded->desc.fileOrIdentifier, original.getFullPathName());
    EXPECT_EQ(loaded->desc.uniqueId, found[0]->uniqueId);
    EXPECT_TRUE(loaded->bypassed);
    EXPECT_EQ(manager.getActiveSlot(), activeImport ? 0 : 1);
    const auto* active = loaded->getProcessor();
    for (const bool missing : {false, true}) {
        ASSERT_NO_FATAL_FAILURE(tryRestore(missing ? found[0]->name : juce::String("Wrong class name"),
            missing ? configDir_.getChildFile("missing.dll") : original, false));
        ASSERT_EQ(chain.getPluginCount(), 1);
        EXPECT_EQ(chain.getPluginSlot(0)->getProcessor(), active);
        EXPECT_EQ(manager.getActiveSlot(), activeImport ? 0 : 1);
    }
}

INSTANTIATE_TEST_SUITE_P(SlotAndActiveImport, LegacyReceiverPresetTest, ::testing::Bool());

#if defined(DIRECTPIPE_TEST_RECEIVER_VST3_PATH)
TEST_F(PresetManagerPortableTest, LegacyVst3PresetProbesOnlyOriginalBundleBeforeCommit) {
    juce::MessageManager::getInstance();
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000, 128);
    ASSERT_TRUE(chain.addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);
    const auto initial = chain.getPluginSlot(0)->instanceId;
    PresetManager manager(engine);
    const auto bundle = juce::File(DIRECTPIPE_TEST_RECEIVER_VST3_PATH)
        .getParentDirectory().getParentDirectory().getParentDirectory();
    ASSERT_TRUE(bundle.hasFileExtension("vst3"));
    const auto original = configDir_.getChildFile("old version").getChildFile(bundle.getFileName());
    ASSERT_TRUE(bundle.copyDirectoryTo(original));
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* format : chain.getFormatManager().getFormats())
        if (format->getName() == "VST3") format->findAllTypesForFile(found, bundle.getFullPathName());
    ASSERT_EQ(found.size(), 1);
    chain.getPluginLibrary()->addType(*found[0]);
    const auto source = configDir_.getChildFile("legacy.dppreset");
    const auto restore = [&](const juce::String& name, bool expected) {
        juce::DynamicObject::Ptr plugin(new juce::DynamicObject());
        plugin->setProperty("path", original.getFullPathName());
        if (name.isNotEmpty()) plugin->setProperty("name", name);
        juce::DynamicObject::Ptr root(new juce::DynamicObject());
        root->setProperty("version", 1);
        root->setProperty("plugins", juce::Array<juce::var>{juce::var(plugin.get())});
        const auto json = juce::JSON::toString(juce::var(root.get()));
        ASSERT_TRUE(source.replaceWithText(json));
        std::atomic<bool> completed{false};
        bool success = !expected;
        manager.loadPresetAsync(source, [&](bool ok) { success = ok; completed.store(true); });
        ASSERT_TRUE(pumpMessagesUntil(completed));
        ASSERT_EQ(success, expected);
        EXPECT_EQ(source.loadFileAsString(), json);
        ASSERT_EQ(chain.getPluginCount(), 1);
        if (!expected) EXPECT_EQ(chain.getPluginSlot(0)->instanceId, initial);
    };
    chain.getPluginLibrary()->addToBlacklist(original.getFullPathName());
    ASSERT_NO_FATAL_FAILURE(restore(found[0]->name, false));
    chain.getPluginLibrary()->removeFromBlacklist(original.getFullPathName());
    ASSERT_NO_FATAL_FAILURE(restore("Another class", false));
    ASSERT_NO_FATAL_FAILURE(restore({}, true));
    EXPECT_EQ(chain.getPluginSlot(0)->desc.fileOrIdentifier, original.getFullPathName());
    EXPECT_EQ(chain.getPluginSlot(0)->desc.uniqueId, found[0]->uniqueId);
    EXPECT_EQ(chain.getKnownPlugins().getTypes().size(), 1);
}
#endif

TEST_F(PresetManagerPortableTest, RestoresRelocatedReceiverAndPreservesPresetAndChainOnAmbiguity) {
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000, 128);
    PresetManager manager(engine);
    const juce::File receiver(DIRECTPIPE_TEST_RECEIVER_VST2_PATH);
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* format : chain.getFormatManager().getFormats())
        if (format->getName() == "VST") format->findAllTypesForFile(found, receiver.getFullPathName());
    ASSERT_EQ(found.size(), 1);
    const auto installed = *found[0];
    chain.getPluginLibrary()->addType(installed);
    auto saved = installed;
    saved.fileOrIdentifier = configDir_.getChildFile("former-location.dll").getFullPathName();
    juce::DynamicObject::Ptr entry(new juce::DynamicObject());
    entry->setProperty("name", saved.name);
    entry->setProperty("path", saved.fileOrIdentifier);
    entry->setProperty("descXml", saved.createXml()->toString());
    juce::DynamicObject::Ptr root(new juce::DynamicObject());
    root->setProperty("version", 4);
    root->setProperty("plugins", juce::Array<juce::var>{juce::var(entry.get())});
    const auto original = juce::JSON::toString(juce::var(root.get()));
    const auto file = configDir_.getChildFile("Moved.dppreset");
    ASSERT_TRUE(file.replaceWithText(original));
    ASSERT_TRUE(manager.loadPreset(file));
    ASSERT_EQ(chain.getPluginCount(), 1);
    EXPECT_EQ(chain.getPluginSlot(0)->desc.fileOrIdentifier, installed.fileOrIdentifier);
    EXPECT_EQ(file.loadFileAsString(), original);
    std::atomic<bool> completed{false};
    bool success = false;
    manager.loadPresetAsync(file, [&](bool ok) { success = ok; completed.store(true); });
    ASSERT_TRUE(pumpMessagesUntil(completed));
    ASSERT_TRUE(success);
    ASSERT_EQ(chain.getPluginCount(), 1);
    EXPECT_EQ(chain.getPluginSlot(0)->desc.fileOrIdentifier, installed.fileOrIdentifier);
    const auto* active = chain.getPluginSlot(0)->getProcessor();

    // The scan library now contains a second installed copy with the same class ID.
    const auto otherFile = configDir_.getChildFile("Receiver-copy.dll");
    ASSERT_TRUE(receiver.copyFileTo(otherFile));
    auto other = installed;
    other.fileOrIdentifier = otherFile.getFullPathName();
    chain.getPluginLibrary()->addType(other);
    EXPECT_FALSE(manager.loadPreset(file));
    completed.store(false);
    success = true;
    manager.loadPresetAsync(file, [&](bool ok) { success = ok; completed.store(true); });
    ASSERT_TRUE(pumpMessagesUntil(completed));
    EXPECT_FALSE(success);
    EXPECT_EQ(file.loadFileAsString(), original);
    ASSERT_EQ(chain.getPluginCount(), 1);
    EXPECT_EQ(chain.getPluginSlot(0)->getProcessor(), active);
}
#endif

TEST_F(PresetManagerTest, SlotNamingKorean) {
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("version", 4);
    root->setProperty("type", "chain");
    root->setProperty("name", juce::String::fromUTF8("\xea\xb2\x8c\xec\x9e\x84"));
    root->setProperty("plugins", juce::Array<juce::var>());

    auto file = tempDir_.getChildFile("slot_0.dppreset");
    file.replaceWithText(juce::JSON::toString(juce::var(root.release()), true));

    auto parsed = juce::JSON::parse(file.loadFileAsString());
    EXPECT_EQ(parsed.getDynamicObject()->getProperty("name").toString(),
              juce::String::fromUTF8("\xea\xb2\x8c\xec\x9e\x84"));
}

TEST_F(PresetManagerTest, SlotNamingPipeDelimiter) {
    juce::String display = "A|" + juce::String::fromUTF8("\xea\xb2\x8c\xec\x9e\x84");
    auto pipeIdx = display.indexOf("|");
    ASSERT_GT(pipeIdx, 0);
    auto label = display.substring(0, pipeIdx);
    auto name = display.substring(pipeIdx + 1);
    EXPECT_EQ(label, "A");
    EXPECT_EQ(name, juce::String::fromUTF8("\xea\xb2\x8c\xec\x9e\x84"));
}

TEST_F(PresetManagerTest, SlotNamingMaxLength) {
    juce::String longName = "VeryLongSlotName";
    EXPECT_GT(longName.length(), 8);
    auto truncated = longName.substring(0, 6) + "..";
    EXPECT_EQ(truncated.length(), 8);
    EXPECT_TRUE(truncated.endsWith(".."));
}

TEST_F(PresetManagerTest, SlotNamingEmptyName) {
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("version", 4);
    root->setProperty("type", "chain");
    root->setProperty("name", "");
    root->setProperty("plugins", juce::Array<juce::var>());

    auto parsed = juce::JSON::parse(
        juce::JSON::toString(juce::var(root.release()), true));
    auto name = parsed.getDynamicObject()->getProperty("name").toString();
    EXPECT_TRUE(name.isEmpty());
}

TEST_F(PresetManagerTest, CorruptJsonRecovery) {
    auto file = tempDir_.getChildFile("corrupt.dppreset");
    file.replaceWithText("{invalid json content here!@#$");

    auto content = file.loadFileAsString();
    auto parsed = juce::JSON::parse(content);
    EXPECT_FALSE(parsed.isObject());
}

TEST_F(PresetManagerTest, EmptyFileRecovery) {
    auto file = tempDir_.getChildFile("empty.dppreset");
    file.create();

    auto content = file.loadFileAsString();
    EXPECT_TRUE(content.isEmpty());
    auto parsed = juce::JSON::parse(content);
    EXPECT_FALSE(parsed.isObject());
}

TEST_F(PresetManagerTest, MissingKeysRecovery) {
    juce::String json = R"({"version": 4})";
    auto parsed = juce::JSON::parse(json);
    ASSERT_TRUE(parsed.isObject());

    auto* root = parsed.getDynamicObject();
    EXPECT_FALSE(root->hasProperty("plugins"));
    EXPECT_FALSE(root->hasProperty("type"));
    auto plugins = root->getProperty("plugins");
    EXPECT_TRUE(plugins.isVoid());
}

TEST_F(PresetManagerTest, MonoInputCaptureRoundTripsAndOldFilesKeepLegacyMode)
{
    AudioEngine engine;
    PresetManager manager(engine);
    EXPECT_FALSE(engine.isMonoInputEnabled());
    ASSERT_TRUE(manager.importFromJSON(
        R"({"version":4,"monoInputEnabled":true,"channelMode":2})"));
    EXPECT_TRUE(engine.isMonoInputEnabled());
    EXPECT_EQ(engine.getChannelMode(), 2);
    const auto saved = juce::JSON::parse(manager.exportToJSON());
    ASSERT_TRUE(saved.hasProperty("monoInputEnabled"));
    EXPECT_TRUE(static_cast<bool>(saved["monoInputEnabled"]));

    // A pre-4.5 file must reset capture to its legacy policy, even if loaded
    // while the user currently has the new opt-in mode enabled.
    engine.setMonoInputEnabled(true);
    ASSERT_TRUE(manager.importFromJSON(R"({"version":4,"channelMode":1})"));
    EXPECT_FALSE(engine.isMonoInputEnabled());
    EXPECT_EQ(engine.getChannelMode(), 1);
}

TEST_F(PresetManagerTest, ExplicitMonoInputKeepsAnalogTwoMaskInsteadOfLegacyPairMigration)
{
    AudioEngine engine;
    PresetManager manager(engine);
    juce::BigInteger pair;
    pair.setBit(0);
    pair.setBit(1);
    juce::BigInteger outputPair;
    outputPair.setBit(2);
    outputPair.setBit(3);
    juce::AudioDeviceManager::AudioDeviceSetup applied;
    manager.configureChannelMaskRestoreForTest(2, 4, pair, outputPair,
        [&](const juce::AudioDeviceManager::AudioDeviceSetup& setup, const juce::String&) {
            applied = setup;
            return ActionResult::ok();
        });

    ASSERT_TRUE(manager.importFromJSON(R"({"version":4,"channelMode":1,
        "monoInputEnabled":true,"inputChannelMask":[1],"outputChannelMask":[2]})"));
    EXPECT_TRUE(engine.isMonoInputEnabled());
    EXPECT_EQ(applied.inputChannels.countNumberOfSetBits(), 1);
    EXPECT_TRUE(applied.inputChannels[1]);
    EXPECT_EQ(applied.outputChannels.countNumberOfSetBits(), 2);
    EXPECT_TRUE(applied.outputChannels[2]);
    EXPECT_TRUE(applied.outputChannels[3]);

    ASSERT_TRUE(manager.importFromJSON(R"({"version":4,"channelMode":1,
        "inputChannelMask":[1],"outputChannelMask":[2]})"));
    EXPECT_FALSE(engine.isMonoInputEnabled());
    EXPECT_EQ(applied.inputChannels.countNumberOfSetBits(), 2);
    EXPECT_TRUE(applied.inputChannels[0]);
    EXPECT_TRUE(applied.inputChannels[1]);
    EXPECT_TRUE(applied.outputChannels[2]);
    EXPECT_TRUE(applied.outputChannels[3]);
}

TEST_F(PresetManagerTest, MonoInputCaptureRejectsMalformedFlagBeforeChangingPolicy)
{
    AudioEngine engine;
    PresetManager manager(engine);
    engine.setMonoInputEnabled(true);
    const juce::String malformed = R"({"version":4,"monoInputEnabled":"not-a-boolean"})";
    EXPECT_FALSE(PresetManager::isPresetJSONStructurallyValid(malformed));
    EXPECT_FALSE(manager.importFromJSON(malformed));
    EXPECT_TRUE(engine.isMonoInputEnabled());
}

TEST_F(PresetManagerTest, ChainOnlyImportDoesNotChangeMonoInputCapture)
{
    AudioEngine engine;
    engine.getVSTChain().prepareToPlay(48000.0, 512);
    engine.setMonoInputEnabled(true);
    PresetManager manager(engine);
    ASSERT_TRUE(manager.importChainFromJSON(R"({"version":4,"plugins":[]})"));
    EXPECT_TRUE(engine.isMonoInputEnabled());
    ASSERT_TRUE(manager.importFromJSON(R"({"version":4,"type":"chain","plugins":[]})"));
    EXPECT_TRUE(engine.isMonoInputEnabled());
}

TEST_F(PresetManagerTest, NonContiguousChannelMaskJsonRoundtrip) {
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("version", 4);
    juce::Array<juce::var> inMask;
    inMask.add(0);
    inMask.add(2);
    juce::Array<juce::var> outMask;
    outMask.add(1);
    outMask.add(3);
    root->setProperty("inputChannelMask", inMask);
    root->setProperty("outputChannelMask", outMask);

    auto parsed = juce::JSON::parse(juce::JSON::toString(juce::var(root.release()), true));
    ASSERT_TRUE(parsed.isObject());
    auto* obj = parsed.getDynamicObject();
    ASSERT_TRUE(obj->hasProperty("inputChannelMask"));
    ASSERT_TRUE(obj->hasProperty("outputChannelMask"));
    auto* in = obj->getProperty("inputChannelMask").getArray();
    auto* out = obj->getProperty("outputChannelMask").getArray();
    ASSERT_NE(in, nullptr);
    ASSERT_NE(out, nullptr);
    EXPECT_EQ(static_cast<int>((*in)[0]), 0);
    EXPECT_EQ(static_cast<int>((*in)[1]), 2);
    EXPECT_EQ(static_cast<int>((*out)[0]), 1);
    EXPECT_EQ(static_cast<int>((*out)[1]), 3);
}

TEST_F(PresetManagerTest, LegacyMonoSingleChannelMaskExpandsOnlyWhenPairExists) {
    juce::BigInteger firstPair;
    firstPair.setBit(0);
    firstPair = PresetManager::migrateLegacyMonoChannelMaskForTest(
        firstPair, 2);
    EXPECT_TRUE(firstPair[0]);
    EXPECT_TRUE(firstPair[1]);
    EXPECT_EQ(firstPair.countNumberOfSetBits(), 2);

    juce::BigInteger laterPair;
    laterPair.setBit(2);
    laterPair = PresetManager::migrateLegacyMonoChannelMaskForTest(
        laterPair, 4);
    EXPECT_TRUE(laterPair[2]);
    EXPECT_TRUE(laterPair[3]);
    EXPECT_EQ(laterPair.countNumberOfSetBits(), 2);

    juce::BigInteger singleChannelDevice;
    singleChannelDevice.setBit(0);
    singleChannelDevice =
        PresetManager::migrateLegacyMonoChannelMaskForTest(
            singleChannelDevice, 1);
    EXPECT_TRUE(singleChannelDevice[0]);
    EXPECT_EQ(singleChannelDevice.countNumberOfSetBits(), 1);

    juce::BigInteger unknownDeviceLayout;
    unknownDeviceLayout.setBit(0);
    unknownDeviceLayout =
        PresetManager::migrateLegacyMonoChannelMaskForTest(
            unknownDeviceLayout, 0);
    EXPECT_TRUE(unknownDeviceLayout[0]);
    EXPECT_TRUE(unknownDeviceLayout[1]);
    EXPECT_EQ(unknownDeviceLayout.countNumberOfSetBits(), 2);

    juce::BigInteger oddTailWithoutPartner;
    oddTailWithoutPartner.setBit(2);
    oddTailWithoutPartner =
        PresetManager::migrateLegacyMonoChannelMaskForTest(
            oddTailWithoutPartner, 3);
    EXPECT_TRUE(oddTailWithoutPartner[0]);
    EXPECT_TRUE(oddTailWithoutPartner[1]);
    EXPECT_FALSE(oddTailWithoutPartner[2]);
    EXPECT_EQ(oddTailWithoutPartner.countNumberOfSetBits(), 2);

    juce::BigInteger existingNonContiguousSelection;
    existingNonContiguousSelection.setBit(0);
    existingNonContiguousSelection.setBit(2);
    const auto unchanged =
        PresetManager::migrateLegacyMonoChannelMaskForTest(
            existingNonContiguousSelection, 4);
    EXPECT_EQ(unchanged, existingNonContiguousSelection);
}

TEST_F(PresetManagerTest, ImportMigratesBoundedLegacyMonoPairWhenChannelNamesAreUnavailable) {
    AudioEngine targetEngine;
    PresetManager targetManager(targetEngine);

    juce::BigInteger currentInputChannels;
    currentInputChannels.setBit(0);
    currentInputChannels.setBit(1);
    juce::BigInteger currentOutputChannels = currentInputChannels;

    int applyCount = 0;
    juce::AudioDeviceManager::AudioDeviceSetup appliedSetup;
    targetManager.configureChannelMaskRestoreForTest(
        0,
        0,
        currentInputChannels,
        currentOutputChannels,
        [&](const juce::AudioDeviceManager::AudioDeviceSetup& setup,
            const juce::String&) {
            ++applyCount;
            appliedSetup = setup;
            return ActionResult::ok();
        });

    const juce::String json = R"({
        "version": 4,
        "channelMode": 1,
        "inputChannelMask": [2, 999],
        "outputChannelMask": [2, 999]
    })";

    ASSERT_TRUE(targetManager.importFromJSON(json));
    ASSERT_EQ(applyCount, 1);
    EXPECT_FALSE(appliedSetup.useDefaultInputChannels);
    EXPECT_FALSE(appliedSetup.useDefaultOutputChannels);
    EXPECT_TRUE(appliedSetup.inputChannels[2]);
    EXPECT_TRUE(appliedSetup.inputChannels[3]);
    EXPECT_EQ(appliedSetup.inputChannels.countNumberOfSetBits(), 2);
    EXPECT_TRUE(appliedSetup.outputChannels[2]);
    EXPECT_TRUE(appliedSetup.outputChannels[3]);
    EXPECT_EQ(appliedSetup.outputChannels.countNumberOfSetBits(), 2);
}

TEST_F(PresetManagerTest, ImportKeepsNativeInputForReportedSingleChannelDevice) {
    AudioEngine targetEngine;
    PresetManager targetManager(targetEngine);

    juce::BigInteger currentInputChannels;
    currentInputChannels.setBit(0);
    juce::BigInteger currentOutputChannels;
    currentOutputChannels.setBit(0);
    currentOutputChannels.setBit(1);

    int applyCount = 0;
    juce::AudioDeviceManager::AudioDeviceSetup appliedSetup;
    targetManager.configureChannelMaskRestoreForTest(
        1,
        2,
        currentInputChannels,
        currentOutputChannels,
        [&](const juce::AudioDeviceManager::AudioDeviceSetup& setup,
            const juce::String&) {
            ++applyCount;
            appliedSetup = setup;
            return ActionResult::ok();
        });

    const juce::String json = R"({
        "version": 4,
        "channelMode": 1,
        "inputChannelMask": [0],
        "outputChannelMask": [0]
    })";

    ASSERT_TRUE(targetManager.importFromJSON(json));
    ASSERT_EQ(applyCount, 1);
    EXPECT_TRUE(appliedSetup.inputChannels[0]);
    EXPECT_EQ(appliedSetup.inputChannels.countNumberOfSetBits(), 1);
    EXPECT_TRUE(appliedSetup.outputChannels[0]);
    EXPECT_TRUE(appliedSetup.outputChannels[1]);
    EXPECT_EQ(appliedSetup.outputChannels.countNumberOfSetBits(), 2);
}

TEST_F(PresetManagerTest, ImportFallsBackToDriverDefaultsWhenUnknownInputIsActuallyMono) {
    AudioEngine targetEngine;
    PresetManager targetManager(targetEngine);

    juce::BigInteger currentInputChannels;
    currentInputChannels.setBit(0);
    juce::BigInteger currentOutputChannels;
    currentOutputChannels.setBit(0);
    currentOutputChannels.setBit(1);

    std::vector<juce::AudioDeviceManager::AudioDeviceSetup> attempts;
    targetManager.configureChannelMaskRestoreForTest(
        0,
        2,
        currentInputChannels,
        currentOutputChannels,
        [&](const juce::AudioDeviceManager::AudioDeviceSetup& setup,
            const juce::String&) {
            attempts.push_back(setup);
            if (attempts.size() == 1)
                return ActionResult::fail(
                    "test one-channel device rejects expanded input pair");
            return ActionResult::ok();
        });

    const juce::String json = R"({
        "version": 4,
        "channelMode": 1,
        "inputChannelMask": [0],
        "outputChannelMask": [0]
    })";

    ASSERT_TRUE(targetManager.importFromJSON(json));
    ASSERT_EQ(attempts.size(), 2u);
    EXPECT_FALSE(attempts[0].useDefaultInputChannels);
    EXPECT_EQ(attempts[0].inputChannels.countNumberOfSetBits(), 2);
    EXPECT_TRUE(attempts[0].inputChannels[0]);
    EXPECT_TRUE(attempts[0].inputChannels[1]);
    EXPECT_TRUE(attempts[1].useDefaultInputChannels);
    EXPECT_TRUE(attempts[1].inputChannels.isZero());
    EXPECT_TRUE(attempts[1].useDefaultOutputChannels);
    EXPECT_TRUE(attempts[1].outputChannels.isZero());
}

TEST_F(PresetManagerTest, InvalidMaskJsonRequiresSafeFallbackPath) {
    juce::String json = R"({
        "version": 4,
        "deviceType": "ASIO",
        "inputChannelMask": [999, -1],
        "outputChannelMask": [9999]
    })";
    auto parsed = juce::JSON::parse(json);
    ASSERT_TRUE(parsed.isObject());
    auto* obj = parsed.getDynamicObject();
    ASSERT_TRUE(obj->hasProperty("inputChannelMask"));
    ASSERT_TRUE(obj->hasProperty("outputChannelMask"));
}

TEST_F(PresetManagerTest, LegacyJsonWithoutChannelMaskStillLoads) {
    auto parsed = juce::JSON::parse(makeSettingsJSON(makeChainJSON(1, {false})));
    ASSERT_TRUE(parsed.isObject());
    auto* obj = parsed.getDynamicObject();
    EXPECT_FALSE(obj->hasProperty("inputChannelMask"));
    EXPECT_FALSE(obj->hasProperty("outputChannelMask"));
}

TEST_F(PresetManagerTest, SafetyLimiterHeadroomFieldRoundtrip) {
    auto limiter = std::make_unique<juce::DynamicObject>();
    limiter->setProperty("enabled", true);
    limiter->setProperty("ceiling_dB", -0.3);
    limiter->setProperty("headroom_enabled", true);
    limiter->setProperty("headroom_dB", -0.3);

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("version", 4);
    root->setProperty("safetyLimiter", juce::var(limiter.release()));

    auto parsed = juce::JSON::parse(juce::JSON::toString(juce::var(root.release()), true));
    ASSERT_TRUE(parsed.isObject());
    auto* obj = parsed.getDynamicObject();
    ASSERT_NE(obj, nullptr);
    ASSERT_TRUE(obj->hasProperty("safetyLimiter"));
    auto* limiterObj = obj->getProperty("safetyLimiter").getDynamicObject();
    ASSERT_NE(limiterObj, nullptr);
    ASSERT_TRUE(limiterObj->hasProperty("headroom_enabled"));
    EXPECT_TRUE(static_cast<bool>(limiterObj->getProperty("headroom_enabled")));
    ASSERT_TRUE(limiterObj->hasProperty("headroom_dB"));
    EXPECT_NEAR(static_cast<double>(limiterObj->getProperty("headroom_dB")), -0.3, 0.0001);
}

TEST_F(PresetManagerTest, SafetyLimiterHeadroomExportImportRoundtrip) {
    AudioEngine sourceEngine;
    PresetManager sourceManager(sourceEngine);
    sourceEngine.setSafetyHeadroomEnabled(false);
    sourceEngine.setSafetyHeadroomdB(-1.7f);

    auto json = sourceManager.exportToJSON();
    auto parsed = juce::JSON::parse(json);
    ASSERT_TRUE(parsed.isObject());
    auto* limiterObj = parsed.getDynamicObject()->getProperty("safetyLimiter").getDynamicObject();
    ASSERT_NE(limiterObj, nullptr);
    EXPECT_FALSE(static_cast<bool>(limiterObj->getProperty("headroom_enabled")));
    EXPECT_NEAR(static_cast<double>(limiterObj->getProperty("headroom_dB")), -1.7, 0.0001);

    AudioEngine targetEngine;
    PresetManager targetManager(targetEngine);
    ASSERT_TRUE(targetManager.importFromJSON(json));
    EXPECT_FALSE(targetEngine.isSafetyHeadroomEnabled());
    EXPECT_NEAR(targetEngine.getSafetyHeadroomdB(), -1.7f, 0.001f);
}

TEST_F(PresetManagerTest, ImportChainReportsMissingVstPluginFailure) {
    AudioEngine targetEngine;
    targetEngine.getVSTChain().prepareToPlay(48000.0, 512);
    PresetManager targetManager(targetEngine);

    EXPECT_FALSE(targetManager.importChainFromJSON(makeChainJSON(1)));
    EXPECT_EQ(targetEngine.getVSTChain().getPluginCount(), 0);
}

TEST_F(PresetManagerTest, ImportFromJSONReportsIncompletePluginChain) {
    AudioEngine targetEngine;
    targetEngine.getVSTChain().prepareToPlay(48000.0, 512);
    PresetManager targetManager(targetEngine);

    EXPECT_FALSE(targetManager.importFromJSON(makeSettingsJSON(makeChainJSON(1))));
    EXPECT_EQ(targetEngine.getVSTChain().getPluginCount(), 0);
}

TEST_F(PresetManagerTest, ImportFromJSONRejectsMalformedPluginChainBeforeApplyingState) {
    AudioEngine targetEngine;
    PresetManager targetManager(targetEngine);
    targetManager.setActiveSlot(3);

    juce::String nonArrayPlugins = R"({
        "version": 4,
        "activeSlot": 1,
        "plugins": "not an array"
    })";
    EXPECT_FALSE(targetManager.importFromJSON(nonArrayPlugins));
    EXPECT_EQ(targetManager.getActiveSlot(), 3);

    juce::String malformedEntry = R"({
        "version": 4,
        "activeSlot": 1,
        "plugins": ["not an object"]
    })";
    EXPECT_FALSE(targetManager.importFromJSON(malformedEntry));
    EXPECT_EQ(targetManager.getActiveSlot(), 3);

    targetEngine.setInputGain(0.6f);
    juce::String emptyPluginObject = R"({
        "version": 4,
        "activeSlot": 1,
        "inputGain": 1.7,
        "plugins": [{}]
    })";
    EXPECT_FALSE(targetManager.importFromJSON(emptyPluginObject));
    EXPECT_EQ(targetManager.getActiveSlot(), 3);
    EXPECT_FLOAT_EQ(targetEngine.getInputGain(), 0.6f);
}

TEST_F(PresetManagerTest, StructuralValidationRejectsMalformedFileWithoutImporting) {
    AudioEngine engine;
    PresetManager manager(engine);
    auto file = tempDir_.getChildFile("candidate.dppreset");

    ASSERT_TRUE(file.replaceWithText(R"({"version":4,"plugins":[{}]})"));
    EXPECT_FALSE(manager.isPresetFileStructurallyValid(file));

    ASSERT_TRUE(file.replaceWithText(makeBuiltinChainJSON()));
    EXPECT_TRUE(manager.isPresetFileStructurallyValid(file));
}

TEST_F(PresetManagerTest, InvalidPluginStateFallsBackToStructurallyValidBackup) {
    auto file = tempDir_.getChildFile("invalid-state.dppreset");
    const juce::String invalidPrimary = R"({
        "version": 4,
        "plugins": [{
            "name": "CorruptState",
            "path": "/tmp/corrupt-state.vst3",
            "state": "1.!!!!"
        }]
    })";
    const auto validBackup = makeBuiltinChainJSON();

    ASSERT_TRUE(file.replaceWithText(invalidPrimary));
    ASSERT_TRUE(file.getSiblingFile(file.getFileName() + ".bak")
                    .replaceWithText(validBackup));

    const auto recovered = PresetManager::loadPresetJSONWithBackupFallback(file, true);
    EXPECT_EQ(recovered, validBackup);
    EXPECT_EQ(file.loadFileAsString(), validBackup);
}

TEST_F(PresetManagerTest, ValidBackupLoadsWhenPrimaryRepairFails) {
    auto blockedPrimary = tempDir_.getChildFile("blocked-primary.dppreset");
    ASSERT_TRUE(blockedPrimary.createDirectory());
    ASSERT_TRUE(blockedPrimary.getChildFile("write-blocker").replaceWithText("blocked"));

    const auto validBackup = makeBuiltinChainJSON();
    ASSERT_TRUE(blockedPrimary.getSiblingFile(blockedPrimary.getFileName() + ".bak")
                    .replaceWithText(validBackup));

    EXPECT_EQ(PresetManager::loadPresetJSONWithBackupFallback(blockedPrimary, true),
              validBackup);
    EXPECT_TRUE(blockedPrimary.isDirectory());
}

TEST_F(PresetManagerTest, ImportChainAcceptsBuiltinOnlyChain) {
    AudioEngine targetEngine;
    targetEngine.getVSTChain().prepareToPlay(48000.0, 512);
    PresetManager targetManager(targetEngine);

    EXPECT_TRUE(targetManager.importChainFromJSON(makeBuiltinChainJSON()));
    EXPECT_EQ(targetEngine.getVSTChain().getPluginCount(), 1);
    auto* slot = targetEngine.getVSTChain().getPluginSlot(0);
    ASSERT_NE(slot, nullptr);
    EXPECT_EQ(slot->type, PluginSlot::Type::BuiltinFilter);
}

TEST_F(PresetManagerTest, ChainImportReportsRebuildAndSameChainSilence) {
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000.0, 128);
    PresetManager manager(engine);
    const auto logFile = tempDir_.getChildFile("preset.log");
    juce::FileLogger logger(logFile, "Chain import");
    auto* previousLogger = juce::Logger::getCurrentLogger();
    juce::Logger::setCurrentLogger(&logger);
    const juce::ScopeGuard restoreLogger{[previousLogger] { juce::Logger::setCurrentLogger(previousLogger); }};

    ASSERT_TRUE(manager.importChainFromJSON(makeBuiltinChainJSON()));
    auto preset = juce::JSON::parse(manager.exportChainToJSON());
    auto* plugins = preset.getProperty("plugins", {}).getArray();
    ASSERT_NE(plugins, nullptr);
    ASSERT_EQ(plugins->size(), 1);
    (*plugins)[0].getDynamicObject()->setProperty("bypassed", true);

    // The bypass change happens inside the outer state-restore suspension.
    juce::AudioBuffer<float> audio(2, 96);
    for (int ch = 0; ch < audio.getNumChannels(); ++ch)
        juce::FloatVectorOperations::fill(audio.getWritePointer(ch), 0.5f, audio.getNumSamples());
    chain.onChainChanged = [&] {
        std::thread callback([&] { chain.processBlock(audio, audio.getNumSamples()); });
        callback.join();
    };
    const juce::ScopeGuard clearCallback{[&] { chain.onChainChanged = nullptr; }};
    ASSERT_TRUE(manager.importChainFromJSON(juce::JSON::toString(preset)));
    EXPECT_FLOAT_EQ(audio.getMagnitude(0, audio.getNumSamples()), 0.0f);
    const auto messages = logFile.loadFileAsString();
    EXPECT_TRUE(messages.contains("synchronous graph rebuild: 0 silenced frames"));
    EXPECT_TRUE(messages.contains("same-chain state restore: 96 silenced frames (2.000 ms at 48000 Hz)"));
}

TEST_F(PresetManagerTest, AsioRestoreDevicePrefersInputForMismatchedDuplexNames) {
    EXPECT_EQ(PresetManager::selectAsioRestoreDeviceForTest("FL Studio ASIO", "Realtek ASIO"),
              "FL Studio ASIO");
    EXPECT_EQ(PresetManager::selectAsioRestoreDeviceForTest({}, "Realtek ASIO"),
              "Realtek ASIO");
}

TEST_F(PresetManagerTest, AsioRestoreDeviceMustMatchBeforeApplyingAsioDetails) {
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    setup.inputDeviceName = "FL Studio ASIO";
    setup.outputDeviceName = "FL Studio ASIO";

    EXPECT_FALSE(PresetManager::isAsioRestoreDeviceActiveForTest("Realtek ASIO", setup));
    EXPECT_TRUE(PresetManager::isAsioRestoreDeviceActiveForTest("FL Studio ASIO", setup));
    EXPECT_TRUE(PresetManager::isAsioRestoreDeviceActiveForTest({}, setup));

    setup.outputDeviceName = "Realtek ASIO";
    EXPECT_FALSE(PresetManager::isAsioRestoreDeviceActiveForTest("FL Studio ASIO", setup));

    setup.inputDeviceName = "Realtek ASIO";
    setup.outputDeviceName = "FL Studio ASIO";
    EXPECT_FALSE(PresetManager::isAsioRestoreDeviceActiveForTest("FL Studio ASIO", setup));
}

TEST_F(PresetManagerTest, ImportRemembersUnavailableStartupDevicesForRetry) {
    AudioEngine targetEngine;
    PresetManager targetManager(targetEngine);
    juce::String surfacedWarning;
    targetManager.onImportWarning = [&](const juce::String& warning) {
        surfacedWarning = warning;
    };

    juce::String json = R"({
        "version": 4,
        "inputDevice": "Boot Mic",
        "outputDevice": "Boot Speakers",
        "outputMuted": false
    })";

    ASSERT_TRUE(targetManager.importFromJSON(json));
    EXPECT_EQ(targetEngine.getDesiredInputDevice(), "Boot Mic");
    EXPECT_EQ(targetEngine.getDesiredOutputDevice(), "Boot Speakers");
    EXPECT_TRUE(targetEngine.isDeviceLost());
    EXPECT_TRUE(targetEngine.isInputDeviceLost());
    EXPECT_TRUE(targetEngine.isOutputAutoMuted());
    EXPECT_TRUE(surfacedWarning.containsIgnoreCase("could not be restored"));
}

TEST_F(PresetManagerTest, LegacySafetyLimiterJsonWithoutHeadroomStillLoads) {
    juce::String json = R"({
        "version": 4,
        "safetyLimiter": {
            "enabled": true,
            "ceiling_dB": -0.3
        }
    })";
    auto parsed = juce::JSON::parse(json);
    ASSERT_TRUE(parsed.isObject());
    auto* obj = parsed.getDynamicObject();
    ASSERT_NE(obj, nullptr);
    auto* limiterObj = obj->getProperty("safetyLimiter").getDynamicObject();
    ASSERT_NE(limiterObj, nullptr);
    EXPECT_FALSE(limiterObj->hasProperty("headroom_enabled"));
    EXPECT_FALSE(limiterObj->hasProperty("headroom_dB"));

    AudioEngine targetEngine;
    PresetManager targetManager(targetEngine);
    targetEngine.setSafetyHeadroomEnabled(false);
    targetEngine.setSafetyHeadroomdB(-2.0f);

    ASSERT_TRUE(targetManager.importFromJSON(json));
    EXPECT_TRUE(targetEngine.isSafetyHeadroomEnabled());
    EXPECT_NEAR(targetEngine.getSafetyHeadroomdB(), -0.3f, 0.001f);
}

TEST_F(PresetManagerTest, SelfHealingFromSlotFile) {
    auto settings = tempDir_.getChildFile("settings.dppreset");
    auto slot0 = tempDir_.getChildFile("slot_0.dppreset");

    settings.replaceWithText(makeSettingsJSON());
    slot0.replaceWithText(makeChainJSON(2, {true, false}));

    auto slotParsed = juce::JSON::parse(slot0.loadFileAsString());
    auto* plugins = slotParsed.getDynamicObject()->getProperty("plugins").getArray();
    ASSERT_NE(plugins, nullptr);
    EXPECT_EQ(plugins->size(), 2);

    auto settingsParsed = juce::JSON::parse(settings.loadFileAsString());
    auto settingsPlugins = settingsParsed.getDynamicObject()->getProperty("plugins");
    EXPECT_TRUE(settingsPlugins.isVoid() || settingsPlugins.getArray() == nullptr
                || settingsPlugins.getArray()->isEmpty());
}

TEST_F(PresetManagerTest, PluginStateBase64Roundtrip) {
    juce::MemoryBlock original("Hello DirectPipe Plugin State!", 30);
    auto encoded = original.toBase64Encoding();
    EXPECT_FALSE(encoded.isEmpty());

    juce::MemoryBlock decoded;
    decoded.fromBase64Encoding(encoded);
    EXPECT_EQ(original, decoded);
}

TEST_F(PresetManagerTest, MultiplePluginChainRoundtrip) {
    auto json = makeChainJSON(3, {true, false, true});
    auto file = tempDir_.getChildFile("chain.dppreset");
    file.replaceWithText(json);

    auto parsed = juce::JSON::parse(file.loadFileAsString());
    auto* plugins = parsed.getDynamicObject()->getProperty("plugins").getArray();
    ASSERT_EQ(plugins->size(), 3);

    for (int i = 0; i < 3; ++i) {
        auto* p = (*plugins)[i].getDynamicObject();
        EXPECT_EQ(p->getProperty("name").toString(), "Plugin" + juce::String(i));
        EXPECT_EQ(p->getProperty("path").toString(),
                  "/fake/path/plugin" + juce::String(i));
    }
    EXPECT_TRUE(static_cast<bool>((*plugins)[0].getDynamicObject()->getProperty("bypassed")));
    EXPECT_FALSE(static_cast<bool>((*plugins)[1].getDynamicObject()->getProperty("bypassed")));
    EXPECT_TRUE(static_cast<bool>((*plugins)[2].getDynamicObject()->getProperty("bypassed")));
}

// ─── Auto Slot Constants ───

TEST_F(PresetManagerPortableTest, CopySlotPreservesDestinationWhenSourceIsCorrupt) {
    AudioEngine engine;
    PresetManager manager(engine);

    auto source = PresetManager::getSlotFile(0);
    auto destination = PresetManager::getSlotFile(1);
    const juce::String destinationJson =
        R"({"version":4,"name":"KeepMe","plugins":[]})";

    ASSERT_TRUE(source.replaceWithText("CORRUPTED"));
    ASSERT_TRUE(destination.replaceWithText(destinationJson));

    EXPECT_FALSE(manager.copySlot(0, 1));
    EXPECT_EQ(destination.loadFileAsString(), destinationJson);
}

TEST_F(PresetManagerPortableTest, CopySlotPreservesDestinationWhenSourceIsParseableButInvalid) {
    AudioEngine engine;
    PresetManager manager(engine);

    const auto source = PresetManager::getSlotFile(0);
    const auto destination = PresetManager::getSlotFile(1);
    const juce::String destinationJson = R"({"version":4,"type":"chain","plugins":[]})";

    ASSERT_TRUE(source.replaceWithText("{}"));
    ASSERT_TRUE(destination.replaceWithText(destinationJson));

    EXPECT_FALSE(manager.copySlot(0, 1));
    EXPECT_EQ(destination.loadFileAsString(), destinationJson);
}

TEST_F(PresetManagerPortableTest, CopySlotUsesStructurallyValidBackup) {
    AudioEngine engine;
    PresetManager manager(engine);

    const auto source = PresetManager::getSlotFile(0);
    const auto backup = source.getSiblingFile(source.getFileName() + ".bak");
    const auto destination = PresetManager::getSlotFile(1);
    const juce::String validBackup = R"({"version":4,"type":"chain","plugins":[]})";

    ASSERT_TRUE(source.replaceWithText("{}"));
    ASSERT_TRUE(backup.replaceWithText(validBackup));

    EXPECT_TRUE(manager.copySlot(0, 1));
    EXPECT_EQ(destination.loadFileAsString(), validBackup);
    EXPECT_EQ(source.loadFileAsString(), validBackup);

    // A crash during the old numeric-name era can leave only .bak or
    // .backup. Both families must migrate to the canonical letter name so
    // load/copy/full-backup callers can resolve the occupied slot.
    const auto slotsDir = configDir_.getChildFile("Slots");
    const auto legacyC = slotsDir.getChildFile("slot_67.dppreset");
    const auto legacyCBackup = legacyC.getSiblingFile(legacyC.getFileName() + ".bak");
    ASSERT_TRUE(legacyCBackup.replaceWithText(validBackup));
    const auto canonicalC = PresetManager::getSlotFile(2);
    EXPECT_EQ(canonicalC.loadFileAsString(), validBackup);
    EXPECT_FALSE(legacyCBackup.existsAsFile());

    const auto legacyD = slotsDir.getChildFile("slot_68.dppreset");
    const auto legacyDBackup = legacyD.withFileExtension(legacyD.getFileExtension() + ".backup");
    ASSERT_TRUE(legacyDBackup.replaceWithText(validBackup));
    const auto canonicalD = PresetManager::getSlotFile(3);
    EXPECT_EQ(canonicalD.loadFileAsString(), validBackup);
    EXPECT_FALSE(legacyDBackup.existsAsFile());
}

TEST_F(PresetManagerPortableTest, SlotNameCacheChangesOnlyAfterDurableWrite) {
    const auto slot = PresetManager::getSlotFile(0);
    ASSERT_TRUE(slot.replaceWithText(
        R"({"version":4,"type":"chain","name":"Original","plugins":[]})"));

    AudioEngine engine;
    PresetManager manager(engine);
    ASSERT_EQ(manager.getSlotName(0), juce::String("Original"));

    const auto blockedTemp = slot.getSiblingFile(slot.getFileName() + ".tmp");
    ASSERT_TRUE(blockedTemp.createDirectory());
    ASSERT_TRUE(blockedTemp.getChildFile("write-blocker").replaceWithText("blocked"));

    EXPECT_FALSE(manager.setSlotName(0, "Unsaved"));
    EXPECT_EQ(manager.getSlotName(0), juce::String("Original"));
    auto persisted = juce::JSON::parse(slot.loadFileAsString());
    ASSERT_TRUE(persisted.isObject());
    EXPECT_EQ(persisted.getDynamicObject()->getProperty("name").toString(),
              juce::String("Original"));
}

TEST_F(PresetManagerPortableTest, ActiveSlotImportRollsBackFileAndRuntimeWhenPluginCannotLoad) {
#if ! JUCE_WINDOWS
    GTEST_SKIP() << "Deterministic JUCE message-queue pumping is Windows-only";
#else
    juce::MessageManager::getInstance();
    AudioEngine engine;
    engine.getVSTChain().prepareToPlay(48000.0, 512);
    ASSERT_TRUE(engine.getVSTChain()
                    .addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);

    PresetManager manager(engine);
    ASSERT_TRUE(manager.saveSlot(0));
    const auto slot = PresetManager::getSlotFile(0);
    const auto originalSlot = slot.loadFileAsString();
    ASSERT_EQ(manager.getActiveSlot(), 0);
    ASSERT_EQ(engine.getVSTChain().getPluginCount(), 1);

    const auto imported = configDir_.getChildFile("missing-plugin.dpchain");
    ASSERT_TRUE(imported.replaceWithText(R"({
        "version": 4,
        "type": "chain",
        "name": "Broken",
        "plugins": [{
            "name": "Definitely Missing Plugin",
            "path": "C:/DirectPipe/tests/definitely-missing.vst3",
            "bypassed": false
        }]
    })"));

    std::atomic<bool> completed{false};
    bool importedOk = true;
    manager.importSlotFromFileAsync(0, imported, [&](bool ok) {
        importedOk = ok;
        completed.store(true, std::memory_order_release);
    });

    ASSERT_TRUE(pumpMessagesUntil(completed));
    EXPECT_FALSE(importedOk);
    EXPECT_EQ(slot.loadFileAsString(), originalSlot);
    EXPECT_EQ(manager.getActiveSlot(), 0);
    EXPECT_EQ(engine.getVSTChain().getPluginCount(), 1);
    auto* restored = engine.getVSTChain().getPluginSlot(0);
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->type, PluginSlot::Type::BuiltinFilter);
#endif
}

TEST_F(PresetManagerPortableTest, CopyToActiveKeepsFileAndRuntimeWhenSourcePluginCannotPrepare) {
#if ! JUCE_WINDOWS
    GTEST_SKIP() << "Deterministic JUCE message-queue pumping is Windows-only";
#else
    juce::MessageManager::getInstance();
    AudioEngine engine;
    engine.getVSTChain().prepareToPlay(48000.0, 512);
    ASSERT_TRUE(engine.getVSTChain()
                    .addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);

    PresetManager manager(engine);
    ASSERT_TRUE(manager.saveSlot(1));
    const auto destination = PresetManager::getSlotFile(1);
    const auto originalDestination = destination.loadFileAsString();

    const auto source = PresetManager::getSlotFile(0);
    ASSERT_TRUE(source.replaceWithText(R"({
        "version":4,
        "type":"chain",
        "name":"Unavailable",
        "plugins":[{
            "name":"Definitely Missing Plugin",
            "path":"C:/DirectPipe/tests/definitely-missing.vst3",
            "bypassed":false
        }]
    })"));

    std::atomic<bool> completed{false};
    bool copyOk = true;
    manager.copySlotToActiveAsync(0, 1, [&](bool ok) {
        copyOk = ok;
        completed.store(true, std::memory_order_release);
    });

    ASSERT_TRUE(pumpMessagesUntil(completed));
    EXPECT_FALSE(copyOk);
    EXPECT_EQ(destination.loadFileAsString(), originalDestination);
    EXPECT_EQ(manager.getActiveSlot(), 1);
    ASSERT_EQ(engine.getVSTChain().getPluginCount(), 1);
    auto* current = engine.getVSTChain().getPluginSlot(0);
    ASSERT_NE(current, nullptr);
    EXPECT_EQ(current->type, PluginSlot::Type::BuiltinFilter);
#endif
}

TEST_F(PresetManagerPortableTest, ActiveImportCommitsFileOnlyAfterPreparedChainCanSwap) {
#if ! JUCE_WINDOWS
    GTEST_SKIP() << "Deterministic JUCE message-queue pumping is Windows-only";
#else
    juce::MessageManager::getInstance();
    AudioEngine engine;
    engine.getVSTChain().prepareToPlay(48000.0, 512);
    ASSERT_TRUE(engine.getVSTChain()
                    .addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);

    PresetManager manager(engine);
    ASSERT_TRUE(manager.saveSlot(0));
    const auto destination = PresetManager::getSlotFile(0);

    const auto imported = configDir_.getChildFile("prepared-builtin.dpchain");
    ASSERT_TRUE(imported.replaceWithText(R"({
        "version":4,
        "type":"chain",
        "name":"Prepared",
        "plugins":[{
            "name":"Auto Gain",
            "type":"builtin_auto_gain",
            "bypassed":false
        }]
    })"));

    std::atomic<bool> completed{false};
    bool importedOk = false;
    manager.importSlotFromFileAsync(0, imported, [&](bool ok) {
        importedOk = ok;
        completed.store(true, std::memory_order_release);
    });

    ASSERT_TRUE(pumpMessagesUntil(completed));
    EXPECT_TRUE(importedOk);
    EXPECT_EQ(manager.getActiveSlot(), 0);
    EXPECT_EQ(manager.getSlotName(0), juce::String("Prepared"));
    ASSERT_EQ(engine.getVSTChain().getPluginCount(), 1);
    auto* current = engine.getVSTChain().getPluginSlot(0);
    ASSERT_NE(current, nullptr);
    EXPECT_EQ(current->type, PluginSlot::Type::BuiltinAutoGain);
    EXPECT_EQ(destination.loadFileAsString(), imported.loadFileAsString());
#endif
}

#if JUCE_WINDOWS
TEST_F(PresetManagerPortableTest, InactiveImportRejectsUnreadableChainBeforeReplacingAnyCopy) {
    AudioEngine engine;
    engine.getVSTChain().prepareToPlay(48000, 128);
    PresetManager manager(engine);
    manager.setActiveSlot(1);
    const auto file = PresetManager::getSlotFile(0);
    const auto backup = file.getSiblingFile(file.getFileName() + ".bak");
    const auto legacy = file.getSiblingFile(file.getFileName() + ".backup");
    const juce::String valid = R"({"version":4,"plugins":[{"type":"builtin_filter","name":"Filter"}]})";
    for (auto f : {file, backup, legacy}) ASSERT_TRUE(f.replaceWithText(valid));
    const auto bad = configDir_.getChildFile("missing-version.dppreset");
    ASSERT_TRUE(bad.replaceWithText(R"({"plugins":[]})"));
    EXPECT_FALSE(manager.importSlotFromFile(0, bad));
    manager.setActiveSlot(0);
    int failed = 0;
    manager.importSlotFromFileAsync(0, bad, [&](bool ok) { if (!ok) ++failed; });
    EXPECT_EQ(1, failed);
    for (auto f : {file, backup, legacy}) EXPECT_EQ(valid, f.loadFileAsString());
    manager.setActiveSlot(1);
    ASSERT_TRUE(bad.replaceWithText(R"({"version":4,"plugins":[]})"));
    EXPECT_TRUE(manager.importSlotFromFile(0, bad));
    EXPECT_EQ(valid, backup.loadFileAsString());
    ASSERT_TRUE(file.replaceWithText("incomplete primary"));
    ASSERT_TRUE(manager.importSlotFromFile(0, bad));
    EXPECT_EQ(valid, backup.loadFileAsString());
    EXPECT_TRUE(PresetManager::isChainJSONStructurallyValid(file.loadFileAsString()));
}

TEST_F(PresetManagerPortableTest, InterruptedRestorePersistsOnlyLocalMuteRequests) {
    AudioEngine engine;
    engine.setIpcAllowed(false);
    engine.getVSTChain().prepareToPlay(48000, 128);
    PresetManager manager(engine);
    std::atomic<bool> loading{false}, partial{false};
    SettingsAutosaver saver(manager, engine, loading, partial);
    auto file = PresetManager::getAutoSaveFile();
    engine.setInputGain(0.25f);
    manager.setActiveSlot(-1);
    ASSERT_TRUE(manager.savePreset(file));
    const auto original = file.loadFileAsString();
    {
        const AudioEngine::ScopedSettingsMute restoring(engine);
        loading = true;
        engine.setInputGain(0.75f);
        engine.setMuted(true);
        engine.setInputMuted(true);
        manager.setActiveSlot(1);
        EXPECT_TRUE(saver.flushForShutdown());
        EXPECT_EQ(original, file.loadFileAsString());
    }
    loading = false;
    manager.setActiveSlot(-1);
    engine.setMuted(false);
    engine.setInputMuted(false);
    saver.loadFromFile();
    EXPECT_TRUE(engine.isMuted());
    EXPECT_TRUE(engine.isInputMuted());
    EXPECT_FLOAT_EQ(0.25f, engine.getInputGain());
    EXPECT_EQ(-1, manager.getActiveSlot());
}

#if JUCE_WINDOWS
TEST_F(PresetManagerPortableTest, CommittedPresetPanicKeepsExistingManualOutputBlock) {
    juce::MessageManager::getInstance();
    AudioEngine engine;
    engine.setIpcAllowed(false);
    engine.getVSTChain().prepareToPlay(48000, 128);
    PresetManager manager(engine);
    engine.setOutputMuted(true);
    bool ok = false;
    std::atomic<bool> done{false};
    manager.importFromJSONTransactionalAsync(
        R"({"version":4,"muted":true,"outputMuted":false,"plugins":[]})",
        nullptr, nullptr, [&](bool success) { ok = success; done = true; });
    ASSERT_TRUE(pumpMessagesUntil(done));
    ASSERT_TRUE(ok);
    EXPECT_TRUE(engine.isMuted());
    EXPECT_TRUE(engine.isOutputManuallyMuted());
}
#endif

#if JUCE_WINDOWS
TEST_F(PresetManagerPortableTest, UserPresetStaysSilentUntilCommitAndCannotClearPanicOrAdoptSlots) {
    juce::MessageManager::getInstance();
    AudioEngine engine;
    engine.setIpcAllowed(false);
    engine.getVSTChain().prepareToPlay(48000, 128);
    PresetManager manager(engine);
    std::atomic<bool> loading{false}, partial{false};
    SettingsAutosaver saver(manager, engine, loading, partial);
    const auto a = PresetManager::getSlotFile(0);
    const auto backup = a.getSiblingFile(a.getFileName() + ".bak");
    const auto legacy = a.getSiblingFile(a.getFileName() + ".backup");
    const juce::String original = R"({"version":4,"plugins":[{"type":"builtin_auto_gain","name":"Auto Gain"}]})";
    for (auto f : {a, backup, legacy}) ASSERT_TRUE(f.replaceWithText(original));
    const auto source = configDir_.getChildFile("external.dppreset");
    manager.setActiveSlot(0);
    engine.setOutputMuted(false);
    ASSERT_TRUE(manager.savePreset(source));
    manager.setActiveSlot(1);
    ASSERT_TRUE(engine.getVSTChain().addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);
    const auto settings = PresetManager::getAutoSaveFile();
    ASSERT_TRUE(manager.savePreset(settings));
    const auto before = settings.loadFileAsString();
    engine.setMuted(true);
    engine.setOutputMuted(true);
    bool ok = false;
    std::atomic<bool> done{false};
    ASSERT_TRUE(saver.loadUserPresetAsync(source, nullptr, [&](bool success) {
        ok = success;
        done = true;
    }));
    EXPECT_TRUE(loading.load());
    EXPECT_TRUE(engine.isOutputMuted());
    EXPECT_TRUE(engine.isMuted());
    EXPECT_TRUE(saver.flushForShutdown());
    EXPECT_EQ(before, settings.loadFileAsString());
    ASSERT_TRUE(pumpMessagesUntil(done));
    EXPECT_TRUE(ok);
    EXPECT_EQ(-1, manager.getActiveSlot());
    EXPECT_TRUE(engine.isMuted());
    EXPECT_FALSE(loading.load());
    for (int i = 0; i < 30; ++i) saver.tick();
    for (auto f : {a, backup, legacy}) EXPECT_EQ(original, f.loadFileAsString());
}
#endif

TEST_F(PresetManagerPortableTest, StartupRetryCommitsOnlyACompleteDetachedMutedPreset) {
    AudioEngine engine;
    engine.setIpcAllowed(false);
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000, 128);
    PresetManager manager(engine);
    std::atomic<bool> loading{false}, partial{false};
    SettingsAutosaver saver(manager, engine, loading, partial);
    const auto settings = PresetManager::getAutoSaveFile();
    const auto slot = PresetManager::getSlotFile(0);
    const auto source = configDir_.getChildFile("known-good.dppreset");
    ASSERT_TRUE(settings.replaceWithText("{broken"));
    ASSERT_TRUE(slot.replaceWithText(R"({"version":4,"plugins":[{"type":"builtin_filter","name":"Filter"}]})"));
    const auto original = slot.loadFileAsString();
    saver.loadFromFile();
    ASSERT_TRUE(partial.load());
    int starts = 0, finishes = 0;
    bool success = false;
    std::atomic<bool> done{false};
    const auto load = [&] {
        done = false;
        return saver.loadUserPresetAsync(source, [&] { ++starts; }, [&](bool ok) {
            ++finishes;
            success = ok;
            done = true;
        });
    };
    ASSERT_TRUE(source.replaceWithText(R"({"version":4,"activeSlot":0})"));
    EXPECT_FALSE(load());
    ASSERT_TRUE(source.replaceWithText(R"({"version":4,"plugins":[]})"));
    EXPECT_FALSE(load());
    EXPECT_FALSE(loading.load());
    EXPECT_EQ(0, starts);
    ASSERT_TRUE(source.replaceWithText(R"({"version":4,"activeSlot":0,"outputMuted":false,
        "deviceType":"","inputDevice":"","outputDevice":"","sampleRate":48000,"bufferSize":128,"plugins":[
        {"type":"vst","name":"Unavailable","path":"C:/DirectPipe-Test-Missing/retry.vst3"}]})"));
    ASSERT_TRUE(load());
    ASSERT_TRUE(pumpMessagesUntil(done));
    EXPECT_FALSE(success);
    EXPECT_TRUE(partial.load());
    EXPECT_TRUE(engine.isOutputMuted());
    EXPECT_TRUE(saver.flushForShutdown());
    EXPECT_EQ(juce::String("{broken"), settings.loadFileAsString());
    EXPECT_EQ(original, slot.loadFileAsString());

    ASSERT_TRUE(source.replaceWithText(R"({"version":4,"activeSlot":0,"outputMuted":false,"inputMuted":false,
        "deviceType":"","inputDevice":"","outputDevice":"","sampleRate":48000,"bufferSize":128,
        "ipcEnabled":true,"outputs":{"monitorEnabled":true},
        "plugins":[{"type":"builtin_auto_gain","name":"Auto Gain"}]})"));
    const auto candidate = source.loadFileAsString();
    ASSERT_TRUE(load());
    EXPECT_TRUE(loading.load());
    EXPECT_TRUE(engine.isOutputMuted());
    EXPECT_TRUE(saver.flushForShutdown());
    EXPECT_FALSE(SettingsAutosaver::getShutdownRecoveryFile().exists());
    EXPECT_EQ(juce::String("{broken"), settings.loadFileAsString());
    EXPECT_FALSE(load());
    ASSERT_TRUE(pumpMessagesUntil(done));
    ASSERT_TRUE(success);
    EXPECT_EQ(2, starts);
    EXPECT_EQ(2, finishes);
    EXPECT_FALSE(manager.isStartupProtected());
    EXPECT_TRUE(engine.isInputMuted());
    EXPECT_EQ(juce::String("{broken"), saver.getRecoveryCopy().getChildFile("settings.dppreset").loadFileAsString());
    EXPECT_FALSE(partial.load());
    EXPECT_FALSE(loading.load());
    EXPECT_TRUE(engine.isOutputManuallyMuted());
    EXPECT_FALSE(engine.isMonitorEnabled());
    EXPECT_FALSE(engine.isIpcEnabled());
    EXPECT_EQ(-1, manager.getActiveSlot());
    EXPECT_EQ(1, chain.getPluginCount());
    ASSERT_TRUE(saver.flushForShutdown());
    EXPECT_EQ(candidate, source.loadFileAsString());
    EXPECT_EQ(original, slot.loadFileAsString());
    EXPECT_TRUE(settings.loadFileAsString().contains("builtin_auto_gain"));
    EXPECT_EQ(-1, static_cast<int>(juce::JSON::parse(settings.loadFileAsString())["activeSlot"]));
}
#endif

TEST_F(PresetManagerPortableTest, TransactionalPresetLoadFailureKeepsSettingsAndChain) {
#if ! JUCE_WINDOWS
    GTEST_SKIP() << "Deterministic JUCE message-queue pumping is Windows-only";
#else
    juce::MessageManager::getInstance();
    AudioEngine engine;
    engine.getVSTChain().prepareToPlay(48000.0, 512);
    ASSERT_TRUE(engine.getVSTChain()
                    .addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);
    engine.setInputGain(0.25f);
    PresetManager manager(engine);

    const juce::String target = R"({
        "version":4,
        "inputGain":0.75,
        "plugins":[{
            "name":"Definitely Missing Plugin",
            "path":"C:\\DirectPipe-Test-Missing\\missing.vst3",
            "bypassed":false
        }]
    })";

    std::atomic<bool> completed{false};
    bool loaded = true;
    manager.importFromJSONTransactionalAsync(
        target, nullptr, nullptr,
        [&](bool ok) {
            loaded = ok;
            completed.store(true, std::memory_order_release);
        });

    ASSERT_TRUE(pumpMessagesUntil(completed));
    EXPECT_FALSE(loaded);
    EXPECT_FLOAT_EQ(engine.getInputGain(), 0.25f);
    ASSERT_EQ(engine.getVSTChain().getPluginCount(), 1);
    auto* current = engine.getVSTChain().getPluginSlot(0);
    ASSERT_NE(current, nullptr);
    EXPECT_EQ(current->type, PluginSlot::Type::BuiltinFilter);
#endif
}

TEST_F(PresetManagerPortableTest, DelayedRecoveryWorkerMayOutlivePresetManager) {
    juce::MessageManager::getInstance();
    juce::WaitableEvent entered, release;
    std::atomic<bool> called{false};
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000.0, 512);
    auto manager = std::make_unique<PresetManager>(engine);
    chain.replaceChainAsync({}, [](bool) {}, [&] {
        entered.signal();
        release.wait(5000);
    });
    ASSERT_TRUE(entered.wait(3000));
    chain.cancelPendingAsyncLoad();
    PresetManager::RecoveryPlan plan;
    plan.problems.add("Missing");
    auto& available = plan.available.emplace_back();
    available.builtinType = PluginSlot::Type::BuiltinFilter;
    available.name = "Filter";
    manager->loadTemporaryChain(std::move(plan), [&](bool) { called.store(true); });
    EXPECT_TRUE(chain.isLoading());
    manager.reset();
    release.signal();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (chain.isLoadWorkerActiveForTest() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    EXPECT_FALSE(chain.isLoadWorkerActiveForTest());
    chain.cancelPendingAsyncLoad();
    EXPECT_FALSE(called.load());
}

TEST_F(PresetManagerPortableTest, TemporaryRecoveryPreservesSlotsAndStartupChain) {
#if ! JUCE_WINDOWS
    GTEST_SKIP() << "Deterministic JUCE message-queue pumping is Windows-only";
#else
    juce::MessageManager::getInstance();
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000.0, 512);
    ASSERT_TRUE(chain.addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);
    engine.setInputGain(0.25f);
    PresetManager manager(engine);
    manager.setActiveSlot(0);
    std::atomic<bool> loading{false}, partial{false};
    SettingsAutosaver autosaver(manager, engine, loading, partial);
    ASSERT_TRUE(autosaver.saveNow());
    const auto slot = PresetManager::getSlotFile(0);
    const auto settings = PresetManager::getAutoSaveFile();
    const auto beforeSlot = slot.loadFileAsString();
    const auto beforeSettings = settings.loadFileAsString();
    ASSERT_TRUE(beforeSlot.isNotEmpty() && beforeSettings.isNotEmpty());

    PresetManager::RecoveryPlan offered;
    manager.onRecoveryAvailable = [&](PresetManager::RecoveryPlan plan) { offered = std::move(plan); };
    const juce::String target = R"({
        "version":4, "activeSlot":1, "inputGain":0.75, "outputMuted":true,
        "plugins":[
            {"type":"vst","name":"Missing A","path":"C:/DirectPipe-Test-Missing/a.vst3"},
            {"type":"builtin_auto_gain","name":"Auto Gain","bypassed":true},
            {"type":"vst","name":"Missing B","path":"C:/DirectPipe-Test-Missing/b.vst3"},
            {"type":"builtin_filter","name":"Filter"}
        ]})";
    bool committed = false;
    bool failed = false;
    manager.importFromJSONTransactionalAsync(target, [&] { committed = true; return true; },
        nullptr, [&](bool ok) { failed = !ok; });
    ASSERT_TRUE(failed);
    EXPECT_FALSE(committed);
    ASSERT_EQ(2, offered.problems.size());
    EXPECT_TRUE(offered.problems[0].contains("Missing A"));
    EXPECT_TRUE(offered.problems[1].contains("Missing B"));
    ASSERT_EQ(2u, offered.available.size());
    EXPECT_TRUE(offered.available.front().bypassed);
    EXPECT_EQ(0, manager.getActiveSlot());
    EXPECT_FALSE(manager.isTemporaryChain());
    EXPECT_EQ(1, chain.getPluginCount());

    std::atomic<bool> done{false};
    manager.loadTemporaryChain(std::move(offered), [&](bool ok) { partial = ok; done = true; });
    ASSERT_TRUE(pumpMessagesUntil(done));
    ASSERT_TRUE(partial.load());
    EXPECT_TRUE(manager.isTemporaryChain());
    EXPECT_EQ(-1, manager.getActiveSlot());
    EXPECT_FLOAT_EQ(0.25f, engine.getInputGain());
    EXPECT_FALSE(engine.isOutputManuallyMuted());
    ASSERT_EQ(2, chain.getPluginCount());
    EXPECT_EQ(PluginSlot::Type::BuiltinAutoGain, chain.getPluginSlot(0)->type);
    EXPECT_EQ(PluginSlot::Type::BuiltinFilter, chain.getPluginSlot(1)->type);
    EXPECT_TRUE(autosaver.saveNow());
    EXPECT_TRUE(autosaver.flushForShutdown());
    EXPECT_EQ(beforeSlot, slot.loadFileAsString());
    EXPECT_EQ(beforeSettings, settings.loadFileAsString());
    EXPECT_TRUE(manager.loadSlot(0));
    EXPECT_FALSE(manager.isTemporaryChain());
    EXPECT_EQ(1, chain.getPluginCount());
#endif
}

TEST_F(PresetManagerPortableTest, TransactionalPresetLoadCommitsCompleteBuiltinChain) {
#if ! JUCE_WINDOWS
    GTEST_SKIP() << "Deterministic JUCE message-queue pumping is Windows-only";
#else
    juce::MessageManager::getInstance();
    AudioEngine engine;
    engine.getVSTChain().prepareToPlay(48000.0, 512);
    ASSERT_TRUE(engine.getVSTChain()
                    .addBuiltinProcessor(PluginSlot::Type::BuiltinFilter).success);
    engine.setInputGain(0.25f);
    PresetManager manager(engine);

    const juce::String target = R"({
        "version":4,
        "inputGain":0.75,
        "plugins":[{
            "name":"Auto Gain",
            "type":"builtin_auto_gain",
            "bypassed":false
        }]
    })";

    std::atomic<bool> completed{false};
    bool loaded = false;
    manager.importFromJSONTransactionalAsync(
        target, nullptr, nullptr,
        [&](bool ok) {
            loaded = ok;
            completed.store(true, std::memory_order_release);
        });

    ASSERT_TRUE(pumpMessagesUntil(completed));
    EXPECT_TRUE(loaded);
    EXPECT_FLOAT_EQ(engine.getInputGain(), 0.75f);
    ASSERT_EQ(engine.getVSTChain().getPluginCount(), 1);
    auto* current = engine.getVSTChain().getPluginSlot(0);
    ASSERT_NE(current, nullptr);
    EXPECT_EQ(current->type, PluginSlot::Type::BuiltinAutoGain);
#endif
}

namespace {
using Builtin = PluginSlot::Type;
constexpr auto liveTrack = Builtin::BuiltinLiveTrackRNNoise;
constexpr auto dpwimType = Builtin::BuiltinDpwim;

juce::AudioProcessorParameter* namedParameter(juce::AudioProcessor& proc, const juce::String& label)
{
    for (auto* parameter : proc.getParameters())
        if (parameter->getName(100) == label)
            return parameter;
    return nullptr;
}
}

TEST_F(PresetManagerPortableTest, AutoPrefersLiveTrackAndKeepsSeparateStableIds) {
    juce::MessageManager::getInstance();
    EXPECT_STREQ(PluginSlot::typeId(liveTrack), "builtin_livetrack_rnnoise");
    EXPECT_STREQ(PluginSlot::typeId(dpwimType), "builtin_dpwim");
    EXPECT_EQ(PluginSlot::typeFromId("vst"), Builtin::VST);
    EXPECT_EQ(PluginSlot::typeFromId("builtin_noise_removal"), Builtin::BuiltinNoiseRemoval);
    EXPECT_EQ(PluginSlot::typeFromId("builtin_livetrack_rnnoise"), liveTrack);
    EXPECT_EQ(PluginSlot::typeFromId("builtin_dpwim"), dpwimType);
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000, 128);
    juce::ScopedValueSetter<juce::File> isolate(bundled::cacheOverrideForTest(),
        configDir_.getChildFile("Auto-" + juce::Uuid().toString()));
    ASSERT_TRUE(chain.addBuiltinProcessor(Builtin::BuiltinNoiseRemoval).success);
    ASSERT_TRUE(chain.addAutoProcessors().success);
    ASSERT_EQ(chain.getPluginCount(), 3);
    EXPECT_EQ(chain.getPluginSlot(2)->type, Builtin::BuiltinNoiseRemoval);
    ASSERT_TRUE(chain.replaceWithAutoProcessors().success);
    ASSERT_TRUE(chain.addAutoProcessors().success);
    ASSERT_EQ(chain.getPluginCount(), 3);
    EXPECT_EQ(chain.getPluginSlot(0)->type, Builtin::BuiltinFilter);
    EXPECT_EQ(chain.getPluginSlot(1)->type, Builtin::AutoLiveTrackRNNoise);
    EXPECT_EQ(chain.getPluginSlot(2)->type, Builtin::BuiltinAutoGain);
    EXPECT_EQ(PluginSlot::typeFromId("auto_livetrack_rnnoise"), Builtin::AutoLiveTrackRNNoise);
}

TEST_F(PresetManagerPortableTest, AutoWorksWithoutBundleCacheAndKeepsOriginalEditor) {
    juce::MessageManager::getInstance();
    const auto blocked = configDir_.getChildFile("blocked");
    ASSERT_TRUE(blocked.replaceWithText("original"));
    juce::ScopedValueSetter<juce::File> isolate(bundled::cacheOverrideForTest(), blocked);
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000, 128);
    ASSERT_TRUE(chain.replaceWithAutoProcessors().success);
    ASSERT_TRUE(chain.addAutoProcessors().success);
    ASSERT_EQ(chain.getPluginCount(), 3);
    auto* native = chain.getPluginSlot(1)->getProcessor();
    ASSERT_NE(native, nullptr);
    EXPECT_EQ(dynamic_cast<juce::AudioPluginInstance*>(native), nullptr);
    EXPECT_EQ(native->getLatencySamples(), 1440);
    auto* model = namedParameter(*native, "Model");
    ASSERT_NE(model, nullptr);
    EXPECT_EQ(model->getCurrentValueAsText(), "LiveTrack RNNoise");
    ASSERT_TRUE(native->hasEditor());
   #if JUCE_WINDOWS
    std::unique_ptr<juce::AudioProcessorEditor> editor(native->createEditorIfNeeded());
    ASSERT_NE(editor, nullptr);
    EXPECT_EQ(editor->getWidth(), 604);
    EXPECT_EQ(editor->getHeight(), 450);
   #endif
    EXPECT_FALSE(chain.addBuiltinProcessor(liveTrack).success);
    EXPECT_EQ(chain.getPluginCount(), 3);
    EXPECT_EQ(blocked.loadFileAsString(), "original");
}

TEST_F(PresetManagerPortableTest, NativeAutoAndManualVst3RestoreIndependentStates) {
    juce::MessageManager::getInstance();
    if (!bundled::available(liveTrack)) GTEST_SKIP() << "No manual VST3 for this platform";
    juce::ScopedValueSetter<juce::File> isolate(bundled::cacheOverrideForTest(),
        configDir_.getChildFile("Independent-" + juce::Uuid().toString()));
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    PresetManager manager(engine);
    chain.prepareToPlay(48000, 128);
    ASSERT_TRUE(chain.addBuiltinProcessor(liveTrack).success);
    ASSERT_TRUE(chain.addAutoProcessors().success);
    ASSERT_EQ(chain.getPluginCount(), 3);
    EXPECT_EQ(chain.getPluginSlot(2)->type, liveTrack);
    ASSERT_TRUE(chain.replaceWithAutoProcessors().success);
    ASSERT_TRUE(chain.addBuiltinProcessor(liveTrack).success);
    ASSERT_EQ(chain.getPluginCount(), 4);
    auto* native = chain.getPluginSlot(1)->getProcessor();
    auto* manual = chain.getPluginSlot(3)->getProcessor();
    ASSERT_NE(dynamic_cast<juce::AudioPluginInstance*>(manual), nullptr);
    ASSERT_EQ(native->getLatencySamples(), manual->getLatencySamples());
    auto* n = namedParameter(*native, "Mix");
    auto* m = namedParameter(*manual, "Mix");
    ASSERT_NE(n, nullptr);
    ASSERT_NE(m, nullptr);
    juce::AudioBuffer<float> a(2, 128), b(2, 128);
    juce::MidiBuffer midi;
    float peak = 0, delta = 0;
    for (int block = 0; block < 100; ++block) {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 128; ++i)
                a.setSample(c, i, 0.2f * std::sin((block * 128 + i) * (0.05f + c * 0.01f)));
        b.makeCopyOf(a);
        native->processBlock(a, midi);
        manual->processBlock(b, midi);
        peak = juce::jmax(peak, a.getMagnitude(0, 128));
        for (int c = 0; c < 2; ++c)
            a.addFrom(c, 0, b, c, 0, 128, -1.0f);
        delta = juce::jmax(delta, a.getMagnitude(0, 128));
    }
    EXPECT_GT(peak, 0.00001f);
    EXPECT_LT(delta, 0.0005f);
    n->setValueNotifyingHost(0.32f);
    m->setValueNotifyingHost(0.78f);
    chain.setPluginBypassed(1, true);
    const auto json = manager.exportToJSON();
    const auto plugins = juce::JSON::parse(json)["plugins"];
    EXPECT_EQ(plugins[1]["type"].toString(), "auto_livetrack_rnnoise");
    EXPECT_EQ(plugins[3]["type"].toString(), "builtin_livetrack_rnnoise");
    ASSERT_TRUE(chain.replaceWithAutoProcessors().success);
    ASSERT_TRUE(manager.importFromJSON(json));
    ASSERT_EQ(chain.getPluginCount(), 4);
    ASSERT_EQ(chain.getPluginSlot(1)->type, Builtin::AutoLiveTrackRNNoise);
    ASSERT_EQ(chain.getPluginSlot(3)->type, liveTrack);
    EXPECT_TRUE(chain.getPluginSlot(1)->bypassed);
    EXPECT_FALSE(chain.getPluginSlot(3)->bypassed);
    for (int idx : {1, 3}) {
        auto* mix = namedParameter(*chain.getPluginSlot(idx)->getProcessor(), "Mix");
        ASSERT_NE(mix, nullptr);
        EXPECT_NEAR(mix->getValue(), idx == 1 ? 0.32f : 0.78f, 0.002f);
    }
}

#if JUCE_WINDOWS && JUCE_INTEL && JUCE_64BIT
TEST_F(PresetManagerPortableTest, BundledDpwimLoadsBeyondWindowsPathLimit) {
    juce::MessageManager::getInstance();
    // Keep the cache under the test profile and force the final DLL past 260.
    auto cache = configDir_.getChildFile("Long path " + juce::Uuid().toString());
    while (cache.getFullPathName().length() < 163)
        cache = cache.getChildFile("cache 0123456789");
    juce::ScopedValueSetter<juce::File> isolate(bundled::cacheOverrideForTest(), cache);
    juce::File bundle;
    const auto ready = bundled::prepareForTest(dpwimType, cache, bundle);
    ASSERT_TRUE(ready.wasOk()) << ready.getErrorMessage();
    const auto dll = bundle.getChildFile("Contents/x86_64-win").getChildFile(bundle.getFileName());
    EXPECT_GT(dll.getFullPathName().length(), 264);
    ASSERT_TRUE(dll.existsAsFile());
    const auto stamp = dll.getLastModificationTime();
    {
        AudioEngine engine;
        auto& chain = engine.getVSTChain();
        chain.prepareToPlay(48000, 128);
        const auto added = chain.addBuiltinProcessor(dpwimType);
        ASSERT_TRUE(added.success) << added.message;
        EXPECT_EQ(chain.getPluginSlot(0)->type, dpwimType);
        EXPECT_EQ(dll.getLastModificationTime(), stamp);
    }
    // Use the same extended root to clean up the long files.
    bundle.getParentDirectory().deleteRecursively();
}
#endif

TEST_F(PresetManagerPortableTest, OriginalBundlesArePrivateCompleteAndVerifiedBeforeUse) {
    const auto cache = configDir_.getChildFile("Originals");
    for (auto type : {liveTrack, dpwimType}) {
        juce::File bundle;
        auto ready = bundled::prepareForTest(type, cache, bundle);
        if (!bundled::available(type)) {
            EXPECT_TRUE(ready.failed());
            EXPECT_EQ(bundle, juce::File());
            continue;
        }
        ASSERT_TRUE(ready.wasOk()) << ready.getErrorMessage();
        // The same cache may have an extended Windows path prefix. Compare
        // the actual directory identity rather than the spelling of the path.
        std::error_code error;
        EXPECT_TRUE(std::filesystem::equivalent(
            std::filesystem::u8path(bundle.getParentDirectory().getParentDirectory().getFullPathName().toRawUTF8()),
            std::filesystem::u8path(cache.getFullPathName().toRawUTF8()), error)) << error.message();
       #if JUCE_WINDOWS || JUCE_MAC
        if (type == liveTrack) {
           #if JUCE_WINDOWS
            const auto license = bundle.getChildFile("Contents/Resources/LICENSES.txt");
           #else
            const auto license = bundle.getSiblingFile("LICENSES.txt");
           #endif
            EXPECT_EQ(juce::SHA256(license).toHexString(), "7fafeb39fc00448798e8a33821b8e332ba967a5eb2c8efc1817807a33a0df8f7");
        } else
       #endif
        {
            EXPECT_TRUE(bundle.getSiblingFile("LICENSE").existsAsFile());
            EXPECT_TRUE(bundle.getSiblingFile("THIRD_PARTY_NOTICES.md").existsAsFile());
        }
        EXPECT_TRUE(bundle.getSiblingFile("SOURCE.txt").loadFileAsString().contains("https://github.com/LiveTrack-X/"));
        const auto metadata = bundle.getChildFile("Contents/Resources/moduleinfo.json");
        ASSERT_TRUE(metadata.existsAsFile());
        EXPECT_TRUE(metadata.loadFileAsString().contains(type == liveTrack ? "1.0.0" : "0.3.5"));
        EXPECT_TRUE(metadata.loadFileAsString().contains(type == liveTrack
            ? "ABCDEF019182FAEB4C7654724C74526E" : "ABCDEF019182FAEB445069704450574D"));
       #if JUCE_WINDOWS
        const auto binary = bundle.getChildFile("Contents/x86_64-win").getChildFile(bundle.getFileName());
        EXPECT_EQ(juce::SHA256(binary).toHexString(), type == liveTrack
            ? "0fbab23f66be48126a17b7c2f74d793e1dc9153d573057307ca5636939f77087"
            : "77fd5e9c1ae904db0e2b18b722a5e623b54751d79cc21fd30b104ced98223a60");
       #elif JUCE_MAC
        const auto binary = bundle.getChildFile("Contents/MacOS/LiveTrack RNNoise");
        EXPECT_EQ(juce::SHA256(binary).toHexString(), "98bf91fbc56912f8be6aec2775cc64131474d10532152d3c45217d71568dd68e");
        EXPECT_TRUE(bundle.getChildFile("Contents/_CodeSignature/CodeResources").existsAsFile());
       #else
        const auto binary = bundle.getChildFile("Contents/x86_64-linux/LiveTrack RNNoise.so");
        const auto provenance = bundle.getSiblingFile("SOURCE.txt").loadFileAsString();
        EXPECT_TRUE(provenance.contains("68c51bc25ae721b31b9d1f5d7ba940a34c6af29d"));
        EXPECT_TRUE(provenance.contains("VST3 SHA-256: " + juce::SHA256(binary).toHexString()));
       #endif
        const auto before = binary.getLastModificationTime();
        juce::File again;
        ASSERT_TRUE(bundled::prepareForTest(type, cache, again).wasOk());
        EXPECT_EQ(again, bundle);
        EXPECT_EQ(binary.getLastModificationTime(), before);
        const auto extra = binary.getSiblingFile("unrelated.txt");
        ASSERT_TRUE(extra.replaceWithText("keep"));
        EXPECT_TRUE(bundled::prepareForTest(type, cache, again).failed());
        EXPECT_EQ(extra.loadFileAsString(), "keep");
        ASSERT_TRUE(extra.deleteFile());
        juce::MemoryBlock bytes;
        ASSERT_TRUE(metadata.loadFileAsData(bytes));
        ASSERT_GT(bytes.getSize(), 0u);
        bytes[0] ^= 1;
        ASSERT_TRUE(metadata.replaceWithData(bytes.getData(), bytes.getSize()));
        EXPECT_TRUE(bundled::prepareForTest(type, cache, again).failed());
        EXPECT_EQ(juce::SHA256(metadata), juce::SHA256(bytes));
    }
}

TEST_F(PresetManagerPortableTest, BundledFailureKeepsExistingChainAndSavedState) {
    juce::MessageManager::getInstance();
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000, 128);
    ASSERT_TRUE(chain.addBuiltinProcessor(Builtin::BuiltinFilter).success);
    const auto previous = chain.getPluginSlot(0)->instanceId;
    const auto cache = configDir_.getChildFile("BundledPlugins");
    ASSERT_TRUE(cache.replaceWithText("reserved"));
    for (auto type : {liveTrack, dpwimType}) {
        EXPECT_FALSE(chain.addBuiltinProcessor(type).success);
        VSTChain::PluginLoadRequest request;
        request.name = bundled::name(type);
        request.builtinType = type;
        request.desc.fileOrIdentifier = "untrusted-preset-path.vst3";
        VSTChain::RecoveryPlan plan;
        EXPECT_FALSE(chain.replaceChainSync({request}, &plan));
        EXPECT_FALSE(plan.problems.isEmpty());
        ASSERT_EQ(chain.getPluginCount(), 1);
        EXPECT_EQ(chain.getPluginSlot(0)->instanceId, previous);
        EXPECT_EQ(cache.loadFileAsString(), "reserved");
    }
}

TEST_F(PresetManagerPortableTest, OriginalVst3ProcessorsRetainTheirParametersBypassAndEditor) {
    juce::MessageManager::getInstance();
    // Windows may keep a VST3 module mapped until the test process exits.
    // Keep that module out of the default cache used by failure/recovery tests.
    juce::ScopedValueSetter<juce::File> isolate(bundled::cacheOverrideForTest(),
        configDir_.getChildFile("Loaded-" + juce::Uuid().toString()));
   #if JUCE_WINDOWS && JUCE_INTEL && JUCE_64BIT
    ASSERT_TRUE(bundled::available(dpwimType));
   #else
    EXPECT_FALSE(bundled::available(dpwimType));
   #endif
   #if JUCE_MAC && JUCE_ARM
    if (__builtin_available(macOS 13.0, *)) {
        ASSERT_TRUE(bundled::available(liveTrack));
    } else {
        EXPECT_FALSE(bundled::available(liveTrack));
    }
   #elif (JUCE_WINDOWS || JUCE_LINUX) && JUCE_INTEL && JUCE_64BIT
    ASSERT_TRUE(bundled::available(liveTrack));
   #endif
    for (auto type : {liveTrack, dpwimType}) {
        if (!bundled::available(type)) continue;
        SCOPED_TRACE(bundled::name(type));
        AudioEngine engine;
        auto& chain = engine.getVSTChain();
        chain.prepareToPlay(48000, 128);
        PresetManager manager(engine);
        const auto added = chain.addBuiltinProcessor(type);
        ASSERT_TRUE(added.success) << added.message;
        ASSERT_EQ(chain.getPluginCount(), 1);
        auto* vst = dynamic_cast<juce::AudioPluginInstance*>(chain.getPluginSlot(0)->getProcessor());
        ASSERT_NE(vst, nullptr);
        EXPECT_TRUE(vst->hasEditor());
       #if JUCE_WINDOWS
        {
            std::unique_ptr<juce::AudioProcessorEditor> editor(vst->createEditorIfNeeded());
            ASSERT_NE(editor, nullptr);
            EXPECT_GT(editor->getWidth(), 100);
            EXPECT_GT(editor->getHeight(), 100);
        }
       #endif
        EXPECT_EQ(vst->getPluginDescription().pluginFormatName, "VST3");
        EXPECT_EQ(vst->getPluginDescription().version, type == liveTrack ? "1.0.0" : "0.3.5");
        EXPECT_TRUE(chain.getPluginSlot(0)->path.isEmpty());
        if (type == liveTrack) {
            auto* model = namedParameter(*vst, "Model");
            ASSERT_NE(model, nullptr);
            EXPECT_EQ(model->getCurrentValueAsText(), "LiveTrack RNNoise");
            EXPECT_EQ(vst->getLatencySamples(), 1440);
        }
        const auto label = type == liveTrack ? "Mix" : "Dry Gain";
        auto* knob = namedParameter(*vst, label);
        ASSERT_NE(knob, nullptr);
        knob->setValueNotifyingHost(0.5f);
        juce::AudioBuffer<float> block(2, 128);
        block.clear();
        chain.processBlock(block, 128);
        EXPECT_NEAR(knob->getValue(), 0.5f, 0.002f);
        // Keep all loopback sources unassigned. Verify the original dry
        // gain and the denoiser's real processing delay with synthetic input.
        auto render = [&] {
            for (int b = 0; b < 90; ++b) {
                for (int c = 0; c < 2; ++c)
                    for (int n = 0; n < 128; ++n)
                        block.setSample(c, n, (c ? -0.15f : 0.25f)
                            * std::sin(juce::MathConstants<float>::twoPi * n / 32.0f));
                chain.processBlock(block, 128);
            }
            return block.getMagnitude(0, 0, 128);
        };
        const auto peak = render();
        EXPECT_TRUE(std::isfinite(peak));
        if (type == dpwimType) {
            // The midpoint of the original -60..12 dB knob is -24 dB.
            EXPECT_NEAR(peak, 0.25f * juce::Decibels::decibelsToGain(-24.0f), 0.001f);
        } else {
            EXPECT_GT(vst->getLatencySamples(), 0);
            EXPECT_GT(peak, 0.001f);
        }
        chain.setPluginBypassed(0, true);
        EXPECT_NEAR(render(), 0.25f, 0.0001f);
        const auto json = manager.exportToJSON();
        const auto node = juce::JSON::parse(json)["plugins"][0];
        EXPECT_EQ(node["type"].toString(), PluginSlot::typeId(type));
        EXPECT_FALSE(node.hasProperty("path"));
        EXPECT_FALSE(node.hasProperty("descXml"));
        EXPECT_TRUE(node["state"].toString().isNotEmpty());
        auto check = [&] {
            ASSERT_EQ(chain.getPluginCount(), 1);
            const auto* slot = chain.getPluginSlot(0);
            ASSERT_EQ(slot->type, type);
            EXPECT_TRUE(slot->bypassed);
            ASSERT_NE(slot->getProcessor(), nullptr);
            auto* restored = namedParameter(*slot->getProcessor(), label);
            ASSERT_NE(restored, nullptr);
            EXPECT_NEAR(restored->getValue(), 0.5f, 0.002f);
        };
        ASSERT_TRUE(chain.removePlugin(0));
        ASSERT_TRUE(manager.importFromJSON(json));
        check();
       #if JUCE_WINDOWS
        ASSERT_TRUE(chain.removePlugin(0));
        std::atomic<bool> completed{false};
        bool success = false;
        manager.importFromJSONTransactionalAsync(json, nullptr, nullptr, [&](bool ok) {
            success = ok;
            completed.store(true, std::memory_order_release);
        });
        ASSERT_TRUE(pumpMessagesUntil(completed, std::chrono::seconds(15)));
        ASSERT_TRUE(success);
        check();
       #endif
        chain.setPluginBypassed(0, false);
        chain.prepareToPlay(44100.0, 128);
        const auto resumed = render();
        EXPECT_TRUE(std::isfinite(resumed));
        EXPECT_GT(resumed, 0.001f);
        if (type == dpwimType) EXPECT_NEAR(resumed, peak, 0.001f);
    }
}

#if JUCE_WINDOWS
TEST_F(PresetManagerPortableTest, BundleFailureDuringAsyncPreparationOffersOnlyReadyEffects)
{
    juce::MessageManager::getInstance();
    AudioEngine engine;
    auto& chain = engine.getVSTChain();
    chain.prepareToPlay(48000, 128);
    ASSERT_TRUE(chain.addBuiltinProcessor(Builtin::BuiltinAutoGain).success);
    const auto previous = chain.getPluginSlot(0)->instanceId;
    // Simulate a cache path occupied by an unrelated file.
    const auto file = configDir_.getChildFile("BundledPlugins");
    ASSERT_TRUE(file.replaceWithText("unrelated"));
    VSTChain::PluginLoadRequest effect, plugin;
    effect.builtinType = Builtin::BuiltinFilter;
    effect.name = "Filter";
    plugin.builtinType = dpwimType;
    plugin.name = "DPWIM";
    auto plan = std::make_shared<VSTChain::RecoveryPlan>();
    auto done = std::make_shared<std::atomic<bool>>(false);
    chain.onPartialPreparation = [plan](auto result) { *plan = std::move(result); };
    chain.replaceChainAsync({effect, plugin}, [done](bool ok) {
        EXPECT_FALSE(ok);
        done->store(true, std::memory_order_release);
    });
    ASSERT_TRUE(pumpMessagesUntil(*done));
    ASSERT_EQ(plan->available.size(), 1u);
    EXPECT_EQ(plan->available[0].builtinType, effect.builtinType);
    EXPECT_TRUE(plan->problems.joinIntoString(" ").contains("DPWIM"));
    ASSERT_EQ(chain.getPluginCount(), 1);
    EXPECT_EQ(chain.getPluginSlot(0)->instanceId, previous);
    EXPECT_EQ(file.loadFileAsString(), "unrelated");
}
#endif

TEST_F(PresetManagerPortableTest, DspNoiseRemoverRoundTripsThroughAsyncPresetFactory) {
#if ! JUCE_WINDOWS
    GTEST_SKIP() << "Deterministic JUCE message-queue pumping is Windows-only";
#else
    juce::MessageManager::getInstance();
    AudioEngine source;
    source.getVSTChain().prepareToPlay(48000.0, 128);
    ASSERT_TRUE(source.getVSTChain().addBuiltinProcessor(PluginSlot::Type::BuiltinNoiseRemovalDSP).success);
    auto* dsp = dynamic_cast<BuiltinNoiseRemovalDSP*>(source.getVSTChain().getPluginSlot(0)->getProcessor());
    ASSERT_NE(dsp, nullptr);
    dsp->setMode(BuiltinNoiseRemovalDSP::Mode::Learn);
    dsp->startLearning();
    juce::AudioBuffer<float> noise(2, 96000);
    for (int i = 0; i < noise.getNumSamples(); ++i) {
        noise.setSample(0, i, 0.02f);
        noise.setSample(1, i, 0.01f);
    }
    juce::MidiBuffer midi;
    dsp->processBlock(noise, midi);
    dsp->finishLearning();
    dsp->processBlock(noise, midi);
    ASSERT_TRUE(dsp->hasLearnedProfile());
    juce::MemoryBlock learnedState;
    dsp->getStateInformation(learnedState);
    const auto learnedProfile = juce::JSON::parse(juce::String::fromUTF8(
        static_cast<const char*>(learnedState.getData()), static_cast<int>(learnedState.getSize())))["profile"];
    dsp->setMode(BuiltinNoiseRemovalDSP::Mode::Realtime);
    dsp->setReductionDb(7.0f);
    dsp->setSensitivityDb(2.5f);
    dsp->setVoiceProtection(45);
    dsp->setTransientProtection(30);
    dsp->setAdaptiveSpeed(65);
    dsp->setFrequencyRange(250, 8400);
    dsp->setNoiseOnly(true);
    PresetManager saved(source);
    const auto json = saved.exportToJSON();
    const auto parsed = juce::JSON::parse(json);
    ASSERT_EQ(parsed["plugins"].size(), 1);
    EXPECT_EQ(parsed["plugins"][0]["type"].toString(), "builtin_noise_removal_dsp");

    AudioEngine target;
    target.getVSTChain().prepareToPlay(48000.0, 128);
    PresetManager restored(target);
    std::atomic<bool> completed{false};
    bool loaded = false;
    restored.importFromJSONTransactionalAsync(json, nullptr, nullptr, [&](bool ok) {
        loaded = ok;
        completed.store(true, std::memory_order_release);
    });
    ASSERT_TRUE(pumpMessagesUntil(completed));
    ASSERT_TRUE(loaded);
    ASSERT_EQ(target.getVSTChain().getPluginCount(), 1);
    const auto* slot = target.getVSTChain().getPluginSlot(0);
    EXPECT_EQ(slot->type, PluginSlot::Type::BuiltinNoiseRemovalDSP);
    dsp = dynamic_cast<BuiltinNoiseRemovalDSP*>(slot->getProcessor());
    ASSERT_NE(dsp, nullptr);
    EXPECT_EQ(dsp->getMode(), BuiltinNoiseRemovalDSP::Mode::Realtime);
    EXPECT_FLOAT_EQ(dsp->getReductionDb(), 7.0f);
    EXPECT_FLOAT_EQ(dsp->getSensitivityDb(), 2.5f);
    EXPECT_FLOAT_EQ(dsp->getVoiceProtection(), 45);
    EXPECT_FLOAT_EQ(dsp->getTransientProtection(), 30);
    EXPECT_FLOAT_EQ(dsp->getAdaptiveSpeed(), 65);
    EXPECT_EQ(dsp->getFrequencyRange().lowHz, 250);
    EXPECT_EQ(dsp->getFrequencyRange().highHz, 8400);
    EXPECT_EQ(dsp->getLatencySamples(), 256);
    EXPECT_EQ(target.getVSTChain().getTotalChainPDC(), 256);
    EXPECT_TRUE(dsp->hasLearnedProfile());
    juce::MemoryBlock restoredState;
    dsp->getStateInformation(restoredState);
    const auto restoredProfile = juce::JSON::parse(juce::String::fromUTF8(
        static_cast<const char*>(restoredState.getData()), static_cast<int>(restoredState.getSize())))["profile"];
    EXPECT_EQ(juce::JSON::toString(restoredProfile), juce::JSON::toString(learnedProfile));
#endif
}

TEST_F(PresetManagerPortableTest, AsyncSlotLoadRejectsMalformedEntriesAtomically) {
    AudioEngine engine;
    engine.getVSTChain().prepareToPlay(48000.0, 512);
    auto addResult = engine.getVSTChain().addBuiltinProcessor(PluginSlot::Type::BuiltinFilter);
    ASSERT_TRUE(addResult.success);

    PresetManager manager(engine);
    manager.setActiveSlot(2);

    auto slot = PresetManager::getSlotFile(0);
    ASSERT_TRUE(slot.replaceWithText(R"({
        "version": 4,
        "name": "Malformed",
        "plugins": [
            {"name":"Filter","type":"builtin_filter","bypassed":false},
            "junk"
        ]
    })"));

    bool callbackCalled = false;
    bool callbackResult = true;
    manager.loadSlotAsync(0, [&](bool ok) {
        callbackCalled = true;
        callbackResult = ok;
    });

    EXPECT_TRUE(callbackCalled);
    EXPECT_FALSE(callbackResult);
    EXPECT_EQ(manager.getActiveSlot(), 2);
    EXPECT_EQ(engine.getVSTChain().getPluginCount(), 1);
}

#if JUCE_WINDOWS
TEST_F(PresetManagerPortableTest, DeleteSlotKeepsStateWhenFileDeletionFails) {
    auto slot = PresetManager::getSlotFile(0);
    ASSERT_TRUE(slot.replaceWithText(R"({"version":4,"plugins":[]})"));

    AudioEngine engine;
    PresetManager manager(engine);
    ASSERT_TRUE(manager.isSlotOccupied(0));

    const auto path = slot.getFullPathName();
    auto lockedFile = CreateFileW(path.toWideCharPointer(),
                                  GENERIC_READ,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr,
                                  OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL,
                                  nullptr);
    ASSERT_NE(lockedFile, INVALID_HANDLE_VALUE) << GetLastError();

    EXPECT_FALSE(manager.deleteSlot(0));
    EXPECT_TRUE(slot.existsAsFile());
    EXPECT_TRUE(manager.isSlotOccupied(0));

    CloseHandle(lockedFile);
}
#endif

TEST(PresetSlotBarConstants, AutoSlotIndex) {
    EXPECT_EQ(PresetSlotBar::kAutoSlotIndex, 5);
    EXPECT_EQ(PresetSlotBar::kNumPresetSlots, 5);  // A-E only (Auto is separate)
}

TEST(PresetManagerConstants, NumSlotsIncludesAuto) {
    EXPECT_EQ(PresetManager::kNumSlots, 6);  // A-E (0-4) + Auto (5)
}

// ─── Atomic File IO ───

TEST_F(PresetManagerTest, AtomicWriteFileCreatesFile) {
    auto target = tempDir_.getChildFile("test.json");
    EXPECT_TRUE(atomicWriteFile(target, R"({"version":4})"));
    EXPECT_TRUE(target.existsAsFile());
    EXPECT_EQ(target.loadFileAsString().trimEnd(), R"({"version":4})");
}

TEST_F(PresetManagerTest, AtomicWriteFileCreatesBackup) {
    auto target = tempDir_.getChildFile("test.json");
    EXPECT_TRUE(atomicWriteFile(target, R"({"version":1})"));
    auto bak = tempDir_.getChildFile("test.json.bak");
    EXPECT_FALSE(bak.existsAsFile());

    EXPECT_TRUE(atomicWriteFile(target, R"({"version":2})"));
    EXPECT_TRUE(bak.existsAsFile());
    EXPECT_EQ(bak.loadFileAsString().trimEnd(), R"({"version":1})");
    EXPECT_EQ(target.loadFileAsString().trimEnd(), R"({"version":2})");
}

TEST_F(PresetManagerTest, AtomicWriteNoTmpLeftOver) {
    auto target = tempDir_.getChildFile("test.json");
    EXPECT_TRUE(atomicWriteFile(target, R"({"ok":true})"));
    auto tmp = tempDir_.getChildFile("test.json.tmp");
    EXPECT_FALSE(tmp.existsAsFile());
}

TEST_F(PresetManagerTest, BackupFallbackRecovery) {
    auto target = tempDir_.getChildFile("test.json");
    auto bak = tempDir_.getChildFile("test.json.bak");

    bak.replaceWithText(R"({"version":4,"type":"chain","plugins":[]})");
    target.replaceWithText("CORRUPTED{{{");

    auto content = loadFileWithBackupFallback(target);
    EXPECT_FALSE(content.isEmpty());
    auto parsed = juce::JSON::parse(content);
    EXPECT_TRUE(parsed.isObject());
    EXPECT_EQ(static_cast<int>(parsed.getDynamicObject()->getProperty("version")), 4);
}

TEST_F(PresetManagerTest, BackupFallbackBothCorrupt) {
    auto target = tempDir_.getChildFile("test.json");
    auto bak = tempDir_.getChildFile("test.json.bak");

    target.replaceWithText("CORRUPTED");
    bak.replaceWithText("ALSO_CORRUPTED");

    auto content = loadFileWithBackupFallback(target);
    EXPECT_TRUE(content.isEmpty());
}

TEST_F(PresetManagerTest, BackupFallbackMainValid) {
    auto target = tempDir_.getChildFile("test.json");
    target.replaceWithText(R"({"version":4,"type":"chain","plugins":[]})");

    auto content = loadFileWithBackupFallback(target);
    EXPECT_FALSE(content.isEmpty());
    EXPECT_TRUE(juce::JSON::parse(content).isObject());
}

TEST_F(PresetManagerTest, WindowsMicLevelSchemaRejectsMalformedOptionalField) {
    EXPECT_TRUE(PresetManager::isPresetJSONStructurallyValid(
        R"({"version":4,"windowsMicLevelHold":{"version":1,"enabledEndpointIds":["capture-a"]}})"));
    for (const auto* json : {
        R"({"version":4,"windowsMicLevelHold":true})",
        R"({"version":4,"windowsMicLevelHold":{"version":2,"enabledEndpointIds":[]}})",
        R"({"version":4,"windowsMicLevelHold":{"version":1,"enabledEndpointIds":"capture-a"}})",
        R"({"version":4,"windowsMicLevelHold":{"version":1,"enabledEndpointIds":["capture-a","capture-a"]}})"}) {
        EXPECT_FALSE(PresetManager::isPresetJSONStructurallyValid(json)) << json;
    }
}

TEST_F(PresetManagerTest, InvalidWindowsMicPreferenceCannotMutateAudioOrReachAppHook) {
    AudioEngine engine;
    PresetManager manager(engine);
    engine.setInputGain(0.35f);
    bool hookCalled = false;
    manager.onImportAppSettings = [&](const juce::DynamicObject&) {
        hookCalled = true;
        return true;
    };
    EXPECT_FALSE(manager.importFromJSON(
        R"({"version":4,"inputGain":1.7,"windowsMicLevelHold":"enabled"})"));
    EXPECT_FLOAT_EQ(engine.getInputGain(), 0.35f);
    EXPECT_FALSE(hookCalled);
}
