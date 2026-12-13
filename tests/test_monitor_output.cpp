// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 LiveTrack

#include <JuceHeader.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <thread>

#if JUCE_WINDOWS
#include <windows.h>
#endif

#define private public
#include "Audio/MonitorOutput.h"
#undef private
#include "Audio/AudioEngine.h"

using namespace directpipe;

namespace directpipe::monitor_output_detail {
int reconnectCooldownAfterAttempt(bool reconnected,
                                  VirtualCableStatus status) noexcept;
bool shouldLogReconnectAttempt(uint64_t attemptNumber) noexcept;
int reconnectCooldownAfterOpenFailure(uint64_t consecutiveFailures) noexcept;
juce::String initialiseSelectedOutputDevice(
    juce::AudioDeviceManager& deviceManager,
    const juce::AudioDeviceManager::AudioDeviceSetup& setup);
}

namespace {

class FakeAudioIODevice final : public juce::AudioIODevice {
public:
    FakeAudioIODevice(const juce::String& deviceName, double sampleRate, int bufferSize,
                      const juce::BigInteger& activeOutput,
                      int outputLatency = 0)
        : juce::AudioIODevice(deviceName, "Fake Audio"),
          sampleRate_(sampleRate),
          bufferSize_(bufferSize),
          activeOutput_(activeOutput),
          outputLatency_(outputLatency)
    {
        outputNames_.add("Out L");
        outputNames_.add("Out R");
    }

    juce::StringArray getOutputChannelNames() override { return outputNames_; }
    juce::StringArray getInputChannelNames() override { return {}; }

    juce::Array<double> getAvailableSampleRates() override
    {
        return { 44100.0, 48000.0 };
    }

    juce::Array<int> getAvailableBufferSizes() override
    {
        return { 128, 256, 512 };
    }

    int getDefaultBufferSize() override { return 128; }

    juce::String open(const juce::BigInteger& inputChannels,
                      const juce::BigInteger& outputChannels,
                      double sampleRate,
                      int bufferSizeSamples) override
    {
        activeInput_ = inputChannels;
        activeOutput_ = outputChannels;
        sampleRate_ = sampleRate;
        bufferSize_ = bufferSizeSamples;
        open_ = true;
        return {};
    }

    void close() override { open_ = false; }
    bool isOpen() override { return open_; }
    void start(juce::AudioIODeviceCallback*) override { playing_ = true; }
    void stop() override { playing_ = false; }
    bool isPlaying() override { return playing_; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return bufferSize_; }
    double getCurrentSampleRate() override { return sampleRate_; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return activeOutput_; }
    juce::BigInteger getActiveInputChannels() const override { return activeInput_; }
    int getOutputLatencyInSamples() override { return outputLatency_; }
    int getInputLatencyInSamples() override { return 0; }

private:
    juce::StringArray outputNames_;
    double sampleRate_ = 48000.0;
    int bufferSize_ = 128;
    juce::BigInteger activeInput_;
    juce::BigInteger activeOutput_;
    int outputLatency_ = 0;
    bool open_ = true;
    bool playing_ = false;
};

struct SelectedOutputStats {
    std::vector<juce::String> createAttempts;
    std::vector<juce::String> openAttempts;
    bool failEveryOpen = false;
};

class SelectedOutputFakeDevice final : public juce::AudioIODevice {
public:
    SelectedOutputFakeDevice(const juce::String& name,
                             std::shared_ptr<SelectedOutputStats> stats)
        : juce::AudioIODevice(name, "Selected Output Test"),
          stats_(std::move(stats))
    {
    }

    juce::StringArray getOutputChannelNames() override { return { "Out L", "Out R" }; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0, 96000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 128, 256 }; }
    int getDefaultBufferSize() override { return 128; }

