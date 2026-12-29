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
 * @file SettingsExporter.h
 * @brief Export/import all DirectPipe settings as a single JSON file
 */
#pragma once

#include <JuceHeader.h>
#include "PresetManager.h"
#include "../Control/ControlMapping.h"
#include <functional>
#include <memory>

namespace directpipe {

/**
 * @brief Exports and restores settings-only and full application backups.
 *
 * Settings-only .dpbackup files contain audio, output/monitor, and control
 * mappings but exclude the VST chain and quick slots. Full .dpfullbackup files
 * also contain the recording folder, VST chain, and A-E + Auto slots; full
 * restores use the transactional asynchronous path while a stable runtime is held.
 */
class SettingsExporter {
public:
    /** Per-restore feedback. Contains safe labels and advice, never backup payloads. */
    struct RestoreDiagnostics {
        juce::String stage;
        juce::String reason;
        juce::String nextCheck;
        bool rollbackIncomplete = false;

        void clear();
        bool fail(const juce::String& failedStage, const juce::String& safeReason,
                  const juce::String& check);
        void markRollbackIncomplete();
        juce::String message() const;
    };

    /** Export settings only (audio, output, controls). No VST chain or slots. */
    static juce::String exportAll(PresetManager& presetManager,
                                   ControlMappingStore& controlStore);

    /** Import settings only. VST chain and slots are left untouched. */
    static bool importAll(const juce::String& json,
                          PresetManager& presetManager,
                          ControlMappingStore& controlStore,
                          RestoreDiagnostics* diagnostics = nullptr);

    /** Export everything: settings + VST chain + all preset slots.
     *  runtimeStateIsStable must be false while a slot is loading, a partial
     *  chain is active, or the VST chain is otherwise being replaced. */
    static juce::String exportFullBackup(PresetManager& presetManager,
                                           ControlMappingStore& controlStore,
                                           bool runtimeStateIsStable);

    /** Legacy synchronous restore for backups without a plugins property.
     *  Full backups containing a VST chain must use importFullBackupAsync().
     *  runtimeStateIsStableBeforeRestore must only be true after the caller has
     *  exclusively claimed the load operation and verified that no partial or
     *  unstable VST-chain transition is active. */
    static bool importFullBackup(const juce::String& json,
                                  PresetManager& presetManager,
                                  ControlMappingStore& controlStore,
                                  bool runtimeStateIsStableBeforeRestore,
                                  RestoreDiagnostics* diagnostics = nullptr);

    /** Transactional full restore. The VST chain remains live until all target
     *  processors are ready and disk/control changes can be committed. */
    static void importFullBackupAsync(
        const juce::String& json,
        PresetManager& presetManager,
        ControlMappingStore& controlStore,
        bool runtimeStateIsStableBeforeRestore,
        std::function<void(bool)> onComplete,
        std::shared_ptr<RestoreDiagnostics> diagnostics = {});

    /** Returns the platform string for the current OS ("windows", "macos", "linux"). */
    static juce::String getCurrentPlatform();

    /** Returns the platform string stored in a backup JSON, or empty if not present. */
    static juce::String getBackupPlatform(const juce::String& json);

    /** Returns true if the backup was created on the same OS as the current one.
     *  Also returns true if the backup has no platform field (legacy format). */
    static bool isPlatformCompatible(const juce::String& json);

    static constexpr const char* kFileExtension = ".dpbackup";
    static constexpr const char* kFullBackupExtension = ".dpfullbackup";

    // ── FileChooser dialog helpers (async, with platform compatibility check) ──
    // Callbacks must be SafePointer-guarded by the caller for async safety.

    /** Show async save FileChooser. exporter() returns JSON to write. */
    static void showSaveDialog(const juce::String& defaultFilename,
                                const juce::String& filter,
                                const juce::String& extension,
                                std::function<juce::String()> exporter);

    /** Show async load FileChooser with platform check. importer(json) returns success. */
    static void showLoadDialog(const juce::String& filter,
                                std::function<bool(const juce::String& json)> importer,
                                std::shared_ptr<RestoreDiagnostics> diagnostics = {});

    /** Validate a full backup and describe all proposed changes without writing files. */
    static bool describeFullRestore(const juce::String& json, juce::String& message,
                                    RestoreDiagnostics& diagnostics);

    /** Confirm a full restore before claiming the live graph or touching settings. */
    static void showLoadDialogAsync(
        const juce::String& filter,
        std::function<void(const juce::String& json,
                           std::function<void(bool)> onComplete)> importer,
        std::shared_ptr<RestoreDiagnostics> diagnostics = {});
};

} // namespace directpipe
