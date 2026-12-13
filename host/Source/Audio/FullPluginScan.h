// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <JuceHeader.h>
#include <functional>

namespace directpipe::plugin_scan {

// Inspect only a legacy preset's saved file in a child process. Call off the
// message thread. Never publish its results to the user's plugin library.
juce::Result probePresetFile(const juce::File& executable, const juce::String& path,
                             const juce::String& name, juce::PluginDescription& resolved,
                             const std::function<bool()>& cancelled = {});

// Run off the message thread. The plan uses two workers for 32 or more eligible modules.
// Progress counts format/module checks. Publish only after all results match the plan.
juce::Result runFullScan(const juce::File& exe, const juce::String& roots,
                         const juce::File& output, const juce::StringArray& initiallyBlocked,
                         juce::StringArray& skipped, std::function<bool()> cancelled = {},
                         const juce::File& previousLibrary = {},
                         std::function<void(int completed, int total)> progress = {});

} // namespace directpipe::plugin_scan
