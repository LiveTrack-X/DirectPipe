// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <JuceHeader.h>
#include "StreamingStftDenoiser.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>

namespace directpipe {

// prepare/release require rendering to be excluded, as for other JUCE processors.
// The rendering thread, or lifecycle methods with rendering excluded, own cores
// and manual_. Control/state methods use atomic mailboxes; neither mailbox reader
// nor writer locks RT.
class BuiltinNoiseRemovalDSP final : public juce::AudioProcessor {
public:
    enum class Mode { Learn = 0, Realtime = 1 };
    static constexpr int kSpectrumMaxBins = 513;
    struct FrequencyRange {
        int lowHz = 0, highHz = 96000; // 96 kHz spans Nyquist at every supported rate.
    };
    struct SpectrumSnapshot {
        uint64_t generation = 0;
        double sampleRate = 0;
        int fftSize = 0, bins = 0;
        bool active = false, learning = false, realtime = false;
        std::array<bool, 2> profileReady{};
        // Normal output / aligned input for L, R and the combined Simple view.
        std::array<float, 3> powerRatio{1, 1, 1};
        std::array<std::array<float, kSpectrumMaxBins>, 2> inputPower{}, noisePower{}, gains{};
    };
    // UI/control reader: one bounded coherent attempt. False means contention.
    bool getSpectrumSnapshot(SpectrumSnapshot&) const noexcept;
    BuiltinNoiseRemovalDSP();
    ~BuiltinNoiseRemovalDSP() override = default;
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void setMode(Mode mode);
    Mode getMode() const { return requestedMode_.load(std::memory_order_relaxed); }
    void startLearning();
    void finishLearning() noexcept;
    void discardLearning() noexcept;
    bool isLearning() const;
    bool isFinishing() const { return learnState_.load() == LearnState::Finishing; }
    bool captureRejected() const { return learnState_.load() == LearnState::Rejected; }
    double getLearnSeconds() const { return seconds_.load(std::memory_order_relaxed); }
    bool hasLearnedProfile() const { return compatibleProfile_.load(std::memory_order_acquire); }
    void setReductionDb(float reduction);
    float getReductionDb() const { return reduction_.load(std::memory_order_relaxed); }
    void setSensitivityDb(float);
    void setVoiceProtection(float percent);
    void setTransientProtection(float percent);
    void setAdaptiveSpeed(float percent);
    void setFrequencyRange(int lowHz, int highHz);
    float getSensitivityDb() const { return sensitivityDb_.load(std::memory_order_relaxed); }
    float getVoiceProtection() const { return voice_.load(std::memory_order_relaxed); }
    float getTransientProtection() const { return transient_.load(std::memory_order_relaxed); }
    float getAdaptiveSpeed() const { return speed_.load(std::memory_order_relaxed); }
    FrequencyRange getFrequencyRange() const { return band_.load(std::memory_order_relaxed); }
    // Momentary, never serialized. Send true periodically only during a press.
    void setNoiseOnly(bool held) noexcept;
    bool isActive() const { return active_.load(std::memory_order_acquire); }
    juce::String getStatusText() const;
    double getProcessingRate() const { return statusRate_.load(); }
    int getProcessingFftSize() const { return statusLatency_.load(); }
    juce::String getLatencyText() const;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    const juce::String getName() const override { return "NoiseRemover (DSP)"; }
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override {
        const auto in = layouts.getMainInputChannelSet();
        return in == layouts.getMainOutputChannelSet()
            && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

private:
    struct SpectrumMailbox {
        SpectrumMailbox() noexcept;
        void publish(const SpectrumSnapshot&) noexcept;
        std::atomic<uint64_t> sequence{0}, generation{0};
        std::atomic<double> sampleRate{0};
        std::atomic<int> fftSize{0}, bins{0}, flags{0};
        std::array<std::atomic<float>, 3> powerRatio;
        using ChannelData = std::array<std::array<std::atomic<float>, kSpectrumMaxBins>, 2>;
        ChannelData inputPower, noisePower, gains;
    };
    void publishSpectrum(bool includeAnalysis) noexcept;
    SpectrumMailbox spectrum_;
    uint64_t spectrumGeneration_ = 0; // Single RT/lifecycle writer; rendering excluded in lifecycle.
    int spectrumCountdown_ = 0;
    static constexpr int kMaxBins = 513;
    struct Profile {
        uint64_t captureBlock = 0; // Local render identity only, never serialized.
        double rate = 0;
        int fftSize = 0, bins = 0;
        std::array<std::array<float, kMaxBins>, 2> spectra{};
    };
    // Commits and restores are serialized on the control thread. Rendering
    // takes at most one coherent read and never waits for a concurrent update.
    struct ProfileMailbox {
        ProfileMailbox() noexcept;
        void publish(const Profile&) noexcept;
        bool read(Profile&, uint64_t& sequence) const noexcept;
        std::atomic<uint64_t> sequence{0}, captureBlock{0};
        std::atomic<double> rate{0};
        std::atomic<int> fftSize{0}, bins{0};
        std::array<std::array<std::atomic<float>, kMaxBins>, 2> spectra;
    };
    static int fftSizeForRate(double) noexcept;
    static bool validProfile(const Profile&) noexcept;
    bool compatible(const Profile&) const noexcept;
    void loadManualIntoCores() noexcept;
    void processChannels(juce::AudioBuffer<float>&) noexcept;
    void snapshotCapture() noexcept;

    std::array<StreamingStftDenoiser, 2> cores_;
    Profile manual_; // Render thread or lifecycle with rendering excluded.
    ProfileMailbox pendingRestore_;
    mutable std::mutex stateMutex_; // Never used by processBlock.
    Profile savedProfile_; // Last committed profile, protected by stateMutex_.
    juce::SpinLock captureLock_; // Render only tries once, control reads on Finish.
    Profile captureSnapshot_;
    uint64_t seenRestoreSequence_ = 0, captured_ = 0, captureBlock_ = 0;
    double preparedRate_ = 0;
    int preparedFft_ = 0;
    float appliedReduction_ = 12;
    bool capturing_ = false;
    Mode renderMode_ = Mode::Learn;
    std::atomic<Mode> requestedMode_{Mode::Learn};
    std::atomic<float> reduction_{12};
    std::atomic<float> sensitivityDb_{0}, voice_{0}, transient_{0}, speed_{50};
    std::atomic<FrequencyRange> band_{FrequencyRange{}};
    enum class Preview { None, Renew, Stop };
    std::atomic<Preview> preview_{Preview::None};
    static_assert(std::atomic<FrequencyRange>::is_always_lock_free && std::atomic<Preview>::is_always_lock_free,
                  "DSP controls require lock-free atomics");
    std::atomic<bool> active_{false}, unsupported_{false}, compatibleProfile_{false};
    std::atomic<double> statusRate_{0};
    std::atomic<int> statusLatency_{0};
    enum class LearnState { Idle, Starting, Capturing, Finishing, Rejected };
    std::atomic<LearnState> learnState_{LearnState::Idle};
    static_assert(std::atomic<LearnState>::is_always_lock_free);
    std::atomic<double> seconds_{0};
};
}
