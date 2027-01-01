// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 LiveTrack
#include <JuceHeader.h>
#include <gtest/gtest.h>
#include "Control/HotkeyHandler.h"

using namespace directpipe;

TEST(GlobalHotkeyTest, PlainAndModifiedKeysRoundTripWithoutChangingActions) {
    juce::TemporaryFile file(".json");
    ControlMappingStore store;
    ControlConfig config;
    const ActionEvent action{ Action::PluginBypass, 2, 0.0f, "Plugin 3" };
    config.hotkeys = {
        { 0, 'K', action, HotkeyHandler::keyToString(0, 'K') },
        { HK_CTRL | HK_SHIFT, 0x75, action, HotkeyHandler::keyToString(HK_CTRL | HK_SHIFT, 0x75) }
    };
    ASSERT_TRUE(store.save(config, file.getFile()));
    const auto loaded = store.load(file.getFile());
    ASSERT_EQ(loaded.hotkeys.size(), 2u);
    for (size_t i = 0; i < loaded.hotkeys.size(); ++i) {
        EXPECT_EQ(loaded.hotkeys[i].virtualKey, config.hotkeys[i].virtualKey);
        EXPECT_EQ(loaded.hotkeys[i].modifiers, config.hotkeys[i].modifiers);
        EXPECT_EQ(loaded.hotkeys[i].displayName, config.hotkeys[i].displayName);
        EXPECT_EQ(loaded.hotkeys[i].action, action);
    }
    EXPECT_EQ(loaded.hotkeys.front().displayName, "K");
    EXPECT_EQ(HotkeyHandler::keyToString(0, 0x2e), "Delete");
    EXPECT_NE(HotkeyHandler::keyToString(0, '1'), HotkeyHandler::keyToString(0, 0x61));
}

TEST(GlobalHotkeyTest, UnavailableHandlerCannotReportASuccessfulRegistration) {
    ActionDispatcher dispatcher;
    HotkeyHandler handler(dispatcher);
    bool wrote = false;
    EXPECT_FALSE(handler.registerHotkey(0, 'X', {}, "X", [&] { wrote = true; return true; }));
    EXPECT_FALSE(wrote);
    EXPECT_TRUE(handler.getBindings().empty());
    EXPECT_TRUE(handler.lastError().isNotEmpty());
}

TEST(GlobalHotkeyTest, ReadOnlySnapshotShowsSavedNamesWithoutRegisteringKeys) {
    ActionDispatcher dispatcher;
    HotkeyHandler handler(dispatcher);
    const ActionEvent action{ Action::PanicMute, 0, 0.0f, "Panic Mute" };
    handler.loadFromMappings({{ 0, 0x77, action, "" }});
    ASSERT_EQ(handler.getBindings().size(), 1u);
    EXPECT_FALSE(handler.getBindings().front().registered);
    EXPECT_EQ(handler.getBindings().front().displayName, "F8");
    const auto oldId = handler.getBindings().front().id;
    handler.loadFromMappings({{ HK_CTRL, 'K', action, "Ctrl+K" }});
    ASSERT_EQ(handler.getBindings().size(), 1u);
    EXPECT_NE(handler.getBindings().front().id, oldId);
    EXPECT_FALSE(handler.updateHotkey(oldId, 0, 'A', "A"));
    EXPECT_EQ(handler.exportMappings().front().displayName, "Ctrl+K");
    EXPECT_FALSE(handler.getBindings().front().registered);
}

