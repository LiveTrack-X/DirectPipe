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
 * @file LogPanel.cpp
 * @brief Real-time log viewer with export and maintenance actions
 */

#include "LogPanel.h"
#if JUCE_WINDOWS
#include <RecoveryData.h>
#include "../Platform/Windows/WindowsRecovery.h"
#endif
#include "../Control/ControlMapping.h"
#include "../Control/Log.h"

#include "../Platform/AutoStart.h"

namespace directpipe {
namespace {
#if JUCE_WINDOWS
void openRecovery(bool installIfMissing)
{
    const auto app = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    const auto result = recovery::withVerifiedHelper(
        app.getParentDirectory(), RecoveryData::DirectPipe_Recovery_exe,
        RecoveryData::DirectPipe_Recovery_exeSize, installIfMissing, recovery::startHelper);
    if (result == recovery::Result::ok) return;
    if (result == recovery::Result::missing && !installIfMissing) {
        const auto options = juce::MessageBoxOptions()
            .withIconType(juce::MessageBoxIconType::QuestionIcon)
            .withTitle("Install DirectPipe Recovery?")
            .withMessage("Save the bundled Recovery tool beside DirectPipe and open it?\n\n"
                         + app.getSiblingFile("DirectPipe Recovery.exe").getFullPathName())
            .withButton("Install and Open").withButton("Cancel");
        juce::AlertWindow::showAsync(options, [](int choice) {
            if (choice == 1) openRecovery(true);
        });
        return;
    }
    const auto reason = result == recovery::Result::mismatch
        ? "This copy of Recovery does not match the installed app. It was not opened or replaced."
        : "Could not install, verify or start Recovery. Check the folder permissions.";
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
        "Recovery unavailable", juce::String(reason)
            + "\n\nUse DirectPipe Recovery.exe from the same official Windows ZIP as DirectPipe.exe.");
}
#endif

juce::File backupFileFor(const juce::File& file)
{
    return file.getSiblingFile(file.getFileName() + ".bak");
}

juce::File legacyBackupFileFor(const juce::File& file)
{
    return file.withFileExtension(file.getFileExtension() + ".backup");
}

juce::File tempFileFor(const juce::File& file)
{
    return file.getSiblingFile(file.getFileName() + ".tmp");
}

bool deleteFileIfPresent(const juce::File& file, juce::StringArray& failures)
{
    if (!file.exists())
        return true;
    if (file.deleteFile())
        return true;
    failures.add(file.getFullPathName());
    return false;
}

bool deleteAtomicFileFamily(const juce::File& file, juce::StringArray& failures)
{
    bool ok = true;
    ok = deleteFileIfPresent(file, failures) && ok;
    ok = deleteFileIfPresent(backupFileFor(file), failures) && ok;
    ok = deleteFileIfPresent(legacyBackupFileFor(file), failures) && ok;
    ok = deleteFileIfPresent(tempFileFor(file), failures) && ok;
    return ok;
}

void showDeletionFailures(const juce::String& operation,
                          const juce::StringArray& failures)
{
    if (failures.isEmpty())
        return;

    juce::Logger::writeToLog("[APP] " + operation + " incomplete; failed paths: "
                             + failures.joinIntoString(", "));
    juce::AlertWindow::showMessageBoxAsync(
        juce::MessageBoxIconType::WarningIcon,
        operation + " Incomplete",
        "Some files could not be removed. Close programs that may be using "
        "DirectPipe files, then try again.\n\n"
        + failures.joinIntoString("\n"));
}
} // namespace

// ============================================================================
//  DirectPipeLogger
// ============================================================================

DirectPipeLogger::DirectPipeLogger()
{
    previousLogger_ = juce::Logger::getCurrentLogger();
    juce::Logger::setCurrentLogger(this);

    // Open log file for crash diagnosis
    logFile_ = ControlMappingStore::getConfigDirectory().getChildFile("directpipe.log");

    // Rotate: keep previous session log as .prev, start fresh
    auto prevFile = logFile_.getSiblingFile("directpipe.log.prev");
    if (logFile_.existsAsFile())
        logFile_.moveFileTo(prevFile);

    // Use wide string on Windows for Unicode path safety (e.g. Korean usernames),
    // UTF-8 std::string on POSIX (native encoding).
#if JUCE_WINDOWS
    logStream_.open(logFile_.getFullPathName().toWideCharPointer(),
                    std::ios::out | std::ios::trunc);
#else
    logStream_.open(logFile_.getFullPathName().toStdString(),
                    std::ios::out | std::ios::trunc);
#endif
    if (logStream_.is_open()) {
        auto now = juce::Time::getCurrentTime();
        auto dateStr = now.toString(true, true, true, true);
        logStream_ << "=== DirectPipe session started: " << dateStr.toStdString() << " ===" << std::endl;
    }
}