    juce::String open(const juce::BigInteger& inputChannels,
                      const juce::BigInteger& outputChannels,
                      double sampleRate,
                      int bufferSizeSamples) override
    {
        stats_->openAttempts.push_back(getName());
        if (stats_->failEveryOpen)
            return "test open failure";

        activeInput_ = inputChannels;
        activeOutput_ = outputChannels;
        sampleRate_ = sampleRate;
        bufferSize_ = bufferSizeSamples;
        open_ = true;
        return {};
    }

    void close() override { open_ = false; }
    bool isOpen() override { return open_; }
    void start(juce::AudioIODeviceCallback* callback) override
    {
        callback_ = callback;
        if (callback_)
            callback_->audioDeviceAboutToStart(this);
        playing_ = true;
    }
    void stop() override
    {
        if (playing_ && callback_)
            callback_->audioDeviceStopped();
        playing_ = false;
    }
    bool isPlaying() override { return playing_; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return bufferSize_; }
    double getCurrentSampleRate() override { return sampleRate_; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return activeOutput_; }
    juce::BigInteger getActiveInputChannels() const override { return activeInput_; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }

private:
    std::shared_ptr<SelectedOutputStats> stats_;
    juce::AudioIODeviceCallback* callback_ = nullptr;
    juce::BigInteger activeInput_;
    juce::BigInteger activeOutput_;
    double sampleRate_ = 0.0;
    int bufferSize_ = 0;
    bool open_ = false;
    bool playing_ = false;
};

class SelectedOutputFakeType final : public juce::AudioIODeviceType {
public:
    explicit SelectedOutputFakeType(std::shared_ptr<SelectedOutputStats> stats)
        : juce::AudioIODeviceType("Selected Output Test"),
          stats_(std::move(stats))
    {
    }

    void scanForDevices() override {}
    juce::StringArray getDeviceNames(bool isInput) const override
    {
        return isInput
            ? juce::StringArray{}
            : juce::StringArray{ "Default Monitor", "Selected Monitor" };
    }
    int getDefaultDeviceIndex(bool isInput) const override { return isInput ? -1 : 0; }
    int getIndexOfDevice(juce::AudioIODevice* device, bool isInput) const override
    {
        if (isInput || !device)
            return -1;
        return getDeviceNames(false).indexOf(device->getName());
    }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice(const juce::String& outputDeviceName,
                                      const juce::String&) override
    {
        stats_->createAttempts.push_back(outputDeviceName);
        if (getDeviceNames(false).contains(outputDeviceName))
            return new SelectedOutputFakeDevice(outputDeviceName, stats_);
        return nullptr;
    }

private:
    std::shared_ptr<SelectedOutputStats> stats_;
};

class SelectedOutputDeviceManager final : public juce::AudioDeviceManager {
public:
    explicit SelectedOutputDeviceManager(std::shared_ptr<SelectedOutputStats> stats)
        : stats_(std::move(stats))
    {
    }

    void createAudioDeviceTypes(
        juce::OwnedArray<juce::AudioIODeviceType>& types) override
    {
        types.add(new SelectedOutputFakeType(stats_));
    }

private:
    std::shared_ptr<SelectedOutputStats> stats_;
};

void prepareActiveMonitor(MonitorOutput& monitor, int producerBlock, int consumerBlock)
{
    monitor.ringBuffer_.initialize(8192, 2);
    monitor.capacityFrames_.store(8192, std::memory_order_relaxed);
    monitor.status_.store(VirtualCableStatus::Active, std::memory_order_release);
    monitor.producerWriteAdmission_.store(true, std::memory_order_seq_cst);
    monitor.actualSampleRate_.store(48000.0, std::memory_order_relaxed);
    monitor.actualBufferSize_.store(consumerBlock, std::memory_order_relaxed);
    monitor.producerBlockSize_.store(producerBlock, std::memory_order_relaxed);
    monitor.consumerBlockSize_.store(consumerBlock, std::memory_order_relaxed);
    monitor.adaptiveTargetState_ = {};
    monitor.adaptiveTargetState_.lastProducerBlock = producerBlock;
    monitor.adaptiveTargetState_.lastConsumerBlock = consumerBlock;
    monitor_drift::resetPll(monitor.pllState_);
}

