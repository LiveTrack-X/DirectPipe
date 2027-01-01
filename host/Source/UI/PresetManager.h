// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025-2026 LiveTrack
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
 * @file PresetManager.h
 * @brief Preset save/load management
 */
#pragma once

#include <JuceHeader.h>
#include <array>
#include <optional>
#include "../Audio/AudioEngine.h"
#include "../Audio/PluginPreloadCache.h"

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
class PresetManagerTest_CacheHitDuplicatePluginsConsumesFreshStateByIndex_Test;
class PresetManagerTest_CacheRejectsSameNamePathWithDifferentDescription_Test;
#endif

namespace directpipe {

/**
 * @brief Manages saving and loading of DirectPipe presets.
 *
 * Presets include:
 * - Input device settings
 * - VST plugin chain (plugins, order, bypass state)
 * - Output volume and enable states
 * - Buffer size and sample rate
 */
class PresetManager {
public:
    explicit PresetManager(AudioEngine& engine);
    ~PresetManager() { alive_->store(false); }

    /**
     * @brief Save current settings to a preset file.
     * @param file Target file path.
     * @return true if saved successfully.
     */
    bool savePreset(const juce::File& file);

    /**
     * @brief Load settings from a preset file.
     * @param file Source file path.
     * @return true if loaded successfully.
     */
    bool loadPreset(const juce::File& file);

    /** Validate preset structure without changing runtime state. */
    bool isPresetFileStructurallyValid(const juce::File& file);

    /** Validate serialized preset JSON without changing runtime state. */
    static bool isPresetJSONStructurallyValid(const juce::String& json);

    /** Validate a quick-slot/chain JSON object (the plugins array is required). */
    static bool isChainJSONStructurallyValid(const juce::String& json);

    /** Do not coerce malformed mute or routing flags to false during load. */
    static bool hasValidSafetyFlags(const juce::DynamicObject& root);
    static constexpr int kUnknownChannelLayoutValidationLimit = 256;

    enum class BackupPolicy { repairPrimary, readOnly };
    /** Return the first valid primary or backup. Metadata discovery must use
        readOnly so simply opening the window cannot replace a damaged file. */
    static juce::String loadPresetJSONWithBackupFallback(
        const juce::File& file, bool requirePluginChain = false,
        BackupPolicy policy = BackupPolicy::repairPrimary, juce::File* source = nullptr);

    /**
     * @brief Get the default presets directory.
     */
    static juce::File getPresetsDirectory();

    /**
     * @brief Get the auto-save settings file path.
     */
    static juce::File getAutoSaveFile();

    /**
     * @brief Get list of available preset files.
     */
    juce::Array<juce::File> getAvailablePresets();

    /**
     * @brief Export current settings as JSON string.
     */
    juce::String exportToJSON(bool includeLocalState = false);

    /** Imports spanning several files must wait for the last successful write
        before latching a new emergency stop. Only the user may release one. */
    struct PendingPanic {
        bool requested = false;
        bool keepManualOutputMute = false;
    };
    void commitImportedPanic(PendingPanic pending);

    bool importFromJSON(const juce::String& json, VSTChain::RecoveryPlan* recovery = nullptr,
                        PendingPanic* deferPanic = nullptr);

    /** Load an interactive preset without replacing the live chain until every
     *  target processor is ready. */
    void loadPresetAsync(const juce::File& file,
                         std::function<void(bool)> onComplete);

    /**
     * Apply non-chain settings, prepare the complete target chain, then run an
     * optional external commit immediately before the staged graph swap.
     * Failure rolls back non-chain settings and any external state while the
     * previous live chain remains installed.
     */
    void importFromJSONTransactionalAsync(
        const juce::String& json,
        std::function<bool()> beforeChainCommit,
        std::function<bool()> rollbackExternalState,
        std::function<void(bool)> onComplete);

    // Quick slots A..E (0..4) plus the separately presented Auto slot (5).

    static constexpr int kNumSlots = 6;  // A-E (0-4) + Auto (5)

    /**
     * @brief Save current state to a quick slot (chain only).
     * @param slotIndex 0..4 (A..E), or 5 (Auto).
     */
    bool saveSlot(int slotIndex);

    /**
     * @brief Load state from a quick slot (chain only, preserves audio/output settings).
     * @param slotIndex 0..4 (A..E), or 5 (Auto).
     * @param loadedPlugins Optional copy of the exact slot entries used for a startup snapshot.
     * @return true if slot existed and loaded successfully.
     */
    bool loadSlot(int slotIndex, VSTChain::RecoveryPlan* recovery = nullptr,
                  juce::var* loadedPlugins = nullptr);

    /** @brief Export only the VST chain as JSON. */
    juce::String exportChainToJSON();

    /** @brief Import only the VST chain from JSON (preserves audio/output settings). */
    bool importChainFromJSON(const juce::String& json, VSTChain::RecoveryPlan* recovery = nullptr);

