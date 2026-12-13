// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 LiveTrack

#include "PluginEditor.h"

DirectPipeReceiverEditor::DirectPipeReceiverEditor(DirectPipeReceiverProcessor& p)
    : AudioProcessorEditor(p)
    , processor_(p)
    , muteAttachment_(*p.getAPVTS().getParameter("mute"), muteButton_, nullptr)
{
    setSize(kWidth, kHeight);

    muteButton_.setClickingTogglesState(true);
    muteButton_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFE05050));
    muteButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF2A2A40));
    muteButton_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    muteButton_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible(muteButton_);

    // Buffer combo — populate items BEFORE creating attachment
    bufferCombo_.addItem("Ultra Low (256)", 1);
    bufferCombo_.addItem("Low (512)", 2);
    bufferCombo_.addItem("Medium (1024)", 3);
    bufferCombo_.addItem("High (2048)", 4);
    bufferCombo_.addItem("Safe (4096)", 5);
    bufferCombo_.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF2A2A40));
    bufferCombo_.setColour(juce::ComboBox::textColourId, juce::Colours::white);
    bufferCombo_.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xFF3A3A5A));
    addAndMakeVisible(bufferCombo_);

    // Attach after items are populated
    bufferAttachment_ = std::make_unique<juce::ComboBoxParameterAttachment>(
        *p.getAPVTS().getParameter("buffer"), bufferCombo_, nullptr);

    bufferLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFF8888AA));
    bufferLabel_.setFont(juce::Font(12.0f));
    addAndMakeVisible(bufferLabel_);

    bufferLatencyLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFF8888AA));
    bufferLatencyLabel_.setFont(juce::Font(10.0f));
    addAndMakeVisible(bufferLatencyLabel_);

    srWarningLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFFCC8844));
    srWarningLabel_.setFont(juce::Font(11.0f));
    srWarningLabel_.setComponentID("sampleRateWarning");
    addAndMakeVisible(srWarningLabel_);

    multiConsumerLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFFFF4444));
    multiConsumerLabel_.setFont(juce::Font(10.0f, juce::Font::bold));
    addAndMakeVisible(multiConsumerLabel_);

    bufferDiagnosticsLabel_.setComponentID("bufferDiagnostics");
    bufferDiagnosticsLabel_.setFont(juce::Font(11.0f));
    bufferDiagnosticsLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFFBBBBCC));
    bufferDiagnosticsLabel_.setTooltip("This Receiver connection: frames rejected by a full queue, "
        "short audio callbacks after playback began, and queued frames trimmed to correct clock drift.");
    addAndMakeVisible(bufferDiagnosticsLabel_);

    startTimerHz(10);
}

DirectPipeReceiverEditor::~DirectPipeReceiverEditor()
{
    stopTimer();
}

void DirectPipeReceiverEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF1E1E2E));

    auto bounds = getLocalBounds().reduced(12);
    int y = bounds.getY();

    // Title
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(16.0f, juce::Font::bold));
    g.drawText("DirectPipe Receiver", bounds.getX(), y, bounds.getWidth(), 22,
               juce::Justification::centredLeft);
    y += 28;

    // Connection status
    bool connected = processor_.isConnected();
    juce::Colour statusColour = connected ? juce::Colour(0xFF4CAF50) : juce::Colour(0xFFE05050);

    // Status circle
    g.setColour(statusColour);
    g.fillEllipse(static_cast<float>(bounds.getX()), static_cast<float>(y + 3), 10.0f, 10.0f);

    // Status text
    g.setFont(juce::Font(13.0f));
    juce::String statusText = connected ? "Connected" : "Disconnected";
    switch (processor_.getConnectionState()) {
        case DirectPipeReceiverProcessor::ConnectionState::Waiting: statusText = "Connecting..."; break;
        case DirectPipeReceiverProcessor::ConnectionState::Legacy: statusText = "Connected (v1)"; break;
        case DirectPipeReceiverProcessor::ConnectionState::LimitReached: statusText = "Receiver limit"; break;
        case DirectPipeReceiverProcessor::ConnectionState::Incompatible: statusText = "Update needed"; break;
        default: break;
    }
    g.drawText(statusText, bounds.getX() + 16, y, 100, 16, juce::Justification::centredLeft);

    // Audio info (sample rate + channels)
    if (connected) {
        uint32_t sr = processor_.getSourceSampleRate();
        uint32_t ch = processor_.getSourceChannels();
        juce::String info = juce::String(sr) + "Hz  " + juce::String(ch) + "ch";
        g.setColour(juce::Colour(0xFF8888AA));
        g.drawText(info, bounds.getX() + 120, y, bounds.getWidth() - 120, 16,
                   juce::Justification::centredRight);
    }
    y += 22;

    // Version
    g.setColour(juce::Colour(0xFF555577));
    g.setFont(juce::Font(10.0f));
    g.drawText(JucePlugin_VersionString, bounds.getX(), bounds.getBottom() - 14, bounds.getWidth(), 14,
               juce::Justification::centredRight);
}