#if JUCE_WINDOWS
namespace {
constexpr uint32_t testModifiers = HK_CTRL | HK_ALT | HK_SHIFT;
const ActionEvent nextAction{ Action::NextPreset, 0, 0.0f, "Next Preset" };

// Reserve an uncommon chord independently of DirectPipe, and release it on
// all exit paths. Do not synthesize system input or trigger any live action.
struct ReservedKey {
    explicit ReservedKey(UINT key, UINT mods = testModifiers)
        : owned(RegisterHotKey(nullptr, id, mods | MOD_NOREPEAT, key) != 0) {}
    ~ReservedKey() { if (owned) UnregisterHotKey(nullptr, id); }
    static constexpr int id = 0x5f12;
    bool owned;
};

TEST(GlobalHotkeyTest, PlainAndModifiedRegistrationSurviveShutdownAndReload) {
    ActionDispatcher dispatcher;
    HotkeyHandler handler(dispatcher);
    handler.initialize();
    const auto name = HotkeyHandler::keyToString(testModifiers, VK_F21);
    ASSERT_TRUE(handler.registerHotkey(0, VK_F20, nextAction, "F20"));
    ASSERT_TRUE(handler.registerHotkey(testModifiers, VK_F21, nextAction, name));
    const auto mappings = handler.exportMappings();
    ASSERT_EQ(mappings.size(), 2u);
    EXPECT_FALSE(ReservedKey(VK_F20, 0).owned);
    EXPECT_FALSE(ReservedKey(VK_F21).owned);
    handler.shutdown();
    EXPECT_TRUE(ReservedKey(VK_F20, 0).owned);
    EXPECT_TRUE(ReservedKey(VK_F21).owned);
    handler.initialize();
    handler.loadFromMappings(mappings);
    ASSERT_EQ(handler.getBindings().size(), 2u);
    EXPECT_TRUE(handler.getBindings()[0].registered);
    EXPECT_TRUE(handler.getBindings()[1].registered);
    EXPECT_FALSE(ReservedKey(VK_F20, 0).owned);
    EXPECT_FALSE(ReservedKey(VK_F21).owned);
    const auto id = handler.getBindings().front().id;
    ASSERT_TRUE(handler.updateHotkey(id, testModifiers, VK_F23, "Ctrl+Alt+Shift+F23"));
    EXPECT_TRUE(ReservedKey(VK_F20, 0).owned);
    EXPECT_FALSE(ReservedKey(VK_F23).owned);
    EXPECT_EQ(handler.getBindings().front().action, nextAction);
    EXPECT_EQ(handler.getBindings().front().id, id);
}

TEST(GlobalHotkeyTest, FailedSaveRollsBackAddChangeMoveAndRemoval) {
    ActionDispatcher dispatcher;
    HotkeyHandler handler(dispatcher);
    handler.initialize();
    int saves = 0;
    auto reject = [&] { ++saves; return false; };
    ASSERT_TRUE(handler.registerHotkey(testModifiers, VK_F21, nextAction, "Ctrl+Alt+Shift+F21"));
    ASSERT_TRUE(handler.registerHotkey(testModifiers, VK_F22, nextAction, "Ctrl+Alt+Shift+F22"));
    const auto original = handler.getBindings().front();
    EXPECT_FALSE(handler.registerHotkey(0, VK_F20, nextAction, "F20", reject));
    EXPECT_TRUE(ReservedKey(VK_F20, 0).owned);
    EXPECT_FALSE(handler.updateHotkey(original.id, testModifiers, VK_F23, "Ctrl+Alt+Shift+F23", reject));
    EXPECT_TRUE(ReservedKey(VK_F23).owned);
    EXPECT_FALSE(handler.moveBinding(0, 1, reject));
    EXPECT_FALSE(handler.unregisterHotkey(original.id, reject));
    EXPECT_EQ(saves, 4);
    ASSERT_EQ(handler.getBindings().size(), 2u);
    EXPECT_EQ(handler.getBindings().front().nativeId, original.nativeId);
    EXPECT_EQ(handler.getBindings().front().virtualKey, original.virtualKey);
    EXPECT_EQ(handler.getBindings().back().virtualKey, static_cast<uint32_t>(VK_F22));
    EXPECT_FALSE(ReservedKey(VK_F21).owned);
    EXPECT_FALSE(ReservedKey(VK_F22).owned);
    EXPECT_TRUE(handler.lastError().containsIgnoreCase("save"));
}

TEST(GlobalHotkeyTest, DuplicateReservedAndModifierOnlyKeysDoNotChangeTheList) {
    ActionDispatcher dispatcher;
    HotkeyHandler handler(dispatcher);
    handler.initialize();
    ASSERT_TRUE(handler.registerHotkey(testModifiers, VK_F21, nextAction, "Ctrl+Alt+Shift+F21"));
    const auto id = handler.getBindings().front().id;
    EXPECT_TRUE(handler.updateHotkey(id, testModifiers, VK_F21, "Ctrl+Alt+Shift+F21"));
    EXPECT_FALSE(handler.registerHotkey(testModifiers, VK_F21, {}, "Ctrl+Alt+Shift+F21"));
    EXPECT_TRUE(handler.lastError().contains("DirectPipe"));
    EXPECT_FALSE(handler.updateHotkey(id, 0, VK_F12, "F12"));
    EXPECT_TRUE(handler.lastError().contains("F12"));
    for (auto key : { VK_CONTROL, VK_LCONTROL, VK_RSHIFT, VK_MENU, VK_LWIN, VK_RWIN, VK_LBUTTON })
        EXPECT_FALSE(handler.updateHotkey(id, 0, static_cast<uint32_t>(key), "invalid"));
    ASSERT_EQ(handler.getBindings().size(), 1u);
    EXPECT_EQ(handler.getBindings().front().id, id);
    EXPECT_FALSE(ReservedKey(VK_F21).owned);
}

TEST(GlobalHotkeyTest, LockedControlsFilePreservesDiskAndActiveBinding) {
    juce::TemporaryFile file(".json");
    ControlMappingStore store;
    ControlConfig config;
    ActionDispatcher dispatcher;
    HotkeyHandler handler(dispatcher);
    handler.initialize();
    auto save = [&] {
        config.hotkeys = handler.exportMappings();
        return store.save(config, file.getFile());
    };
    ASSERT_TRUE(handler.registerHotkey(testModifiers, VK_F21, nextAction, "Ctrl+Alt+Shift+F21", save));
    const auto before = file.getFile().loadFileAsString();
    ASSERT_TRUE(before.isNotEmpty());
    const auto id = handler.getBindings().front().id;
    const auto path = file.getFile().getFullPathName();
    HANDLE lock = CreateFileW(path.toWideCharPointer(), GENERIC_READ, FILE_SHARE_READ,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    ASSERT_NE(lock, INVALID_HANDLE_VALUE);
    const bool changed = handler.updateHotkey(id, 0, VK_F20, "F20", save);
    CloseHandle(lock);
    EXPECT_FALSE(changed);
    EXPECT_TRUE(handler.lastError().containsIgnoreCase("save"));
    EXPECT_EQ(file.getFile().loadFileAsString(), before);
    EXPECT_FALSE(juce::File(path + ".tmp").exists());
    EXPECT_FALSE(ReservedKey(VK_F21).owned);
    EXPECT_TRUE(ReservedKey(VK_F20, 0).owned);
    const auto loaded = store.load(file.getFile());
    ASSERT_EQ(loaded.hotkeys.size(), 1u);
    EXPECT_EQ(loaded.hotkeys.front().virtualKey, handler.getBindings().front().virtualKey);
    EXPECT_EQ(loaded.hotkeys.front().action, nextAction);
}

TEST(GlobalHotkeyTest, BusyReplacementKeepsOldShortcutAndWindowsRegistration) {
    ActionDispatcher dispatcher;
    HotkeyHandler handler(dispatcher);
    handler.initialize();
    ASSERT_TRUE(handler.registerHotkey(testModifiers, VK_F21, nextAction, "Ctrl+Alt+Shift+F21"));
    const auto original = handler.getBindings().front();
    {
        ReservedKey busy(VK_F22);
        ASSERT_TRUE(busy.owned);
        EXPECT_FALSE(handler.updateHotkey(original.id, testModifiers, VK_F22, "Ctrl+Alt+Shift+F22"));
    }
    const auto saved = handler.exportMappings();
    ASSERT_EQ(saved.size(), 1u);
    EXPECT_EQ(saved.front().virtualKey, static_cast<uint32_t>(VK_F21));
    EXPECT_EQ(saved.front().action, nextAction);
    ReservedKey stillInUse(VK_F21);
    EXPECT_FALSE(stillInUse.owned);
}

TEST(GlobalHotkeyTest, StartupConflictSurvivesUnrelatedChangesAndRetry) {
    ActionDispatcher dispatcher;
    HotkeyHandler handler(dispatcher);
    handler.initialize();
    {
        ReservedKey busy(VK_F22);
        ASSERT_TRUE(busy.owned);
        handler.loadFromMappings({{ testModifiers, VK_F22, nextAction, "Ctrl+Alt+Shift+F22" }});
        ASSERT_EQ(handler.getBindings().size(), 1u);
        EXPECT_FALSE(handler.getBindings().front().registered);
        ASSERT_TRUE(handler.registerHotkey(testModifiers, VK_F23, nextAction, "Ctrl+Alt+Shift+F23"));
        ASSERT_EQ(handler.exportMappings().size(), 2u);
        EXPECT_EQ(handler.exportMappings().front().virtualKey, static_cast<uint32_t>(VK_F22));
    }
    const auto id = handler.getBindings().front().id;
    ASSERT_TRUE(handler.updateHotkey(id, testModifiers, VK_F22, "Ctrl+Alt+Shift+F22"));
    EXPECT_TRUE(handler.getBindings().front().registered);
    EXPECT_EQ(handler.getBindings().front().action, nextAction);
}
} // namespace
#endif
