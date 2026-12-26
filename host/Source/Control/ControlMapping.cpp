// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 LiveTrack
//
// This file is part of DirectPipe.
//
// DirectPipe is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// DirectPipe is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with DirectPipe. If not, see <https://www.gnu.org/licenses/>.

/**
 * @file ControlMapping.cpp
 * @brief Control mapping persistence implementation
 */

#include "ControlMapping.h"
#include "HotkeyHandler.h"
#include "MidiHandler.h"
#include "../Util/AtomicFileIO.h"

#include <cmath>
#include <limits>
#if JUCE_WINDOWS
#include <windows.h>
#include <shlobj.h>
#endif

namespace directpipe {

namespace {

bool readIntegerInRange(const juce::var& value, juce::int64 minimum,
                        juce::int64 maximum, int& result)
{
    if (!value.isInt() && !value.isInt64())
        return false;
    const auto integer = static_cast<juce::int64>(value);
    if (integer < minimum || integer > maximum)
        return false;
    result = static_cast<int>(integer);
    return true;
}

bool readFiniteFloat(const juce::var& value, float& result)
{
    if (!value.isDouble() && !value.isInt() && !value.isInt64())
        return false;

    const auto number = static_cast<double>(value);
    const auto maximum = static_cast<double>((std::numeric_limits<float>::max)());
    if (!std::isfinite(number) || number < -maximum || number > maximum)
        return false;

    result = static_cast<float>(number);
    return true;
}

} // namespace

/// Get the application root directory.
/// On macOS .app bundles, currentExecutableFile points to Contents/MacOS/binary,
/// so we use currentApplicationFile which returns the .app bundle root.
/// On Windows/Linux, both resolve to the same directory.
static juce::File getAppRootDirectory()
{
#if JUCE_MAC
    return juce::File::getSpecialLocation(
        juce::File::currentApplicationFile).getParentDirectory();
#else
    return juce::File::getSpecialLocation(
        juce::File::currentExecutableFile).getParentDirectory();
#endif
}

static juce::File& recoveryConfig()
{
    static juce::File folder;
    return folder;
}

bool ControlMappingStore::isRecoverySession()
{
    return recoveryConfig() != juce::File{};
}

#if JUCE_WINDOWS
bool ControlMappingStore::beginRecoverySession()
{
    if (isRecoverySession()) return false;
    PWSTR location = nullptr;
    const auto status = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &location);
    const auto local = SUCCEEDED(status) && location ? juce::String(location) : juce::String();
    CoTaskMemFree(location);
    if (local.isEmpty()) return false;

    const auto parent = juce::File(local).getChildFile("DirectPipe-Recovery");
    if (parent.createDirectory().failed()) return false;
    const auto attrs = GetFileAttributesW(parent.getFullPathName().toWideCharPointer());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
        return false;

    // Never accept a path from the command line, reuse a previous configuration,
    // or fall back to the real profile when the isolated one cannot be created.
    const auto session = parent.getChildFile(juce::String(GetCurrentProcessId())
                                             + "-" + juce::Uuid().toString());
    if (!CreateDirectoryW(session.getFullPathName().toWideCharPointer(), nullptr))
        return false;
    const auto config = session.getChildFile("config");
    if (!CreateDirectoryW(config.getFullPathName().toWideCharPointer(), nullptr))
        return false;
    const auto settings = config.getChildFile("settings.dppreset");
    if (!settings.replaceWithText(R"({"version":4,"plugins":[],"activeSlot":-1,"outputMuted":true,"ipcEnabled":false,"outputs":{"monitorEnabled":false},"startMinimizedToTray":false})"))
        return false;
    recoveryConfig() = config;
    return true;
}
#endif

bool ControlMappingStore::isPortableMode()
{
    return isRecoverySession() || getAppRootDirectory().getChildFile("portable.flag").existsAsFile();
}

juce::File ControlMappingStore::getConfigDirectory()
{
    if (isRecoverySession()) return recoveryConfig();
    if (isPortableMode())
        return getAppRootDirectory().getChildFile("config");

    auto appData = juce::File::getSpecialLocation(
        juce::File::userApplicationDataDirectory);

#if JUCE_MAC
    // macOS convention: ~/Library/Application Support/DirectPipe
    // (userApplicationDataDirectory returns ~/Library, not ~/Library/Application Support)
    return appData.getChildFile("Application Support/DirectPipe");
#else
    return appData.getChildFile("DirectPipe");
#endif
}

juce::File ControlMappingStore::getDefaultConfigFile()
{
    return getConfigDirectory().getChildFile("directpipe-controls.json");
}

