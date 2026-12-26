// SPDX-License-Identifier: GPL-3.0-or-later
// Preallocated streaming STFT/Wiener core. One instance per mono channel.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace directpipe {
class StreamingStftDenoiser {
public:
    void prepare(double rate, int size, float reductionDb = 12.0f) {
        if ((!std::isfinite(rate) || rate < 8000.0 || rate > 192000.0)
            || (size < 64 || size > 1024 || (size & (size - 1)) != 0)
            || !std::isfinite(reductionDb) || reductionDb < 0.0f || reductionDb > 24.0f)
            throw std::invalid_argument("8..192 kHz, power-of-two 64..1024 samples, 0..24 dB required");
        size_ = size;
        hop_ = size / 4;
        floor_ = std::pow(10.0f, -reductionDb / 20.0f);
        bypass_ = reductionDb == 0.0f;
        attack_ = static_cast<float>(std::exp(-hop_ / (rate * 0.002)));
        release_ = static_cast<float>(std::exp(-hop_ / (rate * 0.060)));
        rate_ = rate;
        binHz_ = rate / size;
        voiceDecay_ = static_cast<float>(std::exp(-hop_ / (rate * 0.100)));
        onsetDecay_ = static_cast<float>(std::exp(-hop_ / (rate * 0.018)));
        fadeStep_ = 1.0f / static_cast<float>(std::round(rate * 0.005));
        previewLength_ = static_cast<int>(std::round(rate * 0.250));
        speed_ = -1;
        setAdaptiveSpeed(50);
        setSensitivityDb(0);
        setProtection(0, 0);
        setFrequencyRange(0, 96000);
        input_.resize(size); output_.resize(2 * size); window_.resize(size);
        fft_.resize(size); roots_.resize(size / 2); reversed_.resize(size);
        const int bins = size / 2 + 1;
        power_.resize(bins); noise_.resize(bins); previousClean_.resize(bins);
        gain_.resize(bins); smoothPower_.resize(bins);
        voice_.resize(bins); onset_.resize(bins);
        analysisNoise_.resize(bins); analysisGains_.resize(bins);
        constexpr double pi = 3.14159265358979323846;
        for (int i = 0; i < size; ++i) {
            // Four overlapping periodic Hann windows sum to 2. Analysis and
            // synthesis each use sqrt(Hann); synthesis additionally scales 1/2.
            window_[i] = static_cast<float>(std::sqrt(0.5 - 0.5 * std::cos(2 * pi * i / size)));
            int reverse = 0;
            for (int bits = size, value = i; bits > 1; bits >>= 1, value >>= 1)
                reverse = (reverse << 1) | (value & 1);
            reversed_[i] = reverse;
        }
        for (int i = 0; i < size / 2; ++i) {
            const auto phase = -2 * pi * i / size;
            roots_[i] = {static_cast<float>(std::cos(phase)), static_cast<float>(std::sin(phase))};
        }
        reset();
    }

    // Call only from one rendering thread. learn captures an explicit profile;
    // adaptNoise/autoInitialize separately control adaptive estimation. Gains
    // stay at unity until a captured, restored or automatic estimate is available.
    void process(float* samples, std::size_t count, bool learn = false, bool adaptNoise = true, bool autoInitialize = false) noexcept {
        if (size_ == 0 || samples == nullptr) return;
        for (std::size_t i = 0; i < count; ++i) {
            const auto value = std::isfinite(samples[i]) ? samples[i] : 0.0f;
            // Before overwrite this ring holds exactly the dry sample whose
            // reconstructed output is due now. No second delay line or FFT.
            const float dry = input_[inputPosition_];
            input_[inputPosition_] = value;
            inputPosition_ = (inputPosition_ + 1) % size_;
            learnWindowSamples_ = learn ? (std::min)(learnWindowSamples_ + 1, size_) : 0;
            const float wet = output_[outputPosition_];
            meter_.dry += static_cast<double>(dry) * dry;
            meter_.wet += static_cast<double>(wet) * wet;
            ++meter_.samples;
            if (previewRemaining_ > 0) {
                --previewRemaining_;
                previewMix_ = (std::min)(1.0f, previewMix_ + fadeStep_);
            } else if (previewMix_ > 0) {
                previewMix_ = (std::max)(0.0f, previewMix_ - fadeStep_);
            }
            samples[i] = previewMix_ == 0.0f ? wet : (1.0f - previewMix_) * wet + previewMix_ * (dry - wet);
            output_[outputPosition_] = 0.0f;
            if (++sinceHop_ == hop_) {
                sinceHop_ = 0;
                processFrame(learn, adaptNoise, autoInitialize);
            }
            outputPosition_ = (outputPosition_ + 1) % (2 * size_);
        }
    }

