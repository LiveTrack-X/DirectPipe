// SPDX-License-Identifier: GPL-3.0-or-later
#include "DspNoiseRemovalEditPanel.h"
#include <cmath>

namespace directpipe {
namespace {
const juce::Colour surface(0xff29293f), ink(0xfff0f0fa), muted(0xffbdbdd2);
const juce::Colour accent(0xff938aff), warning(0xffffc574);
constexpr int leftWidth = 338, rightX = 364;
}

juce::Slider::SliderLayout DspNoiseRemovalEditPanel::SliderStyle::getSliderLayout(juce::Slider& s)
{
    return {{7, 22, s.getWidth() - 14, 19}, {s.getWidth() - 86, 0, 86, 22}};
}

void DspNoiseRemovalEditPanel::SliderStyle::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h,
    float position, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto colour = s.isEnabled() ? accent : juce::Colour(0xff62627a);
    g.setColour(s.isEnabled() ? ink : muted);
    g.setFont(juce::Font(14.0f));
    g.drawText(s.isEnabled() ? s.getName() : s.getName() + " (Auto only)",
               0, 0, s.getWidth() - 90, 22, juce::Justification::centredLeft);
    const float centre = static_cast<float>(y) + h * 0.5f;
    const float start = static_cast<float>(x);
    g.setColour(juce::Colour(0xff141424));
    g.fillRoundedRectangle(start, centre - 2, static_cast<float>(w), 4, 2);
    const float anchor = s.getMinimum() < 0 ? start + w * 0.5f : start;
    g.setColour(colour);
    g.fillRoundedRectangle(juce::jmin(position, anchor), centre - 2, std::abs(position - anchor), 4, 2);
    if (s.getMinimum() < 0) g.fillRect(anchor - 1, centre - 5, 2.0f, 10.0f);
    g.setColour(s.isEnabled() ? juce::Colour(0xffd4ceff) : colour);
    g.fillEllipse(position - 6, centre - 6, 12, 12);
}

void DspNoiseRemovalEditPanel::setupSlider(juce::Slider& slider, const juce::String& name,
    const juce::String& help, double low, double high, double step, double initial, const juce::String& suffix)
{
    slider.setName(name);
    slider.setTooltip(help);
    slider.setLookAndFeel(&sliderStyle_);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff19192b));
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxTextColourId, ink);
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setRange(low, high, step);
    slider.setDoubleClickReturnValue(true, initial);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 86, 22);
    slider.setTextValueSuffix(suffix);
    addAndMakeVisible(slider);
}