void writeConstant(MonitorOutput& monitor, int frames, float value)
{
    std::vector<float> left(static_cast<size_t>(frames), value);
    std::vector<float> right(static_cast<size_t>(frames), -value);
    const float* inputs[] = { left.data(), right.data() };
    ASSERT_EQ(monitor.ringBuffer_.write(inputs, 2, frames), frames);
}

std::pair<std::vector<float>, std::vector<float>> runMonitorCallback(MonitorOutput& monitor, int frames)
{
    std::vector<float> left(static_cast<size_t>(frames), 99.0f);
    std::vector<float> right(static_cast<size_t>(frames), 99.0f);
    float* outputs[] = { left.data(), right.data() };
    juce::AudioIODeviceCallbackContext context;

    monitor.audioDeviceIOCallbackWithContext(nullptr, 0, outputs, 2, frames, context);

    return { std::move(left), std::move(right) };
}

void expectSilence(const std::vector<float>& left, const std::vector<float>& right)
{
    for (float sample : left)
        EXPECT_FLOAT_EQ(sample, 0.0f);
    for (float sample : right)
        EXPECT_FLOAT_EQ(sample, 0.0f);
}

struct MonitorWriteBarrier {
    std::atomic<bool> entered{false};
    std::atomic<bool> release{false};

    static void wait(void* context)
    {
        auto& barrier = *static_cast<MonitorWriteBarrier*>(context);
        barrier.entered.store(true, std::memory_order_release);
        while (!barrier.release.load(std::memory_order_acquire))
            std::this_thread::yield();
    }
};

template <typename Predicate>
bool spinWaitUntil(Predicate&& predicate, std::chrono::milliseconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!predicate()) {
        if (std::chrono::steady_clock::now() >= deadline)
            return false;
        std::this_thread::yield();
    }
    return true;
}

#if JUCE_WINDOWS
template <typename Predicate>
bool pumpMessagesUntil(Predicate&& predicate,
                       std::chrono::milliseconds timeout = std::chrono::seconds(2))
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!predicate() && std::chrono::steady_clock::now() < deadline) {
        MSG message;
        bool dispatched = false;
        while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessage(&message);
            dispatched = true;
        }
        if (!dispatched)
            std::this_thread::yield();
    }
    return predicate();
}
#endif

} // namespace

TEST(MonitorOutputTest, ShutdownWaitsForInFlightProducerBeforeReset)
{
    MonitorOutput monitor;
    prepareActiveMonitor(monitor, 64, 64);

    MonitorWriteBarrier barrier;
    monitor.testWriteBarrier_ = &MonitorWriteBarrier::wait;
    monitor.testWriteBarrierContext_ = &barrier;

    std::array<float, 64> left{};
    std::array<float, 64> right{};
    const float* channels[] = { left.data(), right.data() };
    std::thread writer([&] { monitor.writeAudio(channels, 2, 64); });

    if (!spinWaitUntil([&] { return barrier.entered.load(std::memory_order_acquire); },
                       std::chrono::seconds(2))) {
        barrier.release.store(true, std::memory_order_release);
        writer.join();
        FAIL() << "writeAudio did not reach the deterministic barrier";
        return;
    }

    std::atomic<bool> shutdownReturned{false};
    std::thread shutdown([&] {
        monitor.shutdown();
        shutdownReturned.store(true, std::memory_order_release);
    });

    if (!spinWaitUntil([&] {
            return monitor.getStatus() == VirtualCableStatus::NotConfigured;
        }, std::chrono::seconds(2))) {
        barrier.release.store(true, std::memory_order_release);
        writer.join();
        shutdown.join();
        FAIL() << "shutdown did not close producer admission";
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const auto waitedForWriter = !shutdownReturned.load(std::memory_order_acquire);

    barrier.release.store(true, std::memory_order_release);
    writer.join();
    shutdown.join();

    EXPECT_TRUE(waitedForWriter)
        << "shutdown reset the ring while writeAudio was still in flight";
}

TEST(MonitorOutputTest, ShutdownInvalidatesDeferredLifecycleWork)
{
    MonitorOutput monitor;
    const auto previousGeneration = monitor.lifecycleGeneration_.load(std::memory_order_acquire);

    monitor.shutdown();

    EXPECT_NE(previousGeneration,
              monitor.lifecycleGeneration_.load(std::memory_order_acquire));
    EXPECT_FALSE(monitor.activeOutputRecoveryPending_.load(std::memory_order_acquire));
}

TEST(MonitorOutputTest, FailedReconnectRearmsThreeSecondCooldown)
{
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterAttempt(
                  false, VirtualCableStatus::Error),
              90);
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterAttempt(
                  true, VirtualCableStatus::Active),
              0);
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterAttempt(
                  false, VirtualCableStatus::SampleRateMismatch),
              0);
}

