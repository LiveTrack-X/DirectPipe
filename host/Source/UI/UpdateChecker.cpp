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
 * @file UpdateChecker.cpp
 * @brief Background update checker implementation
 */

#include "UpdateChecker.h"
#include "UpdateScript.h"
#include "UpdateStartupSupport.h"

#include <cstring>
#include <exception>

#if JUCE_WINDOWS
#include <windows.h>
#include <shellapi.h>
namespace {
    constexpr const char* kUpdateBatchFile = "_update.bat";
    constexpr const char* kUpdateDir       = "_update";
    constexpr const char* kUpdateZip       = "DirectPipe_update.zip";
    constexpr const char* kUpdateExe       = "DirectPipe_update.exe";
    constexpr const char* kBackupExe       = "DirectPipe_backup.exe";
    constexpr const char* kUpdatedFlag     = "_updated.flag";

    juce::File hostUpdateResultFile()
    {
        return directpipe::update_detail::hostUpdateResultFileForInstall(
            juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory),
            juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName());
    }

    // The host must exit before replacement. A separate, unelevated viewer
    // only reads this attempt's receipt. Closing it never cancels installation.
    void showInstallProgress(HANDLE installer, const directpipe::update_detail::WindowsUpdateInstallSpec& spec)
    {
        const auto pid = ::GetProcessId(installer);
        if (!pid) return;
        juce::String command;
        command << "$installer=" << (int64_t)pid << ";$receipt='" << spec.resultFilePath.replace("'", "''")
                << "';$attempt='" << spec.startupAttemptId << "'\n" << R"PS(
Add-Type -AssemblyName System.Windows.Forms
$form = New-Object Windows.Forms.Form
$form.Text = 'DirectPipe Update'
$form.StartPosition = 'CenterScreen'
$form.FormBorderStyle = 'FixedDialog'
$form.MaximizeBox = $false
$form.ClientSize = New-Object Drawing.Size(420,106)
$label = New-Object Windows.Forms.Label
$label.SetBounds(18,16,388,42)
$bar = New-Object Windows.Forms.ProgressBar
$bar.SetBounds(18,66,384,16)
$bar.Style = 'Marquee'
$form.Controls.AddRange(@($label,$bar))
$clock = [Diagnostics.Stopwatch]::StartNew()
$form.Show()
while ($form.Visible -and $clock.Elapsed.TotalMinutes -lt 5) {
    if (!(Get-Process -Id $installer -ErrorAction SilentlyContinue)) { break }
    $status = 'Installing the update. DirectPipe will restart automatically.'
    try {
        $stream = )PS" << directpipe::update_detail::kOpenProgressReceipt << R"PS(
        try {
            $reader = [IO.StreamReader]::new($stream)
            try { $text = $reader.ReadToEnd() } finally { $reader.Dispose() }
        } finally { $stream.Dispose() }
        $r = $text | ConvertFrom-Json -ErrorAction Stop
        if ($r.startupAttemptId -ceq $attempt) {
            if (!$r.inProgress) { break }
            if ($r.filesCommitted) { $status = 'Restarting DirectPipe and checking startup...' }
        }
    } catch {}
    $label.Text = $status + [Environment]::NewLine + $clock.Elapsed.ToString('mm\:ss') + '    Closing this window keeps the update running.'
    [Windows.Forms.Application]::DoEvents()
    Start-Sleep -Milliseconds 200
}
$form.Dispose()
)PS";
        const auto utf16 = command.toUTF16();
        const auto args = "-NoProfile -NonInteractive -STA -EncodedCommand "
            + juce::Base64::toBase64(utf16.getAddress(), utf16.sizeInBytes() - sizeof(juce::CharPointer_UTF16::CharType));
        const auto shell = juce::File::getSpecialLocation(juce::File::windowsSystemDirectory)
            .getChildFile("WindowsPowerShell/v1.0/powershell.exe").getFullPathName();
        // SW_HIDE also suppresses the first WinForms window. Suppress only
        // the console and let the viewer choose its own window visibility.
        std::wstring commandLine((shell.quoted() + " " + args).toWideCharPointer());
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION child{};
        if (::CreateProcessW(shell.toWideCharPointer(), commandLine.data(), nullptr, nullptr,
                             FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child)) {
            ::CloseHandle(child.hThread);
            ::CloseHandle(child.hProcess);
        } else {
            juce::Logger::writeToLog("[APP] Could not open the update progress window.");
        }
    }

    class ReceiverPlanDialog final : public juce::AlertWindow {
    public:
        explicit ReceiverPlanDialog(const juce::String& details)
            : AlertWindow("Receiver Update", "Review the exact installation paths below.",
                          juce::MessageBoxIconType::InfoIcon)
        {
            details_.setMultiLine(true);
            details_.setReadOnly(true);
            details_.setScrollbarsShown(true);
            details_.setText(details, false);
            details_.setSize(620, 280);
            details_.setCaretPosition(0);
            addCustomComponent(&details_);
        }
    private:
        juce::TextEditor details_;
    };
}
#endif