bool ControlMappingStore::save(const ControlConfig& config, const juce::File& file)
{
    auto targetFile = file.getFullPathName().isEmpty() ? getDefaultConfigFile() : file;
    targetFile.getParentDirectory().createDirectory();

    auto root = std::make_unique<juce::DynamicObject>();

    // Hotkeys
    juce::Array<juce::var> hotkeys;
    for (const auto& hk : config.hotkeys) {
        auto obj = new juce::DynamicObject();
        obj->setProperty("modifiers", static_cast<int>(hk.modifiers));
        obj->setProperty("virtualKey", static_cast<int>(hk.virtualKey));
        obj->setProperty("displayName", juce::String(hk.displayName));
        obj->setProperty("action", actionEventToVar(hk.action));
        hotkeys.add(juce::var(obj));
    }
    root->setProperty("hotkeys", hotkeys);

    // MIDI mappings
    juce::Array<juce::var> midi;
    for (const auto& m : config.midiMappings) {
        auto obj = new juce::DynamicObject();
        obj->setProperty("cc", m.cc);
        obj->setProperty("note", m.note);
        obj->setProperty("channel", m.channel);
        obj->setProperty("type", static_cast<int>(m.type));
        obj->setProperty("deviceName", juce::String(m.deviceName));
        obj->setProperty("action", actionEventToVar(m.action));
        midi.add(juce::var(obj));
    }
    root->setProperty("midi", midi);

    // Server config
    auto server = new juce::DynamicObject();
    server->setProperty("websocketPort", config.server.websocketPort);
    server->setProperty("websocketEnabled", config.server.websocketEnabled);
    server->setProperty("httpPort", config.server.httpPort);
    server->setProperty("httpEnabled", config.server.httpEnabled);
    root->setProperty("server", juce::var(server));

    auto json = juce::JSON::toString(juce::var(root.release()), true);
    return atomicWriteFile(targetFile, json);
}

ControlConfig ControlMappingStore::load(const juce::File& file)
{
    auto sourceFile = file.getFullPathName().isEmpty() ? getDefaultConfigFile() : file;

    auto json = loadFileWithBackupFallback(sourceFile);
    if (json.isEmpty())
        return createDefaults();

    auto parsed = juce::JSON::parse(json);
    if (!parsed.isObject())
        return createDefaults();

    ControlConfig config;
    auto* root = parsed.getDynamicObject();
    if (!root) return createDefaults();

    // Hotkeys
    if (auto* hotkeys = root->getProperty("hotkeys").getArray()) {
        for (const auto& hk : *hotkeys) {
            if (auto* obj = hk.getDynamicObject()) {
                int modifiers = 0;
                int virtualKey = 0;
                ActionEvent action;
                if (!readIntegerInRange(obj->getProperty("modifiers"), 0,
                                        (std::numeric_limits<int>::max)(), modifiers)
                    || !readIntegerInRange(obj->getProperty("virtualKey"), 0,
                                           (std::numeric_limits<int>::max)(), virtualKey)
                    || !varToActionEvent(obj->getProperty("action"), action)) {
                    continue;
                }
                HotkeyMapping mapping;
                mapping.modifiers = static_cast<uint32_t>(modifiers);
                mapping.virtualKey = static_cast<uint32_t>(virtualKey);
                mapping.displayName = obj->getProperty("displayName").toString().toStdString();
                mapping.action = action;
                config.hotkeys.push_back(mapping);
            }
        }
    }

    // MIDI
    if (auto* midi = root->getProperty("midi").getArray()) {
        for (const auto& m : *midi) {
            if (auto* obj = m.getDynamicObject()) {
                int cc = -1;
                int note = -1;
                int channel = 0;
                int type = 0;
                ActionEvent action;
                if (!readIntegerInRange(obj->getProperty("cc"), -1, 127, cc)
                    || !readIntegerInRange(obj->getProperty("note"), -1, 127, note)
                    || !readIntegerInRange(obj->getProperty("channel"), 0, 16, channel)
                    || !readIntegerInRange(obj->getProperty("type"), 0, 3, type)
                    || !varToActionEvent(obj->getProperty("action"), action)) {
                    continue;
                }
                MidiMapping mapping;
                mapping.cc = cc;
                mapping.note = note;
                mapping.channel = channel;
                mapping.type = static_cast<MidiMappingType>(type);
                mapping.deviceName = obj->getProperty("deviceName").toString().toStdString();
                mapping.action = action;
                config.midiMappings.push_back(mapping);
            }
        }
    }

    // Server
    if (auto* server = root->getProperty("server").getDynamicObject()) {
        const auto loadPort = [server](const juce::Identifier& property, int fallback) {
            if (!server->hasProperty(property))
                return fallback;
            int port = fallback;
            return readIntegerInRange(server->getProperty(property), 1, 65535, port)
                ? port : fallback;
        };

        config.server.websocketPort = loadPort("websocketPort", config.server.websocketPort);
        config.server.httpPort = loadPort("httpPort", config.server.httpPort);
        if (server->hasProperty("websocketEnabled")
            && server->getProperty("websocketEnabled").isBool())
            config.server.websocketEnabled = static_cast<bool>(server->getProperty("websocketEnabled"));
        if (server->hasProperty("httpEnabled")
            && server->getProperty("httpEnabled").isBool())
            config.server.httpEnabled = static_cast<bool>(server->getProperty("httpEnabled"));
    }

    return config;
}