    /**
     * @brief Load a slot through same-chain restore, a preload hit, or BG preparation.
     * State restoration and commit run synchronously on the message thread under
     * scoped render suspension; async construction does not make commit nonblocking.
     * @param slotIndex 0..4 (A..E), or 5 (Auto).
     * @param onComplete Called on message thread when done (bool = success).
     */
    void loadSlotAsync(int slotIndex, std::function<void(bool)> onComplete);

    /**
     * @brief Copy one slot's data to another slot (file copy).
     * @param fromSlot Source slot index (0..5; Auto is 5).
     * @param toSlot Destination slot index (0..5; Auto is 5).
     * @return true if copied successfully.
     */
    bool copySlot(int fromSlot, int toSlot);

    /**
     * @brief Delete a slot's saved data.
     * @param slotIndex 0..4 (A..E), or 5 (Auto).
     * @return true if deleted successfully.
     */
    bool deleteSlot(int slotIndex);

    /**
     * @brief Check if a slot has saved data.
     */
    bool isSlotOccupied(int slotIndex) const;

    /**
     * @brief Get the active slot index (-1 if none).
     */
    int getActiveSlot() const { return activeSlot_; }

    /**
     * @brief Set the active slot index (for selecting empty slots).
     */
    void setActiveSlot(int slotIndex);

    /**
     * @brief Get slot label character ('A'..'E', '*' for Auto slot 5).
     */
    static char slotLabel(int slotIndex) {
        if (slotIndex == 5) return '*';  // Auto slot
        return 'A' + static_cast<char>(slotIndex);
    }

    /** @brief Format a slot index for diagnostic logs. */
    static juce::String formatSlotForLog(int slotIndex);

    /**
     * @brief Get user-defined slot name (empty if not set).
     */
    juce::String getSlotName(int slotIndex) const;

    /**
     * @brief Set user-defined slot name for a slot.
     */
    bool setSlotName(int slotIndex, const juce::String& name);

    /**
     * @brief Get display label for slot button (e.g. "A" or "A|Game").
     */
    juce::String getSlotDisplayName(int slotIndex) const;

    /**
     * @brief Load all slot names from slot files (called at startup).
     */
    void loadSlotNames();

    /** Discovery and recovery use readOnly to avoid migrating a legacy family. */
    static juce::File getSlotFile(int slotIndex, BackupPolicy policy = BackupPolicy::repairPrimary);

    /**
     * @brief Export a single slot to a user-chosen file.
     */
    bool exportSlot(int slotIndex);

    /**
     * @brief Import a slot from a user-chosen file.
     */
    void importSlot(int slotIndex, std::function<void(bool)> onComplete = nullptr);

    /** Import from an already selected file. Exposed separately so the
     *  destructive active-slot path can be regression-tested. */
    bool importSlotFromFile(int slotIndex, const juce::File& sourceFile);

    /** Prepare external replacement plug-ins before committing an active-slot
     *  import. Built-ins/state are staged during the guarded graph swap; file
     *  changes are rolled back if that swap fails. */
    void importSlotFromFileAsync(int slotIndex, const juce::File& sourceFile,
                                 std::function<void(bool)> onComplete);

    /** Copy onto the active slot using the same prepare/commit/swap transaction
     *  as active-slot import. */
    void copySlotToActiveAsync(int fromSlot, int toSlot,
                               std::function<void(bool)> onComplete);

    /**
     * @brief Queue occupied slots for preloading, with the active slot last.
     * Called after a slot is loaded or at app startup.
     */
    void triggerPreload(std::function<void()> onComplete = nullptr);

    /** @brief Cancel pending preloads on a rate or block size change. Reuse checks both values. */
    void invalidatePreloadCache();

    /** @brief Drop all cached plugin instances immediately after destructive slot changes. */
    void clearPreloadCache();

    /** @brief Clear in-memory slot occupancy, names, active slot, and preload cache. */
    void clearRuntimeSlotState();

    /** @brief Refresh slot occupancy cache from filesystem. */
    void refreshSlotOccupancy() { refreshSlotOccupancyCache(); }

    /** @brief Get the preload cache (for shutdown cleanup). */
    PluginPreloadCache& getPreloadCache() { return preloadCache_; }

    using RecoveryPlan = VSTChain::RecoveryPlan;

    std::function<void(RecoveryPlan)> onRecoveryAvailable;
    void loadTemporaryChain(RecoveryPlan plan, std::function<void(bool)> onComplete);
    bool isTemporaryChain() const { return temporaryChain_; }

    /** A slot is an effects preview while startup settings are unresolved.
        Only a complete settings restore may re-enable persistence. */
    bool isStartupProtected() const { return startupProtected_; }

    /** Optional hook for exporting app-level settings not owned by PresetManager. */
    std::function<void(juce::DynamicObject& root)> onExportAppSettings;

    /** Optional hook for importing app-level settings not owned by PresetManager. */
    std::function<bool(const juce::DynamicObject& root)> onImportAppSettings;