namespace directpipe {

namespace {
constexpr int maxReleaseInfoBytes = 2 * 1024 * 1024;
constexpr int maxChecksumBytes = 128 * 1024;
constexpr juce::int64 maxPackageBytes = 256 * 1024 * 1024;

juce::String readReleaseText(juce::InputStream& stream, int limit)
{
    if (stream.getTotalLength() > limit) return {};
    juce::MemoryBlock bytes;
    stream.readIntoMemoryBlock(bytes, static_cast<size_t>(limit) + 1);
    if (bytes.getSize() == 0 || bytes.getSize() > static_cast<size_t>(limit)
        || std::memchr(bytes.getData(), 0, bytes.getSize()) != nullptr)
        return {};
    return juce::String::fromUTF8(static_cast<const char*>(bytes.getData()),
                                  static_cast<int>(bytes.getSize()));
}
} // namespace

juce::String update_detail::releasePackageUrl(const juce::var& assets, const juce::String& version)
{
    std::array<int, 3> parts{};
    juce::String canonical;
    if (!parseStrictReleaseVersion(version, parts, canonical) || canonical != version)
        return {};
#if JUCE_WINDOWS
    constexpr auto suffix = "-Windows.zip";
#elif JUCE_MAC
    constexpr auto suffix = "-macOS.dmg";
#else
    constexpr auto suffix = "-Linux.tar.gz";
#endif
    const auto name = "DirectPipe-v" + canonical + suffix;
    const auto url = "https://github.com/LiveTrack-X/DirectPipe/releases/download/v"
        + canonical + "/" + name;
    // Recovery and Receiver downloads must never be selected as a host update.
    bool found = false;
    if (const auto* list = assets.getArray()) {
        for (const auto& asset : *list) {
            const auto* object = asset.getDynamicObject();
            if (object == nullptr || object->getProperty("name").toString() != name)
                continue;
            if (found || object->getProperty("browser_download_url").toString() != url)
                return {};
            found = true;
        }
    }
    return found ? url : juce::String{};
}

bool update_detail::releaseRequiresChecksum(const juce::String& version)
{
    std::array<int, 3> components{};
    juce::String canonical;
    return parseStrictReleaseVersion(version, components, canonical)
        && components >= std::array<int, 3>{4, 2, 0};
}

bool update_detail::parseExpectedSha256(const juce::String& checksumContent,
                                        const juce::String& assetName,
                                        juce::String& expectedHash)
{
    expectedHash.clear();
    juce::String matched;
    for (auto line : juce::StringArray::fromLines(checksumContent)) {
        line = line.trim();
        const int separator = line.indexOfAnyOf(" \t");
        if (separator <= 0)
            continue;

        auto hash = line.substring(0, separator).trim().toLowerCase();
        auto filename = line.substring(separator).trim();
        if (filename.startsWithChar('*'))
            filename = filename.substring(1);
        if (filename != assetName)
            continue;

        if (matched.isNotEmpty() || hash.length() != 64
            || !hash.containsOnly("0123456789abcdef"))
            return false;
        matched = hash;
    }
    expectedHash = matched;
    return matched.isNotEmpty();
}

#if JUCE_WINDOWS
void update_detail::cleanupTransientUpdateFiles(const juce::File& executableDirectory)
{
    executableDirectory.getChildFile(kUpdateBatchFile).deleteFile();
    executableDirectory.getChildFile(kUpdateDir).deleteRecursively();
    executableDirectory.getChildFile(kUpdateZip).deleteFile();
    executableDirectory.getChildFile(kUpdateExe).deleteFile();
}
#endif

UpdateChecker::UpdateChecker() = default;

UpdateChecker::~UpdateChecker()
{
    stopTimer();
    alive_->store(false);
#if JUCE_WINDOWS
    if (receiverInspectionThread_.joinable()) receiverInspectionThread_.join();
    if (maintenanceDialog_) maintenanceDialog_->exitModalState(0);
    if (companionProcess_) ::CloseHandle(static_cast<HANDLE>(companionProcess_));
    {
        std::lock_guard<std::mutex> lock(downloadThreadMutex_);
        if (downloadThread_.joinable())
            downloadThread_.join();
        downloadInProgress_.store(false, std::memory_order_release);
        downloadThreadFinished_.store(false, std::memory_order_release);
    }
#endif
    {
        std::lock_guard<std::mutex> lock(updateCheckThreadMutex_);
        if (updateCheckThread_.joinable())
            updateCheckThread_.join();
    }
}

bool UpdateChecker::startUpdateCheckWorker(std::function<void()> work)
{
    if (!work)
        return false;

    std::lock_guard<std::mutex> lock(updateCheckThreadMutex_);
    if (updateCheckInProgress_.load(std::memory_order_acquire))
        return false;
    if (updateCheckThread_.joinable())
        updateCheckThread_.join();

    updateCheckThreadFinished_.store(false, std::memory_order_release);
    updateCheckInProgress_.store(true, std::memory_order_release);
    try {
        updateCheckThread_ = std::thread([this, work = std::move(work)]() mutable {
            try {
                work();
            } catch (const std::exception& error) {
                setCheckFailure(UpdateCheckStatus::InvalidResponse,
                                "Update check exception: " + juce::String(error.what()));
            } catch (...) {
                setCheckFailure(UpdateCheckStatus::InvalidResponse,
                                "Update check failed with an unknown exception");
            }
            updateCheckThreadFinished_.store(true, std::memory_order_release);
            updateCheckInProgress_.store(false, std::memory_order_release);
        });
    } catch (...) {
        updateCheckInProgress_.store(false, std::memory_order_release);
        return false;
    }
    return true;
}

void UpdateChecker::reapFinishedUpdateCheckThread()
{
    std::lock_guard<std::mutex> lock(updateCheckThreadMutex_);
    if (updateCheckInProgress_.load(std::memory_order_acquire))
        return;
    if (updateCheckThread_.joinable())
        updateCheckThread_.join();
    updateCheckThreadFinished_.store(false, std::memory_order_release);
}

void UpdateChecker::setCheckFailure(UpdateCheckStatus status,
                                    const juce::String& message)
{
    {
        std::lock_guard<std::mutex> lock(checkStateMutex_);
        lastCheckError_ = message;
    }
    checkStatus_.store(status, std::memory_order_release);
    juce::Logger::writeToLog("[APP] " + message);
}

uint64_t UpdateChecker::beginUpdateCheckRequest()
{
    // Invalidate any MessageManager callback queued by a completed prior check
    // before publishing the new request's observable state.
    const auto requestGeneration =
        updateCheckRequestGeneration_.fetch_add(1, std::memory_order_acq_rel) + 1;
    {
        std::lock_guard<std::mutex> lock(checkStateMutex_);
        lastCheckError_.clear();
    }
    updateAvailable_.store(false, std::memory_order_release);
    checkStatus_.store(UpdateCheckStatus::Checking, std::memory_order_release);
    return requestGeneration;
}

bool UpdateChecker::postUpdateAvailable(uint64_t requestGeneration,
                                        const juce::String& version,
                                        const juce::String& downloadUrl)
{
    return juce::MessageManager::callAsync(
        [this, alive = alive_, requestGeneration, version, downloadUrl] {
            if (!alive->load(std::memory_order_acquire)
                || requestGeneration
                       != updateCheckRequestGeneration_.load(std::memory_order_acquire)) {
                return;
            }

            latestVersion_ = version;
            latestDownloadUrl_ = downloadUrl;
            updateAvailable_.store(true, std::memory_order_release);
            checkStatus_.store(UpdateCheckStatus::UpdateAvailable,
                               std::memory_order_release);
            if (onUpdateAvailable)
                onUpdateAvailable(version, downloadUrl);
        });
}

#if JUCE_WINDOWS
bool UpdateChecker::startDownloadWorker(std::function<void()> work)
{
    if (!work)
        return false;

    // Serialize the std::thread object itself. Atomics describe worker state,
    // but they cannot make "finished old thread -> assign new thread" atomic;
    // assigning over a still-joinable std::thread would call std::terminate.
    std::lock_guard<std::mutex> lock(downloadThreadMutex_);
    if (downloadInProgress_.load(std::memory_order_acquire))
        return false;

    if (downloadThread_.joinable())
        downloadThread_.join();

    downloadThreadFinished_.store(false, std::memory_order_release);
    downloadInProgress_.store(true, std::memory_order_release);
    try {
        downloadThread_ = std::thread([this, work = std::move(work)]() mutable {
            try {
                work();
            } catch (const std::exception& error) {
                juce::Logger::writeToLog(
                    "[APP] Update worker failed with exception: " + juce::String(error.what()));
            } catch (...) {
                juce::Logger::writeToLog("[APP] Update worker failed with unknown exception");
            }

            // Publish completion before clearing in-progress. The next attempt
            // can then join/reap this finished std::thread before replacing it.
            downloadThreadFinished_.store(true, std::memory_order_release);
            downloadInProgress_.store(false, std::memory_order_release);
        });
    } catch (...) {
        downloadThreadFinished_.store(false, std::memory_order_release);
        downloadInProgress_.store(false, std::memory_order_release);
        return false;
    }

    return true;
}

void UpdateChecker::reapFinishedDownloadThread()
{
    std::lock_guard<std::mutex> lock(downloadThreadMutex_);
    if (downloadInProgress_.load(std::memory_order_acquire))
        return;

    if (downloadThread_.joinable())
        downloadThread_.join();

    downloadThreadFinished_.store(false, std::memory_order_release);
}
#endif

void UpdateChecker::cleanupPreviousUpdate(bool applicationReady, const juce::String& readinessReason)
{
#if JUCE_WINDOWS
    if (startupMaintenanceHandled_) return;
    startupMaintenanceHandled_ = true;
    const auto currentExe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    const auto exeDir = currentExe.getParentDirectory();
    const juce::String runningVersion(ProjectInfo::versionString);
    const auto resultFile = hostUpdateResultFile();
    const auto receiptText = resultFile.loadFileAsString();
    const auto result = juce::JSON::parse(receiptText);
    juce::String tokenError;
    const auto attempt = update_detail::startupAttemptFromArguments(
        juce::JUCEApplication::getCommandLineParameterArray(), tokenError);
    const auto startupWarning = [&resultFile](const juce::String& detail) {
        juce::Logger::writeToLog("[APP] Update startup: " + detail);
        const auto reason = detail.replaceCharacters("\r\n", "  ").substring(0, 480);
        const auto details = resultFile.existsAsFile()
            ? resultFile.getFullPathName() : juce::String("Settings > log viewer");
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Update Needs Attention", "Update startup or old executable cleanup could not be confirmed. "
            "Retained backup files were kept.\nReason: " + reason
            + "\nCheck the update log before retrying.\nDetails: " + details);
    };
    if (tokenError.isNotEmpty()) {
        startupWarning(tokenError);
        return;
    }
    if (attempt.isNotEmpty()) {
        // The active installer still owns its pending receipt and all backups.
        // Confirm this exact ready/failed startup before ordinary diagnostics.
        juce::String error;
        if (!update_detail::writeHostStartupAcknowledgement(resultFile, attempt, currentExe,
                runningVersion, static_cast<unsigned long>(::GetCurrentProcessId()),
                applicationReady, readinessReason, error))
            startupWarning(error);
        else {
            juce::Logger::writeToLog("[APP] Update startup acknowledgement saved: " + readinessReason);
            if (applicationReady) {
                startupAttemptWaiting_ = attempt;
                const int timeout = juce::jlimit(1000, 180000,
                    static_cast<int>(result.getProperty("startupAckTimeoutMs", 60000)));
                startupCompletionDeadlineMs_ = juce::Time::getMillisecondCounterHiRes() + timeout + 5000.0;
                startTimer(250);
            }
        }
        return;
    }

