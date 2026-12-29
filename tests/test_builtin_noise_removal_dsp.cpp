// SPDX-License-Identifier: GPL-3.0-or-later
#include <gtest/gtest.h>
#include "../host/Source/UI/DirectPipeLookAndFeel.h"
#include "../host/Source/UI/DspNoiseSpectrumView.h"
#include "../host/Source/Audio/BuiltinNoiseRemovalDSP.h"
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <thread>
#include <vector>
#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using directpipe::BuiltinNoiseRemovalDSP;

namespace {
void render(BuiltinNoiseRemovalDSP& processor, int samples, float left = 0.02f, float right = 0.01f)
{
    juce::AudioBuffer<float> block(2, samples);
    for (int i = 0; i < samples; ++i) {
        block.setSample(0, i, left);
        block.setSample(1, i, right);
    }
    juce::MidiBuffer midi;
    processor.processBlock(block, midi);
}

void finishCapture(BuiltinNoiseRemovalDSP& processor)
{
    processor.finishLearning();
    render(processor, 1); // The renderer picks up the committed profile on its next block.
}

juce::var stateOf(BuiltinNoiseRemovalDSP& processor)
{
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    return juce::JSON::parse(juce::String::fromUTF8(static_cast<const char*>(state.getData()),
                                                 static_cast<int>(state.getSize())));
}

void restore(BuiltinNoiseRemovalDSP& processor, const juce::var& state)
{
    const auto text = juce::JSON::toString(state);
    processor.setStateInformation(text.toRawUTF8(), static_cast<int>(text.getNumBytesAsUTF8()));
}

juce::String profileText(BuiltinNoiseRemovalDSP& processor)
{
    return juce::JSON::toString(stateOf(processor)["profile"]);
}
}

TEST(BuiltinNoiseRemovalDSPTest, DefaultsAndNativeRatesHaveExactDelayedUnityInBothModes)
{
    constexpr std::array<double, 8> rates{8000, 16000, 32000, 44100, 48000, 88200, 96000, 192000};
    constexpr std::array<int, 8> sizes{64, 128, 256, 256, 256, 512, 512, 1024};
    for (size_t rateIndex = 0; rateIndex < rates.size(); ++rateIndex) {
        for (const auto mode : {BuiltinNoiseRemovalDSP::Mode::Learn, BuiltinNoiseRemovalDSP::Mode::Realtime}) {
            BuiltinNoiseRemovalDSP processor;
            EXPECT_EQ(processor.getMode(), BuiltinNoiseRemovalDSP::Mode::Learn);
            EXPECT_FLOAT_EQ(processor.getReductionDb(), 12.0f);
            processor.setMode(mode);
            processor.setReductionDb(0);
            processor.prepareToPlay(rates[rateIndex], 17);
            EXPECT_EQ(processor.getLatencySamples(), sizes[rateIndex]);
            EXPECT_TRUE(processor.isActive());
            juce::MidiBuffer midi;
            constexpr int total = 8192;
            std::vector<float> input(total), output(total);
            for (int i = 0; i < total - 2048; ++i)
                input[static_cast<size_t>(i)] = 0.19f * std::sin(i * 0.127f) + (i == 0 ? 0.4f : 0);
            int offset = 0;
            for (const int hint : {0, 1, 17, 63, 513, 4097, 3501}) {
                const int count = (std::min)(hint, total - offset);
                juce::AudioBuffer<float> block(2, count);
                block.clear();
                for (int i = 0; i < count; ++i) block.setSample(0, i, input[static_cast<size_t>(offset + i)]);
                processor.processBlock(block, midi);
                for (int i = 0; i < count; ++i) {
                    output[static_cast<size_t>(offset + i)] = block.getSample(0, i);
                    ASSERT_FLOAT_EQ(block.getSample(1, i), 0.0f);
                }
                offset += count;
            }
            ASSERT_EQ(offset, total);
            for (int i = 0; i < total; ++i)
                ASSERT_NEAR(output[static_cast<size_t>(i)], i >= sizes[rateIndex]
                    ? input[static_cast<size_t>(i - sizes[rateIndex])] : 0, 2.0e-6f)
                    << "rate=" << rates[rateIndex] << " sample=" << i;
        }
    }
}

TEST(BuiltinNoiseRemovalDSPTest, MissingManualProfileUsesDelayedUnityAtDefaultReduction)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(48000, 256);
    EXPECT_FALSE(processor.hasLearnedProfile());
    EXPECT_TRUE(processor.getStatusText().contains("Learn required"));
    juce::AudioBuffer<float> block(1, 2048);
    block.clear();
    block.setSample(0, 7, 0.8f);
    juce::MidiBuffer midi;
    processor.processBlock(block, midi);
    for (int i = 0; i < 2048; ++i)
        EXPECT_NEAR(block.getSample(0, i), i == 263 ? 0.8f : 0, 2.0e-6f);
}