ControlConfig ControlMappingStore::createDefaults()
{
    ControlConfig config;

    // Default hotkeys — curated set avoiding common browser/app conflicts.
    // Avoided: Ctrl+Shift+I (DevTools), Ctrl+Shift+N (Chrome incognito),
    //          Ctrl+Shift+O (Chrome bookmarks). Users can add more via Controls > Hotkeys.

    // Panic mute: Ctrl+Shift+M — essential safety hotkey
    {
        HotkeyMapping hk;
        hk.modifiers = HK_CTRL | HK_SHIFT;
        hk.virtualKey = 'M';
        hk.action = {Action::PanicMute, 0, 0.0f, "Panic Mute"};
        hk.displayName = "Ctrl+Shift+M";
        config.hotkeys.push_back(hk);
    }

    // Master bypass: Ctrl+Shift+0
    {
        HotkeyMapping hk;
        hk.modifiers = HK_CTRL | HK_SHIFT;
        hk.virtualKey = '0';
        hk.action = {Action::MasterBypass, 0, 0.0f, "Master Bypass"};
        hk.displayName = "Ctrl+Shift+0";
        config.hotkeys.push_back(hk);
    }

    // Plugin 1-3 bypass: Ctrl+Shift+1~3 (most users have 1-3 plugins)
    for (int i = 1; i <= 3; ++i) {
        HotkeyMapping hk;
        hk.modifiers = HK_CTRL | HK_SHIFT;
        hk.virtualKey = '0' + static_cast<uint32_t>(i);
        hk.action = {Action::PluginBypass, i - 1, 0.0f, "Plugin " + std::to_string(i) + " Bypass"};
        hk.displayName = "Ctrl+Shift+" + std::to_string(i);
        config.hotkeys.push_back(hk);
    }

    // Input mute uses F6 to avoid the common Ctrl+Shift+N browser conflict.
    {
        HotkeyMapping hk;
        hk.modifiers = HK_CTRL | HK_SHIFT;
        hk.virtualKey = 0x75;  // VK_F6
        hk.action = {Action::InputMuteToggle, 0, 0.0f, "Input Mute Toggle"};
        hk.displayName = "Ctrl+Shift+F6";
        config.hotkeys.push_back(hk);
    }

    // Monitor toggle: Ctrl+Shift+H (low conflict risk)
    {
        HotkeyMapping hk;
        hk.modifiers = HK_CTRL | HK_SHIFT;
        hk.virtualKey = 'H';
        hk.action = {Action::MonitorToggle, 0, 0.0f, ""};
        hk.displayName = "Ctrl+Shift+H";
        config.hotkeys.push_back(hk);
    }

    // Preset slots A-E: Ctrl+Shift+F1..F5 (F-keys rarely conflict)
    for (int i = 0; i < 5; ++i) {
        HotkeyMapping hk;
        hk.modifiers = HK_CTRL | HK_SHIFT;
        hk.virtualKey = 0x70 + static_cast<uint32_t>(i);  // VK_F1=0x70
        std::string label(1, 'A' + static_cast<char>(i));
        hk.action = {Action::SwitchPresetSlot, i, 0.0f, "Preset Slot " + label};
        hk.displayName = "Ctrl+Shift+F" + std::to_string(i + 1);
        config.hotkeys.push_back(hk);
    }

    config.server.websocketPort = 8765;
    config.server.websocketEnabled = true;
    config.server.httpPort = 8766;
    config.server.httpEnabled = true;

    return config;
}

juce::var ControlMappingStore::actionEventToVar(const ActionEvent& event)
{
    auto obj = new juce::DynamicObject();
    obj->setProperty("action", static_cast<int>(event.action));
    obj->setProperty("intParam", event.intParam);
    obj->setProperty("floatParam", static_cast<double>(event.floatParam));
    obj->setProperty("stringParam", juce::String(event.stringParam));
    obj->setProperty("intParam2", event.intParam2);
    return juce::var(obj);
}

bool ControlMappingStore::varToActionEvent(const juce::var& v, ActionEvent& event)
{
    auto* obj = v.getDynamicObject();
    if (!obj)
        return false;

    int actionValue = 0;
    if (!readIntegerInRange(obj->getProperty("action"),
                            static_cast<int>(Action::PluginBypass),
                            static_cast<int>(Action::AutoProcessorsAdd), actionValue)) {
        return false;
    }

    ActionEvent parsed;
    parsed.action = static_cast<Action>(actionValue);

    if (obj->hasProperty("intParam")
        && !readIntegerInRange(obj->getProperty("intParam"),
                               (std::numeric_limits<int>::min)(),
                               (std::numeric_limits<int>::max)(), parsed.intParam)) {
        return false;
    }
    if (obj->hasProperty("intParam2")
        && !readIntegerInRange(obj->getProperty("intParam2"),
                               (std::numeric_limits<int>::min)(),
                               (std::numeric_limits<int>::max)(), parsed.intParam2)) {
        return false;
    }
    if (obj->hasProperty("floatParam")) {
        if (!readFiniteFloat(obj->getProperty("floatParam"), parsed.floatParam))
            return false;
    }
    if (obj->hasProperty("stringParam")) {
        if (!obj->getProperty("stringParam").isString())
            return false;
        parsed.stringParam = obj->getProperty("stringParam").toString().toStdString();
    }

    event = std::move(parsed);
    return true;
}

} // namespace directpipe