DirectPipeLogger::~DirectPipeLogger()
{
    if (logStream_.is_open()) {
        logStream_ << "=== DirectPipe session ended ===" << std::endl;
        logStream_.close();
    }
    juce::Logger::setCurrentLogger(previousLogger_);
}

void DirectPipeLogger::logMessage(const juce::String& message)
{
    // Format with timestamp
    auto now = juce::Time::getCurrentTime();
    auto ts = now.toString(false, true, true, true);  // HH:MM:SS.mmm
    auto line = "[" + ts + "] " + message;

    // Serialize non-RT producers (WebSocket, HTTP, device/control, MIDI).
    // The mutex and disk flush below prohibit use from the audio RT hot path.
    std::lock_guard<std::mutex> lock(writeMutex_);

    // Write to disk (flush immediately for crash safety)
    if (logStream_.is_open()) {
        logStream_ << line.toStdString() << '\n';
        logStream_.flush();
    }

    uint32_t w = writeIdx_.load(std::memory_order_relaxed);
    uint32_t r = readIdx_.load(std::memory_order_acquire);

    // Drop if buffer full
    if (w - r >= static_cast<uint32_t>(kMaxPending))
        return;

    pendingBuf_[w % static_cast<uint32_t>(kMaxPending)] = line;
    writeIdx_.store(w + 1, std::memory_order_release);
}

int DirectPipeLogger::drain(juce::StringArray& out)
{
    // Lock required to prevent data race on juce::String slots in pendingBuf_
    // when the ring buffer wraps and a writer is mid-assignment on a slot
    std::lock_guard<std::mutex> lock(writeMutex_);

    uint32_t r = readIdx_.load(std::memory_order_relaxed);
    uint32_t w = writeIdx_.load(std::memory_order_relaxed);
    int count = 0;

    while (r != w) {
        out.add(pendingBuf_[r % static_cast<uint32_t>(kMaxPending)]);
        ++r;
        ++count;
    }

    readIdx_.store(r, std::memory_order_relaxed);
    return count;
}