TEST(BuiltinNoiseRemovalDSPTest, SpectrumTelemetryExposesNormalizedActualAudioAndMask)
{
    BuiltinNoiseRemovalDSP processor;
    processor.setReductionDb(0);
    processor.prepareToPlay(48000, 128);
    BuiltinNoiseRemovalDSP::SpectrumSnapshot snapshot;
    juce::AudioBuffer<float> tone(2, 4096);
    for (int i = 0; i < tone.getNumSamples(); ++i) {
        tone.setSample(0, i, 0.5f * std::sin(juce::MathConstants<double>::twoPi * 1500 * i / 48000));
        tone.setSample(1, i, 0.25f * std::sin(juce::MathConstants<double>::twoPi * 3000 * i / 48000));
    }
    juce::MidiBuffer midi;
    processor.processBlock(tone, midi);
    ASSERT_TRUE(processor.getSpectrumSnapshot(snapshot));
    ASSERT_TRUE(snapshot.active);
    ASSERT_EQ(snapshot.bins, 129);
    EXPECT_EQ(snapshot.fftSize, 256);
    EXPECT_DOUBLE_EQ(snapshot.sampleRate, 48000);
    EXPECT_FALSE(snapshot.profileReady[0]);
    EXPECT_EQ(processor.getLatencySamples(), 256);
    for (int channel = 0; channel < 2; ++channel) {
        double sum = 0;
        int peak = 0;
        for (int bin = 0; bin < snapshot.bins; ++bin) {
            sum += snapshot.inputPower[channel][bin];
            if (snapshot.inputPower[channel][bin] > snapshot.inputPower[channel][peak]) peak = bin;
            EXPECT_FLOAT_EQ(snapshot.gains[channel][bin], 1);
        }
        EXPECT_NEAR(sum, channel == 0 ? 0.125 : 0.03125, 1e-5);
        EXPECT_EQ(peak, channel == 0 ? 8 : 16);
    }
    const auto generation = snapshot.generation;
    ASSERT_TRUE(processor.getSpectrumSnapshot(snapshot));
    EXPECT_EQ(snapshot.generation, generation); // Re-reading cannot fake fresh audio.
    processor.releaseResources();
    ASSERT_TRUE(processor.getSpectrumSnapshot(snapshot));
    EXPECT_FALSE(snapshot.active);
    EXPECT_EQ(snapshot.bins, 0);
}

TEST(BuiltinNoiseRemovalDSPTest, SpectrumShowsFrozenNoiseAgainstChangingInputAndActualZeroMask)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(8000, 128);
    processor.startLearning();
    render(processor, 16000, 0.02f, 0.01f);
    finishCapture(processor);
    BuiltinNoiseRemovalDSP::SpectrumSnapshot before, after;
    ASSERT_TRUE(processor.getSpectrumSnapshot(before));
    ASSERT_TRUE(before.active);
    ASSERT_TRUE(before.profileReady[0]);
    ASSERT_TRUE(before.profileReady[1]);
    render(processor, 4096, 0.2f, 0.03f);
    ASSERT_TRUE(processor.getSpectrumSnapshot(after));
    EXPECT_GT(after.generation, before.generation);
    EXPECT_EQ(after.noisePower, before.noisePower);
    EXPECT_NE(after.inputPower, before.inputPower);
    EXPECT_GT(after.inputPower[0][0], before.inputPower[0][0]);
    for (int channel = 0; channel < 2; ++channel)
        for (int bin = 0; bin < after.bins; ++bin) {
            EXPECT_GE(after.gains[channel][bin], std::pow(10.0f, -12.0f / 20.0f) - 1e-5f);
            EXPECT_LE(after.gains[channel][bin], 1);
        }
    processor.setReductionDb(0);
    render(processor, 4096, 0.2f, 0.03f);
    ASSERT_TRUE(processor.getSpectrumSnapshot(after));
    for (int channel = 0; channel < 2; ++channel)
        for (int bin = 0; bin < after.bins; ++bin) EXPECT_FLOAT_EQ(after.gains[channel][bin], 1);
    EXPECT_EQ(processor.getLatencySamples(), 64);
}

TEST(BuiltinNoiseRemovalDSPTest, SpectrumReadersStayCoherentWhileRendering)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(48000, 73);
    std::thread audio([&] { for (int i = 0; i < 1000; ++i) render(processor, 73); });
    BuiltinNoiseRemovalDSP::SpectrumSnapshot snapshot;
    for (int i = 0; i < 1000; ++i) {
        if (!processor.getSpectrumSnapshot(snapshot) || !snapshot.active) continue;
        EXPECT_EQ(snapshot.fftSize, 256);
        EXPECT_EQ(snapshot.bins, 129);
        EXPECT_DOUBLE_EQ(snapshot.sampleRate, 48000);
        for (int bin = 0; bin < snapshot.bins; ++bin) {
            EXPECT_TRUE(std::isfinite(snapshot.inputPower[0][bin]));
            EXPECT_GE(snapshot.inputPower[0][bin], 0);
            EXPECT_GE(snapshot.gains[0][bin], 0);
            EXPECT_LE(snapshot.gains[0][bin], 1);
        }
    }
    audio.join();
    ASSERT_TRUE(processor.getSpectrumSnapshot(snapshot));
    EXPECT_TRUE(snapshot.active);
    EXPECT_EQ(processor.getLatencySamples(), 256);
}

TEST(BuiltinNoiseRemovalDSPTest, FinishWithoutAnotherCallbackIsFinalAndImmediatelySerializable)
{
    BuiltinNoiseRemovalDSP dsp;
    dsp.prepareToPlay(48000, 128);
    dsp.startLearning();
    render(dsp, 4096);
    EXPECT_FALSE(stateOf(dsp).hasProperty("profile"));
    // No more callbacks are guaranteed after bypass, device stop or save.
    dsp.finishLearning();
    EXPECT_FALSE(dsp.isFinishing());
    EXPECT_FALSE(dsp.isLearning());
    ASSERT_TRUE(dsp.hasLearnedProfile());
    const auto saved = profileText(dsp);
    EXPECT_TRUE(stateOf(dsp).hasProperty("profile"));
    dsp.discardLearning();
    dsp.setMode(BuiltinNoiseRemovalDSP::Mode::Realtime);
    dsp.setMode(BuiltinNoiseRemovalDSP::Mode::Learn);
    EXPECT_EQ(saved, profileText(dsp));
    dsp.startLearning();
    dsp.finishLearning();
    EXPECT_TRUE(dsp.captureRejected());
    EXPECT_EQ(saved, profileText(dsp));
    render(dsp, 128);
    EXPECT_EQ(saved, profileText(dsp));
}

