// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <JuceHeader.h>
#include <cstdint>
#include <functional>
#include <vector>

namespace directpipe::plugin_scan {

/** Message-thread library shared by preset resolution, the add menu and scanner windows. */
class Library : public juce::KnownPluginList {
public:
    void loadOnce(const juce::File& publishedCache);
    void clearAfterDeletion();
    juce::StringArray skippedFiles;
    std::uint64_t revision = 0;
private:
    bool loaded_ = false;
};

struct DiscoveryFormat {
    juce::String name;
    juce::StringArray candidates;
    std::function<void(juce::OwnedArray<juce::PluginDescription>&, const juce::String&)> probe;
};
struct DiscoveryStats {
    int probed = 0;
    int reused = 0;
};

// A disconnected search root is distinct from a readable directory whose
// plugins were deleted. Retain complete records only for the former.
void retainUnavailablePlugins(juce::XmlElement& snapshot, const juce::File& previous,
                              const juce::StringArray& unavailable);

/** Read after worker exit. A clean, missing, incomplete or malformed marker returns an empty string. */
juce::String readCrashMarker(const juce::File& file);

// The child writes only its private output. A checkpoint may be reused by a
// subsequent attempt but only a final scanComplete result can be published.
juce::Result discover(const std::vector<DiscoveryFormat>& formats, const juce::File& output,
                      const juce::File& pedal, const juce::StringArray& blocked,
                      const juce::File& seed = {}, DiscoveryStats* stats = nullptr,
                      const juce::StringArray& unavailable = {});

// Store discovery fingerprints alongside the JUCE-compatible plugin list.
void mergeDiscoveryIndex(juce::XmlElement& library, const juce::XmlElement* previous,
                         const juce::XmlElement& results);

} // namespace directpipe::plugin_scan