    auto flagFile = exeDir.getChildFile(kUpdatedFlag);
    const auto flagVersionText = flagFile.existsAsFile() ? flagFile.loadFileAsString().trim() : juce::String{};
    if (!resultFile.exists()) {
        const auto legacy = update_detail::cleanupLegacyUpdateExecutables(currentExe, runningVersion,
            flagVersionText, resultFile, {}, applicationReady);
        if (legacy.attempted && !legacy.complete) {
            startupWarning(legacy.warning);
            return;
        }
    }
    const auto decision = update_detail::classifyHostUpdateStartupReceipt(
        result, currentExe.getFullPathName(), runningVersion);
    // Never use unverified receipt state as permission to remove recovery EXEs.
    // New-attempt cleanup belongs exclusively to the verified installer.

    // Acknowledgement suppresses the dialog, not the evidence or recovery files.
    // Do not replace a later updater's receipt while this warning is displayed.
    const auto acknowledgeReceipt = [result, resultFile, receiptText, runningVersion,
                                     stale = decision.stale]() {
        if (resultFile.loadFileAsString() != receiptText) {
            juce::Logger::writeToLog("[APP] Changed update result retained for the next startup");
            return;
        }
        if (auto* root = result.getDynamicObject()) {
            root->setProperty("attentionAcknowledged", true);
            if (stale) root->setProperty("supersededByVersion", runningVersion);
            juce::TemporaryFile temporary(resultFile);
            if (!temporary.getFile().replaceWithText(juce::JSON::toString(result, true))
                || !temporary.overwriteTargetFileWithTemporary())
                juce::Logger::writeToLog("[APP] Could not acknowledge update result; diagnostic evidence retained");
        }
    };

    const bool retainedExe = exeDir.getChildFile(kBackupExe).existsAsFile()
        || exeDir.getChildFile(kUpdateExe).existsAsFile();
    const auto acknowledgedValue = result.getProperty("attentionAcknowledged", false);
    const bool acknowledged = acknowledgedValue.isBool() && static_cast<bool>(acknowledgedValue);
    const bool unverifiedReceipt = resultFile.exists() && retainedExe
        && (!decision.matchesInstall || decision.stale);
    if (decision.showAttention || (unverifiedReceipt && !acknowledged)) {
        const auto stage = result.getProperty("stage", "unknown").toString()
            .replaceCharacters("\r\n", "  ").substring(0, 80);
        const auto restartError = result.getProperty("relaunchError", "").toString().trim()
            .replaceCharacters("\r\n", "  ").substring(0, 480);
        auto reason = result.getProperty("error", "The update did not finish.").toString()
            .replaceCharacters("\r\n", "  ").substring(0, 480);
        if (reason.isEmpty()) reason = "The update was interrupted before it reported completion.";
        const auto details = result.getProperty("logFilePath", resultFile.getFullPathName()).toString();
        const bool installed = static_cast<bool>(result.getProperty("success", false));
        const bool cleanupIncomplete = static_cast<bool>(result.getProperty("startupReady", false))
            && !static_cast<bool>(result.getProperty("backupCleanupSucceeded", false))
            && result.getProperty("error", "").toString().isNotEmpty();
        const bool completionIncomplete = static_cast<bool>(result.getProperty("startupReady", false))
            && static_cast<bool>(result.getProperty("backupCleanupSucceeded", false))
            && result.getProperty("error", "").toString().isNotEmpty();
        auto message = unverifiedReceipt
            ? juce::String("Old update executables were kept because this startup's update receipt could not be verified.")
            : cleanupIncomplete ? "The application started, but old executable cleanup was incomplete: " + reason
            : completionIncomplete ? "Application startup was confirmed, but final update completion needs attention: " + reason
            : installed && restartError.isNotEmpty()
            ? "The executable was updated, but automatic restart did not complete: " + restartError
            : "Previous update stopped at " + stage + ": " + reason;
        if (!installed && restartError.isNotEmpty()) message += "\nRestart: " + restartError;
        message += "\nCheck the update log and retained staging/backup files before retrying.\nDetails: " + details;
        juce::Logger::writeToLog("[APP] " + message.replaceCharacter('\n', ' '));
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Update Needs Attention", message, "OK", nullptr,
            juce::ModalCallbackFunction::create([acknowledgeReceipt](int) { acknowledgeReceipt(); }));
    } else if (decision.stale) {
        const auto staleAcknowledged = result.getProperty("attentionAcknowledged", false);
        if (!staleAcknowledged.isBool() || !static_cast<bool>(staleAcknowledged))
            acknowledgeReceipt();
    }

    if (flagFile.existsAsFile()) {
        const auto version = flagVersionText;
        std::array<int, 3> flagParts{}, runningParts{};
        juce::String flagVersion, canonicalRunningVersion;
        const bool currentFlag = update_detail::parseStrictReleaseVersion(version, flagParts, flagVersion)
            && update_detail::parseStrictReleaseVersion(runningVersion, runningParts, canonicalRunningVersion)
            && flagParts == runningParts;
        if (!decision.retainRecoveryFiles && !unverifiedReceipt && currentFlag && applicationReady) {
            flagFile.deleteFile();
            if (onPostUpdateNotification)
                onPostUpdateNotification(flagVersion);
        }
    }
#else
    juce::ignoreUnused(applicationReady, readinessReason);
#endif
}

#if JUCE_WINDOWS
void UpdateChecker::pollStartupCompletion()
{
    if (startupAttemptWaiting_.isEmpty()) return;
    const auto resultFile = hostUpdateResultFile();
    const auto text = resultFile.loadFileAsString();
    const auto result = juce::JSON::parse(text);
    const auto current = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    const auto receiptExe = result.getProperty("currentExePath", "").toString();
    const bool recordedReady = static_cast<bool>(result.getProperty("startupReady", false));
    const auto expectedAck = update_detail::startupAckFileForAttempt(resultFile, startupAttemptWaiting_);
    const auto ackPath = result.getProperty("startupAckFilePath", "").toString();
    std::array<int, 3> expected{}, running{};
    juce::String canonical, installedVersion;
    const bool matches = result.isObject()
        && result.getProperty("startupAttemptId", "").toString() == startupAttemptWaiting_
        && juce::File::isAbsolutePath(receiptExe) && juce::File(receiptExe) == current
        && juce::File::isAbsolutePath(ackPath) && juce::File(ackPath) == expectedAck
        && (!recordedReady || static_cast<juce::int64>(result.getProperty("startupPid", 0))
            == static_cast<juce::int64>(::GetCurrentProcessId()))
        && update_detail::parseStrictReleaseVersion(result.getProperty("expectedVersion", "").toString(), expected, canonical)
        && update_detail::parseStrictReleaseVersion(ProjectInfo::versionString, running, installedVersion)
        && expected == running;
    const bool pending = static_cast<bool>(result.getProperty("inProgress", true));
    if (!matches || pending) {
        if (juce::Time::getMillisecondCounterHiRes() < startupCompletionDeadlineMs_) return;
        startupAttemptWaiting_.clear();
        juce::Logger::writeToLog("[APP] Application started; final updater confirmation timed out: " + resultFile.getFullPathName());
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Update Needs Attention", "The application started, but final update confirmation did not finish. "
            "Check the update log and keep any retained recovery files.\nDetails: " + resultFile.getFullPathName());
        return;
    }
    startupAttemptWaiting_.clear();
    const bool started = recordedReady;
    if (started && static_cast<bool>(result.getProperty("success", false))
        && static_cast<bool>(result.getProperty("backupCleanupSucceeded", false))) {
        auto flag = current.getSiblingFile(kUpdatedFlag);
        if (flag.existsAsFile()) flag.deleteFile();
        juce::Logger::writeToLog("[APP] Updated application startup and executable cleanup confirmed: " + canonical);
        if (onPostUpdateNotification) onPostUpdateNotification(canonical);
        return;
    }
    const auto reason = result.getProperty("error", "The installer did not confirm completion.").toString()
        .replaceCharacters("\r\n", "  ").substring(0, 480);
    juce::Logger::writeToLog("[APP] Update finalization: " + reason);
    // An unverified-start failure is already reported by the installer, which
    // must also handle the case where no application can display anything.
    if (!started) return;
    const auto completionMessage = static_cast<bool>(result.getProperty("backupCleanupSucceeded", false))
        ? "Application startup was confirmed, but final update completion needs attention: "
        : "The application started, but old executable cleanup was incomplete: ";
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
        "Update Needs Attention", completionMessage + reason
        + "\nCheck the update log and retained files.\nDetails: " + resultFile.getFullPathName(),
        "OK", nullptr, juce::ModalCallbackFunction::create([result, resultFile, text](int) {
            if (resultFile.loadFileAsString() != text) return;
            if (auto* root = result.getDynamicObject()) {
                root->setProperty("attentionAcknowledged", true);
                juce::TemporaryFile temporary(resultFile);
                if (!temporary.getFile().replaceWithText(juce::JSON::toString(result, true))
                    || !temporary.overwriteTargetFileWithTemporary())
                    juce::Logger::writeToLog("[APP] Cleanup warning acknowledgement could not be saved");
            }
        }));
}
#endif


