#include "PluginEditor.h"

LowTideCE2BEditor::LowTideCE2BEditor (LowTideCE2BProcessor& p)
    : AudioProcessorEditor (&p),
      processor_ (p)
{
    setLookAndFeel (&lookAndFeel_);

    // Scalable 100%..200% with locked 440:760 stompbox aspect ratio
    constrainer_.setFixedAspectRatio (static_cast<double> (kBaseWidth) / static_cast<double> (kBaseHeight));
    constrainer_.setSizeLimits (kBaseWidth, kBaseHeight, kBaseWidth * 2, kBaseHeight * 2);
    setConstrainer (&constrainer_);
    setResizable (true, true);
    setSize (kBaseWidth, kBaseHeight);
    setWantsKeyboardFocus (true);

    auto& apvts = processor_.getAPVTS();

    // Main 3 rotary knobs
    for (auto* knob : { &effectLevelKnob_, &rateKnob_, &depthKnob_ })
    {
        addAndMakeVisible (*knob);
        knob->onValueChange = [this] { updateReadoutBanner(); };
        knob->onHoverOrDragChanged = [this] (bool active)
        {
            showReadout_ = active;
            updateReadoutBanner();
            repaint();
        };
    }

    effectLevelAttach_ = std::make_unique<SliderAttachment> (apvts, lowtide::params::kEffectLevelId, effectLevelKnob_);
    rateAttach_        = std::make_unique<SliderAttachment> (apvts, lowtide::params::kRateId,        rateKnob_);
    depthAttach_       = std::make_unique<SliderAttachment> (apvts, lowtide::params::kDepthId,       depthKnob_);

    // CHECK LED
    addAndMakeVisible (checkLed_);

    // Hinged rubber foot treadle
    addAndMakeVisible (footswitch_);
    footswitch_.onToggleBypass = [this] { toggleBypassFromUI(); };

    // Studio Trim Strip: Low Crossover (60..280 Hz)
    crossoverSlider_.setSliderStyle (juce::Slider::LinearHorizontal);
    crossoverSlider_.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    crossoverSlider_.setColour (juce::Slider::trackColourId, juce::Colour (0xFF8C6549));
    crossoverSlider_.setColour (juce::Slider::thumbColourId, juce::Colour (0xFFF5EFE6));
    crossoverSlider_.setColour (juce::Slider::backgroundColourId, juce::Colour (0xFF1F140E));
    crossoverSlider_.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xFFF5EFE6));
    crossoverSlider_.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xFF1B120C));
    crossoverSlider_.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xFF4A3222));
    addAndMakeVisible (crossoverSlider_);
    crossoverAttach_ = std::make_unique<SliderAttachment> (apvts, lowtide::params::kCrossoverHzId, crossoverSlider_);

    // Studio Trim Strip: Stereo A/B vs Mono Sum toggle
    stereoModeButton_.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFF2B1C13));
    stereoModeButton_.setColour (juce::TextButton::textColourOffId, juce::Colour (0xFFFDE68A));
    stereoModeButton_.onClick = [this]
    {
        if (auto* param = processor_.getAPVTS().getParameter (lowtide::params::kStereoModeId))
        {
            const float next = (param->getValue() < 0.5f) ? 1.0f : 0.0f;
            param->beginChangeGesture();
            param->setValueNotifyingHost (next);
            param->endChangeGesture();
            repaint();
        }
    };
    addAndMakeVisible (stereoModeButton_);

    startTimerHz (60);
}

LowTideCE2BEditor::~LowTideCE2BEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void LowTideCE2BEditor::toggleBypassFromUI()
{
    if (auto* param = processor_.getAPVTS().getParameter (lowtide::params::kBypassId))
    {
        const float next = (param->getValue() < 0.5f) ? 1.0f : 0.0f;
        param->beginChangeGesture();
        param->setValueNotifyingHost (next);
        param->endChangeGesture();
        repaint();
    }
}

