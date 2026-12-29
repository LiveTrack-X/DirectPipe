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
 * @file AudioEngine.h
 * @brief Core audio engine: audio input, VST chain, and output routing
 *
 * Manages the audio device, VST plugin processing chain, and output
 * distribution to main output, monitor (headphones), IPC, and recorder.
 */
#pragma once

#include <JuceHeader.h>
#include "../ActionResult.h"
#include "DeviceState.h"
#include "VSTChain.h"
#include "OutputRouter.h"
#include "LatencyMonitor.h"
#include "MonitorOutput.h"
#include "AudioRecorder.h"
#include "SafetyLimiter.h"
#include "../IPC/SharedMemWriter.h"
#include "../Platform/EndpointChangeWatcher.h"
#include "../Util/ScopedGuard.h"

#include <atomic>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>

#include "../UI/NotificationBar.h"

namespace directpipe {

struct PendingNotification {
    juce::String message;
    NotificationLevel level = NotificationLevel::Error;
};

/** @brief Snapshot of audio settings for a specific driver type (for restore on type switch). */
struct DriverTypeSnapshot {
    juce::String inputDevice;
    juce::String outputDevice;
    double sampleRate = 0;
    int bufferSize = 0;
    juce::BigInteger inputChannels;   // Preserve per-driver channel routing
    juce::BigInteger outputChannels;  // Preserve per-driver channel routing
    bool outputNone = false;  // "None" output selection state
    bool monoInputEnabled = false;  // A single bit can also be a native mono mic in pair mode.
};

/**
 * @brief Main audio processing engine.
 *
 * Coordinates:
 * 1. Audio input (WASAPI/ASIO on Windows, CoreAudio on macOS, ALSA/JACK on Linux)
 * 2. VST chain processing with guarded state/lifecycle changes and routed bypass
 * 3. Output routing to monitor (headphones via separate shared-mode device)
 * 4. Mono/Stereo channel mode selection
 */
class AudioEngine : public juce::AudioIODeviceCallback,
                     public juce::ChangeListener {
public:
    AudioEngine();
    ~AudioEngine() override;

    /** Isolated recovery may register callbacks before any device is available.
        Use isCurrentAudioDeviceReady() to check actual stream readiness. */
    [[nodiscard]] bool initialize(bool isolatedRecovery = false);
    void shutdown();

    juce::AudioDeviceManager& getDeviceManager() { return deviceManager_; }
    VSTChain& getVSTChain() { return vstChain_; }
    OutputRouter& getOutputRouter() { return outputRouter_; }
    LatencyMonitor& getLatencyMonitor() { return latencyMonitor_; }
    AudioRecorder& getRecorder() { return recorder_; }
    SafetyLimiter& getSafetyLimiter() { return safetyLimiter_; }
    // Device type (ASIO / Windows Audio)
    [[nodiscard]] ActionResult setAudioDeviceType(const juce::String& typeName, const juce::String& preferredAsioDevice = {});
    juce::String getCurrentDeviceType() const;
    juce::StringArray getAvailableDeviceTypes();

    // Device selection validates playback and active channels before committing the route.
    [[nodiscard]] ActionResult setInputDevice(const juce::String& deviceName);   // [Message thread only]
    [[nodiscard]] ActionResult setOutputDevice(const juce::String& deviceName);  // [Message thread only]
    [[nodiscard]] ActionResult setAsioDevice(const juce::String& deviceName);    // [Message thread only]

    /** @brief Get the desired device type (survives fallback, unlike getCurrentDeviceType). */
    juce::String getDesiredDeviceType() const {
        juce::String desiredType;
        {
            const juce::SpinLock::ScopedLockType sl(desiredDeviceLock_);
            desiredType = desiredDeviceType_;
        }
        return desiredType.isEmpty() ? getCurrentDeviceType() : desiredType;
    }
    /** @brief Get the desired input/output device names (survive fallback). */
    juce::String getDesiredInputDevice() const { const juce::SpinLock::ScopedLockType sl(desiredDeviceLock_); return desiredInputDevice_; }
    juce::String getDesiredOutputDevice() const { const juce::SpinLock::ScopedLockType sl(desiredDeviceLock_); return desiredOutputDevice_; }
    /** @brief Get the desired SR/BS (survives driver fallback). */
    double getDesiredSampleRate() const { return desiredSampleRate_; }
    int getDesiredBufferSize() const { return desiredBufferSize_; }
    /** Adopt the device buffer and runtime rate, keeping an explicit rate request on mismatch. */
    void syncDesiredFromDevice();
    /** @brief Verify playback, negotiated parameters and active channels. */
    bool isCurrentAudioDeviceReady();
    /** @brief Re-applies the current desired setup if the audio device is stopped/invalid. */
    [[nodiscard]] ActionResult ensureAudioDeviceReady();
    /** @brief Remember saved startup device targets even if the first open fails. */
    void rememberRestoredDeviceTargets(const juce::String& deviceType,
                                       const juce::String& inputDevice,
                                       const juce::String& outputDevice,
                                       const juce::BigInteger& inputChannels = {},
                                       const juce::BigInteger& outputChannels = {},
                                       std::optional<bool> monoInput = std::nullopt);
    // Message thread. Keep the saved route independent of any temporary device.
    juce::BigInteger getPendingInputChannels() const { return pendingInputChannels_; }
    juce::BigInteger getPendingOutputChannels() const { return pendingOutputChannels_; }
    std::optional<bool> getPendingMonoInput() const { return pendingMonoInput_; }
    /** @brief Applies a full device setup as an intentional change, preventing false device-loss state. */
    [[nodiscard]] ActionResult applyAudioDeviceSetup(const juce::AudioDeviceManager::AudioDeviceSetup& setup,
                                                     const juce::String& context,
                                                     bool requireExactInput = false);
    // Dynamic capabilities (depends on current device type and device)
    juce::Array<double> getAvailableSampleRates() const;
    juce::Array<int> getAvailableBufferSizes() const;

    [[nodiscard]] ActionResult setBufferSize(int bufferSize);    // [Message thread only]
    [[nodiscard]] ActionResult setSampleRate(double sampleRate); // [Message thread only]

    /** @brief Pre-set SR/BS before device type switch (avoids intermediate restarts). */
    void presetAudioParams(double sampleRate, int bufferSize);

    /** @brief Show the ASIO control panel (only works when ASIO device is active). */
    bool showAsioControlPanel();

    // Channel names (useful for ASIO channel routing)
    juce::StringArray getInputChannelNames() const;
    juce::StringArray getOutputChannelNames() const;

    /** @brief Select contiguous inputs from firstChannel; defaults to a pair,
     *  with numChannels=1 for an explicit single physical input. */
    [[nodiscard]] ActionResult setActiveInputChannels(int firstChannel, int numChannels = 2);
    /** @brief Select contiguous outputs from firstChannel; defaults to a pair. */
    [[nodiscard]] ActionResult setActiveOutputChannels(int firstChannel, int numChannels = 2);

    /** Opt-in physical mono capture, separate from the legacy input fold-down.
     *  The flag setter changes capture policy without reopening the device. Use
     *  setInputCaptureMode() for UI changes that must also update the active input mask. */
    void setMonoInputEnabled(bool enabled) { monoInputEnabled_.store(enabled, std::memory_order_relaxed); }
    bool isMonoInputEnabled() const { return monoInputEnabled_.load(std::memory_order_relaxed); }
    [[nodiscard]] ActionResult setInputCaptureMode(bool monoInputEnabled, int firstPhysicalChannel);

    /** @brief Get the first active input channel index. */
    int getActiveInputChannelOffset() const;
    /** @brief Get the first active output channel index. */
    int getActiveOutputChannelOffset() const;

    void setMonitorEnabled(bool enabled) { outputRouter_.setEnabled(OutputRouter::Output::Monitor, enabled); }
    bool isMonitorEnabled() const { return outputRouter_.isEnabled(OutputRouter::Output::Monitor); }

    /** Open the shared-mode monitor at the main stream's rate with its own buffer preference. */
    [[nodiscard]] ActionResult setMonitorDevice(const juce::String& deviceName);
    juce::String getMonitorDeviceName() const { return monitorOutput_.getDeviceName(); }
    MonitorOutput& getMonitorOutput() { return monitorOutput_; }

    /** Set/get the monitor output buffer size (independent of main device). */
    [[nodiscard]] ActionResult setMonitorBufferSize(int bufferSize);
    int getMonitorBufferSize() const { return monitorOutput_.getPreferredBufferSize(); }

    void setChannelMode(int channels);
    int getChannelMode() const { return channelMode_.load(std::memory_order_relaxed); }

    // Keep every input path within the UI/API range; invalid values retain the
    // last valid gain instead of reaching the real-time audio multiplication.
    void setInputGain(float gain)
    {
        if (std::isfinite(gain))
            inputGain_.store(juce::jlimit(0.0f, 2.0f, gain), std::memory_order_relaxed);
    }
    float getInputGain() const { return inputGain_.load(std::memory_order_relaxed); }

    /** Final global output trim after Safety Guard (dB, default -0.3). */
    void setSafetyHeadroomEnabled(bool enabled) { safetyHeadroomEnabled_.store(enabled, std::memory_order_relaxed); }
    bool isSafetyHeadroomEnabled() const { return safetyHeadroomEnabled_.load(std::memory_order_relaxed); }

    /** Final global output trim after Safety Guard (dB, default -0.3). */
    void setSafetyHeadroomdB(float dB);
    float getSafetyHeadroomdB() const { return safetyHeadroomdB_.load(std::memory_order_relaxed); }

    void setMuted(bool muted) { muted_.store(muted, std::memory_order_release); }
    bool isMuted() const { return muted_.load(std::memory_order_acquire); }

    void setInputMuted(bool muted) { inputMuted_.store(muted, std::memory_order_relaxed); }
    bool isInputMuted() const { return inputMuted_.load(std::memory_order_relaxed); }

    void setOutputMuted(bool muted)
    {
        // User/settings intent is independent from the automatic safety mute.
        // Device recovery must never overwrite a concurrent manual mute.
        outputMuted_.store(muted, std::memory_order_seq_cst);
    }
    bool isOutputManuallyMuted() const
    {
        return outputMuted_.load(std::memory_order_seq_cst);
    }
    bool isOutputMuted() const
    {
        return outputMuted_.load(std::memory_order_seq_cst)
            || outputAutoMuted_.load(std::memory_order_seq_cst)
            || outputNone_.load(std::memory_order_seq_cst)
            || isRestoringSettings();
    }

    /** Message thread. Hold all audio routes silent while device and chain
        settings are being restored, independently of the saved mute intent. */
    class ScopedSettingsMute final {
    public:
        explicit ScopedSettingsMute(AudioEngine& engine) : depth_(engine.settingsMuteDepth_)
        {
            depth_.fetch_add(1, std::memory_order_acq_rel);
            engine.restoreRevision_.fetch_add(1, std::memory_order_release);
        }
        ~ScopedSettingsMute() { depth_.fetch_sub(1, std::memory_order_acq_rel); }
        ScopedSettingsMute(const ScopedSettingsMute&) = delete;
        ScopedSettingsMute& operator=(const ScopedSettingsMute&) = delete;
    private:
        std::atomic<unsigned>& depth_;
    };
    bool isRestoringSettings() const { return settingsMuteDepth_.load(std::memory_order_acquire) != 0; }

    /** Output "None" mode: user selected no output device (persists across restart). */
    void setOutputNone(bool none);
    bool isOutputNone() const { return outputNone_.load(std::memory_order_relaxed); }

    void setIpcEnabled(bool enabled);
    bool isIpcEnabled() const { return ipcEnabled_.load(std::memory_order_relaxed); }

    /** @brief Block IPC from being enabled (audio-only multi-instance mode). */
    void setIpcAllowed(bool allowed) { ipcAllowed_ = allowed; }

    float getInputLevel() const { return inputLevel_.load(std::memory_order_relaxed); }
    float getOutputLevel() const { return outputLevel_.load(std::memory_order_relaxed); }
    /** Input bars show selected capture channels before Mono conversion, after gain/mute.
     * Output bars retain the post-protection, pre-destination tap. */
    float getInputLevel(int channel) const {
        return (channel == 1 ? inputMeterLevelR_ : inputMeterLevelL_).load(std::memory_order_relaxed);
    }
    float getOutputLevel(int channel) const {
        return (channel == 1 ? outputLevelR_ : outputLevelL_).load(std::memory_order_relaxed);
    }

    juce::StringArray getAvailableInputDevices() const;
    juce::StringArray getAvailableOutputDevices() const;

    /** @brief Get shared-mode output devices regardless of current driver type.
     *  On Windows returns WASAPI devices, on macOS CoreAudio devices, on Linux ALSA devices. */
    juce::StringArray getSharedModeOutputDevices();

    bool isRunning() const { return running_; }

    /** Number of XRuns observed on the active device in 60 seconds, or -1 if unavailable. */
    int getRecentXRunCount() const;
    /** @brief Monotonic xrun event counter for audit deltas. */
    uint64_t getTotalXRunEvents() const { return totalXRunEvents_.load(std::memory_order_relaxed); }
    /** @brief Call from UI timer (~30Hz) to update the rolling xrun window. */
    void updateXRunTracking();
    /** @brief Request xrun counter reset (safe from any thread; sets atomic flag). */
    void requestXRunReset() { xrunResetRequested_.store(true, std::memory_order_release); }

    /** @brief Check and attempt device reconnection (call from message thread timer). */
    void checkReconnection();  // [Message thread only]
    /** @brief True if the audio device was lost (error/disconnect). */
    bool isDeviceLost() const { return deviceLost_.load(std::memory_order_relaxed); }

    /** @brief True if the input device was lost (audio callback zeroes input). */
    bool isInputDeviceLost() const { return inputDeviceLost_.load(std::memory_order_relaxed); }
    /** @brief True if output was auto-muted due to device loss. */
    bool isOutputAutoMuted() const { return outputAutoMuted_.load(std::memory_order_seq_cst); }

    /**
     * @brief Get the current device state as an explicit enum.
     *
     * Computes DeviceState from the underlying atomic flags.
     * Use this for switch-based state handling instead of checking
     * individual boolean flags (compiler warns on missing cases).
     *
     * [Message thread only] reads attemptingReconnection_ (non-atomic).
     */
    DeviceState getDeviceState() const
    {
        if (attemptingReconnection_)
            return DeviceState::Reconnecting;
        bool devLost = deviceLost_.load(std::memory_order_relaxed);
        bool inLost = inputDeviceLost_.load(std::memory_order_relaxed);
        bool outMuted = outputAutoMuted_.load(std::memory_order_relaxed);
        if (inLost && outMuted)
            return DeviceState::BothLost;
        if (inLost)
            return DeviceState::InputLost;
        if (outMuted)
            return DeviceState::OutputLost;
        if (devLost)
            return DeviceState::BothLost;
        return DeviceState::Running;
    }

    std::function<void(float)> onInputLevelChanged;
    std::function<void(float)> onOutputLevelChanged;
    std::function<void(const juce::String&)> onDeviceError;
    std::function<void()> onDeviceReconnected;

    /** @brief Clear the chain-crash flag (call after chain structure change: plugin add/remove/slot switch). */
    void clearChainCrash() {
        chainCrashed_.store(false, std::memory_order_relaxed);
        chainCrashNotified_.store(false, std::memory_order_relaxed);
    }

    /** Drain pending notifications (call from message thread timer). */
    bool popNotification(PendingNotification& out);

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    bool isStartupRestorePendingForTest() const noexcept { return startupRestorePending_; }
    bool restoredDeviceTargetsSatisfiedForTest(const juce::AudioDeviceManager::AudioDeviceSetup& setup) const;
    bool clearDeviceLossAfterReadyForTest(const juce::AudioDeviceManager::AudioDeviceSetup& setup);
    bool hasUsableActiveChannelsForTest(const juce::AudioDeviceManager::AudioDeviceSetup& setup,
                                        juce::AudioIODevice* device) const;
    void markInputDeviceLostForTest(const juce::String& desiredInputDevice);
    void markOutputDeviceLostForTest(const juce::String& desiredOutputDevice);
    void forceAggregateDeviceLostForTest(bool lost) noexcept
    {
        deviceLost_.store(lost, std::memory_order_release);
    }
    void clearLossAfterManualInputSelectionForTest() { clearLossAfterManualInputSelection(); }
    void clearLossAfterManualOutputSelectionForTest() { clearLossAfterManualOutputSelection(); }
    void forceReconnectCooldownForTest(int ticks) noexcept { reconnectCooldown_ = ticks; }
    void forceReconnectMissCountForTest(int count) noexcept { reconnectMissCount_ = count; }
    void forceSameDeviceReopenPendingForTest(bool pending) noexcept {
        sameDeviceReopenPending_.store(pending, std::memory_order_release);
    }
    bool isSameDeviceReopenPendingForTest() const noexcept {
        return sameDeviceReopenPending_.load(std::memory_order_acquire);
    }
    bool isActiveChannelRecoveryPendingForTest() const noexcept {
        return activeChannelRecoveryPending_.load(std::memory_order_acquire);
    }
    void attemptImmediateReconnectionForTest() { attemptImmediateReconnectionFromMessageThread(); }
    int getReconnectCooldownForTest() const noexcept { return reconnectCooldown_; }
    double getCurrentSampleRateForTest() const noexcept { return currentSampleRate_.load(); }
    int getCurrentBufferSizeForTest() const noexcept { return currentBufferSize_.load(); }
    juce::AudioDeviceManager& getAudioDeviceManagerForTest() noexcept { return deviceManager_; }
    bool recoverActiveChannelsForTest(const juce::String& reason)
    {
        return recoverActiveChannels(reason);
    }
    void setDesiredInputDeviceForTest(const juce::String& desiredInputDevice);
    bool markInputEndpointRestartPendingForTest(const juce::AudioDeviceManager::AudioDeviceSetup& setup,
                                                const juce::String& reason);
#endif

private:
    void pushNotification(const juce::String& msg, NotificationLevel level);
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void requestImmediateReconnect();
    void attemptImmediateReconnectionFromMessageThread();
    void attemptReconnection();
    void cancelPendingExternalRestartReopen() noexcept;
    void updateInputEndpointWatcherTarget(const juce::String& inputDeviceName);
    void handleInputEndpointChanged(const juce::String& deviceName, const juce::String& reason);
    bool markInputEndpointRestartPending(const juce::AudioDeviceManager::AudioDeviceSetup& setup,
                                         const juce::String& reason);
    void clearLossAfterManualInputSelection();
    void clearLossAfterManualOutputSelection();
    void scheduleSameDeviceReopenAfterExternalRestart(
        const juce::AudioDeviceManager::AudioDeviceSetup& setup);
    // [RT thread only]
    void audioDeviceIOCallbackWithContext(
        const float* const* inputChannelData,
        int numInputChannels,
        float* const* outputChannelData,
        int numOutputChannels,
        int numSamples,
        const juce::AudioIODeviceCallbackContext& context) override;

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void audioDeviceError(const juce::String& errorMessage) override;

    static float calculateRMS(const float* data, int numSamples);
    bool hasUsableActiveChannels(const juce::AudioDeviceManager::AudioDeviceSetup& setup,
                                 juce::AudioIODevice* device) const;
    bool hasUsableActiveChannels(const juce::AudioDeviceManager::AudioDeviceSetup& setup,
                                 juce::AudioIODevice* device,
                                 bool outputNone) const;
    bool restoredDeviceTargetsSatisfied(const juce::AudioDeviceManager::AudioDeviceSetup& setup) const;
    bool clearDeviceLossAfterReady(const juce::AudioDeviceManager::AudioDeviceSetup& setup);
    void enterDeviceRecoveryAfterRestoreFailure();
    struct DeviceRecoverySnapshot {
        bool deviceLost = false;
        bool inputDeviceLost = false;
        bool outputAutoMuted = false;
        bool startupRestorePending = false;
        int reconnectCooldown = 0;
        int reconnectMissCount = 0;
    };
    DeviceRecoverySnapshot captureDeviceRecoveryState() const noexcept;
    void restoreDeviceRecoveryState(
        const DeviceRecoverySnapshot& snapshot) noexcept;
    bool restorePreviousSetupAfterFailedChange(
        const juce::AudioDeviceManager::AudioDeviceSetup& previousSetup,
        bool previousOutputNone,
        const DeviceRecoverySnapshot& previousRecoveryState,
        juce::String& failureMessage,
        const juce::String& context);
    void clearPendingChannelSelection();
    void prepareRecoveryChannels(juce::AudioDeviceManager::AudioDeviceSetup& setup,
                                 bool restoreInput, bool restoreOutput) const;
    void autoMuteOutputForDeviceLoss() noexcept;
    void releaseAutomaticOutputMute() noexcept;
    void publishInputDeviceLoss() noexcept;
    bool markActiveChannelLossIfNeeded(const juce::AudioDeviceManager::AudioDeviceSetup& setup,
                                       juce::AudioIODevice* device,
                                       const juce::String& reason);
    bool recoverActiveChannels(const juce::String& reason);
    void scheduleActiveChannelRecovery(const juce::String& reason);
    struct SuspendedMonitorState {
        bool suspended = false;
        juce::String deviceName;
        double sampleRate = 0.0;
        int bufferSize = 0;
    };
    SuspendedMonitorState suspendMonitorBeforeExclusiveOpen(
        const juce::String& targetDeviceType,
        const juce::String& targetOutputDevice,
        bool suspendForAnyExclusiveTypeSwitch);
    bool restoreSuspendedMonitor(const SuspendedMonitorState& state,
                                 double sampleRate,
                                 const juce::String& reason);
    void resolveSuspendedMonitorAfterMainOpen(
        const SuspendedMonitorState& state,
        const juce::String& actualDeviceType,
        const juce::String& actualOutputDevice);
    void logDeviceSetupSnapshot(const char* reason, juce::AudioIODevice* device = nullptr);
    void syncRuntimeRateFromActual(double sampleRate, int bufferSize,
                                   const char* reason, bool preserveExplicitSampleRate);

    // ============================================================================
    // Thread Ownership - update Audio/README.md "Thread Model" when this changes.
    // ============================================================================

    // Subsystems (owned, thread-safe internally)
    juce::AudioDeviceManager deviceManager_;
    VSTChain vstChain_;
    OutputRouter outputRouter_;
    LatencyMonitor latencyMonitor_;
    MonitorOutput monitorOutput_;
    AudioRecorder recorder_;
    SafetyLimiter safetyLimiter_;
    SharedMemWriter sharedMemWriter_;
    EndpointChangeWatcher endpointChangeWatcher_;

    // Cross-thread atomics
    std::atomic<bool> ipcEnabled_{false};              // [Message write, RT read]
    std::atomic<bool> ipcWasEnabled_{false};            // [Device callbacks only] Remembers IPC state across device stop/start
    bool ipcAllowed_ = true;                            // [Message thread only] false in audio-only multi-instance mode

    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);  // [callAsync lifetime guard]
    std::atomic<bool> running_{false};                  // [Message write, RT read]