void DirectPipeLogger::clearPending()
{
    std::lock_guard<std::mutex> lock(writeMutex_);
    readIdx_.store(writeIdx_.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
}

// ============================================================================
//  LogPanel
// ============================================================================

LogPanel::LogPanel()
{
    // Application section
    appHeaderLabel_.setFont(juce::Font(13.0f, juce::Font::bold));
    appHeaderLabel_.setColour(juce::Label::textColourId, juce::Colour(kDimTextColour));
    addAndMakeVisible(appHeaderLabel_);

    startupToggle_.setButtonText(Platform::getAutoStartLabel());
    startupToggle_.setColour(juce::ToggleButton::textColourId, juce::Colour(kTextColour));
    startupToggle_.setColour(juce::ToggleButton::tickColourId, juce::Colour(kAccentColour));
    if (Platform::isAutoStartSupported()) {
        startupToggle_.setToggleState(Platform::isAutoStartEnabled(), juce::dontSendNotification);
        startupToggle_.onClick = [this] {
            if (!Platform::setAutoStartEnabled(startupToggle_.getToggleState())) {
                // Revert toggle state on failure
                startupToggle_.setToggleState(!startupToggle_.getToggleState(), juce::dontSendNotification);
                juce::Logger::writeToLog("[APP] Failed to change auto-start setting");
            }
        };
    } else {
        startupToggle_.setEnabled(false);
    }
    addAndMakeVisible(startupToggle_);

    startToTrayToggle_.setColour(juce::ToggleButton::textColourId, juce::Colour(kTextColour));
    startToTrayToggle_.setColour(juce::ToggleButton::tickColourId, juce::Colour(kAccentColour));
    startToTrayToggle_.onClick = [this] {
        if (onStartMinimizedToTrayChanged)
            onStartMinimizedToTrayChanged(startToTrayToggle_.getToggleState());
    };
    addAndMakeVisible(startToTrayToggle_);

    quitBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(kRedColour));
    quitBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    quitBtn_.onClick = [] {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    };
    addAndMakeVisible(quitBtn_);

    // Settings Export/Import section
    settingsHeaderLabel_.setFont(juce::Font(13.0f, juce::Font::bold));
    settingsHeaderLabel_.setColour(juce::Label::textColourId, juce::Colour(kDimTextColour));
    addAndMakeVisible(settingsHeaderLabel_);

    // Log view read-only multiline with monospaced font
    logView_.setMultiLine(true, true);
    logView_.setReadOnly(true);
    logView_.setScrollbarsShown(true);
    logView_.setCaretVisible(false);
    logView_.setColour(juce::TextEditor::backgroundColourId,  juce::Colour(kSurfaceColour));
    logView_.setColour(juce::TextEditor::textColourId,        juce::Colour(kTextColour));
    logView_.setColour(juce::TextEditor::outlineColourId,     juce::Colours::transparentBlack);
    logView_.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(kAccentColour));
    logView_.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain));
    addAndMakeVisible(logView_);

    // Export / Clear Log buttons
    auto setupBtn = [this](juce::TextButton& btn) {
        btn.setColour(juce::TextButton::buttonColourId,  juce::Colour(kSurfaceColour));
        btn.setColour(juce::TextButton::textColourOnId,  juce::Colours::white);
        btn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        addAndMakeVisible(btn);
    };

    setupBtn(saveSettingsBtn_);
    setupBtn(loadSettingsBtn_);

    saveSettingsBtn_.onClick = [this] { if (onSaveSettings) onSaveSettings(); };
    loadSettingsBtn_.onClick = [this] { if (onLoadSettings) onLoadSettings(); };

    // Log header
    logHeaderLabel_.setFont(juce::Font(13.0f, juce::Font::bold));
    logHeaderLabel_.setColour(juce::Label::textColourId, juce::Colour(kDimTextColour));
    addAndMakeVisible(logHeaderLabel_);

    auditModeToggle_.setColour(juce::ToggleButton::textColourId, juce::Colour(kTextColour));
    auditModeToggle_.setToggleState(Log::isAuditMode(), juce::dontSendNotification);
    auditModeToggle_.onClick = [this] {
        Log::setAuditMode(auditModeToggle_.getToggleState());
        if (auditModeToggle_.getToggleState())
            Log::info("APP", "Audit mode enabled - verbose logging active");
        else
            Log::info("APP", "Audit mode disabled");
    };
    addAndMakeVisible(auditModeToggle_);

    setupBtn(exportBtn_);
    setupBtn(clearLogBtn_);

    exportBtn_.onClick   = [this] { onExportLog(); };
    clearLogBtn_.onClick = [this] { onClearLog(); };

    // Maintenance section header
    maintenanceLabel_.setFont(juce::Font(13.0f, juce::Font::bold));
    maintenanceLabel_.setColour(juce::Label::textColourId, juce::Colour(kDimTextColour));
    addAndMakeVisible(maintenanceLabel_);

    // Maintenance buttons
    setupBtn(fullBackupBtn_);
    setupBtn(fullRestoreBtn_);
    setupBtn(clearPluginCacheBtn_);
    setupBtn(clearPresetsBtn_);
    setupBtn(resetSettingsBtn_);
#if JUCE_WINDOWS
    setupBtn(recoveryBtn_);
    recoveryBtn_.setEnabled(!ControlMappingStore::isRecoverySession());
    recoveryBtn_.onClick = [] { openRecovery(false); };
    setupBtn(updateReceiverBtn_);
    updateReceiverBtn_.setEnabled(!ControlMappingStore::isRecoverySession());
    updateReceiverBtn_.setTooltip("Find installed DirectPipe Receivers and check for an update.");
    updateReceiverBtn_.onClick = [this] { if (onReceiverMaintenance) onReceiverMaintenance(); };
#endif

    // Reset button with red tint
    resetSettingsBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(kRedColour).withAlpha(0.3f));

    fullBackupBtn_.onClick       = [this] { if (onFullBackup) onFullBackup(); };
    fullRestoreBtn_.onClick      = [this] { if (onFullRestore) onFullRestore(); };
    clearPluginCacheBtn_.onClick = [this] { onClearPluginCache(); };
    clearPresetsBtn_.onClick     = [this] { onClearAllPresets(); };
    resetSettingsBtn_.onClick    = [this] { onResetSettingsClicked(); };
}

