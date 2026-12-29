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
 * @file AudioRecorder.cpp
 * @brief Nonblocking recorder handoff with off-thread WAV writing
 */

#include "AudioRecorder.h"
#include "../Control/Log.h"
#include <algorithm>
#include <utility>
#include <vector>

namespace directpipe {

struct AudioRecorder::WriteStatus {
    std::atomic<bool> failed{false};
    juce::int64 confirmedSamples = 0; // Written by the WAV writer, read after the writer is closed.
};

// JUCE's ThreadedWriter acknowledges FIFO admission and ignores errors while draining it.
// Observe the output itself, including the header rewrite in the WAV writer's destructor.
class AudioRecorder::CheckedOutput final : public juce::OutputStream {
public:
    CheckedOutput(std::unique_ptr<juce::OutputStream> output, std::function<bool()> healthy,
                  WriteStatus& status, std::atomic<bool>& pending)
        : output_(std::move(output)), healthy_(std::move(healthy)), status_(status), pending_(pending) {}

    ~CheckedOutput() override { flush(); }

    void beginAudio(double rate, int channels)
    {
        dataStart_ = highWater_ = lastFlush_ = getPosition();
        frameBytes_ = channels * 3; // 24-bit PCM
        flushInterval_ = juce::jmax<juce::int64>(1, static_cast<juce::int64>(rate) * frameBytes_);
        flush(); // Check the initial header before publishing REC.
    }

    juce::int64 getPosition() override { return output_->getPosition(); }
    bool setPosition(juce::int64 pos) override { return check(output_->setPosition(pos)); }

    bool write(const void* data, size_t size) override
    {
        if (!check(output_->write(data, size))) return false;
        if (frameBytes_ > 0) {
            highWater_ = juce::jmax(highWater_, getPosition());
            if (highWater_ - lastFlush_ >= flushInterval_) {
                flush();
                return !status_.failed.load();
            }
        }
        return true;
    }

    void flush() override
    {
        output_->flush();
        lastFlush_ = highWater_;
        if (check(true) && !status_.failed.load() && frameBytes_ > 0)
            status_.confirmedSamples = (highWater_ - dataStart_) / frameBytes_;
    }

private:
    bool check(bool ok)
    {
        if (ok && healthy_()) return true;
        if (!status_.failed.exchange(true)) pending_.store(true);
        return false;
    }