void LowTideCE2BEditor::updateReadoutBanner()
{
    if (effectLevelKnob_.isMouseOverOrDragging())
    {
        activeReadoutText_ = "E. LEVEL: " + lowtide::params::formatEffectLevel (
            static_cast<float> (effectLevelKnob_.getValue()), 0);
    }
    else if (rateKnob_.isMouseOverOrDragging())
    {
        activeReadoutText_ = "RATE: " + lowtide::params::formatRate (
            static_cast<float> (rateKnob_.getValue()), 0);
    }
    else if (depthKnob_.isMouseOverOrDragging())
    {
        activeReadoutText_ = "DEPTH: " + lowtide::params::formatDepth (
            static_cast<float> (depthKnob_.getValue()), 0);
    }
}

void LowTideCE2BEditor::timerCallback()
{
    auto& apvts = processor_.getAPVTS();
    const bool bypassed = apvts.getRawParameterValue (lowtide::params::kBypassId)->load() >= 0.5f;
    const bool engaged  = ! bypassed;
    const bool isStereo = apvts.getRawParameterValue (lowtide::params::kStereoModeId)->load() < 0.5f;

    checkLed_.setLedState (engaged, processor_.getLiveLfoValue());
    footswitch_.setEngaged (engaged);

    const juce::String desiredModeLabel = isStereo ? "STEREO A/B" : "MONO SUM";
    if (stereoModeButton_.getButtonText() != desiredModeLabel)
    {
        stereoModeButton_.setButtonText (desiredModeLabel);
        repaint();
    }
}

bool LowTideCE2BEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        toggleBypassFromUI();
        return true;
    }
    return false;
}

void LowTideCE2BEditor::rebuildGrainTexture (int width, int height)
{
    if (width <= 0 || height <= 0)
        return;

    grainOverlay_ = juce::Image (juce::Image::ARGB, width, height, true);
    juce::Random rng (0xCE2B2026);

    juce::Image::BitmapData data (grainOverlay_, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const uint8_t v = static_cast<uint8_t> (rng.nextInt (256));
            const uint8_t a = static_cast<uint8_t> (rng.nextInt (14)); // subtle metallic powder-coat micro-grain
            data.setPixelColour (x, y, juce::Colour::fromRGBA (v, v, v, a));
        }
    }
}