    std::atomic<float> inputLevel_{0.0f};               // [RT write, Message read]
    std::atomic<float> outputLevel_{0.0f};              // [RT write, Message read]
    std::atomic<float> inputMeterLevelL_{0.0f}, inputMeterLevelR_{0.0f};
    std::atomic<float> outputLevelL_{0.0f}, outputLevelR_{0.0f};
    std::atomic<float> inputGain_{1.0f};                // [Message write, RT read]
    std::atomic<bool> safetyHeadroomEnabled_{true};     // [Message write, RT read]
    std::atomic<float> safetyHeadroomdB_{-0.3f};        // [Message write, RT read]
    std::atomic<float> safetyHeadroomGain_{1.0f};       // [Message write, RT read] cached linear gain
    std::atomic<int> channelMode_{2};                   // [Message write, RT read]
    std::atomic<bool> monoInputEnabled_{false};         // [Message write, RT read] Opt-in single active input to internal L/R
    std::atomic<bool> muted_{false};                    // [Message write, RT read]
    std::atomic<bool> inputMuted_{false};               // [Any thread write, RT read] Independent input mute: silences input, chain keeps running
    std::atomic<bool> outputMuted_{false};              // [Message write, RT read] Manual/settings mute intent only
    std::atomic<unsigned> restoreRevision_{0};          // Detect restores completed inside one callback
    std::atomic<unsigned> settingsMuteDepth_{0};        // [Message write, RT read] Never persisted
    std::atomic<bool> outputNone_{false};               // [Message write, RT read] "None" output device (persists)

