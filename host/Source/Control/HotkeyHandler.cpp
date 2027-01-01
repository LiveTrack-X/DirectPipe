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
 * @file HotkeyHandler.cpp
 * @brief Global hotkey handler implementation
 */

#if defined(__APPLE__)
// Parse the SDK's Point and Component declarations before JuceHeader.h
// brings juce::Point and juce::Component into unqualified lookup.
#include <CoreGraphics/CoreGraphics.h>
#include <ApplicationServices/ApplicationServices.h>
#include <CoreFoundation/CoreFoundation.h>
#endif

#include "HotkeyHandler.h"
#include "Log.h"
#include <algorithm>
#if JUCE_WINDOWS
#include <commctrl.h>
#if defined(_MSC_VER)
#pragma comment(lib, "comctl32.lib")
#endif
#endif

namespace directpipe {

HotkeyHandler::HotkeyHandler(ActionDispatcher& dispatcher)
    : dispatcher_(dispatcher)
{
}

HotkeyHandler::~HotkeyHandler()
{
    shutdown();
}

#ifdef _WIN32
// ═══════════════════════════════════════════════════════════════
// Windows Implementation
// ═══════════════════════════════════════════════════════════════

LRESULT CALLBACK HotkeyHandler::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    if (msg == WM_HOTKEY) {
        auto* handler = reinterpret_cast<HotkeyHandler*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (handler) handler->processHotkeyMessage(static_cast<int>(wParam));
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void HotkeyHandler::initialize()
{
    if (initialized_) return;
    WNDCLASSW wc{};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"DirectPipeHotkeyWnd";
    if (RegisterClassW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS)
        messageWindow_ = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0,
                                         HWND_MESSAGE, nullptr, wc.hInstance, this);
    initialized_ = messageWindow_ != nullptr;
    if (!initialized_ && onError)
        onError("Windows could not start global shortcuts. Restart DirectPipe to try again.");
}

void HotkeyHandler::shutdown()
{
    stopRecording();
    unregisterAll();
    if (messageWindow_) {
        DestroyWindow(messageWindow_);
        messageWindow_ = nullptr;
        UnregisterClassW(L"DirectPipeHotkeyWnd", GetModuleHandleW(nullptr));
    }
    initialized_ = false;
}

// Only the focused DirectPipe window participates, and only during Add/Set.
// Use the key-down event and its queued modifier state, including very short
// presses and numeric keypad keys that can be lost in text translation.
LRESULT CALLBACK HotkeyHandler::captureProc(HWND hwnd, UINT message, WPARAM key, LPARAM flags,
                                           UINT_PTR, DWORD_PTR context)
{
    auto& handler = *reinterpret_cast<HotkeyHandler*>(context);
    if (message == WM_NCDESTROY || message == WM_KILLFOCUS) {
        handler.stopRecording();
    } else if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
        if ((flags & (1LL << 30)) != 0) return 0; // Held key, including the UI activation key.
        uint32_t mods = 0;
        if (GetKeyState(VK_CONTROL) < 0) mods |= HK_CTRL;
        if (GetKeyState(VK_MENU) < 0) mods |= HK_ALT;
        if (GetKeyState(VK_SHIFT) < 0) mods |= HK_SHIFT;
        if (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) mods |= HK_WIN;
        if (handler.acceptKey(mods, static_cast<uint32_t>(key))) return 0;
    }
    return DefSubclassProc(hwnd, message, key, flags);
}

// JUCE's message loop dispatches WM_HOTKEY directly to the message-only window.
void HotkeyHandler::timerCallback() {}

#elif defined(__APPLE__)
// ═══════════════════════════════════════════════════════════════
// macOS Implementation (CGEventTap)
// ═══════════════════════════════════════════════════════════════

// ─── CGKeyCode → Windows-style VK code mapping ──────────────────