void LogPanel::setStartMinimizedToTrayEnabled(bool enabled)
{
    startToTrayToggle_.setToggleState(enabled, juce::dontSendNotification);
}

void LogPanel::setAutoStartEnabled(bool enabled)
{
    if (!Platform::isAutoStartSupported())
        return;
    startupToggle_.setToggleState(enabled, juce::dontSendNotification);
}

bool LogPanel::isStartMinimizedToTrayEnabled() const
{
    return startToTrayToggle_.getToggleState();
}

void LogPanel::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(kBgColour));
}

void LogPanel::resized()
{
    auto bounds = getLocalBounds().reduced(8);
    constexpr int rowH = 28;
    constexpr int gap  = 6;
    constexpr int headerH = 18;

    // Fixed sections height (bottom):
    int x = bounds.getX();
    int w = bounds.getWidth();
    int y = bounds.getY();

    // Application section
    appHeaderLabel_.setBounds(x, y, w, headerH);
    y += headerH + gap;

    int quitW = 60;
    startupToggle_.setBounds(x, y, w - quitW - gap, rowH);
    quitBtn_.setBounds(x + w - quitW, y, quitW, rowH);
    y += rowH + gap;

    startToTrayToggle_.setBounds(x, y, w, rowH);
    y += rowH + gap;

    // Settings Export/Import section
    settingsHeaderLabel_.setBounds(x, y, w, headerH);
    y += headerH + gap;

    int btnW = (w - gap) / 2;
    saveSettingsBtn_.setBounds(x, y, btnW, rowH);
    loadSettingsBtn_.setBounds(x + btnW + gap, y, w - btnW - gap, rowH);
    y += rowH + gap;

    // Log section
    logHeaderLabel_.setBounds(x, y, w / 2, headerH);
    auditModeToggle_.setBounds(x + w / 2, y, w / 2, headerH);
    y += headerH + gap;

    // Bottom sections: Export/Clear + Maintenance
    constexpr int bottomH = rowH + gap * 2       // export/clear row + gap
                          + headerH + gap         // maintenance header
                          + rowH * 4 + gap * 3;  // 4 rows: backup/restore, cache, presets, reset

    int logH = bounds.getBottom() - y - gap - bottomH;
    if (logH < 60) logH = 60;
    logView_.setBounds(x, y, w, logH);
    y += logH + gap;

    // Export / Clear Log row
    exportBtn_.setBounds(x, y, btnW, rowH);
    clearLogBtn_.setBounds(x + btnW + gap, y, w - btnW - gap, rowH);
    y += rowH + gap * 2;

    // Maintenance section
    maintenanceLabel_.setBounds(x, y, w, headerH);
    y += headerH + gap;

    fullBackupBtn_.setBounds(x, y, btnW, rowH);
    fullRestoreBtn_.setBounds(x + btnW + gap, y, w - btnW - gap, rowH);
    y += rowH + gap;

#if JUCE_WINDOWS
    clearPluginCacheBtn_.setBounds(x, y, btnW, rowH);
    recoveryBtn_.setBounds(x + btnW + gap, y, w - btnW - gap, rowH);
#else
    clearPluginCacheBtn_.setBounds(x, y, w, rowH);
#endif
    y += rowH + gap;

    clearPresetsBtn_.setBounds(x, y, w, rowH);
    y += rowH + gap;

#if JUCE_WINDOWS
    updateReceiverBtn_.setBounds(x, y, btnW, rowH);
    resetSettingsBtn_.setBounds(x + btnW + gap, y, w - btnW - gap, rowH);
#else
    resetSettingsBtn_.setBounds(x, y, w, rowH);
#endif
}

void LogPanel::flushPendingLogs()
{
    // Sync toggle UI with global audit mode (may be changed by loadSettings)
    if (auditModeToggle_.getToggleState() != Log::isAuditMode())
        auditModeToggle_.setToggleState(Log::isAuditMode(), juce::dontSendNotification);

    juce::StringArray newLines;
    int count = logger_.drain(newLines);
    if (count <= 0) return;

    // Batch add to logLines_
    for (const auto& line : newLines)
        logLines_.add(line);

    // Batch trim excess
    int excess = logLines_.size() - kMaxLogLines;
    if (excess > 0)
        logLines_.removeRange(0, excess);

    // Batch update TextEditor (single operation instead of per-line)
    juce::String batch;
    for (const auto& line : newLines)
        batch << line << "\n";

    logView_.moveCaretToEnd();
    logView_.insertTextAtCaret(batch);

    // Trim TextEditor front if over limit
    if (excess > 0) {
        auto fullText = logView_.getText();
        int removeUpTo = 0;
        for (int i = 0; i < excess; ++i) {
            int nl = fullText.indexOf(removeUpTo, "\n");
            if (nl >= 0) removeUpTo = nl + 1;
            else break;
        }
        if (removeUpTo > 0) {
            logView_.setHighlightedRegion({0, removeUpTo});
            logView_.insertTextAtCaret("");
        }
    }
}

