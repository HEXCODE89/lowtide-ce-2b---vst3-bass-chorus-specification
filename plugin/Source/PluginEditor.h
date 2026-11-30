#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/StompboxLookAndFeel.h"
#include "UI/StompboxComponents.h"

class LowTideCE2BEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer
{
public:
    explicit LowTideCE2BEditor (LowTideCE2BProcessor&);
    ~LowTideCE2BEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void updateReadoutBanner();
    void toggleBypassFromUI();
    void rebuildGrainTexture (int width, int height);

    LowTideCE2BProcessor& processor_;
    lowtide::ui::StompboxLookAndFeel lookAndFeel_;

    // Main stompbox rotary knobs
    lowtide::ui::StompboxKnob effectLevelKnob_ { "E. LEVEL", lowtide::params::kDefaultEffectLevel };
    lowtide::ui::StompboxKnob rateKnob_        { "RATE",     lowtide::params::kDefaultRateNorm };
    lowtide::ui::StompboxKnob depthKnob_       { "DEPTH",    lowtide::params::kDefaultDepth };

    // Recessed red CHECK LED & hinged foot treadle
    lowtide::ui::CheckLedComponent          checkLed_;
    lowtide::ui::FootswitchTreadleComponent footswitch_;

    // Discreet studio trim controls (Low Crossover Hz & Stereo A/B vs Mono Sum)
    juce::Slider     crossoverSlider_;
    juce::TextButton stereoModeButton_ { "STEREO A/B" };

    // APVTS attachments
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> effectLevelAttach_;
    std::unique_ptr<SliderAttachment> rateAttach_;
    std::unique_ptr<SliderAttachment> depthAttach_;
    std::unique_ptr<SliderAttachment> crossoverAttach_;

    // Live tabular-monospace value readout overlay when hovering/dragging knobs
    juce::String activeReadoutText_;
    bool showReadout_ = false;

    // Cached procedural micro-grain powder-coat texture
    juce::Image grainOverlay_;

    juce::ComponentBoundsConstrainer constrainer_;

    static constexpr int kBaseWidth  = 440;
    static constexpr int kBaseHeight = 760;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowTideCE2BEditor)
};