    std::atomic<double> currentSampleRate_{48000.0};    // [Message write, RT read]
    std::atomic<int> currentBufferSize_{480};            // [Message write, RT read]

    // XRun tracking (Message thread only, except atomics)
    // The device thread invalidates readings until the next sample for that device generation.
    std::atomic<int> recentXRuns_{-1};                  // [Message write, UI/API read]
    std::atomic<uint64_t> totalXRunEvents_{0};           // [Message write, UI read] Monotonic audit counter
    std::atomic<bool> xrunDeviceActive_{false};
    std::atomic<uint64_t> sampledXRunGeneration_{0};    // Device start generation of the published reading
    std::atomic<bool> xrunResetRequested_{false};       // [Any thread write, Message read]
    juce::String xrunDeviceType_, xrunInputEndpoint_, xrunOutputDevice_;
    int lastDeviceXRunCount_ = -1;                      // [Message thread only]
    int64_t xrunHistory_[60] = {};                      // [Message thread only]
    int xrunHistoryIdx_ = 0;                            // [Message thread only]
    double lastXRunBucketTime_ = juce::Time::getMillisecondCounterHiRes() / 1000.0;  // [Message thread only]
    double lastXRunWarningTime_ = 0.0;                  // [Message thread only] throttles normal-mode diagnostics