// ─── Check admission on caller; network worker posts message-thread results ──

void UpdateChecker::checkForUpdate()
{
    checkForUpdateImpl(false);
}

void UpdateChecker::checkForUpdateImpl(bool receiverOnly)
{
    // Serialize request admission separately from the worker lifecycle mutex.
    // This keeps concurrent callers from invalidating the generation captured
    // by the one worker that actually starts.
    std::lock_guard<std::mutex> invocationLock(updateCheckInvocationMutex_);
    if (updateCheckInProgress_.load(std::memory_order_acquire)) {
        juce::Logger::writeToLog("[APP] Update check already in progress");
        return;
    }
    reapFinishedUpdateCheckThread();
    const auto currentVersion = juce::String(ProjectInfo::versionString);
    const auto requestGeneration = beginUpdateCheckRequest();

    if (!startUpdateCheckWorker([this, currentVersion, requestGeneration, receiverOnly] {
        juce::URL url("https://api.github.com/repos/LiveTrack-X/DirectPipe/releases/latest");
        int statusCode = 0;
        auto stream = url.createInputStream(
            juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                .withConnectionTimeoutMs(10000)
                .withExtraHeaders("User-Agent: DirectPipe-Updater\r\n"
                                  "Accept: application/vnd.github+json\r\n")
                .withStatusCode(&statusCode));
        if (!stream) {
            setCheckFailure(statusCode > 0 ? UpdateCheckStatus::ApiError
                                           : UpdateCheckStatus::NetworkError,
                            statusCode > 0
                                ? "GitHub release API returned HTTP " + juce::String(statusCode)
                                : "Could not connect to the GitHub release API");
            return;
        }

        const auto response = readReleaseText(*stream, maxReleaseInfoBytes);
        if (statusCode != 200) {
            setCheckFailure(UpdateCheckStatus::ApiError,
                            "GitHub release API returned HTTP " + juce::String(statusCode));
            return;
        }
        if (response.isEmpty()) {
            setCheckFailure(UpdateCheckStatus::InvalidResponse,
                            "GitHub release information is empty, invalid or too large");
            return;
        }

        auto parsed = juce::JSON::parse(response);
        auto* object = parsed.getDynamicObject();
        if (object == nullptr) {
            setCheckFailure(UpdateCheckStatus::InvalidResponse,
                            "GitHub release API returned invalid JSON");
            return;
        }

        std::array<int, 3> releaseVersion{};
        std::array<int, 3> installedVersion{};
        juce::String canonicalReleaseVersion;
        juce::String canonicalInstalledVersion;
        const auto tagName = object->getProperty("tag_name").toString();
        if (!update_detail::parseStrictReleaseVersion(
                tagName, releaseVersion, canonicalReleaseVersion)) {
            setCheckFailure(UpdateCheckStatus::InvalidResponse,
                            "GitHub release has a malformed tag: " + tagName);
            return;
        }
        if (!update_detail::parseStrictReleaseVersion(
                currentVersion, installedVersion, canonicalInstalledVersion)) {
            setCheckFailure(UpdateCheckStatus::InvalidResponse,
                            "Installed version is not strict semver: " + currentVersion);
            return;
        }

        // Startup compares the host only. Explicit maintenance still needs the
        // published package so each discovered Receiver can be compared separately.
        if (!receiverOnly && releaseVersion <= installedVersion) {
            checkStatus_.store(UpdateCheckStatus::UpToDate, std::memory_order_release);
            return;
        }

        const auto downloadUrl = update_detail::releasePackageUrl(
            object->getProperty("assets"), canonicalReleaseVersion);
        if (downloadUrl.isEmpty()) {
            setCheckFailure(UpdateCheckStatus::InvalidResponse,
                            "Expected a single official package for this platform and version");
            return;
        }

#if JUCE_WINDOWS
        if (receiverOnly) {
            juce::MessageManager::callAsync([this, alive = alive_, requestGeneration,
                                           canonicalReleaseVersion, downloadUrl] {
                if (!alive->load() || requestGeneration != updateCheckRequestGeneration_.load())
                    return;
                maintenanceCheckPending_ = false;
                if (startupAttemptWaiting_.isEmpty()) stopTimer();
                if (maintenanceDialog_) maintenanceDialog_->exitModalState(0);
                maintenanceDialog_.reset();
                latestVersion_ = canonicalReleaseVersion;
                latestDownloadUrl_ = downloadUrl;
                checkStatus_.store(UpdateCheckStatus::UpToDate, std::memory_order_release);
                prepareReceiverUpdate(true);
            });
            return;
        }
#endif
        if (!postUpdateAvailable(requestGeneration,
                                 canonicalReleaseVersion,
                                 downloadUrl)) {
            setCheckFailure(UpdateCheckStatus::InvalidResponse,
                            "Could not queue the update result on the message thread");
        }
    })) {
        if (updateCheckInProgress_.load(std::memory_order_acquire)) {
            // Another check won the lifecycle race. Keep its observable state.
            juce::Logger::writeToLog("[APP] Update check already in progress");
        } else {
            // std::thread construction can fail. Do not leave the UI-facing
            // state stuck at Checking when no worker exists.
            setCheckFailure(UpdateCheckStatus::InvalidResponse,
                            "Could not start the update-check worker");
        }
    }
}

void UpdateChecker::checkForReceiverUpdate()
{
#if JUCE_WINDOWS
    if (receiverFlowActive_ || companionProcess_ || downloadInProgress_.load()
        || updateCheckInProgress_.load()) {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
            "Update in Progress", "Please finish the current update check or installation first.");
        return;
    }
    receiverFlowActive_ = true;
    maintenanceCheckPending_ = true;
    maintenanceDialog_ = std::make_unique<juce::AlertWindow>(
        "Receiver Update", "Checking the latest published release...",
        juce::MessageBoxIconType::NoIcon);
    maintenanceDialog_->enterModalState(true, nullptr, false);
    checkForUpdateImpl(true);
    startTimer(250);
#endif
}

void UpdateChecker::timerCallback()
{
#if JUCE_WINDOWS
    if (!startupAttemptWaiting_.isEmpty()) pollStartupCompletion();
    if (startupAttemptWaiting_.isEmpty() && !maintenanceCheckPending_ && companionProcess_ == nullptr)
        stopTimer();
    if (maintenanceCheckPending_) {
        const auto status = getCheckStatus();
        if (status == UpdateCheckStatus::Checking) return;
        maintenanceCheckPending_ = false;
        receiverFlowActive_ = false;
        if (startupAttemptWaiting_.isEmpty()) stopTimer();
        if (maintenanceDialog_) maintenanceDialog_->exitModalState(0);
        maintenanceDialog_.reset();
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Receiver Update", getLastCheckError() + "\nPlease try again later.");
        return;
    }
    if (companionProcess_) {
        DWORD exitCode = STILL_ACTIVE;
        if (::GetExitCodeProcess(static_cast<HANDLE>(companionProcess_), &exitCode)
            && exitCode == STILL_ACTIVE) return;
        ::CloseHandle(static_cast<HANDLE>(companionProcess_));
        companionProcess_ = nullptr;
        receiverFlowActive_ = false;
        if (startupAttemptWaiting_.isEmpty()) stopTimer();
        if (maintenanceDialog_) maintenanceDialog_->exitModalState(0);
        maintenanceDialog_.reset();
        const auto result = juce::JSON::parse(companionResultFile_);
        const bool success = result.getProperty("success", false);
        juce::String message;
        if (success) {
            message = "Receiver update complete. You can reopen OBS or your audio application.\n"
                      "DirectPipe and your saved settings were kept running and unchanged.";
        } else {
            message = result.getProperty("error", "The installer did not report a result.").toString();
            if (result.getProperty("rollbackSucceeded", false))
                message += "\nPrevious files were preserved or restored.";
            message += "\nDetails: " + companionResultFile_.getFullPathName()
                     + "\nClose applications using the Receiver, then check again.";
        }
        juce::Logger::writeToLog("[APP] Receiver update: " + message);
        juce::AlertWindow::showMessageBoxAsync(success ? juce::MessageBoxIconType::InfoIcon
                                                     : juce::MessageBoxIconType::WarningIcon,
                                              "Receiver Update", message);
    }
#endif
}