TEST(BuiltinNoiseRemovalDSPTest, UserEndsLearningWithoutTimeoutAndExcludesAudioOutsideCapture)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(8000, 128);
    render(processor, 127, 100.0f, 100.0f);
    processor.startLearning();
    EXPECT_TRUE(processor.isLearning());
    for (int i = 0; i < 60; ++i) render(processor, 8000, 0.01f, 0.02f);
    render(processor, 315, 0.01f, 0.02f);
    EXPECT_TRUE(processor.isLearning());
    EXPECT_FALSE(processor.hasLearnedProfile());
    EXPECT_FALSE(stateOf(processor).hasProperty("profile"));
    EXPECT_NEAR(processor.getLearnSeconds(), 60.0 + 315.0 / 8000, 1.0e-9);
    processor.finishLearning();
    EXPECT_FALSE(processor.isFinishing());
    EXPECT_TRUE(stateOf(processor).hasProperty("profile"));
    render(processor, 500, 100.0f, 100.0f);
    EXPECT_FALSE(processor.isLearning());
    EXPECT_TRUE(processor.hasLearnedProfile());
    const auto profile = stateOf(processor)["profile"];
    ASSERT_TRUE(profile.isObject());
    const auto* channels = profile["channels"].getArray();
    ASSERT_NE(channels, nullptr);
    ASSERT_EQ(channels->size(), 2);
    for (int ch = 0; ch < 2; ++ch) {
        const auto* bins = channels->getReference(ch).getArray();
        ASSERT_NE(bins, nullptr);
        ASSERT_EQ(bins->size(), 33);
        for (const auto& bin : *bins) EXPECT_LT(static_cast<double>(bin), 1.0);
    }
    const auto frozen = profileText(processor);
    render(processor, 32000, 0.8f, 0.5f);
    EXPECT_EQ(profileText(processor), frozen);
}

TEST(BuiltinNoiseRemovalDSPTest, ShortValidCaptureAndInterruptedOrEmptyCapturesKeepLastGoodState)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(48000, 128);
    processor.startLearning();
    render(processor, 12000);
    finishCapture(processor);
    ASSERT_TRUE(processor.hasLearnedProfile());
    const auto initial = profileText(processor);
    for (int samples : {0, 1, 4096}) {
        processor.startLearning();
        if (samples != 0) render(processor, samples, 0, 0);
        finishCapture(processor);
        EXPECT_FALSE(processor.isLearning());
        EXPECT_TRUE(processor.captureRejected());
        EXPECT_EQ(initial, profileText(processor));
    }
    processor.startLearning();
    render(processor, 7500, 0.2f);
    processor.discardLearning();
    render(processor, 128);
    EXPECT_FALSE(processor.isLearning());
    EXPECT_EQ(initial, profileText(processor));
    processor.startLearning();
    render(processor, 5000, 0.1f);
    processor.finishLearning();
    processor.discardLearning(); // Closing after Finish must not undo it.
    render(processor, 128);
    EXPECT_NE(initial, profileText(processor));
    EXPECT_FALSE(processor.isLearning());

    const auto beforeSwitch = profileText(processor);
    processor.startLearning();
    render(processor, 10000, 0.05f);
    processor.finishLearning();
    processor.setMode(BuiltinNoiseRemovalDSP::Mode::Realtime);
    render(processor, 128);
    EXPECT_FALSE(processor.isFinishing());
    EXPECT_NE(beforeSwitch, profileText(processor));
    processor.setMode(BuiltinNoiseRemovalDSP::Mode::Learn);
    render(processor, 128);
    EXPECT_FALSE(processor.isLearning());
    EXPECT_TRUE(processor.hasLearnedProfile());
}

TEST(BuiltinNoiseRemovalDSPTest, StateRestoreCancelsOlderLearningAndAllowsImmediateFreshStart)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(48000, 128);
    processor.startLearning();
    render(processor, 9600);
    finishCapture(processor);
    auto saved = stateOf(processor);
    const auto original = profileText(processor);
    processor.startLearning();
    render(processor, 4800, 0.25f);
    restore(processor, saved);
    EXPECT_FALSE(processor.isLearning());
    processor.startLearning(); // Before the audio thread consumes the restore.
    render(processor, 4800, 0.04f);
    EXPECT_TRUE(processor.isLearning());
    finishCapture(processor);
    EXPECT_FALSE(processor.isLearning());
    EXPECT_NE(profileText(processor), original);

    processor.startLearning();
    render(processor, 2400, 0.15f);
    processor.releaseResources();
    EXPECT_FALSE(processor.isLearning());
    processor.prepareToPlay(48000, 128);
    EXPECT_TRUE(processor.hasLearnedProfile());
    EXPECT_FALSE(processor.isLearning());
}

