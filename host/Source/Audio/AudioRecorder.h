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
 * @file AudioRecorder.h
 * @brief Nonblocking audio-callback handoff to JUCE's ThreadedWriter
 */
#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>

namespace directpipe {

/**
 * @brief Records processed audio to WAV files without waiting in the audio callback.
 *
 * Uses AudioFormatWriter::ThreadedWriter internally:
 * - Audio callback try-locks writer lifetime, then writes to the preallocated FIFO
 * - Contended lifetime changes or a full FIFO drop the block and count the drop
 * - The writer thread drains PCM and checks writes and periodic disk syncs
 * - Non-RT finalization drains remaining PCM, rewrites the header and checks its final sync
 */
class AudioRecorder {
public:
    AudioRecorder();
    ~AudioRecorder();

    [[nodiscard]] bool startRecording(const juce::File& file, double sampleRate, int numChannels);
    void stopRecording();
    /** Finalise a failed take from the control thread, clearing REC and queuing its warning. */
    void stopIfWriteFailed();
    bool lastRecordingHadWriteError() const { return lastWriteFailed_.load(); }

    /** Write audio samples from the real-time callback. RT-safe. */
    void writeBlock(const juce::AudioBuffer<float>& buffer, int numSamples);  // [RT: SpinLock try-lock/drop, then FIFO]

    bool isRecording() const { return recording_.load(std::memory_order_acquire); }
    juce::File getRecordingFile() const;
    /** Includes partial takes. Inspect lastRecordingHadWriteError() for the completion status. */
    juce::File getLastCompletedFile() const;
    /** Consume one completed recording's warning, or an empty string if none are pending. */
    juce::String takeNextRecordingLossWarning();
    static juce::File findLatestRecordingFile(const juce::File& folder);
    /** FIFO-accepted duration while recording, or the last confirmed sync after a failed take. */
    double getRecordedSeconds() const;
    uint64_t getDroppedBlockCount() const { return droppedBlocks_.load(std::memory_order_relaxed); }

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    void setBeforeRecordingPublishHookForTest(std::function<void()> hook);
    void setBeforeCompletionPublishHookForTest(std::function<void()> hook);
    void withWriterLockHeldForTest(const std::function<void()>& callback);
    bool hasWriterForTest() const;
    bool isWriterLockHeldForTest() const;
    bool startRecordingWithOutputForTest(const juce::File&, double, int,
        std::unique_ptr<juce::OutputStream>, std::function<bool()> outputHealthy);
#endif

private:
    struct WriteStatus;
    class CheckedOutput;
    bool startWithOutput(const juce::File&, double, int, std::unique_ptr<juce::OutputStream>,
                         std::function<bool()> outputHealthy);
    void finishRecording(bool onlyIfFailed);
    std::atomic<bool> recording_{false};
    mutable juce::SpinLock writerLock_;  ///< Linearizes writer publication/teardown; RT only try-locks
    juce::SpinLock dropCountLock_;  ///< Orders contention drops against recording start/stop
    std::atomic<bool> writeFailurePending_{false}, lastWriteFailed_{false};
    std::unique_ptr<WriteStatus> writeStatus_;  ///< Outlives the writer, replaced under writerLock_.
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threadedWriter_;
    mutable juce::CriticalSection fileStateLock_;
    juce::File currentFile_;
    juce::File lastCompletedFile_;
    std::deque<juce::String> pendingLossWarnings_;  ///< Protected by fileStateLock_; never used in writeBlock
    juce::TimeSliceThread writerThread_{"Audio Writer"};
    std::atomic<double> sampleRate_{48000.0};
    std::atomic<int64_t> samplesWritten_{0};
    std::atomic<uint64_t> droppedBlocks_{0};
    std::atomic<uint64_t> writerGeneration_{0};

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    std::function<void()> beforeRecordingPublishForTest_;
    std::function<void()> beforeCompletionPublishForTest_;
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioRecorder)
};

} // namespace directpipe