TEST(MonitorOutputTest, EnumeratedOpenFailuresUseBoundedReconnectBackoff)
{
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterOpenFailure(0), 90);
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterOpenFailure(1), 90);
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterOpenFailure(2), 300);
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterOpenFailure(3), 600);
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterOpenFailure(4), 900);
    EXPECT_EQ(monitor_output_detail::reconnectCooldownAfterOpenFailure(100), 900);
}

TEST(MonitorOutputTest, MissingDeviceReconnectLogsAreRateLimited)
{
    EXPECT_TRUE(monitor_output_detail::shouldLogReconnectAttempt(1));
    EXPECT_FALSE(monitor_output_detail::shouldLogReconnectAttempt(2));
    EXPECT_FALSE(monitor_output_detail::shouldLogReconnectAttempt(19));
    EXPECT_TRUE(monitor_output_detail::shouldLogReconnectAttempt(20));
    EXPECT_FALSE(monitor_output_detail::shouldLogReconnectAttempt(21));
    EXPECT_TRUE(monitor_output_detail::shouldLogReconnectAttempt(40));
}

TEST(MonitorOutputTest, InitialOpenTargetsTheSelectedDeviceInsteadOfTheDefault)
{
    auto stats = std::make_shared<SelectedOutputStats>();
    SelectedOutputDeviceManager manager(stats);

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    setup.outputDeviceName = "Selected Monitor";
    setup.sampleRate = 48000.0;
    setup.bufferSize = 128;
    setup.useDefaultOutputChannels = false;
    setup.outputChannels.setRange(0, 2, true);

    EXPECT_TRUE(monitor_output_detail::initialiseSelectedOutputDevice(
                    manager, setup).isEmpty());
    ASSERT_FALSE(stats->createAttempts.empty());
    EXPECT_EQ(stats->createAttempts.front(), "Selected Monitor");
    EXPECT_EQ(std::count(stats->createAttempts.begin(),
                         stats->createAttempts.end(),
                         juce::String("Default Monitor")),
              0);
    ASSERT_FALSE(stats->openAttempts.empty());
    EXPECT_EQ(stats->openAttempts.front(), "Selected Monitor");
}

