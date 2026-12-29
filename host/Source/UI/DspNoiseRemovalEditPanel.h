// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <JuceHeader.h>
#include "DspNoiseSpectrumView.h"

namespace directpipe {
class DspNoiseRemovalEditPanel final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ComponentListener {
public:
    explicit DspNoiseRemovalEditPanel(BuiltinNoiseRemovalDSP&);
    ~DspNoiseRemovalEditPanel() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    struct SliderStyle final : juce::LookAndFeel_V4 {
        juce::Slider::SliderLayout getSliderLayout(juce::Slider&) override;
        void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float,
                              juce::Slider::SliderStyle, juce::Slider&) override;
    };
    void refresh();
    void setAdvanced(bool);
    void editorHidden();
    void componentVisibilityChanged(juce::Component&) override;
    void timerCallback() override { refresh(); }
    void syncAudition();
    void syncBand();
    void resetBand();
    void setupSlider(juce::Slider&, const juce::String& name, const juce::String& help,
                     double low, double high, double step, double initial, const juce::String& suffix);
    BuiltinNoiseRemovalDSP& processor_;
    SliderStyle sliderStyle_;
    struct TuningSlider : juce::Slider {
        // Clicking the caption should not jump the slider to that x position.
        bool hitTest(int x, int y) override { return y >= 22 || x >= getWidth() - 86; }
    };
    TuningSlider reduction_, sensitivity_, speed_, voice_, transient_, low_, high_;
    juce::Label status_, detail_, latency_, hint_, previewHint_, bandHint_;
    juce::Component::SafePointer<juce::Component> parentWindow_;
    juce::TextButton autoMode_{"Auto"}, learnMode_{"Learn"}, expand_{"Advanced"};
    juce::TextButton learnButton_{"Learn"}, preview_{"Hold: Noise Only"}, reset_{"Reset controls"}, full_{"Full band"};
    DspNoiseSpectrumView spectrumView_;
    int nyquist_ = 0;
    float layoutScale_ = 1.0f;
    bool advanced_ = false, auditioning_ = false;
    double lastLearnSeconds_ = -1, lastProgressMs_ = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DspNoiseRemovalEditPanel)
};
}
