// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 LiveTrack

#include <JuceHeader.h>
#include <gtest/gtest.h>

#include "Audio/AudioEngine.h"
#include "Audio/AudioRecorder.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

using namespace directpipe;

namespace {

void writeSilentFrames(AudioRecorder& recorder)
{
    juce::AudioBuffer<float> samples(2, 256);
    samples.clear();
    std::thread writer([&] { recorder.writeBlock(samples, samples.getNumSamples()); });
    writer.join();
}

class AudioRecorderTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        tempDir_ = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getNonexistentChildFile("DirectPipeAudioRecorderTest", {}, false);
        ASSERT_TRUE(tempDir_.createDirectory().wasOk());
    }

    void TearDown() override
    {
        tempDir_.deleteRecursively();
    }

    juce::File tempDir_;
};

// Real file + WAV encoder + background FIFO. Fail only the selected output operation.
struct DiskFault {
    enum Operation { none, dataWrite, sync, headerSeek };
    std::atomic<Operation> operation{none};
    std::atomic<bool> healthy{true};
    juce::WaitableEvent dataFlushed, faultObserved;
};

class FaultingOutput final : public juce::FileOutputStream {
public:
    FaultingOutput(const juce::File& file, DiskFault& fault) : juce::FileOutputStream(file, 0), fault_(fault) {}

    bool write(const void* bytes, size_t size) override
    {
        if (size >= 128 && fault_.operation.load() == DiskFault::dataWrite) {
            fault_.faultObserved.signal();
            return false;
        }
        return juce::FileOutputStream::write(bytes, size);
    }

    bool setPosition(juce::int64 position) override
    {
        if (position == 0 && fault_.operation.load() == DiskFault::headerSeek) {
            fault_.faultObserved.signal();
            return false;
        }
        return juce::FileOutputStream::setPosition(position);
    }

    void flush() override
    {
        juce::FileOutputStream::flush();
        if (fault_.operation.load() == DiskFault::sync) {
            fault_.healthy.store(false);
            fault_.faultObserved.signal();
        } else if (getPosition() > 1024) {
            fault_.dataFlushed.signal();
        }
    }

private:
    DiskFault& fault_;
};

TEST_F(AudioRecorderTest, BackgroundDiskFailureStopsTakePreservesPartialAndReportsOnce)
{
    DiskFault fault;
    AudioRecorder recorder;
    const auto file = tempDir_.getChildFile("partial.wav");
    ASSERT_TRUE(recorder.startRecordingWithOutputForTest(file, 8000.0, 2,
        std::make_unique<FaultingOutput>(file, fault), [&] { return fault.healthy.load(); }));
    juce::AudioBuffer<float> second(2, 8000), oversized(2, 65536);
    second.clear();
    oversized.clear();
    std::thread first([&] { recorder.writeBlock(second, 8000); });
    first.join();
    ASSERT_TRUE(fault.dataFlushed.wait(3000));
    fault.operation.store(DiskFault::dataWrite);
    std::thread next([&] {
        recorder.writeBlock(oversized, 65536);
        recorder.writeBlock(second, 8000);
    });
    next.join();
    ASSERT_TRUE(fault.faultObserved.wait(3000));
    for (int i = 0; i < 300 && recorder.isRecording(); ++i) {
        recorder.stopIfWriteFailed();
        if (recorder.isRecording()) juce::Thread::sleep(10);
    }
    ASSERT_FALSE(recorder.isRecording());
    EXPECT_TRUE(recorder.lastRecordingHadWriteError());
    EXPECT_EQ(recorder.getRecordedSeconds(), 1.0);
    EXPECT_EQ(recorder.getLastCompletedFile(), file);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(file.createInputStream().release(), true));
    ASSERT_TRUE(reader);
    EXPECT_EQ(reader->lengthInSamples, 8000);
    EXPECT_EQ(recorder.getDroppedBlockCount(), 1u);
    // A new clean take must not inherit or consume the preceding error.
    ASSERT_TRUE(recorder.startRecording(tempDir_.getChildFile("clean.wav"), 48000.0, 2));
    writeSilentFrames(recorder);
    recorder.stopIfWriteFailed();
    EXPECT_TRUE(recorder.isRecording());
    recorder.stopRecording();
    const auto warning = recorder.takeNextRecordingLossWarning();
    EXPECT_TRUE(warning.contains("WAV write failed"));
    EXPECT_TRUE(warning.contains(file.getFullPathName()));
    EXPECT_TRUE(warning.contains("dropped audio blocks: 1"));
    EXPECT_FALSE(recorder.lastRecordingHadWriteError());
    EXPECT_TRUE(recorder.takeNextRecordingLossWarning().isEmpty());
}

