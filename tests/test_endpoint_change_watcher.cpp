// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025-2026 LiveTrack

#include <JuceHeader.h>
#include <gtest/gtest.h>

#include "Platform/EndpointChangeWatcher.h"

namespace directpipe {
namespace {

#if JUCE_WINDOWS
constexpr auto kSelectedEndpointId =
    "{0.0.1.00000000}.{c31f6564-d57a-419a-8fd0-94c5fdfd5000}";
constexpr auto kSameNameOtherEndpointId =
    "{0.0.1.00000000}.{d2d84c41-d8c5-4a10-8c28-8a9ee5a74de8}";

TEST(EndpointChangeWatcherTest, RepeatedMetadataChangesDoNotInterruptCapture)
{
    EndpointChangeWatcher watcher;
    int restarts = 0;
    int checks = 0;
    watcher.setInputDeviceName("Selected interface");
    watcher.setCallback([&](const juce::String&, const juce::String&) { ++restarts; },
                        [&] { ++checks; return true; });
    EndpointChangeWatcherTestAccess::setResolvedEndpointId(watcher, kSelectedEndpointId);

    // Eleven separate timer drains, not a burst coalesced into one callback.
    for (int i = 0; i < 11; ++i) {
        EndpointChangeWatcherTestAccess::signalEndpointEvent(
            watcher, kSelectedEndpointId, EndpointChangeWatcherTestAccess::Event::propertyChanged);
        EndpointChangeWatcherTestAccess::drainPendingEvents(watcher);
    }
    EXPECT_EQ(restarts, 0);
    EXPECT_EQ(checks, 11);
}

TEST(EndpointChangeWatcherTest, QueuesOnlyTheExactSelectedEndpointUntilDrain)
{
    EndpointChangeWatcher watcher;
    int callbackCount = 0;
    juce::String callbackDevice;
    juce::String callbackReason;

    watcher.setInputDeviceName("Analog 1/2 (E2x2 OTG)");
    watcher.setCallback([&](const juce::String& device, const juce::String& reason) {
        ++callbackCount;
        callbackDevice = device;
        callbackReason = reason;
    }, [] { return false; });  // A property hint with a stopped stream still needs recovery.
    EndpointChangeWatcherTestAccess::setResolvedEndpointId(watcher, kSelectedEndpointId);

    EXPECT_FALSE(EndpointChangeWatcherTestAccess::signalEndpointEvent(
        watcher,
        kSameNameOtherEndpointId,
        EndpointChangeWatcherTestAccess::Event::propertyChanged));
    EXPECT_EQ(EndpointChangeWatcherTestAccess::drainPendingEvents(watcher), 0);
    EXPECT_EQ(callbackCount, 0);

    EXPECT_TRUE(EndpointChangeWatcherTestAccess::signalEndpointEvent(
        watcher,
        kSelectedEndpointId,
        EndpointChangeWatcherTestAccess::Event::propertyChanged));
    EXPECT_EQ(callbackCount, 0) << "notification callbacks must only enqueue";

    EXPECT_EQ(EndpointChangeWatcherTestAccess::drainPendingEvents(watcher), 1);
    EXPECT_EQ(callbackCount, 1);
    EXPECT_EQ(callbackDevice, "Analog 1/2 (E2x2 OTG)");
    EXPECT_EQ(callbackReason, "capture endpoint property changed (stream not ready)");
    EXPECT_EQ(EndpointChangeWatcherTestAccess::drainPendingEvents(watcher), 0);
}

TEST(EndpointChangeWatcherTest, OnlyRealFormatAndEffectsChangesReopenAHealthyStream)
{
    using Access = EndpointChangeWatcherTestAccess;
    using Event = Access::Event;
    EndpointChangeWatcher watcher;
    juce::StringArray reasons;
    watcher.setInputDeviceName("Selected interface");
    watcher.setCallback([&](const juce::String&, const juce::String& why) { reasons.add(why); },
                        [] { return true; });
    unsigned format = 48000, effects = 0;
    bool readable = true;
    Access::setResolvedEndpointId(watcher, kSelectedEndpointId, [&](Event key) {
        if (!readable) return juce::MemoryBlock{};
        const auto value = key == Event::formatChanged ? format : effects;
        return juce::MemoryBlock(&value, sizeof(value));
    });

    const auto signal = [&](Event e) {
        EXPECT_TRUE(Access::signalEndpointEvent(watcher, kSelectedEndpointId, e));
    };
    for (int i = 0; i < 11; ++i) {
        signal(Event::formatChanged);
        signal(Event::effectsChanged);
        EXPECT_EQ(Access::drainPendingEvents(watcher), 0);
    }
    format = 44100;
    signal(Event::formatChanged);
    signal(Event::propertyChanged);
    EXPECT_TRUE(reasons.isEmpty());
    EXPECT_EQ(Access::drainPendingEvents(watcher), 1);
    EXPECT_EQ(reasons[0], "capture endpoint format changed");
    effects = 1;
    signal(Event::effectsChanged);
    EXPECT_EQ(Access::drainPendingEvents(watcher), 1);
    EXPECT_EQ(reasons[1], "capture endpoint system effects changed");
    readable = false;
    signal(Event::formatChanged);
    EXPECT_EQ(Access::drainPendingEvents(watcher), 0);
    readable = true;
    signal(Event::formatChanged);
    EXPECT_EQ(Access::drainPendingEvents(watcher), 0);
    effects = 0;
    format = 48000;
    signal(Event::formatChanged);
    signal(Event::effectsChanged);
    EXPECT_EQ(Access::drainPendingEvents(watcher), 1);
    signal(Event::effectsChanged);
    EXPECT_EQ(Access::drainPendingEvents(watcher), 0);
    EXPECT_EQ(reasons.size(), 3);
}

TEST(EndpointChangeWatcherTest, FirstReadablePropertyEstablishesAnUnknownBaseline)
{
    using Access = EndpointChangeWatcherTestAccess;
    EndpointChangeWatcher watcher;
    watcher.setInputDeviceName("Selected interface");
    watcher.setCallback([](const auto&, const auto&) {}, [] { return true; });
    unsigned format = 0;
    Access::setResolvedEndpointId(watcher, kSelectedEndpointId, [&](Access::Event) {
        return format ? juce::MemoryBlock(&format, sizeof(format)) : juce::MemoryBlock{};
    });
    format = 48000;
    ASSERT_TRUE(Access::signalEndpointEvent(watcher, kSelectedEndpointId, Access::Event::formatChanged));
    EXPECT_EQ(Access::drainPendingEvents(watcher), 0);
    format = 44100;
    ASSERT_TRUE(Access::signalEndpointEvent(watcher, kSelectedEndpointId, Access::Event::formatChanged));
    EXPECT_EQ(Access::drainPendingEvents(watcher), 1);
}

TEST(EndpointChangeWatcherTest, RemovalIsNotMaskedByBenignPropertyChurn)
{
    using Access = EndpointChangeWatcherTestAccess;
    EndpointChangeWatcher watcher;
    juce::StringArray reasons;
    watcher.setInputDeviceName("Selected interface");
    watcher.setCallback([&](const juce::String&, const juce::String& why) { reasons.add(why); },
                        [] { return true; });
    Access::setResolvedEndpointId(watcher, kSelectedEndpointId);
    ASSERT_TRUE(Access::signalEndpointEvent(watcher, kSelectedEndpointId, Access::Event::propertyChanged));
    ASSERT_TRUE(Access::signalEndpointEvent(watcher, kSelectedEndpointId, Access::Event::deviceRemoved));
    EXPECT_EQ(Access::drainPendingEvents(watcher), 1);
    EXPECT_EQ(reasons[0], "capture endpoint removed");
}

TEST(EndpointChangeWatcherTest, CoalescesRepeatedSignalsAndIgnoresDefaultRoleChanges)
{
    EndpointChangeWatcher watcher;
    int callbackCount = 0;

    watcher.setInputDeviceName("Analog 1/2 (E2x2 OTG)");
    watcher.setCallback([&](const juce::String&, const juce::String&) {
        ++callbackCount;
    });
    EndpointChangeWatcherTestAccess::setResolvedEndpointId(watcher, kSelectedEndpointId);

    EXPECT_FALSE(EndpointChangeWatcherTestAccess::signalEndpointEvent(
        watcher,
        kSelectedEndpointId,
        EndpointChangeWatcherTestAccess::Event::defaultDeviceChanged));

    EXPECT_TRUE(EndpointChangeWatcherTestAccess::signalEndpointEvent(
        watcher,
        kSelectedEndpointId,
        EndpointChangeWatcherTestAccess::Event::deviceStateChanged,
        0x00000008));
    EXPECT_TRUE(EndpointChangeWatcherTestAccess::signalEndpointEvent(
        watcher,
        kSelectedEndpointId,
        EndpointChangeWatcherTestAccess::Event::deviceStateChanged,
        0x00000001));

    EXPECT_EQ(callbackCount, 0);
    EXPECT_EQ(EndpointChangeWatcherTestAccess::drainPendingEvents(watcher), 1);
    EXPECT_EQ(callbackCount, 1);
}
#else
TEST(EndpointChangeWatcherTest, IsWindowsOnly)
{
    GTEST_SKIP() << "Core Audio endpoint notifications are Windows-only";
}
#endif

} // namespace
} // namespace directpipe