    void reset() noexcept {
        inputPosition_ = outputPosition_ = sinceHop_ = learnWindowSamples_ = observedFrames_ = signalFrames_ = 0;
        std::fill(input_.begin(), input_.end(), 0.0f);
        std::fill(output_.begin(), output_.end(), 0.0f);
        previewMix_ = 0.0f;
        clearNoiseProfile();
    }
    void clearNoiseProfile() noexcept {
        learnedFrames_ = 0;
        analysisReady_ = false;
        learnWindowSamples_ = 0;
        signalFrames_ = 0;
        previewRemaining_ = 0;
        meter_ = {};
        for (auto* buffer : {&noise_, &previousClean_, &smoothPower_, &voice_, &onset_})
            std::fill(buffer->begin(), buffer->end(), 0.0f);
        std::fill(gain_.begin(), gain_.end(), 1.0f);
    }
    // The editor renews a short audition while held. An abandoned press or
    // blocked UI cannot leave the chain permanently sending removed audio.
    void setNoiseOnly(bool held) noexcept { previewRemaining_ = held ? previewLength_ : 0; }

    // Ratio of the normal output power to the time-aligned input, even when
    // auditioning. Convert to dB on the UI thread. Silence means no reduction.
    struct Meter {
        double dry = 0, wet = 0;
        std::size_t samples = 0;
        float powerRatio() const noexcept {
            const double ratio = dry > 1e-12 * samples ? wet / dry : 1.0;
            return std::isfinite(ratio) ? static_cast<float>(std::clamp(ratio, 0.0, 1.0)) : 1.0f;
        }
    };
    Meter takeMeter() noexcept {
        const auto measured = meter_;
        meter_ = {};
        return measured;
    }
    void setSensitivityDb(float db) noexcept {
        if (!std::isfinite(db) || sensitivityDb_ == db) return;
        sensitivityDb_ = std::clamp(db, -12.0f, 12.0f);
        noiseScale_ = std::pow(10.0f, sensitivityDb_ / 10.0f);
    }
    void setAdaptiveSpeed(float percent) noexcept {
        if (!std::isfinite(percent) || speed_ == percent || rate_ <= 0) return;
        speed_ = std::clamp(percent, 0.0f, 100.0f);
        const double seconds = 2.0 * std::exp2((50.0 - speed_) / 25.0);
        noiseAlpha_ = static_cast<float>(1.0 - std::exp(-hop_ / (rate_ * seconds)));
    }
    void setProtection(float voicePercent, float transientPercent) noexcept {
        if (std::isfinite(voicePercent)) voiceAmount_ = std::clamp(voicePercent, 0.0f, 100.0f) * 0.01f;
        if (std::isfinite(transientPercent)) onsetAmount_ = std::clamp(transientPercent, 0.0f, 100.0f) * 0.01f;
    }
    void setFrequencyRange(int lowHz, int highHz) noexcept {
        if (lowHz < 0 || highHz > 96000 || lowHz >= highHz) return;
        lowHz_ = lowHz;
        highHz_ = highHz;
    }
    void setReductionDb(float db) noexcept {
        if (!std::isfinite(db)) return;
        db = (std::max)(0.0f, (std::min)(24.0f, db));
        floor_ = std::pow(10.0f, -db / 20.0f);
        bypass_ = db == 0.0f;
    }
    int copyNoiseProfile(float* destination, int capacity) const noexcept {
        const int bins = size_ / 2 + 1;
        if (size_ == 0 || learnedFrames_ == 0 || destination == nullptr || capacity < bins) return 0;
        std::copy(noise_.begin(), noise_.end(), destination);
        return bins;
    }
    bool setNoiseProfile(const float* source, int count) noexcept {
        if (size_ == 0 || source == nullptr || count != size_ / 2 + 1) return false;
        for (int i = 0; i < count; ++i)
            if (!std::isfinite(source[i]) || source[i] < 0.0f || source[i] > 1e12f) return false;
        std::copy(source, source + count, noise_.begin());
        for (auto* buffer : {&previousClean_, &smoothPower_, &voice_, &onset_})
            std::fill(buffer->begin(), buffer->end(), 0.0f);
        learnedFrames_ = 1;
        analysisReady_ = false;
        learnWindowSamples_ = 0;
        return true;
    }
    int latencySamples() const noexcept { return size_; }
    // Rendering/lifecycle thread only. UI must consume a separate atomic snapshot.
    int copyAnalysis(float* inputPower, float* noisePower, float* gains, int capacity) const noexcept {
        const int bins = size_ / 2 + 1;
        if (!analysisReady_ || observedFrames_ < 4 || capacity < bins
            || inputPower == nullptr || noisePower == nullptr || gains == nullptr) return 0;
        std::copy(power_.begin(), power_.end(), inputPower);
        std::copy(analysisNoise_.begin(), analysisNoise_.end(), noisePower);
        std::copy(analysisGains_.begin(), analysisGains_.end(), gains);
        return bins;
    }
    bool hasNoiseProfile() const noexcept { return learnedFrames_ > 0; }
private:
    void transform(bool inverse) noexcept {
        for (int i = 0; i < size_; ++i)
            if (reversed_[i] > i) std::swap(fft_[i], fft_[reversed_[i]]);
        for (int length = 2; length <= size_; length *= 2) {
            const int half = length / 2, step = size_ / length;
            for (int base = 0; base < size_; base += length)
                for (int j = 0; j < half; ++j) {
                    const auto root = inverse ? std::conj(roots_[j * step]) : roots_[j * step];
                    const auto even = fft_[base + j];
                    const auto odd = fft_[base + j + half] * root;
                    fft_[base + j] = even + odd;
                    fft_[base + j + half] = even - odd;
                }
        }
        if (inverse) for (auto& value : fft_) value /= static_cast<float>(size_);
    }