TEST_F(AudioRecorderTest, FailedHeaderRewriteOrFinalFlushCannotReportCleanCompletion)
{
    for (auto failure : {DiskFault::headerSeek, DiskFault::sync}) {
        DiskFault fault;
        AudioRecorder recorder;
        const auto file = tempDir_.getChildFile(failure == DiskFault::sync ? "flush.wav" : "seek.wav");
        ASSERT_TRUE(recorder.startRecordingWithOutputForTest(file, 48000.0, 2,
            std::make_unique<FaultingOutput>(file, fault), [&] { return fault.healthy.load(); }));
        fault.operation.store(failure);
        recorder.stopRecording();
        ASSERT_TRUE(fault.faultObserved.wait(1));
        EXPECT_TRUE(recorder.lastRecordingHadWriteError());
        EXPECT_TRUE(recorder.takeNextRecordingLossWarning().contains(file.getFullPathName()));
        recorder.stopIfWriteFailed();
        recorder.stopRecording();
        EXPECT_TRUE(recorder.takeNextRecordingLossWarning().isEmpty());
    }
}

TEST_F(AudioRecorderTest, UnwritableInitialHeaderDoesNotPublishRecording)
{
    DiskFault fault;
    AudioRecorder recorder;
    fault.operation.store(DiskFault::sync);
    const auto file = tempDir_.getChildFile("initial-header.wav");
    EXPECT_FALSE(recorder.startRecordingWithOutputForTest(file, 48000.0, 2,
        std::make_unique<FaultingOutput>(file, fault), [&] { return fault.healthy.load(); }));
    EXPECT_FALSE(recorder.isRecording());
    EXPECT_EQ(recorder.getLastCompletedFile(), juce::File{});
}

TEST_F(AudioRecorderTest, EmptyTakeReportsOnceAndSilentBlocksCountAsRealFrames)
{
    AudioRecorder recorder;
    const auto empty = tempDir_.getChildFile("DirectPipe_empty.wav");
    const auto silent = tempDir_.getChildFile("DirectPipe_silence.wav");
    ASSERT_TRUE(recorder.startRecording(empty, 48000, 2));
    recorder.stopRecording();
    const auto warning = recorder.takeNextRecordingLossWarning();
    EXPECT_TRUE(warning.contains("no audio frames"));
    EXPECT_TRUE(warning.contains(empty.getFileName()));
    EXPECT_TRUE(recorder.takeNextRecordingLossWarning().isEmpty());
    ASSERT_TRUE(recorder.startRecording(silent, 48000, 2));
    writeSilentFrames(recorder);
    recorder.stopRecording();
    EXPECT_GT(recorder.getRecordedSeconds(), 0);
    EXPECT_TRUE(recorder.takeNextRecordingLossWarning().isEmpty());
}

TEST_F(AudioRecorderTest, DirectStopPublishesCompletedRecording)
{
    AudioRecorder recorder;
    auto output = tempDir_.getChildFile("DirectPipe_20260711_120000.wav");

    EXPECT_FALSE(recorder.getLastCompletedFile().existsAsFile());
    ASSERT_TRUE(recorder.startRecording(output, 48000.0, 2));
    writeSilentFrames(recorder);
    recorder.stopRecording();

    EXPECT_EQ(recorder.getLastCompletedFile(), output);
    EXPECT_TRUE(output.existsAsFile());
    EXPECT_TRUE(recorder.takeNextRecordingLossWarning().isEmpty());
}