DspNoiseRemovalEditPanel::DspNoiseRemovalEditPanel(BuiltinNoiseRemovalDSP& processor)
    : AudioProcessorEditor(processor), processor_(processor)
{
    for (auto* label : {&status_, &detail_, &latency_, &hint_, &previewHint_, &bandHint_}) {
        label->setColour(juce::Label::textColourId, muted);
        label->setFont(juce::Font(13.0f));
        label->setMinimumHorizontalScale(0.9f);
        label->setBorderSize(juce::BorderSize<int>(0));
        addAndMakeVisible(label);
    }
    status_.setFont(juce::Font(15.0f, juce::Font::bold));
    latency_.setJustificationType(juce::Justification::centredRight);
    bandHint_.setJustificationType(juce::Justification::centredRight);
    bandHint_.setColour(juce::Label::textColourId, warning);
    for (auto* button : {&autoMode_, &learnMode_, &expand_, &learnButton_, &preview_, &reset_, &full_}) {
        button->setName(button->getButtonText());
        button->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff40405d));
        button->setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff5d52db));
        button->setColour(juce::TextButton::textColourOffId, ink);
        button->setColour(juce::TextButton::textColourOnId, ink);
        addAndMakeVisible(button);
    }
    autoMode_.onClick = [this] { processor_.setMode(BuiltinNoiseRemovalDSP::Mode::Realtime); refresh(); };
    learnMode_.onClick = [this] { processor_.setMode(BuiltinNoiseRemovalDSP::Mode::Learn); refresh(); };
    expand_.onClick = [this] { setAdvanced(!advanced_); };
    learnButton_.setName("Learn noise profile");
    learnButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff5d52db));
    learnButton_.onClick = [this] {
        if (processor_.isLearning()) processor_.finishLearning();
        else processor_.startLearning();
        refresh();
    };
    preview_.setName("Noise Only");
    preview_.setTooltip("Hold the left mouse button to hear removed audio on all outputs, including live outputs.");
    preview_.onStateChange = [this] { syncAudition(); };
    previewHint_.setText("Replaces audio on all outputs while held.", juce::dontSendNotification);
    full_.setName("Full band");
    full_.onClick = [this] { resetBand(); };
    reset_.setName("Reset controls");
    reset_.setTooltip("Reset sliders only. Keep the estimation mode and learned noise.");
    reset_.onClick = [this] {
        processor_.setReductionDb(12);
        processor_.setSensitivityDb(0);
        processor_.setVoiceProtection(0);
        processor_.setTransientProtection(0);
        processor_.setAdaptiveSpeed(50);
        resetBand();
    };
    setupSlider(reduction_, "Reduction", "Maximum attenuation per frequency bin. 0 dB keeps the DSP delay.",
                0, 24, 0.1, 12, " dB");
    setupSlider(sensitivity_, "Sensitivity", "Raise to suppress more. Lower if quiet words disappear.",
                -12, 12, 0.1, 0, " dB");
    setupSlider(speed_, "Adaptive speed", "Auto only. Faster tracking can absorb sustained sounds.",
                0, 100, 1, 50, "%");
    setupSlider(voice_, "Voice protection", "Preserve prominent voice-band tones and word endings. May also keep tonal noise.",
                0, 100, 1, 0, "%");
    setupSlider(transient_, "Transient protection", "Preserve fast attacks and consonants. Can also let clicks through.",
                0, 100, 1, 0, "%");
    setupSlider(low_, "Low edge", "Leave frequencies below this edge untreated. The graph shows FFT bin spacing.",
                0, 95999, 1, 0, " Hz");
    setupSlider(high_, "High edge", "Leave frequencies above this edge untreated. Full band follows the sample rate.",
                1, 96000, 1, 96000, " Hz");
    reduction_.onValueChange = [this] { processor_.setReductionDb(static_cast<float>(reduction_.getValue())); };
    sensitivity_.onValueChange = [this] { processor_.setSensitivityDb(static_cast<float>(sensitivity_.getValue())); };
    speed_.onValueChange = [this] { processor_.setAdaptiveSpeed(static_cast<float>(speed_.getValue())); };
    voice_.onValueChange = [this] { processor_.setVoiceProtection(static_cast<float>(voice_.getValue())); };
    transient_.onValueChange = [this] { processor_.setTransientProtection(static_cast<float>(transient_.getValue())); };
    low_.onValueChange = [this] {
        const auto high = processor_.getFrequencyRange().highHz;
        processor_.setFrequencyRange(juce::jmin(static_cast<int>(low_.getValue()), high - 1), high);
        syncBand();
    };
    high_.onValueChange = [this] {
        const int high = static_cast<int>(high_.getValue());
        const auto low = juce::jmin(processor_.getFrequencyRange().lowHz, nyquist_ - 1);
        processor_.setFrequencyRange(low, high == nyquist_ ? 96000 : juce::jmax(low + 1, high));
        syncBand();
    };
    addAndMakeVisible(spectrumView_);
    setAdvanced(false);
    startTimerHz(20);
}

DspNoiseRemovalEditPanel::~DspNoiseRemovalEditPanel()
{
    stopTimer();
    preview_.onStateChange = nullptr;
    if (parentWindow_ != nullptr) parentWindow_->removeComponentListener(this);
    processor_.setNoiseOnly(false);
    processor_.discardLearning();
}

void DspNoiseRemovalEditPanel::parentHierarchyChanged()
{
    if (parentWindow_ != nullptr) parentWindow_->removeComponentListener(this);
    parentWindow_ = getParentComponent() != nullptr ? getTopLevelComponent() : nullptr;
    if (parentWindow_ != nullptr) parentWindow_->addComponentListener(this);
}

void DspNoiseRemovalEditPanel::componentVisibilityChanged(juce::Component& component)
{
    // DirectPipe caches the editor and hides the window on close.
    if (!component.isVisible()) editorHidden();
}

void DspNoiseRemovalEditPanel::visibilityChanged()
{
    if (!isVisible()) editorHidden();
}

void DspNoiseRemovalEditPanel::editorHidden()
{
    processor_.discardLearning();
    processor_.setNoiseOnly(false);
    if (advanced_) setAdvanced(false);
}