void DirectPipeReceiverEditor::resized()
{
    auto bounds = getLocalBounds().reduced(12);
    int y = bounds.getY() + 28 + 22 + 8; // after title + status + gap

    muteButton_.setBounds(bounds.getX(), y, bounds.getWidth(), 32);
    y += 40;

    // Buffer selector row
    int labelW = 50;
    bufferLabel_.setBounds(bounds.getX(), y, labelW, 24);
    bufferCombo_.setBounds(bounds.getX() + labelW + 4, y, bounds.getWidth() - labelW - 4, 24);
    y += 26;
    bufferLatencyLabel_.setBounds(bounds.getX() + labelW + 4, y, bounds.getWidth() - labelW - 4, 14);
    y += 16;
    srWarningLabel_.setBounds(bounds.getX(), y, bounds.getWidth(), 30);
    y += 32;
    multiConsumerLabel_.setBounds(bounds.getX(), y, bounds.getWidth(), 14);
    y += 16;
    bufferDiagnosticsLabel_.setBounds(bounds.getX(), y, bounds.getWidth(), 46);
}

void DirectPipeReceiverEditor::timerCallback()
{
    const auto diagnostics = processor_.getBufferDiagnostics();
    const auto countText = [](const std::optional<uint64_t>& count) -> juce::String {
        return count ? juce::String(*count) : juce::String("N/A");
    };
    bufferDiagnosticsLabel_.setText("Dropped frames: " + countText(diagnostics.droppedFrames)
        + "\nShort buffers: " + countText(diagnostics.shortBuffers)
        + "\nTrimmed frames: " + countText(diagnostics.trimmedFrames), juce::dontSendNotification);

    bool connected = processor_.isConnected();
    uint32_t sr = processor_.getSourceSampleRate();
    uint32_t ch = processor_.getSourceChannels();
    const bool connectionChanged = connected != lastConnected_;
    bool srChanged = sr != lastSampleRate_;
    const auto connectionState = processor_.getConnectionState();
    const bool connectionStateChanged = connectionState != lastConnectionState_;

    if (connectionChanged || srChanged || ch != lastChannels_ || connectionStateChanged) {
        lastConnectionState_ = connectionState;
        lastConnected_ = connected;
        lastSampleRate_ = sr;
        lastChannels_ = ch;
        repaint();
    }

    // Show selected fill in milliseconds using the containing audio host's rate.
    // Before preparation that rate can be zero; source rate can be unknown offline.
    int bufIdx = bufferCombo_.getSelectedItemIndex();
    uint32_t hostSr = static_cast<uint32_t>(processor_.getSampleRate());
    const bool hostRateChanged = hostSr != lastHostSr_;
    if (bufIdx != lastBufferIdx_ || srChanged || hostRateChanged) {
        lastBufferIdx_ = bufIdx;
        lastHostSr_ = hostSr;
        uint32_t samples = processor_.getTargetFillFrames();
        if (hostSr > 0 && samples > 0) {
            double ms = (static_cast<double>(samples) / static_cast<double>(hostSr)) * 1000.0;
            bufferLatencyLabel_.setText(
                juce::String(ms, 2) + " ms  (" + juce::String(samples) + " samples @ "
                    + juce::String(hostSr) + " Hz)",
                juce::dontSendNotification);
        } else {
            bufferLatencyLabel_.setText("", juce::dontSendNotification);
        }
    }

    // FanOut capacity/compatibility status and the legacy-only one-reader warning.
    // A normal FanOut connection does not warn merely because another slot is used.
    bool multiConsumer = processor_.hasMultiConsumerWarning();
    if (multiConsumer != lastMultiConsumer_ || connectionStateChanged) {
        lastMultiConsumer_ = multiConsumer;
        multiConsumerLabel_.setColour(juce::Label::textColourId,
            connectionState == DirectPipeReceiverProcessor::ConnectionState::Legacy && !multiConsumer
                ? juce::Colour(0xFF8888AA) : juce::Colour(0xFFFF8844));
        if (connectionState == DirectPipeReceiverProcessor::ConnectionState::LimitReached)
            multiConsumerLabel_.setText("8 in use: close an unused Receiver", juce::dontSendNotification);
        else if (connectionState == DirectPipeReceiverProcessor::ConnectionState::Incompatible)
            multiConsumerLabel_.setText("Update host and Receiver together", juce::dontSendNotification);
        else if (multiConsumer)
            multiConsumerLabel_.setText(
                "Legacy: multiple Receivers conflict",
                juce::dontSendNotification);
        else if (connectionState == DirectPipeReceiverProcessor::ConnectionState::Legacy)
            multiConsumerLabel_.setText("Legacy: one Receiver per host", juce::dontSendNotification);
        else
            multiConsumerLabel_.setText("", juce::dontSendNotification);
    }

    if (connectionChanged || srChanged || hostRateChanged) {
        if (connected && sr > 0 && hostSr > 0 && sr != hostSr)
            srWarningLabel_.setText(
                "DirectPipe " + juce::String(sr) + " Hz / Host " + juce::String(hostSr)
                    + " Hz\nSet both to the same sample rate.",
                juce::dontSendNotification);
        else
            srWarningLabel_.setText("", juce::dontSendNotification);
    }
}