TEST(BuiltinNoiseRemovalDSPTest, ManualProfileSurvivesRealtimeAndInterruptedRelearnAndRoundtrip)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(8000, 128);
    processor.startLearning();
    render(processor, 16000);
    finishCapture(processor);
    const auto frozen = profileText(processor);
    processor.startLearning();
    render(processor, 7000, 0.4f, 0.3f);
    EXPECT_TRUE(processor.isLearning());
    EXPECT_EQ(profileText(processor), frozen);
    processor.setMode(BuiltinNoiseRemovalDSP::Mode::Realtime);
    render(processor, 32000, 0.5f, 0.4f);
    EXPECT_FALSE(processor.isLearning());
    EXPECT_EQ(profileText(processor), frozen);
    processor.setReductionDb(19);
    auto state = stateOf(processor);
    BuiltinNoiseRemovalDSP restored;
    restore(restored, state);
    EXPECT_EQ(restored.getMode(), BuiltinNoiseRemovalDSP::Mode::Realtime);
    EXPECT_FLOAT_EQ(restored.getReductionDb(), 19);
    EXPECT_EQ(profileText(restored), frozen);
    restored.prepareToPlay(8000, 128);
    render(restored, 1);
    EXPECT_TRUE(restored.hasLearnedProfile());
    restored.setMode(BuiltinNoiseRemovalDSP::Mode::Learn);
    render(restored, 1);
    EXPECT_TRUE(restored.hasLearnedProfile());
    EXPECT_EQ(profileText(restored), frozen);
}

TEST(BuiltinNoiseRemovalDSPTest, UnsupportedReleasedAndMismatchedRateRequireLearn)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(8000, 128);
    processor.startLearning();
    render(processor, 16000);
    finishCapture(processor);
    ASSERT_TRUE(processor.hasLearnedProfile());
    processor.prepareToPlay(48000, 128);
    EXPECT_FALSE(processor.hasLearnedProfile());
    EXPECT_TRUE(processor.getStatusText().contains("Learn required"));
    for (double rate : {0.0, 7999.0, 192001.0, std::numeric_limits<double>::quiet_NaN()}) {
        processor.prepareToPlay(rate, 128);
        EXPECT_FALSE(processor.isActive());
        EXPECT_EQ(processor.getLatencySamples(), 0);
        EXPECT_TRUE(processor.getStatusText().contains("Inactive"));
        juce::AudioBuffer<float> block(1, 1);
        block.setSample(0, 0, 0.4f);
        juce::MidiBuffer midi;
        processor.processBlock(block, midi);
        EXPECT_FLOAT_EQ(block.getSample(0, 0), 0.4f);
    }
    processor.prepareToPlay(8000, 128);
    EXPECT_TRUE(processor.hasLearnedProfile());
    processor.releaseResources();
    EXPECT_EQ(processor.getLatencySamples(), 0);
    EXPECT_FALSE(processor.isActive());
}

TEST(BuiltinNoiseRemovalDSPTest, CorruptProfileAndNonfiniteControlsCannotBecomeLearned)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(8000, 128);
    processor.startLearning();
    render(processor, 16000);
    finishCapture(processor);
    auto good = stateOf(processor);
    for (const juce::String field : {"rate", "fftSize", "channels"}) {
        auto bad = good.clone();
        bad["profile"].getDynamicObject()->setProperty(field, -1);
        restore(processor, bad);
        render(processor, 1);
        EXPECT_FALSE(processor.hasLearnedProfile());
        EXPECT_TRUE(processor.getStatusText().contains("Learn required"));
    }
    auto negative = good.clone();
    negative["profile"]["channels"].getArray()->getReference(0).getArray()->set(0, -0.1);
    restore(processor, negative);
    render(processor, 1);
    EXPECT_FALSE(processor.hasLearnedProfile());
    processor.setReductionDb(std::numeric_limits<float>::quiet_NaN());
    EXPECT_TRUE(std::isfinite(processor.getReductionDb()));
    processor.setReductionDb(100);
    EXPECT_FLOAT_EQ(processor.getReductionDb(), 24);
    processor.setReductionDb(-10);
    EXPECT_FLOAT_EQ(processor.getReductionDb(), 0);
}

TEST(BuiltinNoiseRemovalDSPTest, ModeTransitionsAndLearnDoNotResetAudioTimeline)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(8000, 17);
    processor.setReductionDb(0);
    juce::MidiBuffer midi;
    int position = 0;
    for (int blockIndex = 0; blockIndex < 1200; ++blockIndex) {
        if (blockIndex == 3 || blockIndex == 800) processor.startLearning();
        if (blockIndex == 17) processor.setMode(BuiltinNoiseRemovalDSP::Mode::Realtime);
        if (blockIndex == 107) processor.setMode(BuiltinNoiseRemovalDSP::Mode::Learn);
        juce::AudioBuffer<float> block(1, 17);
        for (int i = 0; i < 17; ++i) block.setSample(0, i, 0.2f * std::sin((position + i) * 0.1f));
        processor.processBlock(block, midi);
        for (int i = 0; i < 17; ++i)
            ASSERT_NEAR(block.getSample(0, i), position + i < 64 ? 0 :
                0.2f * std::sin((position + i - 64) * 0.1f), 1.0e-6f);
        position += 17;
    }
}