void DspNoiseRemovalEditPanel::setAdvanced(bool expand)
{
    advanced_ = expand;
    if (!expand) syncAudition();
    for (auto* slider : {&reduction_, &sensitivity_, &speed_, &voice_, &transient_, &low_, &high_})
        slider->setVisible(expand);
    for (auto* label : {&hint_, &latency_, &previewHint_, &bandHint_}) label->setVisible(expand);
    for (auto* button : {&preview_, &full_, &reset_}) button->setVisible(expand);
    spectrumView_.setVisible(expand);
    expand_.setButtonText(expand ? "Simple" : "Advanced");
    expand_.setName(expand_.getButtonText());

    // The native plug-in window follows its content size. Keep its centre on
    // the same monitor even when expanded near the edge of the work area.
    auto* window = dynamic_cast<juce::DocumentWindow*>(parentWindow_.getComponent());
    const auto previous = window != nullptr ? window->getBounds() : juce::Rectangle<int>();
    const auto* display = window != nullptr
        ? juce::Desktop::getInstance().getDisplays().getDisplayForRect(previous) : nullptr;
    const auto workArea = display != nullptr ? display->userArea.reduced(8).withTrimmedTop(32)
                                             : juce::Rectangle<int>();
    // Scale the contents as well as the window on small or high-DPI screens.
    layoutScale_ = expand && window != nullptr && window->isOnDesktop() && !workArea.isEmpty()
        ? juce::jmin(1.0f, workArea.getWidth() / 842.0f, workArea.getHeight() / 560.0f) : 1.0f;
    for (auto* child : getChildren()) child->setTransform(juce::AffineTransform::scale(layoutScale_));
    setSize(expand ? juce::roundToInt(842 * layoutScale_) : 420,
            expand ? juce::roundToInt(560 * layoutScale_) : 188);
    if (window != nullptr && !workArea.isEmpty()) {
        const auto next = window->getBounds().withCentre(previous.getCentre()).constrainedWithin(workArea);
        window->setTopLeftPosition(next.getPosition());
    }
    refresh();
    repaint();
}

void DspNoiseRemovalEditPanel::syncAudition()
{
    // Return and triggerClick() both flash a JUCE button down. Require the
    // pointer captured by this button and a live left-button hold as well.
    const auto pointer = juce::Desktop::getInstance().getMainMouseSource();
    const bool held = advanced_ && preview_.isEnabled() && preview_.isDown() && preview_.isShowing()
        && pointer.getComponentUnderMouse() == &preview_ && pointer.getCurrentModifiers().isLeftButtonDown()
        && juce::Process::isForegroundProcess();
    if (held || auditioning_) processor_.setNoiseOnly(held);
    if (held == auditioning_) return;
    auditioning_ = held;
    preview_.setButtonText(held ? "Noise Only active" : "Hold: Noise Only");
    preview_.setColour(juce::TextButton::buttonColourId, held ? juce::Colour(0xff985123) : juce::Colour(0xff40405d));
    previewHint_.setColour(juce::Label::textColourId, held ? warning : muted);
    previewHint_.setText(held ? "Release to restore normal output." : "Replaces audio on all outputs while held.",
                         juce::dontSendNotification);
}

void DspNoiseRemovalEditPanel::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1e1e2e));
    g.addTransform(juce::AffineTransform::scale(layoutScale_));
    g.setColour(surface);
    g.fillRect(0, 0, advanced_ ? 842 : 420, 62);
    if (!advanced_) {
        if (processor_.getMode() == BuiltinNoiseRemovalDSP::Mode::Realtime) {
            const auto db = spectrumView_.getReductionDb(true);
            const bool valid = spectrumView_.hasVisibleData();
            g.setFont(juce::Font(13.5f));
            g.setColour(muted);
            g.drawText("Live reduction", 18, 134, 110, 26, juce::Justification::centredLeft);
            g.setColour(juce::Colour(0xff41415a));
            g.fillRoundedRectangle(130, 144, 190, 6, 3);
            g.setColour(accent);
            if (valid && db > 0) g.fillRoundedRectangle(130, 144, 190 * juce::jmin(1.0f, db / 24.0f), 6, 3);
            g.setColour(ink);
            g.setFont(juce::Font(15.0f, juce::Font::bold));
            g.drawText(valid ? juce::String(db < 0.05f ? 0.0f : db, 1) + " dB" : "-- dB",
                       324, 134, 76, 26, juce::Justification::centredRight);
        }
        return;
    }
    const auto section = [&](int y, int height, const juce::String& title) {
        g.setColour(surface);
        g.fillRoundedRectangle(14.0f, static_cast<float>(y), static_cast<float>(leftWidth), static_cast<float>(height), 7);
        g.setColour(juce::Colour(0xffb8b1ff));
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        g.drawText(title, 28, y + 5, 168, 23, juce::Justification::centredLeft);
    };
    section(74, 172, "SUPPRESSION");
    section(256, 126, "PROTECTION");
    section(392, 126, "FREQUENCY RANGE");
    g.setColour(surface);
    g.fillRoundedRectangle(static_cast<float>(rightX), 458, 464, 60, 7);
}