    // Device reconnection tracking (Message thread only, except atomics)
    mutable juce::SpinLock desiredDeviceLock_;           // Protects all desired device type/name strings
    juce::String desiredInputDevice_;                   // [Protected by desiredDeviceLock_]
    juce::String desiredOutputDevice_;                  // [Protected by desiredDeviceLock_]
    juce::String desiredDeviceType_;                    // [Protected by desiredDeviceLock_] Tracks intended driver type across fallbacks
    juce::String lastAsioDevice_;                       // [Message thread only] Remembers last used ASIO device for type switches
    std::map<juce::String, DriverTypeSnapshot> driverSnapshots_;  // [Message thread only] Per-driver-type settings for restore on switch
    bool desiredSRBSSet_ = false;                       // [Message thread only] true after user/settings explicitly set SR/BS
    double desiredSampleRate_ = 48000.0;                // [Message thread only]
    int desiredBufferSize_ = 480;                       // [Message thread only]
    std::atomic<bool> deviceLost_{false};               // [RT/Device write, Message read]
    std::atomic<bool> inputDeviceLost_{false};          // [RT/Device write, Message read] Input specifically lost: zero input in audio callback
    std::atomic<bool> outputAutoMuted_{false};          // [RT/Device write, Message read] Output auto-muted due to device loss
    std::atomic<uint64_t> deferredDeviceSnapshotGeneration_{0}; // [Device write, Message read] Latest start owns deferred runtime synchronization
    std::atomic<uint64_t> monitorConfigurationGeneration_{0}; // [Device/Message write, Message read] Invalidates stale deferred monitor reopens
    bool attemptingReconnection_ = false;               // [Message thread only] Re-entrancy guard
    std::atomic<bool> intentionalChange_{false};        // [Message write, Device thread read] Guards audioDeviceStopped from setting deviceLost_ during intentional changes
    std::atomic<bool> activeChannelRecoveryPending_{false}; // [Device/Message write, Message read] Guards zero-active reopen retry
    std::atomic<bool> externalDeviceRestartPending_{false}; // [Device write, Message read] External same-device restart needs a forced re-open before clearing loss
    std::atomic<bool> sameDeviceReopenPending_{false};  // [Device/Message write, Message read] Debounces Windows endpoint property-change re-open
    std::atomic<uint64_t> sameDeviceReopenGeneration_{0}; // [Message write/read] Invalidates stale delayed same-device reopen callbacks
    double endpointEventSuppressedUntilMs_ = 0.0;       // [Message thread only] Ignores notifications emitted by DirectPipe's own forced reopen
    bool startupRestorePending_ = false;                // [Message thread only] Saved startup target is not active yet; keep retrying instead of accepting fallback
    juce::BigInteger pendingInputChannels_, pendingOutputChannels_; // [Message thread only]
    std::optional<bool> pendingMonoInput_;             // [Message thread only] Capture policy of the saved input
    int reconnectCooldown_ = 0;                         // [Message thread only] Ticks before next reconnect attempt (30Hz timer)
    int reconnectMissCount_ = 0;                        // [Message thread only] Consecutive failed reconnect attempts
    static constexpr int kMaxReconnectMisses = 5;       // ~15s at 3s intervals
    bool monitorWasLost_ = false;                       // [Message thread only] Edge detection for monitor disconnect notification
    bool monitorSRMismatchNotified_ = false;             // [Message thread only] One-shot SR mismatch notification
    bool inputWasLost_ = false;                         // [Message thread only] Edge detection for input device loss notification
    bool outputWasAutoMuted_ = false;                   // [Message thread only] Edge detection for output auto-mute notification