static uint32_t cgKeyToVK(int64_t cgKey)
{
    // Letters (macOS CGKeyCode is non-sequential)
    static const struct { int64_t cg; uint32_t vk; } letters[] = {
        {0x00,'A'},{0x0B,'B'},{0x08,'C'},{0x02,'D'},{0x0E,'E'},{0x03,'F'},
        {0x05,'G'},{0x04,'H'},{0x22,'I'},{0x26,'J'},{0x28,'K'},{0x25,'L'},
        {0x2E,'M'},{0x2D,'N'},{0x1F,'O'},{0x23,'P'},{0x0C,'Q'},{0x0F,'R'},
        {0x01,'S'},{0x11,'T'},{0x20,'U'},{0x09,'V'},{0x0D,'W'},{0x07,'X'},
        {0x10,'Y'},{0x06,'Z'},
    };
    for (const auto& m : letters) if (m.cg == cgKey) return m.vk;

    // Preserve the distinction between the top row and numeric keypad.
    static const struct { int64_t cg; uint32_t vk; } keypad[] = {
        {0x52,0x60},{0x53,0x61},{0x54,0x62},{0x55,0x63},{0x56,0x64},
        {0x57,0x65},{0x58,0x66},{0x59,0x67},{0x5B,0x68},{0x5C,0x69},
        {0x43,0x6A},{0x45,0x6B},{0x4E,0x6D},{0x41,0x6E},{0x4B,0x6F},
    };
    for (const auto& m : keypad) if (m.cg == cgKey) return m.vk;

    // Numbers
    static const struct { int64_t cg; uint32_t vk; } nums[] = {
        {0x1D,'0'},{0x12,'1'},{0x13,'2'},{0x14,'3'},{0x15,'4'},
        {0x17,'5'},{0x16,'6'},{0x1A,'7'},{0x1C,'8'},{0x19,'9'},
    };
    for (const auto& m : nums) if (m.cg == cgKey) return m.vk;

    // Function keys (F1-F12): VK 0x70-0x7B
    static const struct { int64_t cg; uint32_t vk; } fkeys[] = {
        {0x7A,0x70},{0x78,0x71},{0x63,0x72},{0x76,0x73},{0x60,0x74},
        {0x61,0x75},{0x62,0x76},{0x64,0x77},{0x65,0x78},{0x6D,0x79},
        {0x67,0x7A},{0x6F,0x7B},
    };
    for (const auto& m : fkeys) if (m.cg == cgKey) return m.vk;

    // Arrow keys
    if (cgKey == 0x7E) return 0x26;  // Up
    if (cgKey == 0x7D) return 0x28;  // Down
    if (cgKey == 0x7B) return 0x25;  // Left
    if (cgKey == 0x7C) return 0x27;  // Right

    // Common keys
    if (cgKey == 0x31) return 0x20;  // Space
    if (cgKey == 0x24) return 0x0D;  // Return
    if (cgKey == 0x35) return 0x1B;  // Escape
    if (cgKey == 0x30) return 0x09;  // Tab

    return 0;  // Unknown
}

static uint32_t cgFlagsToMods(CGEventFlags flags)
{
    uint32_t mods = 0;
    if (flags & kCGEventFlagMaskControl)   mods |= HK_CTRL;
    if (flags & kCGEventFlagMaskAlternate) mods |= HK_ALT;
    if (flags & kCGEventFlagMaskShift)     mods |= HK_SHIFT;
    if (flags & kCGEventFlagMaskCommand)   mods |= HK_WIN;
    return mods;
}

// ─── CGEventTap callback ────────────────────────────────────────

static CGEventRef macEventTapCallback(
    CGEventTapProxy /*proxy*/, CGEventType type,
    CGEventRef event, void* refcon)
{
    // Let non-keydown events pass through
    if (type != kCGEventKeyDown)
        return event;

    auto* handler = static_cast<HotkeyHandler*>(refcon);
    if (!handler) return event;

    int64_t cgKeyCode = CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode);
    CGEventFlags cgFlags = CGEventGetFlags(event);

    uint32_t vk = cgKeyToVK(cgKeyCode);
    uint32_t mods = cgFlagsToMods(cgFlags);

    if (vk == 0) return event;  // Unknown key

    const bool repeat = CGEventGetIntegerValueField(event, kCGKeyboardEventAutorepeat) != 0;
    if (handler->macHandleKeyDown(mods, vk, repeat))
        return nullptr;  // Consumed — don't pass to other apps

    return event;  // Pass through
}

// ─── macHandleKeyDown (called by event tap callback) ────────────

bool HotkeyHandler::macHandleKeyDown(uint32_t mods, uint32_t vk, bool repeat)
{
    if (recording_ && !repeat) return acceptKey(mods, vk);

    // Match against registered bindings
    for (const auto& binding : bindings_) {
        if (binding.registered && binding.modifiers == mods && binding.virtualKey == vk) {
            if (!repeat) processHotkeyMessage(binding.nativeId);
            return true;
        }
    }
    return false;
}