#if JUCE_WINDOWS
void UpdateChecker::runReceiverInspection(std::function<void()> task)
{
    // Message-thread entry only. A preceding inspection posts its result only
    // after all I/O has finished, so reaping it here never waits on that I/O.
    if (receiverInspectionThread_.joinable()) receiverInspectionThread_.join();
    const auto failed = [this, alive = alive_] {
        juce::MessageManager::callAsync([this, alive] {
            if (!alive->load()) return;
            if (maintenanceDialog_) maintenanceDialog_->exitModalState(0);
            maintenanceDialog_.reset();
            receiverFlowActive_ = false;
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                "Receiver Update", "The installation check could not finish. No files were replaced. Please retry.");
        });
    };
    try {
        receiverInspectionThread_ = std::thread([task = std::move(task), failed] {
            try { task(); } catch (...) { failed(); }
        });
    } catch (...) { failed(); }
}

void UpdateChecker::prepareReceiverUpdate(bool receiverOnly, const juce::File& customFolder)
{
    // Discovery reads metadata without loading plug-ins. A custom directory is
    // added to the standard search roots; it does not authorize a new install.
    if (companionProcess_ || downloadInProgress_.load()) return;
    receiverFlowActive_ = true;
    maintenanceDialog_ = std::make_unique<juce::AlertWindow>("Receiver Update",
        "Finding installed Receivers...", juce::MessageBoxIconType::NoIcon);
    maintenanceDialog_->enterModalState(true, nullptr, false);
    runReceiverInspection([this, alive = alive_, receiverOnly, customFolder] {
        auto found = update_detail::discoverInstalledReceivers(customFolder);
        juce::MessageManager::callAsync([this, alive, receiverOnly, found = std::move(found)]() mutable {
            if (!alive->load()) return;
            if (maintenanceDialog_) maintenanceDialog_->exitModalState(0);
            maintenanceDialog_.reset();
            showReceiverUpdatePlan(receiverOnly, std::move(found));
        });
    });
}

void UpdateChecker::showReceiverUpdatePlan(bool receiverOnly, update_detail::ReceiverDiscoveryResult found)
{
    std::vector<update_detail::ReceiverInstallTarget> targets;
    juce::String details = receiverOnly
        ? "DirectPipe will keep running. Installed Receivers older than v" + latestVersion_
              + " can be updated from that published release.\n\n"
        : "DirectPipe will close and restart after the update to v" + latestVersion_ + ".\n\n";
    for (const auto& target : found.targets) {
        const bool update = update_detail::receiverNeedsUpdate(target.installedVersion, latestVersion_);
        details += target.installPath + "\n  v" + target.installedVersion;
        details += update ? " -> v" + latestVersion_ : " (kept: same or newer version)";
        details += "\n\n";
        if (update) targets.push_back(target);
    }
    if (found.targets.empty())
        details += "No verified installed Receiver was found in the standard VST folders.\n"
                   "Use Choose Folder for a custom installation.\n\n";
    if (!found.warnings.isEmpty())
        details += "Some locations could not be verified:\n" + found.warnings.joinIntoString("\n") + "\n\n";
    if (!targets.empty())
        details += "Close OBS or other applications using these Receivers before continuing.\n"
                   "Windows may request administrator permission for protected folders.";
    auto* window = new ReceiverPlanDialog(details);
    if (!receiverOnly || !targets.empty()) window->addButton("Update", 1);
    window->addButton("Choose Folder...", 2);
    window->addButton("Later", 0);
    window->enterModalState(true, juce::ModalCallbackFunction::create(
        [this, alive = alive_, receiverOnly, targets](int choice) {
            if (!alive->load()) return;
            if (choice == 1) {
                checkReceiverUseAndUpdate(receiverOnly, targets);
            } else if (choice == 2) {
                auto chooser = std::make_shared<juce::FileChooser>("Select your Receiver installation folder");
                chooser->launchAsync(juce::FileBrowserComponent::openMode
                                     | juce::FileBrowserComponent::canSelectDirectories,
                    [this, alive, receiverOnly, chooser](const juce::FileChooser& selected) {
                        if (!alive->load()) return;
                        if (selected.getResult().isDirectory())
                            prepareReceiverUpdate(receiverOnly, selected.getResult());
                        else receiverFlowActive_ = false;
                    });
            } else receiverFlowActive_ = false;
        }), true);
}

void UpdateChecker::checkReceiverUseAndUpdate(
    bool receiverOnly, std::vector<update_detail::ReceiverInstallTarget> targets)
{
    checkReceiverUse(targets, [this, alive = alive_, receiverOnly, targets] {
        if (!alive->load()) return;
        receiverFlowActive_ = false;
        performUpdate(receiverOnly, targets);
    });
}

void UpdateChecker::checkReceiverUse(std::vector<update_detail::ReceiverInstallTarget> targets,
                                    std::function<void()> whenReady)
{
    // Read-only preflight: Retry repeats inspection after the user closes OBS or
    // another owner manually; Later cancels this flow. The installer rechecks use
    // and target identity because this UI check is not a lasting file lock.
    receiverFlowActive_ = true;
    maintenanceDialog_ = std::make_unique<juce::AlertWindow>("Receiver Update",
        "Checking whether the selected Receivers are in use...", juce::MessageBoxIconType::NoIcon);
    maintenanceDialog_->enterModalState(true, nullptr, false);
    runReceiverInspection([this, alive = alive_, targets, whenReady] {
      const auto usage = update_detail::queryReceiverUse(targets);
      juce::MessageManager::callAsync([this, alive, targets, whenReady, usage] {
        if (!alive->load()) return;
        if (maintenanceDialog_) maintenanceDialog_->exitModalState(0);
        maintenanceDialog_.reset();
        if (!targets.empty() && (!usage.inspectable || usage.busy)) {
        auto* window = new juce::AlertWindow("Receiver In Use",
            usage.busy
                ? "Close the applications using the selected Receiver, then retry.\n\n"
                    + usage.processes.joinIntoString("\n")
                : "Receiver access could not be verified. No files have been replaced.\n\n"
                    + usage.error,
            juce::MessageBoxIconType::WarningIcon);
        window->addButton("Retry", 1);
        window->addButton("Later", 0);
        window->enterModalState(true, juce::ModalCallbackFunction::create(
            [this, alive = alive_, targets, whenReady](int result) {
                if (!alive->load()) return;
                if (result == 1) checkReceiverUse(targets, whenReady);
                else receiverFlowActive_ = false;
            }), true);
        return;
        }
        receiverFlowActive_ = false;
        whenReady();
      });
    });
}
#endif

void UpdateChecker::showUpdateDialog()
{
    auto* window = new juce::AlertWindow(
        "Update Available",
        "New version v" + latestVersion_ + " is available.\n"
        "Current version: v" + juce::String(ProjectInfo::versionString) + "\n\n"
        "Would you like to update?",
        juce::MessageBoxIconType::InfoIcon);

#if JUCE_WINDOWS
    window->addButton("Update Now", 1);
#endif
    window->addButton("View on GitHub", 2);
    window->addButton("Later", 0);

    window->enterModalState(true, juce::ModalCallbackFunction::create(
        [this, alive = alive_](int result) {
            if (!alive->load()) return;
#if JUCE_WINDOWS
            if (result == 1) {
                prepareReceiverUpdate(false);
            } else
#endif
            if (result == 2) {
                juce::URL("https://github.com/LiveTrack-X/DirectPipe/releases/latest")
                    .launchInDefaultBrowser();
            }
        }), true);
}

// ─── Auto-Update (Windows only) ──────────────────────────────────────────

