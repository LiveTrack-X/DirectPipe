// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 LiveTrack
#pragma once

#include <JuceHeader.h>
#include "../Control/StartupRecovery.h"

namespace directpipe {

/** Non-blocking startup dialog. Closing it always keeps protection active. */
class StartupRecoveryPanel final : public juce::Component {
public:
    enum Choice { close = 0, lastWorking, choosePreset, skipMicHold, temporary };
    using SaveCopy = std::function<juce::Result(juce::File&)>;

    StartupRecoveryPanel(const StartupRecovery& info, bool muted, bool canPreview,
                         SaveCopy saveCopy);
    void resized() override;

private:
    void finish(Choice choice);
    void toggleDetails();

    juce::Label heading_, reason_, state_, hint_;
    juce::TextEditor details_;
    juce::TextButton last_{"Open last working setup"}, choose_{"Choose preset..."},
        alternative_, copy_{"Save a copy"}, expand_{"View details"}, continue_{"Continue for now"};
    juce::File savedFolder_;
    int baseHeight_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StartupRecoveryPanel)
};

} // namespace directpipe