    // RT thread only
    juce::AudioBuffer<float> workBuffer_;               // [RT thread only]
    uint32_t rmsDecimationCounter_ = 0;                 // [RT thread only] RMS computed every 4th callback (no atomic needed)
    std::atomic<bool> chainCrashed_{false};              // [RT write, Message read] Plugin processBlock exception: silence output
    std::atomic<bool> chainCrashNotified_{false};        // [Message thread only] One-shot notification for chainCrashed_
    std::atomic<bool> mmcssRegistered_{false};           // [Device thread reset, RT thread write+read] MMCSS registration flag (Windows)

#if defined(_WIN32)
    // Cached MMCSS function pointers loaded once in audioDeviceAboutToStart (device thread),
    // read from RT callback. Safe: written once before any RT read, never modified after.
    using AvSetMmThreadCharFn = HANDLE(WINAPI*)(LPCWSTR, LPDWORD);
    using AvSetMmThreadPrioFn = BOOL(WINAPI*)(HANDLE, int);
    using AvRevertMmThreadCharFn = BOOL(WINAPI*)(HANDLE);
    AvSetMmThreadCharFn avSetMmThreadChar_ = nullptr;   // [Device thread write-once, RT thread read]
    AvSetMmThreadPrioFn avSetMmThreadPrio_ = nullptr;   // [Device thread write-once, RT thread read]
    AvRevertMmThreadCharFn avRevertMmThreadChar_ = nullptr; // [Device callback write-once, Device callback read]
    std::atomic<HANDLE> mmcssTaskHandle_{nullptr};        // [RT thread write, Device callback read]
    std::atomic<DWORD> mmcssThreadId_{0};                 // [RT thread write, Device callback read] Creator thread for same-thread revert
#endif

    // MPSC notification queue (Device/Message producers, Message consumer; not audio RT)
    static constexpr int kNotifQueueSize = 8;
    PendingNotification notifQueue_[kNotifQueueSize];
    std::atomic<bool> notifReady_[kNotifQueueSize]{};   // [Device/Message producer publish, Message consumer clear]
    std::atomic<uint32_t> notifWriteIdx_{0};            // [Device/Message producers]
    std::atomic<uint32_t> notifReadIdx_{0};             // [Message consumer write, producers read]

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};

} // namespace directpipe
