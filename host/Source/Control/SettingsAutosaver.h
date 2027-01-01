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
 * @file SettingsAutosaver.h
 * @brief Dirty-flag auto-save with 1-second debounce timer.
 *
 * Owns the settings persistence lifecycle: markDirty() / tick() / saveNow().
 * tick() is called every 30Hz timer tick from MainComponent.
 */
#pragma once

#include <JuceHeader.h>
#include "../Audio/AudioEngine.h"
#include <atomic>
#include <functional>
#include <memory>
#include <optional>

namespace directpipe {

class PresetManager;

class SettingsAutosaver {
public:
    SettingsAutosaver(PresetManager& presetMgr, AudioEngine& engine,
                      std::atomic<bool>& loadingSlot,
                      std::atomic<bool>& partialLoad);
    ~SettingsAutosaver();

    /** Mark settings dirty — save will happen ~1s later. */
    void markDirty();

    /** Call every timer tick (~30Hz). Handles debounce countdown and triggers save. */
    void tick();

    /** Immediate save (called from destructor or explicit flush).
     *  @return true if saved or a temporary preview requires no writes. */
    bool saveNow();

    /**
     * Persist current non-plugin settings during shutdown even when an
     * in-flight chain transition makes saveNow() unsafe.
     *
     * A complete persisted plugin chain is merged when available. Otherwise a
     * separate recovery sidecar is written; the main preset is never replaced
     * by an incomplete chain. A pending settings import may persist only
     * additional local panic or input mute requests to the sidecar.
     */
    [[nodiscard]] bool flushForShutdown();

    /** Recovery sidecar when shutdown or idle audio cannot safely update the full preset. */
    static juce::File getShutdownRecoveryFile();

    /** Remove the recovery sidecar and its atomic-write siblings (Factory Reset). */
    [[nodiscard]] static bool deleteShutdownRecoveryFiles();

    /** Load settings from auto-save file.
     *  Calls onPostLoad after loading (for UI refresh). */
    void loadFromFile();

    /** Only the isolated, empty recovery window can be usable without audio.
        Normal startup still requires a prepared graph to acknowledge an update. */
    enum class StartupState { incomplete, ready, recoveryOffline };
    StartupState startupState(bool isolatedRecovery) const;

    /** Message-thread entry point for Load Preset. A rejected request starts
        no UI transition. An accepted request completes exactly once while alive. */
    ActionResult loadUserPresetAsync(const juce::File& file, std::function<void()> onStarted,
                                     std::function<void(bool)> onComplete, bool skipInvalidMicHold = false);

    /** Explicit recovery copy, also required before replacing an unreadable startup. */
    juce::Result saveRecoveryCopy();
    const juce::File& getRecoveryCopy() const { return recoveryCopy_; }

    // ── Callbacks (set by MainComponent) ──

    /** Called after settings are loaded for UI refresh. */
    std::function<void()> onPostLoad;

    /** Show the window after preload, or immediately if startup needs recovery. */
    std::function<void()> onShowWindow;

    /** Restore panic mute state after loading. */
    std::function<void()> onRestorePanicMute;

    /** Flush pending logs after loading. */
    std::function<void()> onFlushLogs;

private:
    void protectStartupOutputs();

    // Persists controls/app preferences without serializing a transitional
    // chain. Caller decides whether a complete-chain save remains pending.
    bool persistNonPluginSettings(const juce::String& context);

    PresetManager& presetMgr_;
    AudioEngine& engine_;
    std::atomic<bool>& loadingSlot_;
    std::atomic<bool>& partialLoad_;

    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);  // [callAsync lifetime guard]

    // Slot selection and the settings recovery transaction have independent lifetimes.
    juce::File recoveryCopy_;
    std::optional<AudioEngine::ScopedSettingsMute> retryMute_;
    bool dirty_ = false;
    int cooldown_ = 0;      // ticks remaining before save (at 30Hz)
    int deferCount_ = 0;    // consecutive transitional-state deferrals

    // A partial load may have no complete persisted chain to merge yet. Keep
    // the dirty state pending, but avoid retrying and logging every 10 ticks.
    static constexpr int kMissingChainInitialRetryTicks = 150; // 5s
    static constexpr int kMissingChainMaxRetryTicks = 900;     // 30s
    bool waitingForCompletePluginChain_ = false;
    bool missingCompletePluginChainLogged_ = false;
    bool lastSaveDeferredForMissingChain_ = false;
    int missingChainRetryTicks_ = kMissingChainInitialRetryTicks;

    static constexpr int kMaxDeferCount = 50;  // report prolonged transition after ~15s

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsAutosaver)
};

} // namespace directpipe