void LowTideCE2BEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float sx = bounds.getWidth()  / static_cast<float> (kBaseWidth);
    const float sy = bounds.getHeight() / static_cast<float> (kBaseHeight);
    const bool isStereo = processor_.getAPVTS().getRawParameterValue (lowtide::params::kStereoModeId)->load() < 0.5f;

    // Dark studio backdrop
    g.fillAll (juce::Colour (0xFF0E0B09));

    auto S = [sx, sy] (float x, float y, float w, float h) -> juce::Rectangle<float>
    {
        return { x * sx, y * sy, w * sx, h * sy };
    };

    // 1. Top 9V DC Barrel Jack
    {
        g.setColour (juce::Colour (0xFF181A1F));
        g.fillRoundedRectangle (S (196, 4, 48, 18), 3.0f * sx);
        g.setColour (juce::Colour (0xFF334155));
        g.drawRoundedRectangle (S (196, 4, 48, 18), 3.0f * sx, 1.0f);
        g.setColour (juce::Colour (0xFF0A0C10));
        g.fillRoundedRectangle (S (204, 8, 32, 8), 2.0f * sx);
    }

    // 2. Side 1/4" TS Machined Nickel Jack Collars
    auto drawSideJack = [&] (float x, float y, float w, float h, bool highlightAmber)
    {
        const auto r = S (x, y, w, h);
        juce::ColourGradient nickel (
            juce::Colour (0xFFE2E8F0), r.getX(), r.getY(),
            juce::Colour (0xFF1E293B), r.getX(), r.getBottom(),
            false);
        nickel.addColour (0.35, juce::Colour (0xFF94A3B8));
        nickel.addColour (0.58, juce::Colour (0xFFCBD5E1));
        g.setGradientFill (nickel);
        g.fillRoundedRectangle (r, 2.5f * sx);
        g.setColour (juce::Colour (0xFF0F172A));
        g.drawRoundedRectangle (r, 2.5f * sx, 1.0f);

        if (highlightAmber)
        {
            g.setColour (juce::Colour (0xFFF59E0B).withAlpha (0.85f));
            g.fillRoundedRectangle (S (x + 6, y + 4, 3, h - 8), 1.0f);
        }
    };

    // Left Output A (Mono) & Output B (Stereo Inverted)
    drawSideJack (10, 224, 18, 52, false);
    drawSideJack (10, 306, 18, 52, isStereo);
    // Right Input Jack
    drawSideJack (412, 264, 18, 54, false);

    // 3. Main Die-Cast Anodized Bronze-Brown Enclosure
    const auto chassis = S (26, 18, 388, 694);
    {
        juce::ColourGradient bodyGrad (
            juce::Colour (0xFF846046), chassis.getX(), chassis.getY(),
            juce::Colour (0xFF352317), chassis.getRight(), chassis.getBottom(),
            false);
        bodyGrad.addColour (0.24, juce::Colour (0xFF6B4C36));
        bodyGrad.addColour (0.65, juce::Colour (0xFF523826));
        g.setGradientFill (bodyGrad);
        g.fillRoundedRectangle (chassis, 22.0f * sx);

        // Powder-coat micro-grain overlay clipped to chassis
        if (grainOverlay_.isValid())
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clipPath;
            clipPath.addRoundedRectangle (chassis, 22.0f * sx);
            g.reduceClipRegion (clipPath);
            g.drawImageAt (grainOverlay_, 0, 0);
        }

        // Chamfered aluminum rim highlight
        juce::ColourGradient rimGrad (
            juce::Colour (0xFFB89071).withAlpha (0.85f), chassis.getX(), chassis.getY(),
            juce::Colour (0xFF1A110B).withAlpha (0.95f), chassis.getX(), chassis.getBottom(),
            false);
        g.setGradientFill (rimGrad);
        g.drawRoundedRectangle (chassis, 22.0f * sx, 3.5f * sx);

        // Inner bevel line
        g.setColour (juce::Colour (0xFFC8A284).withAlpha (0.22f));
        g.drawRoundedRectangle (chassis.reduced (7.0f * sx), 16.0f * sx, 1.2f);
    }

    // 4. Upper Sloped Recessed Knob Deck
    const auto deck = S (44, 38, 352, 188);
    {
        juce::ColourGradient deckGrad (
            juce::Colour (0xFF3A271B), deck.getX(), deck.getY(),
            juce::Colour (0xFF7C5A41), deck.getX(), deck.getBottom(),
            false);
        deckGrad.addColour (0.20, juce::Colour (0xFF563C29));
        deckGrad.addColour (0.88, juce::Colour (0xFF674934));
        g.setGradientFill (deckGrad);
        g.fillRoundedRectangle (deck, 12.0f * sx);
        g.setColour (juce::Colour (0xFF2A1B12));
        g.drawRoundedRectangle (deck, 12.0f * sx, 2.0f);

        // Model Header Silkscreen
        g.setColour (juce::Colour (0xFFF3ECE1).withAlpha (0.88f));
        g.setFont (juce::FontOptions (11.5f * sy).withStyle ("Bold"));
        g.drawText ("BASS CHORUS  -  LOWTIDE CE-2B",
                    S (44, 46, 352, 20), juce::Justification::centred, false);

        // Knob Legends
        g.setColour (juce::Colour (0xFFF5EFE6));
        g.setFont (juce::FontOptions (12.5f * sy).withStyle ("Bold"));
        g.drawText ("E. LEVEL", S (50,  196, 110, 20), juce::Justification::centred, false);
        g.drawText ("RATE",     S (165, 196, 110, 20), juce::Justification::centred, false);
        g.drawText ("DEPTH",    S (280, 196, 110, 20), juce::Justification::centred, false);
    }

    // 5. Middle Deck: CHECK LED & Silkscreen I/O Legends
    const auto midDeck = S (44, 240, 352, 108);
    {
        juce::ColourGradient midGrad (
            juce::Colour (0xFF7C5A41), midDeck.getX(), midDeck.getY(),
            juce::Colour (0xFF463020), midDeck.getRight(), midDeck.getBottom(),
            false);
        g.setGradientFill (midGrad);
        g.fillRoundedRectangle (midDeck, 7.0f * sx);
        g.setColour (juce::Colour (0xFF362417));
        g.drawRoundedRectangle (midDeck, 7.0f * sx, 1.3f);

        g.setColour (juce::Colour (0xFFF5EFE6));
        g.setFont (juce::FontOptions (10.5f * sy).withStyle ("Bold"));
        g.drawText ("< OUTPUT A", S (56, 252, 110, 16), juce::Justification::centredLeft, false);
        g.setColour (juce::Colour (0xFFE2D5C3).withAlpha (0.78f));
        g.setFont (juce::FontOptions (9.0f * sy));
        g.drawText ("(MONO)", S (68, 266, 90, 14), juce::Justification::centredLeft, false);

        g.setColour (isStereo ? juce::Colour (0xFFFDE68A) : juce::Colour (0xFFF5EFE6).withAlpha (0.60f));
        g.setFont (juce::FontOptions (10.5f * sy).withStyle ("Bold"));
        g.drawText ("< OUTPUT B", S (56, 322, 110, 16), juce::Justification::centredLeft, false);

        g.setColour (juce::Colour (0xFFF5EFE6));
        g.drawText ("INPUT <", S (274, 286, 110, 16), juce::Justification::centredRight, false);

        g.setFont (juce::FontOptions (11.5f * sy).withStyle ("Bold"));
        g.drawText ("CHECK", S (165, 250, 110, 18), juce::Justification::centred, false);
    }

    // 6. Floating Precision Value Readout Pill (visible on knob hover/drag)
    if (showReadout_ && activeReadoutText_.isNotEmpty())
    {
        const auto pill = S (110, 218, 220, 22);
        g.setColour (juce::Colour (0xEE140E0A));
        g.fillRoundedRectangle (pill, 6.0f * sx);
        g.setColour (juce::Colour (0xFFF59E0B).withAlpha (0.85f));
        g.drawRoundedRectangle (pill, 6.0f * sx, 1.0f);
        g.setColour (juce::Colour (0xFFFDE68A));
        g.setFont (juce::FontOptions (11.5f * sy).withStyle ("Bold"));
        g.drawText (activeReadoutText_, pill, juce::Justification::centred, false);
    }

    // 7. Bottom Recessed Studio Trim Bar (Low Crossover Hz & Output Routing)
    {
        const auto trimBar = S (26, 718, 388, 34);
        g.setColour (juce::Colour (0xFF1A120D));
        g.fillRoundedRectangle (trimBar, 8.0f * sx);
        g.setColour (juce::Colour (0xFF4A3222));
        g.drawRoundedRectangle (trimBar, 8.0f * sx, 1.0f);

        g.setColour (juce::Colour (0xFFD6C7B2));
        g.setFont (juce::FontOptions (10.0f * sy).withStyle ("Bold"));
        g.drawText ("XOVER", S (34, 722, 48, 26), juce::Justification::centredLeft, false);
    }
}

void LowTideCE2BEditor::resized()
{
    rebuildGrainTexture (getWidth(), getHeight());

    const float sx = static_cast<float> (getWidth())  / static_cast<float> (kBaseWidth);
    const float sy = static_cast<float> (getHeight()) / static_cast<float> (kBaseHeight);

    auto S = [sx, sy] (float x, float y, float w, float h) -> juce::Rectangle<int>
    {
        return juce::Rectangle<float> (x * sx, y * sy, w * sx, h * sy).toNearestInt();
    };

    // 3 Rotary Knobs (76x76 logical diameter + tick clearance -> 108x108 bounding box)
    effectLevelKnob_.setBounds (S (51,  78, 108, 108));
    rateKnob_.setBounds        (S (166, 78, 108, 108));
    depthKnob_.setBounds       (S (281, 78, 108, 108));

    // Recessed CHECK LED with optical bloom canvas
    checkLed_.setBounds (S (180, 260, 80, 80));

    // Hinged Foot Treadle Switch
    footswitch_.setBounds (S (44, 362, 352, 330));

    // Bottom Studio Trim Controls
    crossoverSlider_.setBounds  (S (84,  724, 214, 22));
    stereoModeButton_.setBounds (S (306, 723, 100, 24));
}
