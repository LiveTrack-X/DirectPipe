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
 * @file HotkeyHandler.h
 * @brief Global keyboard shortcut handler (Windows RegisterHotKey)
 *
 * Registers system-wide hotkeys that work even when DirectPipe
 * is minimized or in the system tray.
 */
#pragma once

#ifdef _WIN32
#include <windows.h>
#endif

#include <JuceHeader.h>
#include "ActionDispatcher.h"
#include "ControlMapping.h"

#include <string>
#include <vector>
#include <functional>

namespace directpipe {

/// Modifier key flags (matches Windows MOD_ constants)
enum HotkeyModifier : uint32_t {
    MOD_NONE  = 0,
    HK_ALT   = 0x0001,
    HK_CTRL  = 0x0002,
    HK_SHIFT = 0x0004,
    HK_WIN   = 0x0008,
};

/// Represents a single hotkey binding
struct HotkeyBinding {
    int id = 0;                 ///< Stable row identity across edits
    int nativeId = 0;           ///< Unique OS registration, replaced only after a successful edit
    uint32_t modifiers = 0;     ///< Modifier keys (HotkeyModifier flags)
    uint32_t virtualKey = 0;    ///< Virtual key code
    ActionEvent action;         ///< Action to dispatch when triggered
    std::string displayName;    ///< Human-readable description (e.g., "Ctrl+Shift+1")
    bool registered = false;    ///< Whether currently registered with the OS
};

/**
 * @brief Manages global keyboard shortcuts.
 *
 * Uses RegisterHotKey on Windows and a CGEventTap on macOS. Linux retains
 * mappings for transfer. Editing only captures input in the focused tab.
 */
class HotkeyHandler : public juce::Timer {
public:
    using Persist = std::function<bool()>;
    using Capture = std::function<void(uint32_t, uint32_t, const std::string&)>;

    explicit HotkeyHandler(ActionDispatcher& dispatcher);
    ~HotkeyHandler() override;

    /**
     * @brief Initialize the hotkey handler.
     * Creates a hidden message window for receiving WM_HOTKEY messages.
     */
    void initialize();

    /**
     * @brief Shut down and unregister all hotkeys.
     */
    void shutdown();

    /**
     * @brief Register a new hotkey binding.
     * @param modifiers Modifier key flags.
     * @param virtualKey Virtual key code.
     * @param action Action to dispatch.
     * @param displayName Readable name.
     * @return true if registered successfully.
     */
    bool registerHotkey(uint32_t modifiers, uint32_t virtualKey,
                        const ActionEvent& action, const std::string& displayName, Persist persist = {});

    /**
     * @brief Unregister a hotkey by ID.
     */
    bool unregisterHotkey(int id, Persist persist = {});

    /**
     * @brief Update a hotkey's key combination in-place (preserves list position).
     */
    bool updateHotkey(int id, uint32_t newModifiers, uint32_t newVirtualKey,
                      const std::string& newDisplayName, Persist persist = {});

    /**
     * @brief Move a binding from one index to another (for drag-and-drop reorder).
     */
    bool moveBinding(int fromIndex, int toIndex, Persist persist = {});

    /// Initialization or saved shortcuts need attention.
    std::function<void(const juce::String&)> onError;

    /**
     * @brief Unregister all hotkeys.
     */
    void unregisterAll();

    /**
     * @brief Get saved bindings including those temporarily unavailable.
     */
    const std::vector<HotkeyBinding>& getBindings() const { return bindings_; }

    /**
     * @brief Load hotkey bindings from mapping config.
     */
    void loadFromMappings(const std::vector<HotkeyMapping>& mappings);

    /**
     * @brief Export current bindings to mapping format.
     */
    std::vector<HotkeyMapping> exportMappings() const;

    /**
     * @brief Capture one key in the focused editor. A plain key keeps
     * dispatch suspended until the editor confirms or cancels it.
     * @param callback Called with the captured key combination.
     */
    bool startRecording(juce::Component& owner, Capture callback);
    bool isAvailable() const;
    const juce::String& lastError() const { return lastError_; }

    /**
     * @brief Cancel recording mode.
     */
    void stopRecording();

    /**
     * @brief Check if currently in recording mode.
     */
    bool isRecording() const { return recording_; }

    /**
     * @brief Convert modifier+vk to display string (e.g., "Ctrl+Shift+1").
     */
    static std::string keyToString(uint32_t modifiers, uint32_t virtualKey);

#if defined(__APPLE__)
    /** @internal Called by CGEventTap callback. Returns true if event was consumed. */
    bool macHandleKeyDown(uint32_t modifiers, uint32_t virtualKey, bool repeat);
#endif

private:
    void timerCallback() override;
    void processHotkeyMessage(int hotkeyId);
    bool acceptKey(uint32_t modifiers, uint32_t virtualKey);
    bool activate(HotkeyBinding& binding);
    void release(const HotkeyBinding& binding);
    bool persistEdit(const Persist& persist);
    bool fail(const juce::String& reason);

    ActionDispatcher& dispatcher_;
    std::vector<HotkeyBinding> bindings_;
    int nextId_ = 1;
    bool initialized_ = false;
    bool recording_ = false;
    Capture recordCallback_;
    juce::Component::SafePointer<juce::Component> recordingOwner_;
    juce::String lastError_;

#ifdef _WIN32
    HWND messageWindow_ = nullptr;
    HWND captureWindow_ = nullptr;
    int nextNativeId_ = 1;
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK captureProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
#elif defined(__APPLE__)
    void* eventTap_ = nullptr;       // CFMachPortRef
    void* runLoopSource_ = nullptr;   // CFRunLoopSourceRef
#endif
};

} // namespace directpipe
