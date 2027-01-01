// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "VSTChain.h"

namespace directpipe::bundled {

using Type = PluginSlot::Type;
constexpr bool isBundled(Type type) noexcept
{
    return type == Type::BuiltinLiveTrackRNNoise || type == Type::BuiltinDpwim;
}

bool available(Type type) noexcept;
const char* name(Type type) noexcept;

// These are original VST3 processors, selected by a portable preset ID.
// No installed VST path or saved PluginDescription participates in resolution.
juce::Result resolve(Type type, juce::PluginDescription& result);

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
juce::Result prepareForTest(Type type, const juce::File& root, juce::File& bundle);
juce::File& cacheOverrideForTest();
#endif
} // namespace directpipe::bundled
