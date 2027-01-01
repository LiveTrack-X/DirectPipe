// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <JuceHeader.h>

namespace directpipe::dpwim {
// Read-only compatibility for VST3 copies installed by older versions.
// Built-in DPWIM never reads this manifest and never writes to this root.
bool validVersion(const juce::String& version);
int compareVersions(const juce::String& a, const juce::String& b);
juce::File managedRoot();
juce::File installedBundle(const juce::File& root);
} // namespace directpipe::dpwim
