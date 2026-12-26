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
 * @file UpdateChecker.h
 * @brief Published-release checks and explicit Windows Receiver maintenance.
 *
 * Startup reports only a strictly newer host release. Settings maintenance can
 * separately find older Receiver installations, preview exact destinations and
 * ask the user to close audio applications. File inspection/downloads run off
 * the message thread; dialogs, installer launch and result polling run on it.
 */
#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>
#include <functional>
#include <utility>
#include "ReceiverUpdateSupport.h"

namespace directpipe {

namespace update_detail {
/** Current release line: checksum metadata is mandatory from v4.2.0 onward. */
bool releaseRequiresChecksum(const juce::String& version);

/** Accept one official package for this platform and canonical release version. */
juce::String releasePackageUrl(const juce::var& assets, const juce::String& version);

/** Find one exact asset entry and validate its 64-character SHA-256 value. */
bool parseExpectedSha256(const juce::String& checksumContent,
                         const juce::String& assetName,
                         juce::String& expectedHash);
#if JUCE_WINDOWS
/** Remove transient updater files while preserving the known-good backup executable. */
void cleanupTransientUpdateFiles(const juce::File& executableDirectory);
#endif
} // namespace update_detail

enum class UpdateCheckStatus {
    Idle,
    Checking,
    UpToDate,
    UpdateAvailable,
    NetworkError,
    ApiError,
    InvalidResponse,
};

class UpdateChecker : private juce::Timer {
public:
    UpdateChecker();
    ~UpdateChecker();

    /** Start a background GitHub check. Equal/older host releases stay quiet;
        result callbacks are posted to the message thread. */
    void checkForUpdate();

    /** Message-thread Windows maintenance entry: preview strictly older installed
        Receivers even if this host is current/ahead. Receiver-only installation
        keeps the host running; it never downgrades a Receiver or kills its host. */
    void checkForReceiverUpdate();

    /** Finalize update startup only after initial restore/preload and the saved
        window/tray policy have settled. New installers receive an ACK and own
        cleanup; old flag-only installers use verified legacy EXE cleanup. */
    void cleanupPreviousUpdate(bool applicationReady, const juce::String& readinessReason);

    /** Message-thread host-update dialog. Windows Update Now opens the Receiver
        destination preview before download; other platforms offer the release page. */
    void showUpdateDialog();

    bool isUpdateAvailable() const { return updateAvailable_.load(std::memory_order_acquire); }
    juce::String getLatestVersion() const { return latestVersion_; }
    UpdateCheckStatus getCheckStatus() const {
        return checkStatus_.load(std::memory_order_acquire);
    }
    juce::String getLastCheckError() const {
        std::lock_guard<std::mutex> lock(checkStateMutex_);
        return lastCheckError_;
    }

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    bool startUpdateCheckWorkerForTest(std::function<void()> work)
    {
        return startUpdateCheckWorker(std::move(work));
    }
    void reapFinishedUpdateCheckThreadForTest() { reapFinishedUpdateCheckThread(); }
    bool isUpdateCheckInProgressForTest() const {
        return updateCheckInProgress_.load(std::memory_order_acquire);
    }
    uint64_t beginUpdateCheckRequestForTest() { return beginUpdateCheckRequest(); }
    bool postUpdateAvailableForTest(uint64_t requestGeneration,
                                    const juce::String& version,
                                    const juce::String& downloadUrl)
    {
        return postUpdateAvailable(requestGeneration, version, downloadUrl);
    }
#endif

#if JUCE_WINDOWS && defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    bool startDownloadWorkerForTest(std::function<void()> work)
    {
        return startDownloadWorker(std::move(work));
    }
    void reapFinishedDownloadThreadForTest() { reapFinishedDownloadThread(); }
    bool isDownloadInProgressForTest() const
    {
        return downloadInProgress_.load(std::memory_order_acquire);
    }
    bool isDownloadThreadFinishedForTest() const
    {
        return downloadThreadFinished_.load(std::memory_order_acquire);
    }
    bool hasJoinableDownloadThreadForTest()
    {
        std::lock_guard<std::mutex> lock(downloadThreadMutex_);
        return downloadThread_.joinable();
    }
#endif

    /** Called on message thread when a newer release is found.
     *  Parameters: (version string, download URL). */
    std::function<void(const juce::String& version,
                       const juce::String& downloadUrl)> onUpdateAvailable;

    /** Called on message thread after detecting a host post-update flag at startup.
     *  Receiver-only results are handled by timerCallback without restarting the host.
     *  Parameter: version string from the flag file; not an OBS reload/audio check. */
    std::function<void(const juce::String& version)> onPostUpdateNotification;

private:
    void checkForUpdateImpl(bool receiverOnly);
    void timerCallback() override;
    bool startUpdateCheckWorker(std::function<void()> work);
    void reapFinishedUpdateCheckThread();
    void setCheckFailure(UpdateCheckStatus status, const juce::String& message);
    uint64_t beginUpdateCheckRequest();
    bool postUpdateAvailable(uint64_t requestGeneration,
                             const juce::String& version,
                             const juce::String& downloadUrl);

#if JUCE_WINDOWS
    bool startupMaintenanceHandled_ = false; // message thread, first settled startup only
    juce::String startupAttemptWaiting_;
    double startupCompletionDeadlineMs_ = 0.0;
    void pollStartupCompletion();
    void prepareReceiverUpdate(bool receiverOnly, const juce::File& customFolder = {});
    void showReceiverUpdatePlan(bool receiverOnly, update_detail::ReceiverDiscoveryResult found);
    void runReceiverInspection(std::function<void()> task);
    void checkReceiverUse(std::vector<update_detail::ReceiverInstallTarget> targets,
                          std::function<void()> whenReady);
    void checkReceiverUseAndUpdate(bool receiverOnly,
                                  std::vector<update_detail::ReceiverInstallTarget> targets);
    void performUpdate(bool receiverOnly = false,
                       std::vector<update_detail::ReceiverInstallTarget> targets = {});
    bool receiverFlowActive_ = false; // message thread only
    bool maintenanceCheckPending_ = false;
    juce::File companionResultFile_;
    void* companionProcess_ = nullptr; // Receiver-only installer handle; closing it does not kill the child
    std::unique_ptr<juce::AlertWindow> maintenanceDialog_;
    std::thread receiverInspectionThread_; // Discovery/exact-file use checks; joined before reuse/destruction
    bool startDownloadWorker(std::function<void()> work);
    void reapFinishedDownloadThread();
    double downloadProgress_ = -1.0;
    std::mutex downloadThreadMutex_;                      // [Protects downloadThread_ lifecycle/start/reap]
    std::thread downloadThread_;
    std::atomic<bool> downloadInProgress_{false};
    std::atomic<bool> downloadThreadFinished_{false};
#endif

    std::mutex updateCheckInvocationMutex_;
    std::mutex updateCheckThreadMutex_;
    std::thread updateCheckThread_;
    std::atomic<bool> updateCheckInProgress_{false};
    std::atomic<bool> updateCheckThreadFinished_{false};
    std::atomic<uint64_t> updateCheckRequestGeneration_{0};
    std::atomic<UpdateCheckStatus> checkStatus_{UpdateCheckStatus::Idle};
    mutable std::mutex checkStateMutex_;
    juce::String lastCheckError_;
    juce::String latestVersion_;
    juce::String latestDownloadUrl_;
    std::atomic<bool> updateAvailable_{false};

    /// Shared lifetime flag — set to false in destructor to invalidate pending callAsync lambdas
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UpdateChecker)
};

} // namespace directpipe