TEST(BuiltinNoiseRemovalDSPTest, LegacyStateResetsTuningAndMalformedFieldsStayBounded)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(48000, 128);
    processor.setSensitivityDb(10);
    processor.setVoiceProtection(80);
    processor.setTransientProtection(20);
    processor.setAdaptiveSpeed(75);
    processor.setFrequencyRange(1000, 3000);
    auto legacy = juce::JSON::parse(R"({"version":1,"mode":1,"reductionDb":6})");
    restore(processor, legacy);
    EXPECT_FLOAT_EQ(processor.getReductionDb(), 6);
    EXPECT_EQ(processor.getMode(), BuiltinNoiseRemovalDSP::Mode::Realtime);
    EXPECT_FLOAT_EQ(processor.getSensitivityDb(), 0);
    EXPECT_FLOAT_EQ(processor.getVoiceProtection(), 0);
    EXPECT_FLOAT_EQ(processor.getTransientProtection(), 0);
    EXPECT_FLOAT_EQ(processor.getAdaptiveSpeed(), 50);
    EXPECT_EQ(processor.getFrequencyRange().lowHz, 0);
    EXPECT_EQ(processor.getFrequencyRange().highHz, 96000);

    restore(processor, juce::JSON::parse(R"({"version":2,"lowHz":30000,"highHz":5,"sensitivityDb":99,
        "adaptiveSpeed":"fast","voiceProtection":-6,"transientProtection":130,"noiseOnly":true})"));
    EXPECT_FLOAT_EQ(processor.getSensitivityDb(), 12);
    EXPECT_FLOAT_EQ(processor.getVoiceProtection(), 0);
    EXPECT_FLOAT_EQ(processor.getTransientProtection(), 100);
    EXPECT_FLOAT_EQ(processor.getAdaptiveSpeed(), 50);
    EXPECT_EQ(processor.getFrequencyRange().highHz, 96000);
    processor.setAdaptiveSpeed(std::numeric_limits<float>::infinity());
    processor.setSensitivityDb(std::numeric_limits<float>::quiet_NaN());
    processor.setFrequencyRange(-1, 6);
    EXPECT_FLOAT_EQ(processor.getAdaptiveSpeed(), 50);
    EXPECT_FLOAT_EQ(processor.getSensitivityDb(), 12);
    EXPECT_EQ(processor.getFrequencyRange().lowHz, 0);
    EXPECT_FALSE(stateOf(processor).hasProperty("noiseOnly"));
}

TEST(BuiltinNoiseRemovalDSPTest, NoiseOnlyRoutesTheAlignedDifferenceThenRestoresBothChannels)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(48000, 128);
    processor.startLearning();
    render(processor, 96000);
    finishCapture(processor);
    render(processor, 48000);
    const auto preset = stateOf(processor);
    juce::AudioBuffer<float> block(2, 4096);
    juce::MidiBuffer midi;
    const auto run = [&] {
        for (int ch = 0; ch < 2; ++ch)
            std::fill_n(block.getWritePointer(ch), block.getNumSamples(), ch == 0 ? 0.02f : 0.01f);
        processor.processBlock(block, midi);
    };
    run();
    const auto normal = block;
    processor.setNoiseOnly(true);
    run();
    for (int ch = 0; ch < 2; ++ch) {
        EXPECT_GT(block.getSample(ch, 2048), normal.getSample(ch, 2048));
        for (int i = 256; i < 4096; i += 127)
            EXPECT_NEAR(block.getSample(ch, i) + normal.getSample(ch, i), ch == 0 ? 0.02f : 0.01f, 1e-6f);
    }
    BuiltinNoiseRemovalDSP::SpectrumSnapshot snapshot;
    ASSERT_TRUE(processor.getSpectrumSnapshot(snapshot));
    for (float ratio : snapshot.powerRatio) EXPECT_NEAR(-10 * std::log10(ratio), 12.0f, 0.05f);
    EXPECT_EQ(juce::JSON::toString(preset), juce::JSON::toString(stateOf(processor)));
    processor.setNoiseOnly(false);
    run();
    EXPECT_NEAR(block.getSample(0, 1024), normal.getSample(0, 1024), 1e-6f);
    processor.setNoiseOnly(true);
    run();
    restore(processor, preset);
    render(processor, 48000);
    run();
    EXPECT_NEAR(block.getSample(0, 1024), normal.getSample(0, 1024), 1e-6f);
    EXPECT_EQ(processor.getLatencySamples(), 256);
}

TEST(BuiltinNoiseRemovalDSPTest, ControlStateSnapshotsRemainCoherentDuringRendering)
{
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(8000, 128);
    processor.startLearning();
    render(processor, 16000);
    finishCapture(processor);
    const auto good = stateOf(processor);
    const auto expected = juce::JSON::toString(good["profile"]);
    std::thread audio([&] {
        for (int i = 0; i < 1000; ++i) render(processor, 73);
    });
    for (int i = 0; i < 100; ++i) {
        processor.setMode(i % 2 ? BuiltinNoiseRemovalDSP::Mode::Learn : BuiltinNoiseRemovalDSP::Mode::Realtime);
        processor.setReductionDb(static_cast<float>(i % 25));
        processor.setSensitivityDb(static_cast<float>(i % 25 - 12));
        processor.setFrequencyRange(i * 5, 1000 + i * 11);
        processor.setVoiceProtection(static_cast<float>(i));
        processor.setTransientProtection(static_cast<float>(100 - i));
        processor.setAdaptiveSpeed(static_cast<float>(i));
        processor.setNoiseOnly(i % 3 == 0);
        restore(processor, good);
        EXPECT_EQ(profileText(processor), expected);
    }
    audio.join();
}