    void processFrame(bool learn, bool adaptNoise, bool autoInitialize) noexcept {
        for (int j = 0; j < size_; ++j)
            fft_[j] = {input_[(inputPosition_ + j) % size_] * window_[j], 0.0f};
        transform(false);
        const int bins = size_ / 2 + 1;
        for (int k = 0; k < bins; ++k) power_[k] = std::norm(fft_[k]);
        observedFrames_ = (std::min)(observedFrames_ + 1, 4);
        const bool hasSignal = std::any_of(power_.begin(), power_.end(), [](float power) { return power > 1e-10f; });
        signalFrames_ = hasSignal ? (std::min)(signalFrames_ + 1, 5) : 0;
        // Learn may begin mid-hop with old audio still in the input history.
        // Accumulate only windows made entirely of post-request capture samples.
        const bool accumulate = learn && learnWindowSamples_ >= size_;
        const bool silentProfile = std::all_of(noise_.begin(), noise_.end(), [](float power) { return power <= 1e-12f; });
        const bool initialize = !learn && autoInitialize && observedFrames_ >= 4 && signalFrames_ >= 5
            && (learnedFrames_ == 0 || silentProfile);
        if (accumulate || initialize) ++learnedFrames_;
        for (int k = 0; k < bins; ++k) {
            const float power = 0.5f * power_[k]
                + 0.25f * power_[(std::max)(0, k - 1)]
                + 0.25f * power_[(std::min)(bins - 1, k + 1)];
            const float history = smoothPower_[k];
            smoothPower_[k] = 0.9f * history + 0.1f * power;
            if (accumulate) noise_[k] += (power - noise_[k]) / static_cast<float>(learnedFrames_);
            if (initialize) noise_[k] = power;
            float target = 1.0f;
            const double hz = k * binHz_;
            const bool inBand = hz >= lowHz_ && hz <= highHz_;
            if (!learn && learnedFrames_ > 0) {
                const float noise = (std::max)(noise_[k], 1e-12f);
                const float posterior = power / noise;
                // Only bias suppression. Learning and tracking use the actual
                // estimate so a sensitivity change cannot train a new profile.
                const float threshold = noise * noiseScale_;
                const float prior = 0.92f * previousClean_[k] / threshold
                    + 0.08f * (std::max)(power / threshold - 1.0f, 0.0f);
                if (!bypass_) target = (std::max)(floor_, prior / (1.0f + prior));

                // Sustained, locally prominent speech-band bins get a longer
                // release for word endings. This is a cue, not speech detection.
                if (voiceAmount_ > 0 && hz >= 90 && hz <= 4500) {
                    const float sustained = std::clamp((smoothPower_[k] / noise - 1.8f) * 0.8f, 0.0f, 1.0f);
                    const float peak = std::clamp((power_[k] / (power + 1e-12f) - 1.0f) * 1.6f, 0.0f, 1.0f);
                    voice_[k] = (std::max)(voice_[k] * voiceDecay_, sustained * peak);
                } else voice_[k] = 0.0f;
                // Short positive spectral changes can be unvoiced consonants.
                // Compare with both the recent signal and the noise floor.
                if (onsetAmount_ > 0) {
                    const float rise = power / (std::max)(noise, history);
                    onset_[k] = (std::max)(onset_[k] * onsetDecay_, std::clamp((rise - 3.5f) * 0.20f, 0.0f, 1.0f));
                } else onset_[k] = 0.0f;
                const float protect = (std::max)(voiceAmount_ * voice_[k], onsetAmount_ * onset_[k]);
                target += protect * (1.0f - target);

                // A conservative tracker: avoid learning loud voice or
                // collapsing the profile during clean/silent intervals.
                if (adaptNoise && posterior > 0.1f && posterior < 3.0f && smoothPower_[k] < 1.5f * noise)
                    noise_[k] += noiseAlpha_ * (power - noise_[k]);
            }
            const float smooth = target > gain_[k] ? attack_ : release_;
            gain_[k] = (bypass_ || learnedFrames_ == 0 || !inBand) ? 1.0f
                : smooth * gain_[k] + (1.0f - smooth) * target;
            previousClean_[k] = gain_[k] * gain_[k] * power;
            analysisNoise_[k] = noise_[k];
            analysisGains_[k] = gain_[k];
            fft_[k] *= gain_[k];
            if (k > 0 && k < size_ / 2) fft_[size_ - k] *= gain_[k];
        }
        analysisReady_ = true;
        transform(true);
        // Frame start is t-N+1. Schedule its j-th sample for t+1+j:
        // (t-N+1+j) + N. This yields exactly N samples delay regardless
        // of callback boundaries, including zero padding at startup/EOF.
        for (int j = 0; j < size_; ++j)
            output_[(outputPosition_ + 1 + j) % (2 * size_)] += fft_[j].real() * window_[j] * 0.5f;
    }

    int size_ = 0, hop_ = 0, inputPosition_ = 0, outputPosition_ = 0, sinceHop_ = 0;
    int learnWindowSamples_ = 0, observedFrames_ = 0, signalFrames_ = 0;
    std::uint64_t learnedFrames_ = 0;
    bool bypass_ = false;
    bool analysisReady_ = false;
    float floor_ = 0.25f, attack_ = 0.0f, release_ = 0.0f, noiseAlpha_ = 0.0f;
    std::vector<float> input_, output_, window_, power_, noise_, previousClean_, gain_, smoothPower_;
    double rate_ = 0, binHz_ = 0;
    Meter meter_;
    int lowHz_ = 0, highHz_ = 96000, previewRemaining_ = 0, previewLength_ = 0;
    float previewMix_ = 0, fadeStep_ = 0, speed_ = -1, sensitivityDb_ = 0, noiseScale_ = 1;
    float voiceDecay_ = 0, onsetDecay_ = 0, voiceAmount_ = 0, onsetAmount_ = 0;
    std::vector<float> voice_, onset_, analysisNoise_, analysisGains_;
    std::vector<int> reversed_;
    std::vector<std::complex<float>> fft_, roots_;
};
}
