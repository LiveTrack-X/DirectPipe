// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <JuceHeader.h>

namespace directpipe {
std::unique_ptr<juce::AudioProcessor> createAutoLiveTrack();
bool autoLiveTrackReady(juce::AudioProcessor& processor);
}