// ─── Lifecycle ──────────────────────────────────────────────────

void HotkeyHandler::initialize()
{
    if (initialized_) return;

    // Check accessibility permission (required for CGEventTap).
    // AXIsProcessTrustedWithOptions with kAXTrustedCheckOptionPrompt=true
    // automatically shows the system "allow accessibility" dialog on first run.
    {
        const void* keys[]   = { kAXTrustedCheckOptionPrompt };
        const void* values[] = { kCFBooleanTrue };
        CFDictionaryRef opts = CFDictionaryCreate(
            kCFAllocatorDefault, keys, values, 1,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        bool trusted = AXIsProcessTrustedWithOptions(opts);
        CFRelease(opts);

        if (!trusted) {
            juce::Logger::writeToLog(
                "[HOTKEY] Accessibility permission not granted — "
                "global hotkeys disabled until permission is granted in "
                "System Settings > Privacy & Security > Accessibility");
        }
    }

    // Create a global event tap for key-down events
    CGEventMask mask = CGEventMaskBit(kCGEventKeyDown);
    CFMachPortRef tap = CGEventTapCreate(
        kCGSessionEventTap,
        kCGHeadInsertEventTap,
        kCGEventTapOptionDefault,  // Active tap (can consume events)
        mask,
        macEventTapCallback,
        this);

    if (!tap) {
        Log::warn("HOTKEY", "Failed to create event tap — hotkeys will not work");
        if (onError)
            onError("Hotkeys require Accessibility permission. "
                    "Grant in System Settings > Privacy > Accessibility.");
        initialized_ = true;  // Allow binding storage even without tap
        return;
    }

    // Add to main run loop (= JUCE message thread on macOS)
    CFRunLoopSourceRef src = CFMachPortCreateRunLoopSource(
        kCFAllocatorDefault, tap, 0);
    if (!src) {
        CFRelease(tap);
        if (onError) onError("Could not start global shortcuts. Restart DirectPipe to try again.");
        return;
    }
    CFRunLoopAddSource(CFRunLoopGetMain(), src, kCFRunLoopCommonModes);
    CGEventTapEnable(tap, true);

    eventTap_ = tap;
    runLoopSource_ = src;
    initialized_ = true;

    // Timer for re-enabling disabled tap
    startTimer(500);

    juce::Logger::writeToLog("[HOTKEY] macOS event tap initialized");
}

void HotkeyHandler::shutdown()
{
    stopTimer();
    stopRecording();
    unregisterAll();

    if (eventTap_) {
        auto* tap = static_cast<CFMachPortRef>(eventTap_);
        CGEventTapEnable(tap, false);  // 1. Disable tap first (stops callbacks)

        if (runLoopSource_) {
            auto* src = static_cast<CFRunLoopSourceRef>(runLoopSource_);
            CFRunLoopRemoveSource(CFRunLoopGetMain(), src, kCFRunLoopCommonModes);
            CFRelease(src);            // 2. Release source
            runLoopSource_ = nullptr;
        }

        CFRelease(tap);                // 3. Release port last
        eventTap_ = nullptr;
    }

    initialized_ = false;
}



void HotkeyHandler::timerCallback()
{
    // Re-enable event tap if system disabled it (timeout protection)
    if (eventTap_) {
        auto* tap = static_cast<CFMachPortRef>(eventTap_);
        if (!CGEventTapIsEnabled(tap)) {
            CGEventTapEnable(tap, true);
            juce::Logger::writeToLog("[HOTKEY] Re-enabled event tap");
        }
    }
}

#else
// ═══════════════════════════════════════════════════════════════
// Linux Stub
// ═══════════════════════════════════════════════════════════════

void HotkeyHandler::initialize()
{
    initialized_ = true;
#if JUCE_LINUX
    juce::Logger::writeToLog("[HOTKEY] Global hotkeys not supported on Linux — use MIDI, WebSocket, or HTTP instead");
#endif
}
void HotkeyHandler::shutdown() { stopRecording(); unregisterAll(); initialized_ = false; }
void HotkeyHandler::timerCallback() {}

#endif

// ═══════════════════════════════════════════════════════════════
// Common Implementation
// ═══════════════════════════════════════════════════════════════

namespace {
bool validMainKey(uint32_t vk)
{
    // Exclude mouse buttons, modifiers, IME processing and injected Unicode
    // placeholders. A modifier can be used with any supported main key.
    return vk >= 0x08 && vk <= 0xfe && !(vk >= 0x10 && vk <= 0x12)
        && vk != 0x5b && vk != 0x5c && !(vk >= 0xa0 && vk <= 0xa5)
        && vk != 0xe5 && vk != 0xe7;
}
} // namespace

bool HotkeyHandler::isAvailable() const
{
#if JUCE_WINDOWS
    return initialized_ && messageWindow_ != nullptr;
#elif JUCE_MAC
    return initialized_ && eventTap_ != nullptr;
#else
    return false;
#endif
}

bool HotkeyHandler::fail(const juce::String& reason)
{
    lastError_ = reason;
    juce::Logger::writeToLog("[HOTKEY] " + reason);
    return false;
}

bool HotkeyHandler::activate(HotkeyBinding& candidate)
{
    lastError_.clear();
    if (!isAvailable()) return fail("Global shortcuts are unavailable in this window.");
    if (!validMainKey(candidate.virtualKey) || (candidate.modifiers & ~0x0fu) != 0)
        return fail("Choose a regular key, with or without modifiers.");
    const auto name = juce::String::fromUTF8(candidate.displayName.c_str());
    for (const auto& binding : bindings_)
        if (binding.id != candidate.id && binding.registered
            && binding.modifiers == candidate.modifiers && binding.virtualKey == candidate.virtualKey)
            return fail(name + " is already assigned in DirectPipe. Choose another key.");
#if JUCE_WINDOWS
    if (candidate.virtualKey == VK_F12)
        return fail("Windows reserves F12. Choose another key.");
    // Register under a free ID so the old shortcut stays live through both
    // OS registration and the atomic configuration write. IDs are per HWND.
    for (int attempt = 0; attempt < 0xbfff; ++attempt) {
        const int next = nextNativeId_;
        nextNativeId_ = next == 0xbfff ? 1 : next + 1;
        if (std::none_of(bindings_.begin(), bindings_.end(), [next](const HotkeyBinding& item) {
                return item.registered && item.nativeId == next;
            })) {
            candidate.nativeId = next;
            break;
        }
    }
    if (candidate.nativeId == 0) return fail("No free shortcut IDs. Remove an unused shortcut.");
    if (!RegisterHotKey(messageWindow_, candidate.nativeId,
                        candidate.modifiers | MOD_NOREPEAT, candidate.virtualKey)) {
        const auto code = GetLastError();
        if (code == ERROR_HOTKEY_ALREADY_REGISTERED)
            return fail(name + " is in use by another app or Windows. Choose another key.");
        return fail("Windows could not register " + name + " (error " + juce::String(static_cast<int>(code)) + ").");
    }
#else
    candidate.nativeId = candidate.id;
#endif
    candidate.registered = true;
    return true;
}

void HotkeyHandler::release(const HotkeyBinding& binding)
{
#if JUCE_WINDOWS
    if (binding.registered && messageWindow_)
        UnregisterHotKey(messageWindow_, binding.nativeId);
#else
    juce::ignoreUnused(binding);
#endif
}

bool HotkeyHandler::persistEdit(const Persist& persist)
{
    lastError_.clear();
    return !persist || persist() || fail("Could not save shortcuts. Check folder access and disk space.");
}

bool HotkeyHandler::registerHotkey(uint32_t modifiers, uint32_t virtualKey,
                                    const ActionEvent& action, const std::string& displayName, Persist persist)
{
    HotkeyBinding candidate{nextId_++, 0, modifiers, virtualKey, action, displayName, false};
    if (!activate(candidate)) return false;
    bindings_.push_back(candidate);
    if (!persistEdit(persist)) {
        bindings_.pop_back();
        release(candidate);
        return false;
    }
    juce::Logger::writeToLog("[HOTKEY] Registered: " + juce::String::fromUTF8(displayName.c_str()));
    return true;
}

bool HotkeyHandler::updateHotkey(int id, uint32_t modifiers, uint32_t key,
                                  const std::string& displayName, Persist persist)
{
    auto it = std::find_if(bindings_.begin(), bindings_.end(),
                           [id](const HotkeyBinding& item) { return item.id == id; });
    if (it == bindings_.end()) return fail("The shortcut list changed. Select a row again.");
    if (it->registered && it->modifiers == modifiers && it->virtualKey == key) {
        lastError_.clear();
        return true;
    }
    HotkeyBinding candidate{id, 0, modifiers, key, it->action, displayName, false};
    if (!activate(candidate)) return false;
    const auto previous = *it;
    *it = candidate;
    if (!persistEdit(persist)) {
        *it = previous;
        release(candidate);
        return false;
    }
    release(previous);
    return true;
}

bool HotkeyHandler::unregisterHotkey(int id, Persist persist)
{
    auto it = std::find_if(bindings_.begin(), bindings_.end(),
                           [id](const HotkeyBinding& item) { return item.id == id; });
    if (it == bindings_.end()) return fail("The shortcut list changed. Select a row again.");
    const auto previous = *it;
    const auto pos = bindings_.erase(it);
    if (!persistEdit(persist)) {
        bindings_.insert(pos, previous);
        return false;
    }
    release(previous);
    return true;
}

void HotkeyHandler::unregisterAll()
{
    stopRecording();
    for (const auto& binding : bindings_) release(binding);
    bindings_.clear();
}

void HotkeyHandler::processHotkeyMessage(int nativeId)
{
    for (const auto& binding : bindings_) {
        if (binding.registered && binding.nativeId == nativeId) {
            // A chord we already own arrives as WM_HOTKEY instead of a local
            // key-down. Never toggle a live mute, recording or preset by editing.
            if (recording_) {
                acceptKey(binding.modifiers, binding.virtualKey);
                return;
            }
            const auto action = binding.action;
            juce::Logger::writeToLog("[HOTKEY] Triggered: " + juce::String::fromUTF8(binding.displayName.c_str()));
            dispatcher_.dispatch(action);
            return;
        }
    }
}

void HotkeyHandler::loadFromMappings(const std::vector<HotkeyMapping>& mappings)
{
    unregisterAll();
    int inactive = 0;
    for (const auto& m : mappings) {
        const auto name = m.displayName.empty() ? keyToString(m.modifiers, m.virtualKey) : m.displayName;
        HotkeyBinding item{nextId_++, 0, m.modifiers, m.virtualKey, m.action, name, false};
        if (isAvailable() && !activate(item)) ++inactive;
        // A shortcut can be busy only for this launch. Keep its mapping and
        // list position when subsequent hotkey or MIDI edits save the file.
        bindings_.push_back(std::move(item));
    }
    if (inactive > 0 && onError)
        onError("Some shortcuts are unavailable. Check Controls > Hotkeys.");
}

std::vector<HotkeyMapping> HotkeyHandler::exportMappings() const
{
    std::vector<HotkeyMapping> mappings;
    for (const auto& b : bindings_) {
        HotkeyMapping m;
        m.modifiers = b.modifiers;
        m.virtualKey = b.virtualKey;
        m.action = b.action;
        m.displayName = b.displayName;
        mappings.push_back(m);
    }
    return mappings;
}

bool HotkeyHandler::moveBinding(int fromIndex, int toIndex, Persist persist)
{
    const int size = static_cast<int>(bindings_.size());
    if (!juce::isPositiveAndBelow(fromIndex, size) || !juce::isPositiveAndBelow(toIndex, size))
        return fail("The shortcut list changed. Select a row again.");
    if (fromIndex == toIndex) return true;
    auto move = [this](int from, int to) {
        const auto item = bindings_[static_cast<size_t>(from)];
        bindings_.erase(bindings_.begin() + from);
        bindings_.insert(bindings_.begin() + to, item);
    };
    move(fromIndex, toIndex);
    if (persistEdit(persist)) return true;
    move(toIndex, fromIndex);
    return false;
}

bool HotkeyHandler::startRecording(juce::Component& owner, Capture callback)
{
    stopRecording();
    if (!isAvailable() || !callback) return fail("Shortcut capture is unavailable in this window.");
    if (!owner.isShowing() || !owner.hasKeyboardFocus(false) || !owner.getPeer())
        return fail("Focus the Hotkeys tab and try again.");
#if JUCE_WINDOWS
    auto window = static_cast<HWND>(owner.getPeer()->getNativeHandle());
    const auto context = reinterpret_cast<DWORD_PTR>(this);
    if (!window || !SetWindowSubclass(window, captureProc, context, context))
        return fail("Windows could not start shortcut capture.");
    captureWindow_ = window;
#endif
    lastError_.clear();
    recordingOwner_ = &owner;
    recordCallback_ = std::move(callback);
    recording_ = true;
    return true;
}

bool HotkeyHandler::acceptKey(uint32_t modifiers, uint32_t vk)
{
    if (!recording_) return false;
    auto* owner = recordingOwner_.getComponent();
    if (!owner || !owner->isShowing() || !owner->hasKeyboardFocus(false)
        || !juce::Process::isForegroundProcess() || owner->isCurrentlyBlockedByAnotherModalComponent()) {
        stopRecording();
        return false;
    }
    if (!validMainKey(vk)) return false;
    if (modifiers == 0 && vk == 0x1b) {
        stopRecording();
        return true;
    }
    // Waiting for Use key. Another shortcut must not fire a live action
    // or change the preview before the user confirms the displayed key.
    if (!recordCallback_) return true;
    auto cb = std::move(recordCallback_);
    recordCallback_ = nullptr;
    if (modifiers != 0) stopRecording();
    cb(modifiers, vk, keyToString(modifiers, vk));
    return true;
}

void HotkeyHandler::stopRecording()
{
#if JUCE_WINDOWS
    if (captureWindow_) {
        RemoveWindowSubclass(captureWindow_, captureProc, reinterpret_cast<UINT_PTR>(this));
        captureWindow_ = nullptr;
    }
#endif
    recording_ = false;
    recordingOwner_ = nullptr;
    recordCallback_ = nullptr;
}

std::string HotkeyHandler::keyToString(uint32_t modifiers, uint32_t virtualKey)
{
    std::string result;
#if JUCE_MAC
    // macOS convention: ⌃ Control, ⌥ Option, ⇧ Shift, ⌘ Command
    // HK_WIN maps to Command key (kCGEventFlagMaskCommand)
    if (modifiers & HK_CTRL)  result += "\xe2\x8c\x83";  // ⌃
    if (modifiers & HK_ALT)   result += "\xe2\x8c\xa5";  // ⌥
    if (modifiers & HK_SHIFT) result += "\xe2\x87\xa7";  // ⇧
    if (modifiers & HK_WIN)   result += "\xe2\x8c\x98";  // ⌘
#else
    if (modifiers & HK_CTRL)  result += "Ctrl+";
    if (modifiers & HK_ALT)   result += "Alt+";
    if (modifiers & HK_SHIFT) result += "Shift+";
    if (modifiers & HK_WIN)   result += "Win+";
#endif

    // Common VK codes
    if (virtualKey >= '0' && virtualKey <= '9') {
        result += static_cast<char>(virtualKey);
    } else if (virtualKey >= 'A' && virtualKey <= 'Z') {
        result += static_cast<char>(virtualKey);
    } else if (virtualKey >= 0x70 && virtualKey <= 0x87) {
        result += "F" + std::to_string(virtualKey - 0x70 + 1);
    } else if (virtualKey >= 0x60 && virtualKey <= 0x69) {
        result += "Num " + std::to_string(virtualKey - 0x60);
    } else if (virtualKey == 0x26) {
        result += "Up";
    } else if (virtualKey == 0x28) {
        result += "Down";
    } else if (virtualKey == 0x25) {
        result += "Left";
    } else if (virtualKey == 0x27) {
        result += "Right";
    } else {
        static constexpr struct { uint32_t code; const char* label; } names[] = {
            {0x08, "Backspace"}, {0x09, "Tab"}, {0x0d, "Enter"}, {0x13, "Pause"},
            {0x14, "Caps Lock"}, {0x1b, "Esc"}, {0x20, "Space"}, {0x21, "Page Up"},
            {0x22, "Page Down"}, {0x23, "End"}, {0x24, "Home"}, {0x2c, "Print Screen"},
            {0x2d, "Insert"}, {0x2e, "Delete"}, {0x6a, "Num *"}, {0x6b, "Num +"},
            {0x6d, "Num -"}, {0x6e, "Num ."}, {0x6f, "Num /"}, {0x90, "Num Lock"},
            {0x91, "Scroll Lock"}
        };
        for (const auto& k : names)
            if (virtualKey == k.code) return result + k.label;
#if JUCE_WINDOWS
        WCHAR buffer[64]{};
        const auto scan = MapVirtualKeyW(virtualKey, MAPVK_VK_TO_VSC);
        if (scan && GetKeyNameTextW(static_cast<LONG>(scan << 16), buffer, 64) > 0)
            return result + juce::String(buffer).toStdString();
#endif
        result += "0x" + juce::String::toHexString(static_cast<int>(virtualKey)).toStdString();
    }

    return result;
}

} // namespace directpipe