    /** Reports best-effort device/output restore failures that do not make the
     *  serialized preset structurally invalid. */
    std::function<void(const juce::String& message)> onImportWarning;

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    static juce::String selectAsioRestoreDeviceForTest(const juce::String& inputDevice,
                                                       const juce::String& outputDevice);
    static bool isAsioRestoreDeviceActiveForTest(
        const juce::String& restoredAsioDevice,
        const juce::AudioDeviceManager::AudioDeviceSetup& setup);
    static juce::BigInteger migrateLegacyMonoChannelMaskForTest(
        juce::BigInteger mask, int maxChannels);
    void configureChannelMaskRestoreForTest(
        int reportedInputChannels,
        int reportedOutputChannels,
        const juce::BigInteger& currentInputChannels,
        const juce::BigInteger& currentOutputChannels,
        std::function<ActionResult(
            const juce::AudioDeviceManager::AudioDeviceSetup&,
            const juce::String&)> applySetup);
#endif

private:
#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    friend class ::PresetManagerTest_CacheHitDuplicatePluginsConsumesFreshStateByIndex_Test;
    friend class ::PresetManagerTest_CacheRejectsSameNamePathWithDifferentDescription_Test;
#endif

    struct TargetPlugin {
        juce::String name, path;
        juce::PluginDescription desc;
        bool hasDesc = false;
        bool bypassed = false;
        juce::MemoryBlock stateData;
        bool hasState = false;
        PluginSlot::Type type = PluginSlot::Type::VST;  ///< Built-in or VST
        std::shared_ptr<juce::PluginDescription> pendingDescription;
    };

    static std::vector<TargetPlugin> parseTargetPlugins(const juce::Array<juce::var>* pluginsArray);
    static bool isStructurallyValidPresetRoot(juce::DynamicObject* root);
    static std::vector<TargetPlugin> parseSlotFile(int slotIndex);
    bool resolveForLoad(std::vector<TargetPlugin>& targets);
    static bool resolveTargets(std::vector<TargetPlugin>& targets, VSTChain& chain,
                               bool synchronous = false, juce::StringArray* problems = nullptr);
    static bool isSameChain(const std::vector<TargetPlugin>& targets, VSTChain& chain);
    static bool loadedChainMatchesTargets(const std::vector<TargetPlugin>& targets,
                                          VSTChain& chain,
                                          const char* context);
    static juce::String selectAsioRestoreDevice(const juce::String& inputDevice,
                                                const juce::String& outputDevice);
    static bool isAsioRestoreDeviceActive(
        const juce::String& restoredAsioDevice,
        const juce::AudioDeviceManager::AudioDeviceSetup& setup);
    static bool cachedSlotMatchesTargets(const PluginPreloadCache::CachedSlot& cached,
                                          const std::vector<TargetPlugin>& targets);
    static std::vector<VSTChain::PreloadedPlugin> buildPreloadedPluginsFromCache(
        PluginPreloadCache::CachedSlot& cached,
        std::vector<TargetPlugin>& freshTargets);
    std::vector<VSTChain::PluginLoadRequest> buildLoadRequests(
        std::vector<TargetPlugin> targets);
    void applyActiveSlotTransactionAsync(int slotIndex, juce::String json,
                                         bool deleteDestination,
                                         std::function<void(bool)> onComplete);
    static void applyFastPath(const std::vector<TargetPlugin>& targets, VSTChain& chain);

    AudioEngine& engine_;
    // Member ownership releases the guard even when an async callback is abandoned.
    std::optional<AudioEngine::ScopedSettingsMute> transactionMute_;
    friend class SettingsAutosaver;
    bool startupProtected_ = false;
    bool temporaryChain_ = false;
    int activeSlot_ = -1;
    void setActiveSlotInternal(int slotIndex, const char* reason);

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    bool channelMaskRestoreOverrideEnabledForTest_ = false;
    int reportedInputChannelsForTest_ = 0;
    int reportedOutputChannelsForTest_ = 0;
    juce::BigInteger currentInputChannelsForTest_;
    juce::BigInteger currentOutputChannelsForTest_;
    std::function<ActionResult(
        const juce::AudioDeviceManager::AudioDeviceSetup&,
        const juce::String&)> applyChannelMaskSetupForTest_;
#endif

    // Cached slot occupancy (avoids filesystem queries in hot paths like NextPreset)
    std::array<bool, kNumSlots> slotOccupiedCache_{};
    void refreshSlotOccupancyCache();

    // Slot names (user-defined, persisted in slot files)
    std::array<juce::String, kNumSlots> slotNames_{};
    bool querySlotOccupied(int slotIndex) const;  ///< Filesystem query (no cache)

    // Lifetime guard for callAsync lambdas (replaceChainAsync completion)
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);

    PluginPreloadCache preloadCache_;
    std::atomic<bool> suppressPreload_{false};  ///< Suppress deferred triggerPreload during async load

    static constexpr const char* kPresetExtension = ".dppreset";
};

} // namespace directpipe