void LogPanel::appendLine(const juce::String& line)
{
    logLines_.add(line);

    // Enforce line cap
    if (logLines_.size() > kMaxLogLines) {
        int excess = logLines_.size() - kMaxLogLines;
        logLines_.removeRange(0, excess);

        // Remove from the TextEditor front instead of full rebuild
        auto fullText = logView_.getText();
        int removeUpTo = 0;
        for (int i = 0; i < excess; ++i) {
            int nl = fullText.indexOf(removeUpTo, "\n");
            if (nl >= 0) removeUpTo = nl + 1;
            else break;
        }
        if (removeUpTo > 0) {
            logView_.setHighlightedRegion({0, removeUpTo});
            logView_.insertTextAtCaret("");
        }
        logView_.moveCaretToEnd();
        logView_.insertTextAtCaret(line + "\n");
    } else {
        logView_.moveCaretToEnd();
        logView_.insertTextAtCaret(line + "\n");
    }
}

void LogPanel::onExportLog()
{
    auto timestamp = juce::Time::getCurrentTime().formatted("%Y-%m-%d");
    auto defaultFile = juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
        .getChildFile("DirectPipe-log-" + timestamp + ".txt");

    fileChooser_ = std::make_shared<juce::FileChooser>(
        "Export Log", defaultFile, "*.txt");

    auto safeThis = juce::Component::SafePointer<LogPanel>(this);
    fileChooser_->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [safeThis](const juce::FileChooser& fc) {
            if (!safeThis) return;
            auto file = fc.getResult();
            if (file == juce::File())
                return;
            file.replaceWithText(safeThis->logLines_.joinIntoString("\n") + "\n");
            juce::Logger::writeToLog("[APP] Log exported to " + file.getFullPathName());
        });
}

void LogPanel::onClearLog()
{
    logLines_.clear();
    logView_.clear();
    logger_.clearPending();
}

void LogPanel::onClearPluginCache()
{
    auto safeThis = juce::Component::SafePointer<LogPanel>(this);
    auto options = juce::MessageBoxOptions()
        .withIconType(juce::MessageBoxIconType::WarningIcon)
        .withTitle("Clear Plugin Cache")
        .withMessage("This will delete the scanned plugin list.\n"
                     "DirectPipe will need to re-scan all plugins.\n\nContinue?")
        .withButton("OK")
        .withButton("Cancel");
    juce::AlertWindow::showAsync(options, [safeThis](int result) {
        if (result != 1 || !safeThis) return;

        auto dir = getConfigDir();
        juce::StringArray failures;
        if (deleteFileIfPresent(dir.getChildFile("plugin-cache.xml"), failures) && safeThis->onPluginCacheCleared)
            safeThis->onPluginCacheCleared();
        deleteFileIfPresent(dir.getChildFile("scan-result.xml"), failures);
        deleteFileIfPresent(dir.getChildFile("scan-deadmanspedal.txt"), failures);
        deleteFileIfPresent(dir.getChildFile("scan-blacklist.txt"), failures);

        if (failures.isEmpty())
            juce::Logger::writeToLog("[APP] Plugin cache cleared");
        showDeletionFailures("Clear Plugin Cache", failures);
    });
}

