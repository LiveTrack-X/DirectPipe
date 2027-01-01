// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <JuceHeader.h>
#include <optional>

namespace directpipe::windows {

// Only used for a host executable placed directly on the user's desktop.
// The receipt carries no icon names, links or positions of other applications.
struct DesktopIcon {
    juce::Point<int> position, spacing, viewSize;
    juce::int64 shellPid = 0, tick = 0;
    juce::String encode() const;
    static std::optional<DesktopIcon> decode(const juce::String&);
    bool canRestoreTo(const DesktopIcon& saved) const;
    bool overlaps(juce::Point<int> other) const;
};

juce::String captureDesktopIcon(const juce::File& executable);
void restoreDesktopIcon(const juce::File& executable, const juce::String& saved);

} // namespace directpipe::windows