    std::unique_ptr<juce::OutputStream> output_;
    std::function<bool()> healthy_;
    WriteStatus& status_;
    std::atomic<bool>& pending_;
    juce::int64 dataStart_ = 0, highWater_ = 0, lastFlush_ = 0, flushInterval_ = 0;
    int frameBytes_ = 0;
};

AudioRecorder::AudioRecorder()
{
    writerThread_.startThread(juce::Thread::Priority::normal);
}

AudioRecorder::~AudioRecorder()
{
    stopRecording();
    writerThread_.stopThread(2000);
}

bool AudioRecorder::startRecording(const juce::File& file, double sampleRate, int numChannels)
{
    if (recording_.load()) stopRecording();

    auto parentDir = file.getParentDirectory();
    if (!parentDir.exists())
        parentDir.createDirectory();

    // PCM blocks are already batched in ThreadedWriter. An unbuffered JUCE stream
    // surfaces short writes directly rather than hiding them in a later seek/flush.
    auto outputStream = std::make_unique<juce::FileOutputStream>(file, 0);
    if (outputStream->failedToOpen()) {
        Log::error("REC", "Failed to open file for writing: " + file.getFullPathName());
        return false;
    }
    auto* fileStream = outputStream.get();
    return startWithOutput(file, sampleRate, numChannels, std::move(outputStream),
                           [fileStream] { return fileStream->getStatus().wasOk(); });
}

bool AudioRecorder::startWithOutput(const juce::File& file, double sampleRate, int numChannels,
                                    std::unique_ptr<juce::OutputStream> output, std::function<bool()> healthy)
{
    auto status = std::make_unique<WriteStatus>();
    auto stream = std::make_unique<CheckedOutput>(std::move(output), std::move(healthy), *status, writeFailurePending_);
    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::AudioFormatWriter> writer(wavFormat.createWriterFor(
        stream.get(),
        sampleRate,
        static_cast<unsigned int>(numChannels),
        24, {}, 0));

    if (!writer) {
        Log::error("REC", "Failed to create WAV writer (SR=" + juce::String(sampleRate) + " ch=" + juce::String(numChannels) + ")");
        return false;
    }
    auto* checkedOutput = stream.release(); // Owned by the WAV writer from here.
    checkedOutput->beginAudio(sampleRate, numChannels);
    if (status->failed.load()) {
        Log::error("REC", "Failed to write the initial WAV header: " + file.getFullPathName());
        return false;
    }

    // ThreadedWriter takes ownership of the writer
    // FIFO size: 32768 samples (~0.68s at 48kHz)
    auto newThreadedWriter = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(
        writer.release(), writerThread_, 32768);

    {
        // Install the writer and publish recording=true as one linearized
        // transition. stopRecording() uses the same lock, so it can never reset
        // a newly installed writer before the corresponding state is visible.
        const juce::SpinLock::ScopedLockType writerStateLock(writerLock_);
        threadedWriter_ = std::move(newThreadedWriter);
        writeStatus_ = std::move(status);
        lastWriteFailed_.store(false);
        sampleRate_.store(sampleRate, std::memory_order_relaxed);
        samplesWritten_.store(0, std::memory_order_relaxed);
        {
            const juce::SpinLock::ScopedLockType countLock(dropCountLock_);
            writerGeneration_.fetch_add(1, std::memory_order_acq_rel);
            droppedBlocks_.store(0, std::memory_order_relaxed);
        }

        {
            const juce::ScopedLock fileStateLock(fileStateLock_);
            currentFile_ = file;
        }

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
        if (beforeRecordingPublishForTest_)
            beforeRecordingPublishForTest_();
#endif

        recording_.store(true, std::memory_order_release);
    }

    Log::info("REC", "Started recording to " + file.getFullPathName());
    Log::audit("REC", "Recording config: SR=" + juce::String(sampleRate) + " ch=" + juce::String(numChannels) + " bits=24 FIFO=32768");
    return true;
}

void AudioRecorder::stopRecording()
{
    finishRecording(false);
}

void AudioRecorder::stopIfWriteFailed()
{
    if (writeFailurePending_.exchange(false)) finishRecording(true);
}

void AudioRecorder::finishRecording(bool onlyIfFailed)
{
    bool wasRecording = false;
    juce::File completedFile;
    double completedSampleRate = 0.0;
    int64_t completedSamples = 0;
    uint64_t completedDroppedBlocks = 0;
    bool writeFailed = false;
    juce::String fileError;
    {
        // recording=false, generation invalidation, writer teardown, completion
        // publication, and the statistics snapshot are one ordered transition.
        // RT writeBlock() only try-locks and therefore never waits.
        const juce::SpinLock::ScopedLockType sl(writerLock_);
        if (onlyIfFailed && (!writeStatus_ || !writeStatus_->failed.load())) return;
        {
            const juce::SpinLock::ScopedLockType countLock(dropCountLock_);
            wasRecording = recording_.exchange(false, std::memory_order_acq_rel);
            writerGeneration_.fetch_add(1, std::memory_order_acq_rel);
            completedDroppedBlocks = droppedBlocks_.load(std::memory_order_relaxed);
        }
        threadedWriter_.reset();

        completedSampleRate = sampleRate_.load(std::memory_order_relaxed);
        completedSamples = samplesWritten_.load(std::memory_order_relaxed);
        writeFailed = writeStatus_ && writeStatus_->failed.load();
        if (writeFailed) {
            completedSamples = writeStatus_->confirmedSamples;
            samplesWritten_.store(completedSamples, std::memory_order_relaxed);
        }
        writeStatus_.reset();

        {
            const juce::ScopedLock stateLock(fileStateLock_);
            completedFile = currentFile_;
        }

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
        if (wasRecording && beforeCompletionPublishForTest_)
            beforeCompletionPublishForTest_();
#endif

        if (wasRecording) {
            const juce::ScopedLock stateLock(fileStateLock_);
            lastCompletedFile_ = completedFile;
            lastWriteFailed_.store(writeFailed);
            if (writeFailed) {
                fileError = "WAV write failed. Recording may be incomplete: " + completedFile.getFullPathName();
                if (completedDroppedBlocks > 0)
                    fileError += " (dropped audio blocks: " + juce::String(completedDroppedBlocks) + ")";
                pendingLossWarnings_.push_back(fileError);
            } else if (completedDroppedBlocks > 0) {
                pendingLossWarnings_.push_back("Recording lost " + juce::String(completedDroppedBlocks)
                    + (completedDroppedBlocks == 1 ? " audio block in " : " audio blocks in ")
                    + completedFile.getFileName());
            } else if (completedSamples == 0) {
                pendingLossWarnings_.push_back("Recording received no audio frames. Check your device: "
                    + completedFile.getFileName());
            }
        }
    }

    if (wasRecording && writeFailed) {
        Log::error("REC", fileError + " (last successful audio flush: " + juce::String(completedSamples) + " frames)");
    } else if (wasRecording && completedFile.existsAsFile()) {
        const auto seconds = completedSampleRate > 0.0
            ? static_cast<double>(completedSamples) / completedSampleRate
            : 0.0;
        auto fileSize = completedFile.getSize();
        auto summary = "Stopped. File: " + completedFile.getFullPathName() + " (" + juce::String(seconds, 1) + "s)";
        if (completedSamples == 0 && completedDroppedBlocks == 0)
            Log::warn("REC", summary + " no audio frames");
        else if (completedDroppedBlocks > 0)
            Log::warn("REC", summary + " droppedBlocks=" + juce::String(completedDroppedBlocks));
        else
            Log::info("REC", summary);
        Log::audit("REC", "Recording stats: duration=" + juce::String(seconds, 2)
            + "s fileSize=" + juce::String(fileSize)
            + " bytes samples=" + juce::String(completedSamples)
            + " droppedBlocks=" + juce::String(completedDroppedBlocks));
    }
}

void AudioRecorder::writeBlock(const juce::AudioBuffer<float>& buffer, int numSamples)
{
    // RT thread only — must NOT be called from the message thread
    jassert(!juce::MessageManager::getInstanceWithoutCreating()
            || !juce::MessageManager::getInstance()->isThisTheMessageThread());

    const auto generation = writerGeneration_.load(std::memory_order_acquire);
    if (!recording_.load(std::memory_order_acquire)) return;
    const int samplesToWrite = juce::jlimit(0, buffer.getNumSamples(), numSamples);
    if (samplesToWrite <= 0 || buffer.getNumChannels() <= 0) return;

    const juce::SpinLock::ScopedTryLockType sl(writerLock_);
    if (!sl.isLocked()) {
        // Count only a drop belonging to the still-current recording. A block
        // that raced a stop/restart belongs to the retired generation.
        const juce::SpinLock::ScopedTryLockType countLock(dropCountLock_);
        if (countLock.isLocked() && recording_.load(std::memory_order_acquire)
            && writerGeneration_.load(std::memory_order_acquire) == generation) {
            droppedBlocks_.fetch_add(1, std::memory_order_relaxed);
        }
        return;
    }

    if (!recording_.load(std::memory_order_acquire)
        || writerGeneration_.load(std::memory_order_acquire) != generation
        || !threadedWriter_ || writeStatus_->failed.load(std::memory_order_relaxed)) {
        return;
    }

    if (threadedWriter_->write(buffer.getArrayOfReadPointers(), samplesToWrite))
        samplesWritten_.fetch_add(samplesToWrite, std::memory_order_relaxed);
    else
        droppedBlocks_.fetch_add(1, std::memory_order_relaxed);
}

juce::File AudioRecorder::getRecordingFile() const
{
    const juce::ScopedLock stateLock(fileStateLock_);
    return currentFile_;
}

juce::File AudioRecorder::getLastCompletedFile() const
{
    const juce::ScopedLock stateLock(fileStateLock_);
    return lastCompletedFile_;
}

juce::String AudioRecorder::takeNextRecordingLossWarning()
{
    const juce::ScopedLock stateLock(fileStateLock_);
    if (pendingLossWarnings_.empty())
        return {};

    auto warning = std::move(pendingLossWarnings_.front());
    pendingLossWarnings_.pop_front();
    return warning;
}

juce::File AudioRecorder::findLatestRecordingFile(const juce::File& folder)
{
    if (!folder.isDirectory())
        return {};

    juce::Array<juce::File> recordings;
    folder.findChildFiles(recordings, juce::File::findFiles, false, "DirectPipe_*.wav");

    // Read headers newest first, stopping at the first playable take. An
    // interrupted, header-only file must not hide the previous recording.
    std::vector<std::pair<juce::Time, juce::File>> candidates;
    candidates.reserve(static_cast<size_t>(recordings.size()));
    for (const auto& file : recordings)
        candidates.emplace_back(file.getLastModificationTime(), file);
    std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first > b.first
                                  : a.second.getFileName().compareNatural(b.second.getFileName()) > 0;
    });
    juce::WavAudioFormat wav;
    for (const auto& candidate : candidates) {
        auto input = candidate.second.createInputStream();
        if (!input) continue;
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(input.release(), true));
        if (reader && reader->lengthInSamples > 0) return candidate.second;
    }
    return {};
}

