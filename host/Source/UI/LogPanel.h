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
 * @file LogPanel.h
 * @brief Real-time log viewer with export and maintenance (clear) actions
 */
#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <fstream>

namespace directpipe {

/**
 * @brief Thread-safe logger sink that captures juce::Logger output
 *        from any thread into a ring buffer drained on the message thread.
 *        Uses a mutex for multi-producer safety (logMessage called from many threads).
 *        Also writes all log messages to directpipe.log on disk for crash diagnosis.
 */
class DirectPipeLogger : public juce::Logger {
public:
    DirectPipeLogger();
    ~DirectPipeLogger() override;

    void logMessage(const juce::String& message) override;

    /** Drain pending entries. Call from message thread only. Returns count drained. */
    int drain(juce::StringArray& out);

    /** Discard all pending entries. */
    void clearPending();

    /** Get the log file path (for user reference). */
    juce::File getLogFile() const { return logFile_; }

private:
    static constexpr int kMaxPending = 512;
    juce::String pendingBuf_[kMaxPending];
    std::atomic<uint32_t> writeIdx_{0};
    std::atomic<uint32_t> readIdx_{0};
    std::mutex writeMutex_;  ///< Protects multi-producer writes (MPSC safety)
    juce::Logger* previousLogger_ = nullptr;

    // File logging for crash diagnosis
    juce::File logFile_;
    std::ofstream logStream_;
};

/**
 * @brief Log viewer tab: real-time log display, export, and maintenance actions.
 */
class LogPanel : public juce::Component {
public:
    explicit LogPanel(bool recoverySession);
    ~LogPanel() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;

    /** Call from MainComponent::timerCallback() at 30Hz. */
    void flushPendingLogs();
    void setAutoStartEnabled(bool enabled);
    void setStartMinimizedToTrayEnabled(bool enabled);
    bool isStartMinimizedToTrayEnabled() const;

    /** Wired by MainComponent: called after Reset Settings deletes config files. */
    /** Allow the host to preserve protected originals after confirmation and before deletion. */
    std::function<bool()> onBeforePresetDeletion;
    std::function<void()> onResetSettings;
    std::function<void()> onSaveSettings;
    std::function<void()> onLoadSettings;
    std::function<void(bool)> onStartMinimizedToTrayChanged;
    /** Wired by MainComponent: called after Clear All Presets deletes slot files. */
    std::function<void()> onPresetsCleared;
    std::function<void()> onPluginCacheCleared;
    std::function<void()> onFullBackup;
    /** Explicit Windows Receiver update flow; MainComponent owns the checker. */
    std::function<void()> onReceiverMaintenance;
    std::function<void()> onFullRestore;

private:
    // Application section
    juce::Label appHeaderLabel_{"", "Application"};
    juce::ToggleButton startupToggle_{"Start with System"};
    juce::ToggleButton startToTrayToggle_{"Start Minimized to Tray"};
    juce::TextButton quitBtn_{"Quit"};

    // Settings Export/Import section
    juce::Label settingsHeaderLabel_{"", "Settings"};
    juce::TextButton saveSettingsBtn_{"Save Settings"};
    juce::TextButton loadSettingsBtn_{"Load Settings"};

    // Log display
    juce::Label logHeaderLabel_{"", "Log"};
    juce::ToggleButton auditModeToggle_{"Audit Mode"};
    juce::TextEditor logView_;
    juce::TextButton exportBtn_{"Export Log"};
    juce::TextButton clearLogBtn_{"Clear Log"};

    // Maintenance section
    juce::Label maintenanceLabel_{"", "Maintenance"};
    juce::TextButton fullBackupBtn_{"Full Backup"};
    juce::TextButton fullRestoreBtn_{"Full Restore"};
    juce::TextButton clearPluginCacheBtn_{"Clear Plugin Cache"};
    juce::TextButton clearPresetsBtn_{"Clear All Presets"};
    juce::TextButton resetSettingsBtn_{"Factory Reset"};
    juce::TextButton updateReceiverBtn_{"Update Receiver..."};

    // In-memory log history
    juce::StringArray logLines_;
    static constexpr int kMaxLogLines = 1000;

    // Logger sink
    DirectPipeLogger logger_;

    // File chooser (prevent dangling async chooser)
    std::shared_ptr<juce::FileChooser> fileChooser_;

    // Actions
    void onExportLog();
    void onClearLog();
    void onClearPluginCache();
    void onClearAllPresets();
    void onResetSettingsClicked();

    void appendLine(const juce::String& line);

    static juce::File getConfigDir();

    // Theme
    static constexpr juce::uint32 kBgColour      = 0xFF1E1E2E;
    static constexpr juce::uint32 kSurfaceColour  = 0xFF2A2A40;
    static constexpr juce::uint32 kAccentColour   = 0xFF6C63FF;
    static constexpr juce::uint32 kTextColour     = 0xFFE0E0E0;
    static constexpr juce::uint32 kDimTextColour  = 0xFF8888AA;
    static constexpr juce::uint32 kRedColour      = 0xFFE05050;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LogPanel)
};

} // namespace directpipe
