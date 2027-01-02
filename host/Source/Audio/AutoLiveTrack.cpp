// SPDX-License-Identifier: GPL-3.0-or-later
// Only this translation unit sees the V1 processor and its patched RNNoise API.
#include "PluginProcessor.h"
#include "AutoLiveTrack.h"

namespace directpipe {

std::unique_ptr<juce::AudioProcessor> createAutoLiveTrack()
{
    return std::make_unique<livetrack_rnnoise::LiveTrackRNNoiseProcessor>();
}

bool autoLiveTrackReady(juce::AudioProcessor& processor)
{
    auto* native = dynamic_cast<livetrack_rnnoise::LiveTrackRNNoiseProcessor*>(&processor);
    return native && native->hasRetrainedModel();
}

} // namespace directpipe