TEST_F(AudioRecorderTest, ConcurrentStopCannotLeavePublishedStateWithoutWriter)
{
    AudioRecorder recorder;
    auto output = tempDir_.getChildFile("DirectPipe_race.wav");

    std::mutex mutex;
    std::condition_variable cv;
    bool beforePublish = false;
    bool releaseStart = false;

    recorder.setBeforeRecordingPublishHookForTest([&] {
        std::unique_lock lock(mutex);
        beforePublish = true;
        cv.notify_all();
        cv.wait(lock, [&] { return releaseStart; });
    });

    bool startResult = false;
    std::thread starter([&] {
        startResult = recorder.startRecording(output, 48000.0, 2);
    });

    {
        std::unique_lock lock(mutex);
        cv.wait(lock, [&] { return beforePublish; });
    }

    std::thread stopper([&] { recorder.stopRecording(); });
    {
        const std::lock_guard lock(mutex);
        releaseStart = true;
    }
    cv.notify_all();

    starter.join();
    stopper.join();

    EXPECT_TRUE(startResult);
    EXPECT_FALSE(recorder.isRecording());
    EXPECT_FALSE(recorder.hasWriterForTest());
    EXPECT_EQ(recorder.getLastCompletedFile(), output);
}

TEST_F(AudioRecorderTest, CompletionPublicationIsOrderedAcrossRapidRestart)
{
    AudioRecorder recorder;
    auto firstOutput = tempDir_.getChildFile("DirectPipe_first.wav");
    auto secondOutput = tempDir_.getChildFile("DirectPipe_second.wav");
    ASSERT_TRUE(recorder.startRecording(firstOutput, 48000.0, 2));

    std::mutex mutex;
    std::condition_variable cv;
    bool firstStopBeforePublish = false;
    bool releaseFirstStop = false;
    std::atomic<int> completionHookCalls{0};
    std::atomic<bool> completionHookHeldWriterLock{false};

    recorder.setBeforeCompletionPublishHookForTest([&] {
        if (completionHookCalls.fetch_add(1, std::memory_order_acq_rel) != 0)
            return;

        completionHookHeldWriterLock.store(
            recorder.isWriterLockHeldForTest(), std::memory_order_release);
        std::unique_lock lock(mutex);
        firstStopBeforePublish = true;
        cv.notify_all();
        cv.wait(lock, [&] { return releaseFirstStop; });
    });

    std::thread firstStopper([&] { recorder.stopRecording(); });
    {
        std::unique_lock lock(mutex);
        cv.wait(lock, [&] { return firstStopBeforePublish; });
    }

    std::atomic<bool> secondStartAttempted{false};
    bool secondStartResult = false;
    std::thread secondStarter([&] {
        secondStartAttempted.store(true, std::memory_order_release);
        secondStartResult = recorder.startRecording(secondOutput, 48000.0, 2);
        if (secondStartResult)
            recorder.stopRecording();
    });

    while (!secondStartAttempted.load(std::memory_order_acquire))
        std::this_thread::yield();

    {
        const std::lock_guard lock(mutex);
        releaseFirstStop = true;
    }
    cv.notify_all();

    firstStopper.join();
    secondStarter.join();

    ASSERT_TRUE(secondStartResult);
    EXPECT_TRUE(completionHookHeldWriterLock.load(std::memory_order_acquire));
    EXPECT_EQ(recorder.getLastCompletedFile(), secondOutput);
    EXPECT_EQ(recorder.getRecordingFile(), secondOutput);
}

TEST_F(AudioRecorderTest, DurationCountsOnlyBlocksAcceptedByThreadedWriter)
{
    AudioRecorder recorder;
    auto output = tempDir_.getChildFile("DirectPipe_accounting.wav");
    ASSERT_TRUE(recorder.startRecording(output, 48000.0, 2));

    juce::AudioBuffer<float> block(2, 256);
    block.clear();
    std::thread writer([&] { recorder.writeBlock(block, block.getNumSamples()); });
    writer.join();

    EXPECT_DOUBLE_EQ(recorder.getRecordedSeconds(), 256.0 / 48000.0);
    EXPECT_EQ(recorder.getDroppedBlockCount(), 0u);
    recorder.stopRecording();
}