#if JUCE_WINDOWS
void UpdateChecker::performUpdate(bool receiverOnly,
                                  std::vector<update_detail::ReceiverInstallTarget> targets)
{
    if (latestDownloadUrl_.isEmpty()) {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon,
            "Update Error",
            "Download URL not found.\nPlease download manually from GitHub.",
            "OK");
        juce::URL("https://github.com/LiveTrack-X/DirectPipe/releases/latest")
            .launchInDefaultBrowser();
        return;
    }

    // std::thread::joinable() remains true after a worker has returned. Reap a
    // completed attempt first, then use the explicit running flag to distinguish
    // a real in-progress download from a finished thread awaiting join().
    reapFinishedDownloadThread();
    if (downloadInProgress_.load(std::memory_order_acquire)) {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon,
            "Update in Progress",
            "A download is already in progress. Please wait for it to finish.",
            "OK");
        return;
    }

    // Selected Receiver targets use an isolated companion transaction. A host-only
    // update with no eligible Receiver keeps the existing batch-script path.
    auto currentExe = juce::File::getSpecialLocation(
        juce::File::currentExecutableFile);
    const bool companionUpdate = receiverOnly || !targets.empty();
    auto companionDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getChildFile("DirectPipe-update-" + juce::Uuid().toString());
    const auto hostWorkDir = companionDir; // Caller-writable even for Program Files installations.
    const auto hostInstallStageDir = currentExe.getParentDirectory()
        .getChildFile(".dp-update-" + juce::Uuid().toString());
    auto updateDir = companionUpdate ? companionDir.getChildFile("expanded")
                                    : hostWorkDir.getChildFile("expanded");
    auto batchFile = hostWorkDir.getChildFile(kUpdateBatchFile);

    // Only the message thread updates the value referenced by the progress bar.
    auto progressDlg = std::make_shared<std::unique_ptr<juce::AlertWindow>>(
        std::make_unique<juce::AlertWindow>("Updating...",
            "Downloading v" + latestVersion_ + "...",
            juce::MessageBoxIconType::NoIcon));
    downloadProgress_ = -1.0;
    (*progressDlg)->addProgressBarComponent(downloadProgress_);
    (*progressDlg)->enterModalState(true, nullptr, false);

    auto downloadUrl = latestDownloadUrl_;
    auto version = latestVersion_;
    std::array<int, 3> versionComponents{};
    juce::String canonicalVersion;
    if (!update_detail::parseStrictReleaseVersion(version, versionComponents, canonicalVersion)) {
        (*progressDlg)->exitModalState(0);
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon,
            "Update Error",
            "The release version is invalid. Please download manually from GitHub.",
            "OK");
        return;
    }

    version = canonicalVersion;
    bool isZip = downloadUrl.endsWithIgnoreCase(".zip");
    const auto currentProcessId = static_cast<unsigned long>(::GetCurrentProcessId());

    const bool workerStarted = startDownloadWorker(
        [this, alive = alive_, downloadUrl, updateDir, batchFile, currentExe,
         version, isZip, currentProcessId, progressDlg, receiverOnly, targets,
         companionUpdate, companionDir, hostWorkDir, hostInstallStageDir]() {
        const auto reportProgress = [this, alive, progressDlg](double fraction, juce::String message) {
            juce::MessageManager::callAsync([this, alive, progressDlg, fraction, message] {
                if (!alive->load() || !*progressDlg) return;
                downloadProgress_ = fraction;
                if (message.isNotEmpty()) (*progressDlg)->setMessage(message);
            });
        };
        const auto hostResultFile = hostUpdateResultFile();
        const auto hostLogFile = hostWorkDir.getChildFile("update.log");
        const auto reportHostFailure = [receiverOnly, hostResultFile, hostLogFile, version, currentExe](
            const juce::String& stage, const juce::String& error) {
            juce::Logger::writeToLog("[APP] Update " + stage + ": " + error);
            if (receiverOnly) return;
            hostLogFile.appendText("[update] " + stage + ": " + error + "\n");
            auto data = std::make_unique<juce::DynamicObject>();
            data->setProperty("success", false); data->setProperty("inProgress", false);
            data->setProperty("stage", stage); data->setProperty("error", error);
            data->setProperty("rollbackSucceeded", true); data->setProperty("expectedVersion", version);
            data->setProperty("currentExePath", currentExe.getFullPathName());
            data->setProperty("logFilePath", hostLogFile.getFullPathName());
            juce::TemporaryFile temporary(hostResultFile);
            if (temporary.getFile().replaceWithText(juce::JSON::toString(juce::var(data.release()))))
                temporary.overwriteTargetFileWithTemporary();
        };
        const auto savePendingHostReceipt = [hostResultFile, hostLogFile, version, currentExe](
                const update_detail::WindowsUpdateInstallSpec& spec) {
            const auto privateAck = update_detail::startupAckFileForAttempt(hostResultFile, spec.startupAttemptId);
            if (!spec.requireStartupAck || juce::File(spec.resultFilePath) != hostResultFile
                || privateAck == juce::File{} || juce::File(spec.startupAckFilePath) != privateAck)
                return false;
            auto data = std::make_unique<juce::DynamicObject>();
            data->setProperty("success", false); data->setProperty("inProgress", true);
            data->setProperty("stage", "prepared"); data->setProperty("expectedVersion", version);
            data->setProperty("currentExePath", currentExe.getFullPathName());
            data->setProperty("logFilePath", hostLogFile.getFullPathName());
            data->setProperty("requireStartupAck", true);
            data->setProperty("startupAttemptId", spec.startupAttemptId);
            data->setProperty("startupAckFilePath", privateAck.getFullPathName());
            data->setProperty("startupAckTimeoutMs", spec.startupAckTimeoutMs);
            data->setProperty("filesCommitted", false); data->setProperty("startupReady", false);
            data->setProperty("backupCleanupSucceeded", false);
            juce::TemporaryFile temporary(hostResultFile);
            return temporary.getFile().replaceWithText(juce::JSON::toString(juce::var(data.release()), true))
                && temporary.overwriteTargetFileWithTemporary();
        };
        if (!receiverOnly && (!hostResultFile.getParentDirectory().createDirectory()
                                 || !hostWorkDir.createDirectory()
                                 || !hostLogFile.replaceWithText("[update] download: " + version + "\n"))) {
            reportHostFailure("preflight", "Could not create the update log/staging directory. Check write permissions and free space.");
            juce::MessageManager::callAsync([alive, progressDlg] {
                if (!alive->load()) return;
                if (*progressDlg) (*progressDlg)->exitModalState(0);
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Update Failed", "Could not prepare update diagnostics. DirectPipe was not changed. Check write permissions and free space.");
            });
            return;
        }
        // Download the file
        juce::URL url(downloadUrl);
        int statusCode = 0;
        auto stream = url.createInputStream(
            juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                .withConnectionTimeoutMs(15000)
                .withStatusCode(&statusCode));

        if (!stream || statusCode != 200) {
            reportHostFailure("download", "Could not download the update (HTTP " + juce::String(statusCode) + "). Retry or download manually.");
            juce::MessageManager::callAsync([alive, progressDlg]() {
                if (!alive->load()) return;
                if (*progressDlg)
                    (*progressDlg)->exitModalState(0);
                juce::AlertWindow::showMessageBoxAsync(
                    juce::MessageBoxIconType::WarningIcon,
                    "Download Failed",
                    "Could not download the update.\nPlease try again or download manually.",
                    "OK");
            });
            return;
        }

        // Determine download target
        if (companionUpdate) companionDir.createDirectory();
        auto downloadFile = companionUpdate ? companionDir.getChildFile(kUpdateZip)
            : hostWorkDir.getChildFile(isZip ? kUpdateZip : kUpdateExe);

        // Write to file
        const auto expectedBytes = stream->getTotalLength();
        juce::int64 received = 0;
        bool writeFailed = false;
        bool tooLarge = expectedBytes > maxPackageBytes;
        {
            juce::FileOutputStream output(downloadFile);
            if (!output.openedOk()) {
                reportHostFailure("download-write", "Could not write the downloaded update. Check permissions, free space and file locks.");
                juce::MessageManager::callAsync([alive, progressDlg]() {
                    if (!alive->load()) return;
                    if (*progressDlg)
                        (*progressDlg)->exitModalState(0);
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::MessageBoxIconType::WarningIcon,
                        "Update Error",
                        "Could not write update file.\nCheck write permissions.",
                        "OK");
                });
                return;
            }

            writeFailed = !output.setPosition(0) || output.truncate().failed();
            char buffer[32768];
            double nextRefresh = 0.0;
            while (!writeFailed && !tooLarge && !stream->isExhausted()) {
                const auto bytesRead = stream->read(buffer, sizeof(buffer));
                if (bytesRead <= 0) break;
                if (received > maxPackageBytes - bytesRead) {
                    tooLarge = true;
                    break;
                }
                writeFailed = !output.write(buffer, static_cast<size_t>(bytesRead));
                received += bytesRead;
                const auto now = juce::Time::getMillisecondCounterHiRes();
                if (now >= nextRefresh) {
                    nextRefresh = now + 100.0;
                    const auto fraction = expectedBytes > 0
                        ? juce::jmin(1.0, static_cast<double>(received) / static_cast<double>(expectedBytes))
                        : -1.0;
                    reportProgress(fraction, "Downloading v" + version + "  "
                        + juce::File::descriptionOfSizeInBytes(received));
                }
            }
            output.flush();
            writeFailed = writeFailed || output.getStatus().failed();
        }

        // Verify downloaded file — size check
        if (tooLarge || writeFailed || (expectedBytes > 0 && received != expectedBytes)
            || received < 100 * 1024 || downloadFile.getSize() != received) {
            const juce::String reason = tooLarge ? "The update exceeds the 256 MiB download limit." : writeFailed
                ? "Could not save the update. Check disk space and write permissions."
                : "Download incomplete. Check the connection and retry.";
            reportHostFailure(writeFailed ? "download-write" : "download", reason);
            downloadFile.deleteFile();
            juce::MessageManager::callAsync([alive, progressDlg, reason]() {
                if (!alive->load()) return;
                if (*progressDlg)
                    (*progressDlg)->exitModalState(0);
                juce::AlertWindow::showMessageBoxAsync(
                    juce::MessageBoxIconType::WarningIcon,
                    "Download Failed",
                    reason,
                    "OK");
            });
            return;
        }

        reportProgress(-1.0, "Verifying the download (SHA-256)...");
        juce::String expectedHash;
        // Verify downloaded file — SHA-256 integrity check
        {
            const bool checksumRequired = update_detail::releaseRequiresChecksum(version);
            const auto remoteAssetName = juce::URL::removeEscapeChars(
                downloadUrl.fromLastOccurrenceOf("/", false, false));
            const auto checksumUrl =
                downloadUrl.upToLastOccurrenceOf("/", true, false) + "checksums.sha256";
            int checksumStatus = 0;
            auto checksumStream = juce::URL(checksumUrl).createInputStream(
                juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                    .withConnectionTimeoutMs(5000)
                    .withStatusCode(&checksumStatus));

            bool checksumEntryValid = false;
            if (checksumStream && checksumStatus == 200) {
                checksumEntryValid = update_detail::parseExpectedSha256(
                    readReleaseText(*checksumStream, maxChecksumBytes), remoteAssetName, expectedHash);
            }

            auto failIntegrityCheck =
                [downloadFile, alive, progressDlg, reportHostFailure](juce::String reason) mutable {
                reportHostFailure("checksum", reason);
                downloadFile.deleteFile();
                juce::Logger::writeToLog("[APP] Update integrity verification failed: " + reason);
                juce::MessageManager::callAsync([alive, progressDlg, reason]() mutable {
                    if (!alive->load()) return;
                    if (*progressDlg)
                        (*progressDlg)->exitModalState(0);
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::MessageBoxIconType::WarningIcon,
                        "Integrity Check Failed",
                        reason + "\nDirectPipe was not changed. Please download manually from GitHub.",
                        "OK");
                });
                };

            if (!checksumEntryValid) {
                if (checksumRequired) {
                    const auto reason = checksumStatus == 200
                        ? "The release checksum does not contain a valid exact entry for "
                              + remoteAssetName + "."
                        : "The release checksum could not be downloaded (HTTP "
                              + juce::String(checksumStatus) + ").";
                    failIntegrityCheck(reason);
                    return;
                }
                juce::Logger::writeToLog(
                    "[APP] Legacy release has no usable checksum; continuing for compatibility");
            } else {
                juce::FileInputStream input(downloadFile);
                if (!input.openedOk()) {
                    if (checksumRequired) {
                        failIntegrityCheck("The downloaded update could not be read for verification.");
                        return;
                    }
                } else {
                    const auto actualHash = juce::SHA256(input).toHexString().toLowerCase();
                    if (actualHash != expectedHash) {
                        failIntegrityCheck("The downloaded update hash does not match the release checksum.");
                        return;
                    }
                    juce::Logger::writeToLog("[APP] SHA-256 verified: " + actualHash);
                }
            }
        }

        reportProgress(-1.0, "Preparing the installation...");
        // The companion independently revalidates the ZIP hash, source identities,
        // selected destination versions and file use immediately before replacement.
        if (companionUpdate) {
            update_detail::WindowsUpdateInstallSpec spec;
            spec.currentExePath = currentExe.getFullPathName();
            spec.downloadedFilePath = downloadFile.getFullPathName();
            spec.stagedExePath = companionDir.getChildFile(kUpdateExe).getFullPathName();
            spec.backupExePath = currentExe.getSiblingFile(kBackupExe).getFullPathName();
            spec.updateDirPath = updateDir.getFullPathName();
            spec.expectedVersion = version;
            spec.isZip = isZip;
            spec.receiverTargets = targets;
            spec.skipHostUpdate = receiverOnly;
            spec.processId = currentProcessId;
            spec.resultFilePath = receiverOnly ? companionDir.getChildFile("result.json").getFullPathName()
                                               : hostResultFile.getFullPathName();
            spec.updatedFlagPath = currentExe.getSiblingFile(kUpdatedFlag).getFullPathName();
            spec.relaunchHostAfterUpdate = !receiverOnly;
            spec.expectedPackageSha256 = expectedHash;
            spec.requireStartupAck = !receiverOnly;
            if (!receiverOnly) {
                spec.logFilePath = hostLogFile.getFullPathName();
                spec.startupAttemptId = juce::Uuid().toString();
                spec.startupAckFilePath = update_detail::startupAckFileForAttempt(
                    hostResultFile, spec.startupAttemptId).getFullPathName();
                if (!savePendingHostReceipt(spec)) {
                    reportHostFailure("preflight", "Could not save the paired host startup receipt. Check write permissions and file locks.");
                    juce::MessageManager::callAsync([alive, progressDlg] {
                        if (!alive->load()) return;
                        if (*progressDlg) (*progressDlg)->exitModalState(0);
                        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                            "Update Failed", "Could not prepare update startup confirmation. DirectPipe is still running; no files were replaced.");
                    });
                    return;
                }
            }
            // Use the same path rules as installation while this host is still
            // running. This child only extracts into the private download folder;
            // no elevation, installation writes, host wait, or relaunch occurs.
            auto preflightSpec = spec;
            preflightSpec.resultFilePath = companionDir.getChildFile("preflight-result.json").getFullPathName();
            preflightSpec.requireStartupAck = false;
            preflightSpec.startupAttemptId.clear();
            preflightSpec.startupAckFilePath.clear();
            const auto preflightFile = companionDir.getChildFile("preflight.ps1");
            const auto preflightScript = update_detail::buildWindowsCompanionInstallPowerShell(preflightSpec, true);
            juce::String preparationError;
            juce::ChildProcess preflight;
            const auto powershell = juce::File::getSpecialLocation(juce::File::windowsSystemDirectory)
                .getChildFile("WindowsPowerShell/v1.0/powershell.exe").getFullPathName();
            if (preflightScript.isEmpty() || !preflightFile.replaceWithText(preflightScript, false, true)
                || !preflight.start(juce::StringArray{powershell, "-NoProfile", "-NonInteractive",
                    "-ExecutionPolicy", "Bypass", "-File", preflightFile.getFullPathName()})) {
                preparationError = "Could not start the update path check.";
            } else {
                const auto deadline = juce::Time::getMillisecondCounterHiRes() + 90000.0;
                while (preflight.isRunning() && alive->load()
                       && juce::Time::getMillisecondCounterHiRes() < deadline)
                    preflight.waitForProcessToFinish(100);
                if (preflight.isRunning()) {
                    preflight.kill();
                    preflight.waitForProcessToFinish(5000);
                    preparationError = "The update path check did not finish. Please retry.";
                } else {
                    const auto checked = juce::JSON::parse(juce::File(preflightSpec.resultFilePath).loadFileAsString());
                    if (preflight.getExitCode() != 0 || !static_cast<bool>(checked["success"])) {
                        preparationError = checked["error"].toString();
                        if (preparationError.isEmpty()) preparationError = "The update paths could not be verified.";
                    }
                }
            }
            if (!alive->load()) return;
            const auto script = update_detail::buildWindowsCompanionInstallPowerShell(spec);
            const auto scriptFile = companionDir.getChildFile("install.ps1");
            const bool prepared = preparationError.isEmpty() && script.isNotEmpty()
                && scriptFile.replaceWithText(script, false, true);
            juce::MessageManager::callAsync([this, alive, progressDlg, prepared, scriptFile,
                                            receiverOnly, targets, spec, preparationError] {
                if (!alive->load()) return;
                if (*progressDlg) (*progressDlg)->exitModalState(0);
                if (!prepared) {
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                        "Update Failed", (preparationError.isEmpty()
                            ? "Could not prepare a verified Receiver update." : preparationError)
                            + "\nDirectPipe is still running; no installed files were replaced.");
                    return;
                }
                // A retry here keeps the already verified download; no second download is needed.
                checkReceiverUse(targets, [this, alive, scriptFile, receiverOnly, targets, spec] {
                if (!alive->load()) return;
                bool elevate = std::any_of(targets.begin(), targets.end(),
                    [](const auto& target) { return target.needsElevation; });
                // Receiver ACL/root checks are not enough for paired updates:
                // the host executable's destination may also need elevation.
                if (!receiverOnly && !elevate) {
                    const auto probe = juce::File(spec.currentExePath).getParentDirectory()
                        .getChildFile(".DirectPipe-write-probe-" + juce::Uuid().toString()).getFullPathName();
                    HANDLE access = ::CreateFileW(probe.toWideCharPointer(), GENERIC_WRITE | DELETE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_NEW,
                        FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
                    elevate = access == INVALID_HANDLE_VALUE;
                    if (access != INVALID_HANDLE_VALUE) ::CloseHandle(access);
                }
                const auto powershell = juce::File::getSpecialLocation(juce::File::windowsSystemDirectory)
                    .getChildFile("WindowsPowerShell/v1.0/powershell.exe").getFullPathName();
                const auto arguments = "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File \""
                                       + scriptFile.getFullPathName() + "\"";
                SHELLEXECUTEINFOW launch{};
                launch.cbSize = sizeof(launch);
                launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
                launch.lpVerb = elevate ? L"runas" : L"open";
                launch.lpFile = powershell.toWideCharPointer();
                launch.lpParameters = arguments.toWideCharPointer();
                launch.nShow = SW_HIDE;
                if (!::ShellExecuteExW(&launch) || !launch.hProcess) {
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
                        "Update Not Started", "The installer could not start or administrator permission was cancelled."
                                              "\nDirectPipe is still running; no files were replaced.");
                    return;
                }
                // Quit only after a paired installer has started. Receiver-only
                // work keeps the audio host alive and polls the child result file.
                if (receiverOnly) {
                    companionProcess_ = launch.hProcess;
                    companionResultFile_ = juce::File(spec.resultFilePath);
                    receiverFlowActive_ = true;
                    maintenanceDialog_ = std::make_unique<juce::AlertWindow>("Receiver Update",
                        "Updating the selected Receivers. DirectPipe will keep running...",
                        juce::MessageBoxIconType::NoIcon);
                    maintenanceDialog_->enterModalState(true, nullptr, false);
                    startTimer(250);
                } else {
                    showInstallProgress(launch.hProcess, spec);
                    ::CloseHandle(launch.hProcess);
                    juce::JUCEApplication::getInstance()->systemRequestedQuit();
                }
                });
            });
            return;
        }

        // Legacy host-only batch installer (no selected Receiver destinations).
        auto currentPath = currentExe.getFullPathName().replace("/", "\\");
        auto downloadPath = downloadFile.getFullPathName().replace("/", "\\");
        auto backupPath = currentExe.getSiblingFile(kBackupExe)
                              .getFullPathName().replace("/", "\\");
        auto updateDirPath = updateDir.getFullPathName().replace("/", "\\");

        update_detail::WindowsUpdateInstallSpec hostSpec {
            currentPath, downloadPath,
            hostInstallStageDir.getChildFile(kUpdateExe).getFullPathName(), backupPath,
            updateDirPath, version, isZip,
        };
        hostSpec.processId = currentProcessId;
        hostSpec.resultFilePath = hostResultFile.getFullPathName();
        hostSpec.logFilePath = hostLogFile.getFullPathName();
        hostSpec.previousBackupExePath = hostInstallStageDir.getChildFile("previous-backup.exe").getFullPathName();
        hostSpec.updatedFlagPath = currentExe.getSiblingFile(kUpdatedFlag).getFullPathName();
        hostSpec.expectedPackageSha256 = expectedHash;
        hostSpec.relaunchHostAfterUpdate = true; // Real updater retains the existing restart behavior.
        hostSpec.requireStartupAck = true;
        hostSpec.startupAttemptId = juce::Uuid().toString();
        hostSpec.startupAckFilePath = update_detail::startupAckFileForAttempt(
            hostResultFile, hostSpec.startupAttemptId).getFullPathName();
        const auto operation = update_detail::buildWindowsHostUpdateScript(hostSpec);
        if (operation.isEmpty()) {
            reportHostFailure("prepare", "The host update plan was invalid. No installed files were changed.");
            juce::MessageManager::callAsync([alive, progressDlg]() {
                if (!alive->load()) return;
                if (*progressDlg) (*progressDlg)->exitModalState(0);
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Update Failed", "Could not prepare the update transaction. DirectPipe was not changed; check the update log.");
            });
            return;
        }
        if (!savePendingHostReceipt(hostSpec)) {
            reportHostFailure("preflight", "The update result could not be saved. Check write permissions, file locks and free space.");
            juce::MessageManager::callAsync([alive, progressDlg]() {
                if (!alive->load()) return;
                if (*progressDlg) (*progressDlg)->exitModalState(0);
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Update Failed", "Could not save update diagnostics. DirectPipe was not changed; check permissions and file locks.");
            });
            return;
        }
        const auto script = "@echo off\r\nchcp 65001 > nul\r\n" + operation;

        if (!batchFile.replaceWithText(script)) {
            reportHostFailure("launch", "Could not create the update installer script. Check write permissions and file locks.");
            juce::Logger::writeToLog("[APP] Failed to create update installer script: "
                + batchFile.getFullPathName());
            juce::MessageManager::callAsync([alive, progressDlg]() {
                if (!alive->load()) return;
                if (*progressDlg)
                    (*progressDlg)->exitModalState(0);
                juce::AlertWindow::showMessageBoxAsync(
                    juce::MessageBoxIconType::WarningIcon,
                    "Update Failed",
                    "Could not create the update installer. DirectPipe was not changed.",
                    "OK");
            });
            return;
        }

        juce::MessageManager::callAsync([alive, batchFile, progressDlg, reportHostFailure, currentExe, hostSpec]() {
            if (!alive->load()) return;
            if (*progressDlg)
                (*progressDlg)->exitModalState(0);
            const auto probe = currentExe.getParentDirectory()
                .getChildFile(".DirectPipe-write-probe-" + juce::Uuid().toString()).getFullPathName();
            HANDLE access = ::CreateFileW(probe.toWideCharPointer(), GENERIC_WRITE | DELETE,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_NEW,
                FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
            const bool elevate = access == INVALID_HANDLE_VALUE;
            if (access != INVALID_HANDLE_VALUE) ::CloseHandle(access);
            const auto installerPath = batchFile.getFullPathName();
            const auto powershell = juce::File::getSpecialLocation(juce::File::windowsSystemDirectory)
                .getChildFile("WindowsPowerShell/v1.0/powershell.exe").getFullPathName();
            const auto arguments = update_detail::buildWindowsHostUpdateLauncherArguments(installerPath);
            SHELLEXECUTEINFOW launch{};
            launch.cbSize = sizeof(launch);
            launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
            launch.lpVerb = elevate ? L"runas" : L"open";
            launch.lpFile = powershell.toWideCharPointer();
            launch.lpParameters = arguments.toWideCharPointer();
            launch.nShow = SW_HIDE;
            if (!::ShellExecuteExW(&launch) || !launch.hProcess) {
                reportHostFailure("launch", "Could not launch the update installer, or permission was cancelled. No installed files were changed.");
                juce::AlertWindow::showMessageBoxAsync(
                    juce::MessageBoxIconType::WarningIcon,
                    "Update Failed",
                    "Could not launch the update installer. DirectPipe was not changed.",
                    "OK");
                return;
            }
            showInstallProgress(launch.hProcess, hostSpec);
            ::CloseHandle(launch.hProcess);
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        });
        });

    if (!workerStarted) {
        if (*progressDlg)
            (*progressDlg)->exitModalState(0);
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon,
            "Update Error",
            "Could not start the update worker. Please try again.",
            "OK");
    }
}
#endif // JUCE_WINDOWS

} // namespace directpipe