double AudioRecorder::getRecordedSeconds() const
{
    const double sampleRate = sampleRate_.load(std::memory_order_relaxed);
    if (sampleRate <= 0.0) return 0.0;
    return static_cast<double>(samplesWritten_.load(std::memory_order_relaxed)) / sampleRate;
}

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
bool AudioRecorder::startRecordingWithOutputForTest(const juce::File& file, double rate, int channels,
    std::unique_ptr<juce::OutputStream> output, std::function<bool()> healthy)
{
    if (recording_.load()) stopRecording();
    return startWithOutput(file, rate, channels, std::move(output), std::move(healthy));
}

void AudioRecorder::setBeforeRecordingPublishHookForTest(std::function<void()> hook)
{
    beforeRecordingPublishForTest_ = std::move(hook);
}

void AudioRecorder::setBeforeCompletionPublishHookForTest(std::function<void()> hook)
{
    beforeCompletionPublishForTest_ = std::move(hook);
}

void AudioRecorder::withWriterLockHeldForTest(const std::function<void()>& callback)
{
    const juce::SpinLock::ScopedLockType sl(writerLock_);
    callback();
}

bool AudioRecorder::hasWriterForTest() const
{
    const juce::SpinLock::ScopedLockType sl(writerLock_);
    return threadedWriter_ != nullptr;
}

bool AudioRecorder::isWriterLockHeldForTest() const
{
    const juce::SpinLock::ScopedTryLockType sl(writerLock_);
    return !sl.isLocked();
}
#endif

} // namespace directpipe