TEST_F(AudioRecorderTest, WriterLockContentionDropsWithoutInflatingDuration)
{
    AudioRecorder recorder;
    auto output = tempDir_.getChildFile("DirectPipe_drop.wav");
    ASSERT_TRUE(recorder.startRecording(output, 48000.0, 2));

    std::mutex mutex;
    std::condition_variable cv;
    bool lockHeld = false;
    bool releaseLock = false;

    std::thread holder([&] {
        recorder.withWriterLockHeldForTest([&] {
            std::unique_lock lock(mutex);
            lockHeld = true;
            cv.notify_all();
            cv.wait(lock, [&] { return releaseLock; });
        });
    });

    {
        std::unique_lock lock(mutex);
        cv.wait(lock, [&] { return lockHeld; });
    }

    juce::AudioBuffer<float> block(2, 256);
    block.clear();
    std::thread writer([&] { recorder.writeBlock(block, block.getNumSamples()); });
    writer.join();

    {
        const std::lock_guard lock(mutex);
        releaseLock = true;
    }
    cv.notify_all();
    holder.join();

    EXPECT_DOUBLE_EQ(recorder.getRecordedSeconds(), 0.0);
    EXPECT_EQ(recorder.getDroppedBlockCount(), 1u);
    recorder.stopRecording();
    recorder.stopRecording();
    EXPECT_EQ(recorder.takeNextRecordingLossWarning(), "Recording lost 1 audio block in DirectPipe_drop.wav");
    EXPECT_TRUE(recorder.takeNextRecordingLossWarning().isEmpty());
}

TEST_F(AudioRecorderTest, LossWarningsSurviveRestartAndDeviceStopUntilConsumed)
{
    AudioEngine engine;
    auto& recorder = engine.getRecorder();
    // Each write exceeds the entire recording FIFO, so disk speed cannot affect the count.
    juce::AudioBuffer<float> oversized(2, 65536);
    oversized.clear();
    const auto writeOversized = [&] { recorder.writeBlock(oversized, oversized.getNumSamples()); };

    ASSERT_TRUE(recorder.startRecording(tempDir_.getChildFile("first.wav"), 48000.0, 2));
    std::thread firstWriter(writeOversized);
    firstWriter.join();
    EXPECT_TRUE(recorder.takeNextRecordingLossWarning().isEmpty());

    // Starting again finalises the first take. A few takes may end between UI ticks.
    ASSERT_TRUE(recorder.startRecording(tempDir_.getChildFile("clean.wav"), 48000.0, 2));
    writeSilentFrames(recorder);
    recorder.stopRecording();
    ASSERT_TRUE(recorder.startRecording(tempDir_.getChildFile("second.wav"), 48000.0, 2));
    std::thread secondWriter([&] { writeOversized(); writeOversized(); });
    secondWriter.join();
    juce::AudioIODeviceCallback& deviceCallback = engine;
    deviceCallback.audioDeviceStopped();
    EXPECT_FALSE(recorder.isRecording());
    recorder.stopRecording();

    EXPECT_EQ(recorder.takeNextRecordingLossWarning(), "Recording lost 1 audio block in first.wav");
    EXPECT_EQ(recorder.takeNextRecordingLossWarning(), "Recording lost 2 audio blocks in second.wav");
    EXPECT_TRUE(recorder.takeNextRecordingLossWarning().isEmpty());
}

TEST_F(AudioRecorderTest, FindsNewestDirectPipeRecordingForStartupRestore)
{
    auto older = tempDir_.getChildFile("DirectPipe_20260711_120000.wav");
    auto newer = tempDir_.getChildFile("DirectPipe_20260711_120100.wav");
    auto unrelated = tempDir_.getChildFile("other.wav");
    AudioRecorder recorder;
    for (const auto& file : { older, newer, unrelated }) {
        ASSERT_TRUE(recorder.startRecording(file, 48000.0, 2));
        writeSilentFrames(recorder);
        recorder.stopRecording();
    }
    const auto empty = tempDir_.getChildFile("DirectPipe_20260711_120200.wav");
    ASSERT_TRUE(recorder.startRecording(empty, 48000.0, 2));
    recorder.stopRecording();
    const auto invalid = tempDir_.getChildFile("DirectPipe_invalid.wav");
    ASSERT_TRUE(invalid.replaceWithText("incomplete"));
    ASSERT_TRUE(older.setLastModificationTime(juce::Time(1000)));
    ASSERT_TRUE(newer.setLastModificationTime(juce::Time(3000)));
    ASSERT_TRUE(unrelated.setLastModificationTime(juce::Time(5000)));

    EXPECT_EQ(AudioRecorder::findLatestRecordingFile(tempDir_), newer);
}

TEST_F(AudioRecorderTest, StartupRestoreReturnsEmptyWhenFolderHasNoRecording)
{
    EXPECT_EQ(AudioRecorder::findLatestRecordingFile(tempDir_), juce::File{});
}

} // namespace