TEST(MonitorOutputTest, FirstSelectionUsesActualMainRateAndPreferredMonitorBuffer)
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    for (double rate : { 44100.0, 96000.0 }) {
        SCOPED_TRACE(rate);
        auto engine = std::make_unique<AudioEngine>();
        auto& manager = engine->getAudioDeviceManagerForTest();
        manager.addAudioDeviceType(std::make_unique<SelectedOutputFakeType>(
            std::make_shared<SelectedOutputStats>()));
        manager.setCurrentAudioDeviceType("Selected Output Test", true);
        juce::AudioDeviceManager::AudioDeviceSetup main;
        main.outputDeviceName = "Default Monitor";
        main.sampleRate = rate;
        main.bufferSize = 128;
        main.useDefaultOutputChannels = false;
        main.outputChannels.setRange(0, 2, true);
        ASSERT_TRUE(manager.setAudioDeviceSetup(main, true).isEmpty());
        ASSERT_NE(manager.getCurrentAudioDevice(), nullptr);
        ASSERT_DOUBLE_EQ(manager.getCurrentAudioDevice()->getCurrentSampleRate(), rate);

        auto& monitor = engine->getMonitorOutput();
        ASSERT_TRUE(engine->setMonitorBufferSize(256));
        monitor.nextDeviceManagerForTest_ = std::make_unique<SelectedOutputDeviceManager>(
            std::make_shared<SelectedOutputStats>());
        ASSERT_TRUE(engine->setMonitorDevice("Selected Monitor"));
        EXPECT_TRUE(monitor.isActive());
        EXPECT_DOUBLE_EQ(monitor.getActualSampleRate(), rate);
        EXPECT_EQ(monitor.getActualBufferSize(), 256);
    }
}

TEST(MonitorOutputTest, ShutdownCancelsLostMonitorRetryUntilExplicitReopen)
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    auto stats = std::make_shared<SelectedOutputStats>();
    MonitorOutput monitor;
    stats->failEveryOpen = true;
    monitor.nextDeviceManagerForTest_ = std::make_unique<SelectedOutputDeviceManager>(stats);
    ASSERT_FALSE(monitor.initialize("Selected Monitor", 44100.0, 256));
    ASSERT_TRUE(monitor.isDeviceLost());
    const auto attempts = stats->openAttempts.size();

    monitor.shutdown();
    ASSERT_EQ(monitor.getStatus(), VirtualCableStatus::NotConfigured);
    ASSERT_FALSE(monitor.isDeviceLost());
    EXPECT_FALSE(monitor.monitorLost_.load(std::memory_order_relaxed));
    monitor.checkReconnection();
    EXPECT_EQ(monitor.reconnectAttemptCount_, 0u);
    EXPECT_EQ(stats->openAttempts.size(), attempts);
    EXPECT_EQ(monitor.getDeviceName(), "Selected Monitor");
    EXPECT_EQ(monitor.getPreferredBufferSize(), 256);

    stats->failEveryOpen = false;
    monitor.nextDeviceManagerForTest_ = std::make_unique<SelectedOutputDeviceManager>(stats);
    ASSERT_TRUE(monitor.setDevice("Selected Monitor", 96000.0));
    EXPECT_TRUE(monitor.isActive());
    EXPECT_DOUBLE_EQ(monitor.getActualSampleRate(), 96000.0);
    EXPECT_EQ(monitor.getActualBufferSize(), 256);
}

TEST(MonitorOutputTest, AutomaticRetryPreservesTargetRateAndFailureBackoff)
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    auto stats = std::make_shared<SelectedOutputStats>();
    MonitorOutput monitor;
    stats->failEveryOpen = true;
    monitor.nextDeviceManagerForTest_ = std::make_unique<SelectedOutputDeviceManager>(stats);
    ASSERT_FALSE(monitor.initialize("Selected Monitor", 44100.0, 256));
    for (int cooldown : { 90, 300 }) {
        monitor.reconnectCooldown_ = 0;
        monitor.nextDeviceManagerForTest_ = std::make_unique<SelectedOutputDeviceManager>(stats);
        monitor.checkReconnection();
        ASSERT_TRUE(monitor.isDeviceLost());
        EXPECT_EQ(monitor.reconnectCooldown_, cooldown);
    }

    stats->failEveryOpen = false;
    monitor.reconnectCooldown_ = 0;
    monitor.nextDeviceManagerForTest_ = std::make_unique<SelectedOutputDeviceManager>(stats);
    monitor.checkReconnection();
    EXPECT_TRUE(monitor.isActive());
    EXPECT_FALSE(monitor.isDeviceLost());
    EXPECT_EQ(monitor.getActualDeviceName(), "Selected Monitor");
    EXPECT_DOUBLE_EQ(monitor.getActualSampleRate(), 44100.0);
    EXPECT_EQ(monitor.getActualBufferSize(), 256);
}

