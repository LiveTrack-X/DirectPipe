// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 LiveTrack

#include "StartupRecoveryPanel.h"

namespace directpipe {

StartupRecoveryPanel::StartupRecoveryPanel(const StartupRecovery& info, bool muted,
                                           bool canPreview, SaveCopy saveCopy)
{
    const auto label = [this](juce::Label& field, const juce::String& text,
                              float size, juce::uint32 colour, bool bold = false) {
        addAndMakeVisible(field);
        field.setBorderSize(juce::BorderSize<int>{});
        field.setJustificationType(juce::Justification::centredLeft);
        field.setFont(juce::Font(size, bold ? juce::Font::bold : juce::Font::plain));
        field.setColour(juce::Label::textColourId, juce::Colour(colour));
        field.setText(text, juce::dontSendNotification);
        field.setMinimumHorizontalScale(1.0f);
    };
    label(heading_, "Your settings are protected", 22.0f, 0xFFF5F5FF, true);
    label(reason_, info.reason, 16.0f, 0xFFE0DEF0);
    const juce::String state = muted ? "Input and output are muted. Autosave is paused."
                                    : "Autosave is paused. Check your current mute settings.";
    label(state_, state + "\nSlots preview effects only. They won't replace your saved setup.",
          15.0f, 0xFFCCC9DE);
    label(hint_, "Restoring saves a copy first. Check your devices before unmuting.",
          14.0f, 0xFFC0BDD6);

    for (auto* button : { &last_, &choose_, &copy_, &expand_, &continue_ }) addAndMakeVisible(button);
    last_.setEnabled(info.lastWorking != juce::File{});
    auto& preferred = last_.isEnabled() ? last_ : (info.canSkipMicHold || canPreview ? alternative_ : choose_);
    preferred.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF554BCC));
    last_.onClick = [this] { finish(lastWorking); };
    choose_.onClick = [this] { finish(choosePreset); };
    continue_.onClick = [this] { finish(close); };
    expand_.onClick = [this] { toggleDetails(); };
    if (info.canSkipMicHold || canPreview) {
        addAndMakeVisible(alternative_);
        alternative_.setButtonText(canPreview ? "Load temporarily" : "Recover without mic level hold");
        alternative_.onClick = [this, canPreview] { finish(canPreview ? temporary : skipMicHold); };
    }

    addChildComponent(details_);
    details_.setTitle("Startup details");
    details_.setMultiLine(true, true);
    details_.setReadOnly(true);
    details_.setCaretVisible(false);
    details_.setScrollbarsShown(true);
    details_.setFont(juce::Font(14.0f));
    details_.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xFF161624));
    details_.setColour(juce::TextEditor::textColourId, juce::Colour(0xFFE1DFF0));
    details_.setText(info.details, false);
    details_.setCaretPosition(0);

    copy_.onClick = [this, saveCopy = std::move(saveCopy)] {
        if (savedFolder_.isDirectory()) {
            savedFolder_.revealToUser();
            return;
        }
        const auto result = saveCopy(savedFolder_);
        if (result.wasOk() && savedFolder_.isDirectory()) {
            copy_.setButtonText("Show copy");
            hint_.setColour(juce::Label::textColourId, juce::Colour(0xFF93E6CB));
            hint_.setText("Verified settings and slots in Recovery Copies / " + savedFolder_.getFileName(),
                          juce::dontSendNotification);
        } else {
            copy_.setButtonText("Save a copy");
            hint_.setColour(juce::Label::textColourId, juce::Colour(0xFFFFC793));
            hint_.setText(result.failed() ? result.getErrorMessage() : "The saved copy could not be verified.",
                          juce::dontSendNotification);
        }
    };

    baseHeight_ = 268 + (alternative_.isVisible() ? 42 : 0);
    setSize(544, baseHeight_);
}

void StartupRecoveryPanel::resized()
{
    auto area = getLocalBounds().reduced(22, 16);
    heading_.setBounds(area.removeFromTop(30));
    reason_.setBounds(area.removeFromTop(37));
    state_.setBounds(area.removeFromTop(44));
    area.removeFromTop(10);
    auto row = area.removeFromTop(34);
    last_.setBounds(row.removeFromLeft(260));
    row.removeFromLeft(8);
    choose_.setBounds(row);
    if (alternative_.isVisible()) {
        area.removeFromTop(8);
        alternative_.setBounds(area.removeFromTop(34));
    }
    area.removeFromTop(3);
    hint_.setBounds(area.removeFromTop(42));
    auto footer = area.removeFromBottom(32);
    copy_.setBounds(footer.removeFromLeft(130));
    footer.removeFromLeft(8);
    expand_.setBounds(footer.removeFromLeft(130));
    continue_.setBounds(footer.removeFromRight(180));
    details_.setBounds(area.reduced(0, 8));
}

void StartupRecoveryPanel::finish(Choice choice)
{
    if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
        window->exitModalState(choice);
}

void StartupRecoveryPanel::toggleDetails()
{
    const bool show = !details_.isVisible();
    details_.setVisible(show);
    expand_.setButtonText(show ? "Hide details" : "View details");
    setSize(getWidth(), baseHeight_ + (show ? 150 : 0));
    if (auto* window = findParentComponentOfClass<juce::DialogWindow>()) {
        const auto bounds = window->getBounds();
        const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(bounds);
        if (display != nullptr) window->setBounds(bounds.constrainedWithin(display->userArea));
    }
}

} // namespace directpipe