TEST(BuiltinNoiseRemovalDSPTest, CompletedLearnPublicationCanBeSavedConcurrently)
{
    BuiltinNoiseRemovalDSP processor, reference;
    for (auto* dsp : {&processor, &reference}) {
        dsp->prepareToPlay(8000, 128);
        dsp->startLearning();
        render(*dsp, 16000, 0.01f, 0.02f);
        finishCapture(*dsp);
    }
    const auto before = profileText(processor);
    reference.startLearning();
    for (int offset = 0; offset < 16000; offset += 73)
        render(reference, (std::min)(73, 16000 - offset), 0.04f, 0.08f);
    finishCapture(reference);
    const auto after = profileText(reference);
    ASSERT_NE(before, after);

    processor.startLearning();
    std::atomic<bool> readerReady{false}, finished{false};
    std::thread audio([&] {
        while (!readerReady.load(std::memory_order_acquire)) std::this_thread::yield();
        for (int offset = 0; offset < 16000; offset += 73)
            render(processor, (std::min)(73, 16000 - offset), 0.04f, 0.08f);
        finishCapture(processor);
        finished.store(true, std::memory_order_release);
    });
    readerReady.store(true, std::memory_order_release);
    do {
        const auto snapshot = profileText(processor);
        EXPECT_TRUE(snapshot == before || snapshot == after)
            << "Saved state must contain a complete old or new profile";
    } while (!finished.load(std::memory_order_acquire));
    audio.join();
    EXPECT_FALSE(processor.isLearning());
    EXPECT_EQ(profileText(processor), after);
}

TEST(BuiltinNoiseRemovalDSPTest, MonoLearningAndFractionalRateCaptureRemainValid)
{
    BuiltinNoiseRemovalDSP processor;
    const auto mono = juce::AudioChannelSet::mono();
    ASSERT_TRUE(processor.setBusesLayout({{mono}, {mono}}));
    processor.prepareToPlay(8000.25, 128);
    processor.startLearning();
    juce::AudioBuffer<float> block(1, 16000);
    for (int i = 0; i < block.getNumSamples(); ++i) block.setSample(0, i, 0.01f);
    juce::MidiBuffer midi;
    processor.processBlock(block, midi);
    EXPECT_TRUE(processor.isLearning());
    EXPECT_FALSE(processor.hasLearnedProfile());
    juce::AudioBuffer<float> last(1, 1);
    last.setSample(0, 0, 0.01f);
    processor.finishLearning();
    processor.processBlock(last, midi);
    ASSERT_TRUE(processor.hasLearnedProfile());
    EXPECT_FALSE(processor.isLearning());
    const auto saved = stateOf(processor);
    ASSERT_TRUE(saved["profile"].isObject());
    EXPECT_DOUBLE_EQ(static_cast<double>(saved["profile"]["rate"]), 8000.25);
    const auto* channels = saved["profile"]["channels"].getArray();
    ASSERT_NE(channels, nullptr);
    ASSERT_EQ(channels->size(), 2);
    for (const auto& bin : *channels->getReference(1).getArray())
        EXPECT_DOUBLE_EQ(static_cast<double>(bin), 0);
    BuiltinNoiseRemovalDSP restored;
    restore(restored, saved);
    ASSERT_TRUE(restored.setBusesLayout({{mono}, {mono}}));
    restored.prepareToPlay(8000.25, 128);
    EXPECT_TRUE(restored.hasLearnedProfile());
}

TEST(BuiltinNoiseRemovalDSPTest, EditorControlsSelectModesAndShowExactLatency)
{
    juce::ScopedJuceInitialiser_GUI initialiser;
    BuiltinNoiseRemovalDSP processor;
    processor.prepareToPlay(48000, 128);
    directpipe::DirectPipeLookAndFeel theme;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    editor->setLookAndFeel(&theme);
    // Use the host's resize-to-fit window policy. Normal CI runs off screen.
    const bool desktop = juce::SystemStats::getEnvironmentVariable("DIRECTPIPE_DSP_DESKTOP", {}) == "1";
    juce::DocumentWindow window("NoiseRemover (DSP) - test signal", juce::Colours::darkgrey,
                                juce::DocumentWindow::closeButton, desktop);
    window.setUsingNativeTitleBar(true);
    window.setContentNonOwned(editor.get(), true);
    window.setResizable(false, false);
    if (desktop) window.centreWithSize(editor->getWidth(), editor->getHeight());
    window.setVisible(true);
    if (desktop) window.toFront(true);
    const int compactWindowWidth = window.getWidth();
    const auto exportImage = [&](const juce::String& name) {
        const auto path = juce::SystemStats::getEnvironmentVariable("DIRECTPIPE_DSP_EVIDENCE_DIR", {});
        if (path.isEmpty()) return;
        const juce::File directory(path);
        ASSERT_TRUE(directory.createDirectory().wasOk());
        auto stream = directory.getChildFile(name + ".png").createOutputStream();
        ASSERT_NE(stream, nullptr);
        ASSERT_TRUE(stream->setPosition(0));
        ASSERT_TRUE(stream->truncate().wasOk());
        juce::PNGImageFormat png;
        ASSERT_TRUE(png.writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()), *stream));
    };
    const auto sliderNamed = [&](const juce::String& name) -> juce::Slider* {
        for (auto* child : editor->getChildren())
            if (child->getName() == name) return dynamic_cast<juce::Slider*>(child);
        return nullptr;
    };
    const auto buttonNamed = [&](const juce::String& name) -> juce::TextButton* {
        for (auto* child : editor->getChildren())
            if (child->getName() == name) return dynamic_cast<juce::TextButton*>(child);
        return nullptr;
    };
    auto* automatic = buttonNamed("Auto");
    auto* manual = buttonNamed("Learn");
    auto* expand = buttonNamed("Advanced");
    auto* learn = buttonNamed("Learn noise profile");
    auto* reduction = sliderNamed("Reduction");
    ASSERT_TRUE(automatic && manual && expand && learn && reduction);
    EXPECT_FALSE(reduction->isVisible());
    EXPECT_TRUE(manual->getToggleState());
    EXPECT_EQ(learn->getButtonText(), "Start Learning");
    const int compactWidth = editor->getWidth();
    exportImage("simple-learn");
    automatic->onClick();
    EXPECT_TRUE(automatic->getToggleState());
    EXPECT_FALSE(learn->isVisible());
    directpipe::DspNoiseSpectrumView* spectrum = nullptr;
    for (auto* child : editor->getChildren())
        if (auto* view = dynamic_cast<directpipe::DspNoiseSpectrumView*>(child)) spectrum = view;
    ASSERT_NE(spectrum, nullptr);
    EXPECT_FALSE(spectrum->isVisible());
    render(processor, 48000);
    // The timer thread and this message-thread fixture run independently.
    // Wait for the displayed state, not just the underlying processor value.
    const auto waitUntil = [&](const auto& updated) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        do {
#if JUCE_WINDOWS
            if (desktop) {
                MSG msg;
                while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    TranslateMessage(&msg);
                    DispatchMessage(&msg);
                }
            }
