// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <JuceHeader.h>
#include <functional>

namespace directpipe::recovery {

enum class Result { ok, missing, mismatch, failed };

/** Run the action only while the matching local helper is protected against
    writes and replacement. Creating a missing copy requires user confirmation. */
Result withVerifiedHelper(const juce::File& folder, const char* expected, int length,
                          bool installIfMissing, const std::function<bool(const juce::File&)>& action);

bool startHelper(const juce::File& file);

} // namespace directpipe::recovery
