// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 LiveTrack
#pragma once

#include <JuceHeader.h>

namespace directpipe {

/** Message-thread recovery for the current profile only. Never exports live fallback settings. */
struct StartupRecovery {
    juce::String reason, details;
    juce::File lastWorking;
    bool canSkipMicHold = false;

    static StartupRecovery inspect();
    static bool isCompleteSetup(const juce::String& json);
    static juce::String withoutInvalidMicHold(const juce::String& json);

    /** Save the original bytes in a new local folder. Reuse a verified unchanged copy. */
    static juce::Result copyOriginals(juce::File& verifiedFolder);
};

} // namespace directpipe