void DspNoiseRemovalEditPanel::resized()
{
    const bool manual = processor_.getMode() == BuiltinNoiseRemovalDSP::Mode::Learn;
    const int tab = advanced_ ? 84 : 132;
    autoMode_.setBounds(14, 13, tab, 36);
    learnMode_.setBounds(18 + tab, 13, tab, 36);
    expand_.setBounds(advanced_ ? 722 : 300, 13, 106, 36);
    if (!advanced_) {
        status_.setBounds(18, 72, 386, 25);
        detail_.setBounds(18, 97, 386, 24);
        learnButton_.setBounds(18, 132, 384, 39);
        return;
    }
    learnButton_.setBounds(200, 14, 148, 34);
    const int x = manual ? 362 : 204;
    status_.setBounds(x, 8, 712 - x, 22);
    detail_.setBounds(x, 30, 712 - x, 23);
    latency_.setBounds(487, 524, 206, 29);
    reduction_.setBounds(28, 105, 310, 42);
    sensitivity_.setBounds(28, 151, 310, 42);
    speed_.setBounds(28, 197, 310, 42);
    voice_.setBounds(28, 287, 310, 42);
    transient_.setBounds(28, 333, 310, 42);
    low_.setBounds(28, 423, 310, 42);
    high_.setBounds(28, 469, 310, 42);
    full_.setBounds(258, 396, 80, 22);
    bandHint_.setBounds(152, 396, 100, 22);
    spectrumView_.setBounds(rightX, 74, 464, 374);
    preview_.setBounds(rightX + 13, 471, 156, 34);
    previewHint_.setBounds(rightX + 182, 468, 271, 40);
    hint_.setBounds(18, 524, 462, 29);
    reset_.setBounds(706, 526, 122, 26);
}

void DspNoiseRemovalEditPanel::resetBand()
{
    processor_.setFrequencyRange(0, 96000);
    refresh();
}

void DspNoiseRemovalEditPanel::syncBand()
{
    const double rate = processor_.getProcessingRate();
    const int maximum = rate > 0 ? static_cast<int>(std::ceil(rate * 0.5)) : 96000;
    if (nyquist_ != maximum) {
        nyquist_ = maximum;
        low_.setRange(0, maximum - 1, 1);
        high_.setRange(1, maximum, 1);
        low_.setSkewFactorFromMidPoint(juce::jmin(2000, maximum / 4));
        high_.setSkewFactorFromMidPoint(juce::jmin(6000, maximum / 2));
        high_.setDoubleClickReturnValue(true, maximum);
    }
    const auto band = processor_.getFrequencyRange();
    low_.setValue(band.lowHz, juce::dontSendNotification);
    high_.setValue(juce::jmin(band.highHz, maximum), juce::dontSendNotification);
    spectrumView_.setFrequencyRange(band);
    const auto fft = processor_.getProcessingFftSize();
    const double binHz = fft > 0 ? rate / fft : 0;
    const bool noBin = binHz > 0 && std::ceil(band.lowHz / binHz) * binHz > juce::jmin(rate * 0.5, static_cast<double>(band.highHz));
    bandHint_.setText(noBin ? "No FFT bins" : "", juce::dontSendNotification);
}