#endif
            juce::Timer::callPendingTimersSynchronously();
            if (updated()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        } while (std::chrono::steady_clock::now() < deadline);
        return false;
    };
    const auto statusShows = [&](const juce::String& text) {
        for (auto* child : editor->getChildren())
            if (auto* label = dynamic_cast<juce::Label*>(child))
                if (label->isVisible() && label->getText().contains(text)) return true;
        return false;
    };
    ASSERT_TRUE(waitUntil([&] { return spectrum->hasVisibleData(); }));
    EXPECT_GT(spectrum->getReductionDb(true), 0);
    exportImage("simple-auto");
    manual->onClick();
    expand->onClick();
    EXPECT_TRUE(reduction->isVisible());
    EXPECT_TRUE(spectrum->isVisible());
    EXPECT_FALSE(spectrum->hasVisibleData()); // Do not show Auto data under Learn.
    EXPECT_GT(editor->getWidth(), compactWidth);
    EXPECT_GT(window.getWidth(), compactWindowWidth);
    for (auto* child : editor->getChildren())
        if (child->isVisible())
            EXPECT_TRUE(editor->getLocalBounds().contains(child->getBoundsInParent())) << child->getName();
    bool latencyVisible = false;
    for (auto* child : editor->getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child))
            latencyVisible |= label->isVisible() && label->getText().contains("256 samples") && label->getText().contains("5.333 ms");
    EXPECT_TRUE(latencyVisible);
    auto* speed = sliderNamed("Adaptive speed");
    auto* low = sliderNamed("Low edge");
    auto* high = sliderNamed("High edge");
    auto* voice = sliderNamed("Voice protection");
    auto* transient = sliderNamed("Transient protection");
    auto* sensitivity = sliderNamed("Sensitivity");
    auto* audition = buttonNamed("Noise Only");
    auto* full = buttonNamed("Full band");
    auto* reset = buttonNamed("Reset controls");
    ASSERT_TRUE(speed && low && high && voice && transient && sensitivity && audition && full && reset);
    EXPECT_FALSE(speed->isEnabled());
    EXPECT_FALSE(audition->isEnabled());
    EXPECT_EQ(high->getValue(), 24000);
    exportImage("dsp-learn-required");
    automatic->onClick();
    EXPECT_EQ(processor.getMode(), BuiltinNoiseRemovalDSP::Mode::Realtime);
    EXPECT_FALSE(processor.getStatusText().contains("Learn required"));
    EXPECT_FALSE(learn->isEnabled());
    EXPECT_TRUE(speed->isEnabled());
    speed->setValue(75, juce::sendNotificationSync);
    sensitivity->setValue(2.5, juce::sendNotificationSync);
    voice->setValue(55, juce::sendNotificationSync);
    transient->setValue(32, juce::sendNotificationSync);
    low->setValue(400, juce::sendNotificationSync);
    high->setValue(8000, juce::sendNotificationSync);
    EXPECT_FLOAT_EQ(processor.getAdaptiveSpeed(), 75);
    EXPECT_FLOAT_EQ(processor.getVoiceProtection(), 55);
    EXPECT_FLOAT_EQ(processor.getTransientProtection(), 32);
    EXPECT_FLOAT_EQ(processor.getSensitivityDb(), 2.5);
    EXPECT_EQ(processor.getFrequencyRange().lowHz, 400);
    EXPECT_EQ(processor.getFrequencyRange().highHz, 8000);
    exportImage("dsp-realtime");
    high->setValue(100, juce::sendNotificationSync);
    EXPECT_GT(processor.getFrequencyRange().highHz, processor.getFrequencyRange().lowHz);
    expand->onClick();
    bool warnsAboutBand = false;
    for (auto* child : editor->getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child))
            warnsAboutBand |= label->isVisible() && label->getText().contains("Full band");
    EXPECT_TRUE(warnsAboutBand);
    expand->onClick();
    EXPECT_FALSE(audition->isEnabled());
    full->onClick();
    EXPECT_EQ(processor.getFrequencyRange().lowHz, 0);
    EXPECT_EQ(processor.getFrequencyRange().highHz, 96000);
    manual->onClick();
    EXPECT_TRUE(learn->isEnabled());
    learn->onClick();
    EXPECT_TRUE(processor.isLearning());
    reduction->setValue(7, juce::sendNotificationSync);
    EXPECT_FLOAT_EQ(processor.getReductionDb(), 7);
    render(processor, 48000);
    ASSERT_TRUE(waitUntil([&] { return statusShows("1.0 s"); }));
    exportImage("dsp-learning");
    expand->onClick();
    EXPECT_EQ(editor->getWidth(), compactWidth);
    EXPECT_FALSE(audition->isVisible());
    EXPECT_EQ(window.getWidth(), compactWindowWidth);
    EXPECT_TRUE(processor.isLearning());
    render(processor, 144000);
    ASSERT_TRUE(waitUntil([&] { return statusShows("4.0 s"); }));
    EXPECT_EQ(learn->getButtonText(), "Finish Learning");
    EXPECT_FLOAT_EQ(processor.getLearnSeconds(), 4.0);
    exportImage("simple-learning");
    learn->onClick();
    render(processor, 48000);
    ASSERT_TRUE(waitUntil([&] { return statusShows("Using learned noise"); }));
    exportImage("simple-finished");
    expand->onClick();
    EXPECT_FLOAT_EQ(processor.getReductionDb(), 7);
    exportImage("dsp-frozen");
    EXPECT_TRUE(learn->isEnabled());
    EXPECT_EQ(learn->getButtonText(), "Relearn");
    EXPECT_TRUE(audition->isEnabled());
    // JUCE flashes the down state on keyboard or programmatic activation.
    // A visual state alone must never change the live audio.
    audition->setState(juce::Button::buttonDown);
    EXPECT_EQ(audition->getButtonText(), "Hold: Noise Only");
    audition->setState(juce::Button::buttonNormal);
    if (desktop) {
        ASSERT_TRUE(editor->isShowing());
        const auto renderLevel = [&] {
            juce::AudioBuffer<float> signal(2, 2048);
            for (int channel = 0; channel < 2; ++channel)
                std::fill_n(signal.getWritePointer(channel), 2048, channel == 0 ? 0.02f : 0.01f);
            juce::MidiBuffer midi;
            processor.processBlock(signal, midi);
            return signal.getSample(0, 1536);
        };
        const auto normal = renderLevel();
        // A background window must never activate the live-output audition.
        if (!juce::Process::isForegroundProcess()) {
            audition->setState(juce::Button::buttonDown);
            EXPECT_EQ(audition->getButtonText(), "Hold: Noise Only");
            EXPECT_NEAR(renderLevel(), normal, 1e-5f);
            audition->setState(juce::Button::buttonNormal);
            window.toFront(true);
        }
        ASSERT_TRUE(waitUntil([] { return juce::Process::isForegroundProcess(); }))
            << "The opt-in Noise Only test needs the test window in the foreground.";
       #if JUCE_WINDOWS
        bool entered = false;
        audition->onClick = [&] {
            entered = true;
            EXPECT_EQ(audition->getButtonText(), "Hold: Noise Only");
            EXPECT_NEAR(renderLevel(), normal, 1e-5f);
        };
        EXPECT_TRUE(static_cast<juce::Component*>(audition)->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)));
        EXPECT_TRUE(waitUntil([&] { return entered && !audition->isDown(); }));
        audition->onClick = nullptr;
       #endif
        auto* peer = window.getPeer();
        ASSERT_NE(peer, nullptr);
        const auto pointer = [&](int buttons) {
            const auto point = window.getLocalPoint(audition, audition->getLocalBounds().getCentre());
            peer->handleMouseEvent(juce::MouseInputSource::mouse, point.toFloat(),
                juce::ModifierKeys(buttons), 0.0f, 0.0f, juce::Time::currentTimeMillis());
        };
        pointer(0);
        pointer(juce::ModifierKeys::rightButtonModifier);
        EXPECT_EQ(audition->getButtonText(), "Hold: Noise Only");
        EXPECT_NEAR(renderLevel(), normal, 1e-5f);
        pointer(0);
        pointer(juce::ModifierKeys::leftButtonModifier);
        EXPECT_EQ(audition->getButtonText(), "Noise Only active");
        EXPECT_NEAR(renderLevel() + normal, 0.02f, 1e-5f);
        exportImage("dsp-audition");
        pointer(0);
        EXPECT_EQ(audition->getButtonText(), "Hold: Noise Only");
        EXPECT_NEAR(renderLevel(), normal, 1e-5f);
        pointer(juce::ModifierKeys::leftButtonModifier);
        EXPECT_EQ(audition->getButtonText(), "Noise Only active");
        expand->onClick();
        EXPECT_EQ(audition->getButtonText(), "Hold: Noise Only");
        EXPECT_NEAR(renderLevel(), normal, 1e-5f);
        pointer(0);
        expand->onClick();
    }
    EXPECT_FALSE(speed->isEnabled());
    const auto savedProfile = profileText(processor);
    learn->onClick();
    render(processor, 24000, 0.08f);
    window.setVisible(false);
    render(processor, 128);
    EXPECT_FALSE(processor.isLearning());
    EXPECT_EQ(window.getWidth(), compactWindowWidth);
    EXPECT_EQ(profileText(processor), savedProfile);
    window.setVisible(true);
    EXPECT_EQ(editor->getWidth(), compactWidth);
    expand->onClick();
    reset->onClick();
    EXPECT_EQ(profileText(processor), savedProfile);
    EXPECT_EQ(processor.getMode(), BuiltinNoiseRemovalDSP::Mode::Learn);
    EXPECT_FLOAT_EQ(processor.getReductionDb(), 12);
    EXPECT_FLOAT_EQ(processor.getAdaptiveSpeed(), 50);
    EXPECT_FLOAT_EQ(processor.getSensitivityDb(), 0);
    EXPECT_FLOAT_EQ(processor.getVoiceProtection(), 0);
    EXPECT_FLOAT_EQ(processor.getTransientProtection(), 0);
    processor.releaseResources();
    ASSERT_TRUE(waitUntil([&] { return statusShows("Audio unavailable"); }));
    exportImage("dsp-inactive");
    window.clearContentComponent();
    EXPECT_FALSE(learn->isEnabled());
}