void LogPanel::onClearAllPresets()
{
    auto safeThis = juce::Component::SafePointer<LogPanel>(this);
    auto options = juce::MessageBoxOptions()
        .withIconType(juce::MessageBoxIconType::WarningIcon)
        .withTitle("Clear All Presets")
        .withMessage("This will delete all 5 quick slot presets (A-E)\n"
                     "and all saved user presets.\n\nThis cannot be undone. Continue?")
        .withButton("OK")
        .withButton("Cancel");
    juce::AlertWindow::showAsync(options, [safeThis](int result) {
        if (result != 1 || !safeThis) return;

        auto dir = getConfigDir();
        juce::StringArray failures;

        // Quick slots A-E (main + backup + temp files)
        auto slotsDir = dir.getChildFile("Slots");
        for (int i = 0; i < 5; ++i) {
            char label = static_cast<char>('A' + i);
            auto base = juce::String("slot_") + juce::String::charToString(label);
            deleteAtomicFileFamily(slotsDir.getChildFile(base + ".dppreset"), failures);
        }
        // NOTE: The wildcard deletion below also catches slot_Auto.dppreset
        // (the Auto preset slot) and any .tmp files from interrupted saves.
        // This is intentional -- "Clear All Presets" means ALL slots including Auto.
        for (auto& f : slotsDir.findChildFiles(juce::File::findFiles, false, "*"))
            deleteFileIfPresent(f, failures);

        // User presets
        auto presetsDir = dir.getChildFile("Presets");
        for (auto& f : presetsDir.findChildFiles(juce::File::findFiles, false, "*"))
            deleteFileIfPresent(f, failures);

        if (failures.isEmpty())
            juce::Logger::writeToLog("[APP] All presets cleared");
        showDeletionFailures("Clear All Presets", failures);

        if (safeThis->onPresetsCleared)
            safeThis->onPresetsCleared();
    });
}

void LogPanel::onResetSettingsClicked()
{
    auto safeThis = juce::Component::SafePointer<LogPanel>(this);
    auto options = juce::MessageBoxOptions()
        .withIconType(juce::MessageBoxIconType::WarningIcon)
        .withTitle("Factory Reset")
        .withMessage("This will delete ALL data and restore DirectPipe\n"
                     "to its initial state:\n\n"
                     "  - Audio settings\n"
                     "  - Hotkeys / MIDI mappings\n"
                     "  - Quick slot presets (A-E + Auto)\n"
                     "  - User presets\n"
                     "  - Plugin scan cache\n"
                     "  - Recording config\n\n"
                     "This cannot be undone. Continue?")
        .withButton("OK")
        .withButton("Cancel");
    juce::AlertWindow::showAsync(options, [safeThis](int result) {
        if (result != 1 || !safeThis) return;

        auto dir = getConfigDir();
        juce::StringArray failures;

        // Settings
        deleteAtomicFileFamily(dir.getChildFile("settings.dppreset"), failures);
        deleteAtomicFileFamily(dir.getChildFile("directpipe-controls.json"), failures);
        deleteAtomicFileFamily(dir.getChildFile("recording-config.json"), failures);
        deleteFileIfPresent(dir.getChildFile("plugin-folders.xml"), failures);

        // Plugin cache
        if (deleteFileIfPresent(dir.getChildFile("plugin-cache.xml"), failures) && safeThis->onPluginCacheCleared)
            safeThis->onPluginCacheCleared();
        deleteFileIfPresent(dir.getChildFile("scan-result.xml"), failures);
        deleteFileIfPresent(dir.getChildFile("scan-deadmanspedal.txt"), failures);
        deleteFileIfPresent(dir.getChildFile("scan-blacklist.txt"), failures);

        // Quick slots A-E (main + backup + temp)
        auto slotsDir = dir.getChildFile("Slots");
        for (int i = 0; i < 5; ++i) {
            char label = static_cast<char>('A' + i);
            auto base = juce::String("slot_") + juce::String::charToString(label);
            deleteAtomicFileFamily(slotsDir.getChildFile(base + ".dppreset"), failures);
        }
        // Both reset actions remove every file directly in Slots and Presets,
        // including the Auto slot, stale backups and files with other extensions.
        for (auto& f : slotsDir.findChildFiles(juce::File::findFiles, false, "*"))
            deleteFileIfPresent(f, failures);

        // User presets (saved via "Save Preset" button, stored in Presets/ folder)
        auto presetsDir = dir.getChildFile("Presets");
        for (auto& f : presetsDir.findChildFiles(juce::File::findFiles, false, "*"))
            deleteFileIfPresent(f, failures);

        if (failures.isEmpty())
            juce::Logger::writeToLog("[APP] Factory reset complete");
        showDeletionFailures("Factory Reset", failures);

        if (safeThis->onResetSettings)
            safeThis->onResetSettings();
    });
}

juce::File LogPanel::getConfigDir()
{
    return ControlMappingStore::getConfigDirectory();
}

} // namespace directpipe