TEST(MonitorOutputTest, FailedActiveOutputRecoveryRearmsThreeSecondCooldown)
{
#if !JUCE_WINDOWS
    GTEST_SKIP() << "Message-thread callback pump is Windows-specific";
#else
    ASSERT_NE(juce::MessageManager::getInstance(), nullptr);

    auto stats = std::make_shared<SelectedOutputStats>();
    auto manager = std::make_unique<SelectedOutputDeviceManager>(stats);

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    setup.outputDeviceName = "Selected Monitor";
    setup.sampleRate = 48000.0;
    setup.bufferSize = 128;
    setup.useDefaultOutputChannels = false;
    setup.outputChannels.setRange(0, 2, true);
    ASSERT_TRUE(monitor_output_detail::initialiseSelectedOutputDevice(
                    *manager, setup).isEmpty());

    manager->closeAudioDevice();
    stats->failEveryOpen = true;

    MonitorOutput monitor;
    monitor.deviceManager_ = std::move(manager);
    monitor.deviceName_ = "Selected Monitor";
    monitor.sampleRate_ = 48000.0;
    monitor.bufferSize_ = 128;
    monitor.reconnectCooldown_ = 0;

    juce::BigInteger noActiveOutputs;
    FakeAudioIODevice zeroActiveDevice(
        "Selected Monitor", 48000.0, 128, noActiveOutputs);
    juce::AudioIODeviceCallback& callback = monitor;
    callback.audioDeviceAboutToStart(&zeroActiveDevice);

    ASSERT_TRUE(pumpMessagesUntil([&] {
        return !monitor.activeOutputRecoveryPending_.load(std::memory_order_acquire);
    }));
    EXPECT_EQ(monitor.getStatus(), VirtualCableStatus::Error);
    EXPECT_EQ(monitor.reconnectCooldown_, 90);
#endif
}