void DspNoiseRemovalEditPanel::refresh()
{
    BuiltinNoiseRemovalDSP::SpectrumSnapshot snapshot;
    const bool copied = processor_.getSpectrumSnapshot(snapshot);
    const bool manual = processor_.getMode() == BuiltinNoiseRemovalDSP::Mode::Learn;
    const bool learning = processor_.isLearning();
    // Do not label the previous mode's frame as the current one while audio
    // is still picking up a mode change or the start/end of learning.
    if (copied && (snapshot.realtime != !manual || snapshot.learning != learning))
        snapshot.active = false;
    const double now = juce::Time::getMillisecondCounterHiRes();
    spectrumView_.updateSnapshot(copied ? &snapshot : nullptr, now);
    const double seconds = learning ? processor_.getLearnSeconds() : -1;
    if (seconds != lastLearnSeconds_) {
        lastProgressMs_ = now;
        lastLearnSeconds_ = seconds;
    }
    const bool waiting = learning && now - lastProgressMs_ >= 750;
    const bool active = processor_.isActive();
    const bool ready = processor_.hasLearnedProfile();
    autoMode_.setToggleState(!manual, juce::dontSendNotification);
    learnMode_.setToggleState(manual, juce::dontSendNotification);
    if (learnButton_.isVisible() != manual) {
        learnButton_.setVisible(manual);
        resized();
        repaint();
    }
    learnButton_.setButtonText(processor_.isFinishing() ? "Finishing..." : learning ? "Finish Learning"
                                 : ready ? "Relearn" : "Start Learning");
    learnButton_.setColour(juce::TextButton::buttonColourId,
        learning ? juce::Colour(0xff9a4b28) : juce::Colour(0xff5d52db));
    learnButton_.setEnabled(manual && active && !processor_.isFinishing());
    const bool rejected = manual && processor_.captureRejected();
    syncBand();
    const bool canReduce = (!manual || ready) && !learning && !rejected;
    const bool emptyBand = canReduce && bandHint_.getText().isNotEmpty();
    const bool zero = canReduce && processor_.getReductionDb() == 0;
    status_.setColour(juce::Label::textColourId, !active || rejected || learning || zero || emptyBand ? warning : ink);
    status_.setText(!active ? "Audio unavailable" : zero ? "Reduction is off"
        : emptyBand ? "No frequencies in range"
        : !manual ? "Automatic noise reduction"
        : waiting ? "Waiting for audio"
                    : learning ? "Learning background noise   " + juce::String(seconds, 1) + " s"
        : rejected ? "No usable audio captured" : ready ? "Using learned noise" : "Learn your background noise",
        juce::dontSendNotification);
    detail_.setText(!active ? processor_.getStatusText().upToFirstOccurrenceOf(";", false, false)
        : zero ? (advanced_ ? "Raise Reduction to remove noise." : "Open Advanced and raise Reduction to remove noise.")
        : emptyBand ? (advanced_ ? "Choose Full band or widen the frequency range." : "Open Advanced and choose Full band.")
        : !manual ? "Adapts automatically as background noise changes."
        : waiting ? "Check input or turn bypass off. Finish uses captured audio."
                    : learning ? "Stay quiet. Choose Finish Learning when ready."
        : rejected ? (ready ? "Previous settings kept. Check your input and retry." : "Check the input and try again.")
        : ready ? "Relearn if your background changes." : "Start when only background noise is audible.",
        juce::dontSendNotification);
    if (!advanced_) {
        if (!manual) repaint(14, 125, 392, 52);
        return;
    }
    speed_.setEnabled(!manual);
    reduction_.setValue(processor_.getReductionDb(), juce::dontSendNotification);
    sensitivity_.setValue(processor_.getSensitivityDb(), juce::dontSendNotification);
    speed_.setValue(processor_.getAdaptiveSpeed(), juce::dontSendNotification);
    voice_.setValue(processor_.getVoiceProtection(), juce::dontSendNotification);
    transient_.setValue(processor_.getTransientProtection(), juce::dontSendNotification);
    preview_.setEnabled(active && !learning && (!manual || ready) && processor_.getReductionDb() > 0
                        && bandHint_.getText().isEmpty());
    syncAudition();
    latency_.setText("DSP: " + processor_.getLatencyText(), juce::dontSendNotification);
    juce::String hint = "Hover over a control for help. Double-click a slider to reset it.";
    for (auto* slider : {&reduction_, &sensitivity_, &speed_, &voice_, &transient_, &low_, &high_})
        if (slider->isMouseOver(true) || slider->isMouseButtonDown()) hint = slider->getTooltip();
    if (reset_.isMouseOver()) hint = reset_.getTooltip();
    if (preview_.isMouseOver()) hint = preview_.getTooltip();
    const bool longHint = hint_.getFont().getStringWidth(hint) > 455;
    latency_.setVisible(!longHint);
    hint_.setSize(longHint ? 672 : 462, hint_.getHeight());
    hint_.setText(hint, juce::dontSendNotification);
}
}