TEST(MonitorOutputTest, DeviceRestartWaitsForInFlightProducerBeforeReset)
{
    MonitorOutput monitor;
    monitor.deviceName_ = "Monitor Device";
    monitor.sampleRate_ = 48000.0;
    monitor.bufferSize_ = 64;
    prepareActiveMonitor(monitor, 64, 64);

    MonitorWriteBarrier barrier;
    monitor.testWriteBarrier_ = &MonitorWriteBarrier::wait;
    monitor.testWriteBarrierContext_ = &barrier;

    std::array<float, 64> left{};
    std::array<float, 64> right{};
    const float* channels[] = { left.data(), right.data() };
    std::thread writer([&] { monitor.writeAudio(channels, 2, 64); });

    if (!spinWaitUntil([&] { return barrier.entered.load(std::memory_order_acquire); },
                       std::chrono::seconds(2))) {
        barrier.release.store(true, std::memory_order_release);
        writer.join();
        FAIL() << "writeAudio did not reach the deterministic barrier";
        return;
    }

    juce::BigInteger activeStereo;
    activeStereo.setRange(0, 2, true);
    FakeAudioIODevice device("Monitor Device", 48000.0, 64, activeStereo);
    std::atomic<bool> restartEntered{false};
    std::atomic<bool> restartReturned{false};
    std::thread restart([&] {
        restartEntered.store(true, std::memory_order_release);
        juce::AudioIODeviceCallback& callback = monitor;
        callback.audioDeviceAboutToStart(&device);
        restartReturned.store(true, std::memory_order_release);
    });

    if (!spinWaitUntil([&] { return restartEntered.load(std::memory_order_acquire); },
                       std::chrono::seconds(2))) {
        barrier.release.store(true, std::memory_order_release);
        writer.join();
        restart.join();
        FAIL() << "device restart thread did not start";
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const auto waitedForWriter = !restartReturned.load(std::memory_order_acquire);

    barrier.release.store(true, std::memory_order_release);
    writer.join();
    restart.join();

    EXPECT_TRUE(waitedForWriter)
        << "device restart reset the ring while writeAudio was still in flight";
    EXPECT_EQ(monitor.getStatus(), VirtualCableStatus::Active);
}

TEST(MonitorOutputTest, ZeroActiveOutputDoesNotReportActive)
{
    MonitorOutput monitor;
    monitor.deviceName_ = "Monitor Device";
    monitor.sampleRate_ = 48000.0;
    monitor.bufferSize_ = 128;

    juce::BigInteger noActiveOutput;
    FakeAudioIODevice device("Monitor Device", 48000.0, 128, noActiveOutput);

    juce::AudioIODeviceCallback& callback = monitor;
    callback.audioDeviceAboutToStart(&device);

    EXPECT_EQ(monitor.getStatus(), VirtualCableStatus::Error);
    EXPECT_TRUE(monitor.monitorLost_.load(std::memory_order_relaxed));
    EXPECT_TRUE(monitor.activeOutputRecoveryPending_.load(std::memory_order_relaxed));
    EXPECT_FALSE(monitor.isActive());
}

TEST(MonitorOutputTest, ActiveOutputCanReportActive)
{
    MonitorOutput monitor;
    monitor.deviceName_ = "Monitor Device";
    monitor.sampleRate_ = 48000.0;
    monitor.bufferSize_ = 128;

    juce::BigInteger activeStereo;
    activeStereo.setRange(0, 2, true);
    FakeAudioIODevice device("Monitor Device", 48000.0, 128, activeStereo);

    juce::AudioIODeviceCallback& callback = monitor;
    callback.audioDeviceAboutToStart(&device);

    EXPECT_EQ(monitor.getStatus(), VirtualCableStatus::Active);
    EXPECT_FALSE(monitor.monitorLost_.load(std::memory_order_relaxed));
    EXPECT_TRUE(monitor.isActive());
}

TEST(MonitorOutputTest, CapturesReportedOutputLatencyAndFallsBackToBuffer)
{
    juce::BigInteger activeStereo;
    activeStereo.setRange(0, 2, true);

    MonitorOutput reportedMonitor;
    reportedMonitor.deviceName_ = "Monitor Device";
    reportedMonitor.sampleRate_ = 48000.0;
    reportedMonitor.bufferSize_ = 128;
    FakeAudioIODevice reportedDevice(
        "Monitor Device", 48000.0, 128, activeStereo, 384);
    juce::AudioIODeviceCallback& reportedCallback = reportedMonitor;
    reportedCallback.audioDeviceAboutToStart(&reportedDevice);

    EXPECT_TRUE(reportedMonitor.isActive());
    EXPECT_EQ(reportedMonitor.getOutputLatencySamples(), 384);

    MonitorOutput fallbackMonitor;
    fallbackMonitor.deviceName_ = "Monitor Device";
    fallbackMonitor.sampleRate_ = 48000.0;
    fallbackMonitor.bufferSize_ = 128;
    FakeAudioIODevice fallbackDevice(
        "Monitor Device", 48000.0, 128, activeStereo, 0);
    juce::AudioIODeviceCallback& fallbackCallback = fallbackMonitor;
    fallbackCallback.audioDeviceAboutToStart(&fallbackDevice);

    EXPECT_TRUE(fallbackMonitor.isActive());
    EXPECT_EQ(fallbackMonitor.getOutputLatencySamples(), 128);
}

TEST(MonitorOutputTest, QueueAndOutputEstimateUsesTargetFillOnlyWhileActive)
{
    MonitorOutput monitor;
    prepareActiveMonitor(monitor, 256, 128);
    monitor.targetFillFrames_.store(384, std::memory_order_relaxed);
    monitor.actualOutputLatencySamples_.store(192, std::memory_order_relaxed);

    EXPECT_NEAR(monitor.getEstimatedQueueAndOutputLatencyMs(),
                static_cast<double>(576) / 48000.0 * 1000.0, 0.0001);

    monitor.status_.store(
        VirtualCableStatus::Error, std::memory_order_release);
    EXPECT_DOUBLE_EQ(monitor.getEstimatedQueueAndOutputLatencyMs(), 0.0);
}

TEST(MonitorOutputTest, FallbackWithSampleRateMismatchRemainsRetryable)
{
    MonitorOutput monitor;
    monitor.deviceName_ = "Desired Monitor";
    monitor.sampleRate_ = 48000.0;
    monitor.bufferSize_ = 128;

    juce::BigInteger activeStereo;
    activeStereo.setRange(0, 2, true);
    FakeAudioIODevice device("Fallback Monitor", 44100.0, 128, activeStereo);

    juce::AudioIODeviceCallback& callback = monitor;
    callback.audioDeviceAboutToStart(&device);

    EXPECT_EQ(monitor.getStatus(), VirtualCableStatus::Error);
    EXPECT_TRUE(monitor.monitorLost_.load(std::memory_order_relaxed));
    EXPECT_TRUE(monitor.isDeviceLost());
    EXPECT_FALSE(monitor.isActive());
}

TEST(MonitorOutputTest, PrimingOutputsSilenceUntilAdaptiveTargetFill)
{
    MonitorOutput monitor;
    prepareActiveMonitor(monitor, 512, 128);
    monitor.priming_.store(true, std::memory_order_relaxed);
    writeConstant(monitor, 512, 0.5f);

    auto [left, right] = runMonitorCallback(monitor, 128);

    expectSilence(left, right);
    EXPECT_TRUE(monitor.isPriming());
    EXPECT_EQ(monitor.getFillFrames(), 512);
    EXPECT_EQ(monitor.getTargetFillFrames(), 640);
    EXPECT_EQ(monitor.ringBuffer_.availableRead(), 512);
}

TEST(MonitorOutputTest, BlockSizeChangeReprimesUntilNewTargetFill)
{
    MonitorOutput monitor;
    prepareActiveMonitor(monitor, 256, 128);
    monitor.priming_.store(false, std::memory_order_relaxed);
    monitor.producerBlockSize_.store(1024, std::memory_order_relaxed);
    writeConstant(monitor, 512, 0.5f);

    auto [left, right] = runMonitorCallback(monitor, 128);

    expectSilence(left, right);
    EXPECT_TRUE(monitor.isPriming());
    EXPECT_EQ(monitor.getTargetFillFrames(), 1152);
    EXPECT_EQ(monitor.ringBuffer_.availableRead(), 512);
}

TEST(MonitorOutputTest, UnderrunTriggersReprimeInsteadOfPartialZeroFill)
{
    MonitorOutput monitor;
    prepareActiveMonitor(monitor, 512, 128);
    monitor.priming_.store(false, std::memory_order_relaxed);
    writeConstant(monitor, 64, 0.5f);

    auto [left, right] = runMonitorCallback(monitor, 128);

    expectSilence(left, right);
    EXPECT_TRUE(monitor.isPriming());
    EXPECT_EQ(monitor.getUnderrunCount(), 1);
    EXPECT_EQ(monitor.ringBuffer_.availableRead(), 64);
}

TEST(MonitorOutputTest, NormalDriftDoesNotIncrementEmergencyTrimCounter)
{
    MonitorOutput monitor;
    prepareActiveMonitor(monitor, 512, 128);
    monitor.priming_.store(false, std::memory_order_relaxed);
    monitor.callbacksSinceStart_.store(51, std::memory_order_relaxed);
    writeConstant(monitor, 1024, 0.5f);

    auto [left, right] = runMonitorCallback(monitor, 128);

    EXPECT_FALSE(monitor.isPriming());
    EXPECT_EQ(monitor.getLatencyTrimmedFrames(), 0);
    EXPECT_EQ(monitor.getUnderrunCount(), 0);
    EXPECT_GT(left[0], 0.0f);
    EXPECT_LT(right[0], 0.0f);
}
