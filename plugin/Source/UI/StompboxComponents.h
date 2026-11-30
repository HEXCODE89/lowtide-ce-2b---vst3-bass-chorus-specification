#pragma once

#include <JuceHeader.h>
#include <functional>

namespace lowtide::ui
{

/**
 * Tactile Boss-style rotary knob with 200 px vertical drag throw,
 * Shift/Ctrl 10x fine precision, double-click reset, and hover callback.
 */
class StompboxKnob final : public juce::Slider
{
public:
    StompboxKnob (const juce::String& labelText, double defaultVal)
        : labelText_ (labelText)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (juce::degreesToRadians (-135.0f),
                             juce::degreesToRadians (135.0f),
                             true);
        setMouseDragSensitivity (200);
        setDoubleClickReturnValue (true, defaultVal);
        setScrollWheelEnabled (true);
        setWantsKeyboardFocus (true);
        setTitle (labelText);
    }

    std::function<void (bool)> onHoverOrDragChanged;

    void mouseEnter (const juce::MouseEvent& e) override
    {
        juce::Slider::mouseEnter (e);
        if (onHoverOrDragChanged) onHoverOrDragChanged (true);
    }

    void mouseExit (const juce::MouseEvent& e) override
    {
        juce::Slider::mouseExit (e);
        if (! isMouseButtonDown() && onHoverOrDragChanged)
            onHoverOrDragChanged (false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity (e.mods.isShiftDown() || e.mods.isCommandDown() ? 1400 : 200);
        juce::Slider::mouseDown (e);
        if (onHoverOrDragChanged) onHoverOrDragChanged (true);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        juce::Slider::mouseUp (e);
        setMouseDragSensitivity (200);
        if (! isMouseOver() && onHoverOrDragChanged)
            onHoverOrDragChanged (false);
    }

    const juce::String& getLabelText() const noexcept { return labelText_; }

private:
    juce::String labelText_;
};

/**
 * Recessed Chrome-Bezel Red CHECK Indicator LED with multi-stop optical bloom
 * and live LFO rail breathing modulation.
 */
class CheckLedComponent final : public juce::Component
{
public:
    CheckLedComponent() { setInterceptsMouseClicks (false, false); }

    void setLedState (bool engaged, float lfoValue) noexcept
    {
        const float breath = engaged ? (0.88f + 0.12f * lfoValue) : 0.0f;
        if (engaged_ != engaged || std::abs (breath_ - breath) > 0.005f)
        {
            engaged_ = engaged;
            breath_  = breath;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float unit = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

        // Active optical bloom halo
        if (engaged_)
        {
            const float bloomR = unit * 0.96f;
            juce::ColourGradient bloom (
                juce::Colour (0xFFEF4444).withAlpha (0.85f * breath_), cx, cy,
                juce::Colour (0xFFDC2626).withAlpha (0.0f), cx + bloomR, cy,
                true);
            bloom.addColour (0.42, juce::Colour (0xFFDC2626).withAlpha (0.32f * breath_));
            g.setGradientFill (bloom);
            g.fillEllipse (cx - bloomR, cy - bloomR, bloomR * 2.0f, bloomR * 2.0f);
        }

        // Recessed chrome bezel
        const float outerBezel = unit * 0.42f;
        const float midBezel   = unit * 0.34f;
        const float innerWell  = unit * 0.27f;
        const float lensR      = unit * 0.24f;

        g.setColour (juce::Colour (0xFF1C1410));
        g.fillEllipse (cx - outerBezel, cy - outerBezel, outerBezel * 2.0f, outerBezel * 2.0f);
        g.setColour (juce::Colour (0xFF9A7659).withAlpha (0.38f));
        g.drawEllipse (cx - outerBezel, cy - outerBezel, outerBezel * 2.0f, outerBezel * 2.0f, 1.0f);

        juce::ColourGradient chrome (
            juce::Colour (0xFFE2E8F0), cx, cy - midBezel,
            juce::Colour (0xFF334155), cx, cy + midBezel,
            false);
        g.setGradientFill (chrome);
        g.fillEllipse (cx - midBezel, cy - midBezel, midBezel * 2.0f, midBezel * 2.0f);

        g.setColour (juce::Colour (0xFF110404));
        g.fillEllipse (cx - innerWell, cy - innerWell, innerWell * 2.0f, innerWell * 2.0f);

        // Ruby polycarbonate LED dome
        if (engaged_)
        {
            juce::ColourGradient core (
                juce::Colour (0xFFFFF1F2), cx - lensR * 0.2f, cy - lensR * 0.25f,
                juce::Colour (0xFF7F1D1D), cx + lensR, cy + lensR,
                true);
            core.addColour (0.28, juce::Colour (0xFFFF5252));
            core.addColour (0.64, juce::Colour (0xFFDC2626));
            g.setGradientFill (core);
        }
        else
        {
            juce::ColourGradient offGlass (
                juce::Colour (0xFF7F1D1D), cx - lensR * 0.25f, cy - lensR * 0.25f,
                juce::Colour (0xFF1C0404), cx + lensR, cy + lensR,
                true);
            offGlass.addColour (0.48, juce::Colour (0xFF450A0A));
            g.setGradientFill (offGlass);
        }
        g.fillEllipse (cx - lensR, cy - lensR, lensR * 2.0f, lensR * 2.0f);

        // Overhead specular glass glint
        g.setColour (juce::Colours::white.withAlpha (engaged_ ? 0.78f : 0.28f));
        g.fillEllipse (cx - lensR * 0.45f, cy - lensR * 0.48f, lensR * 0.62f, lensR * 0.38f);
    }

private:
    bool  engaged_ = true;
    float breath_  = 1.0f;
};

/**
 * Hinged Vulcanized Rubber Foot Treadle with knurled thumbscrew and physical
 * spring-loaded depression animation.
 */
class FootswitchTreadleComponent final : public juce::Component
{
public:
    FootswitchTreadleComponent()
    {
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTitle ("Bass Chorus Footswitch");
    }

    std::function<void()> onToggleBypass;

    void setEngaged (bool engaged) noexcept
    {
        if (engaged_ != engaged)
        {
            engaged_ = engaged;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        pressed_ = true;
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool wasPressed = pressed_;
        pressed_ = false;
        repaint();
        if (wasPressed && getLocalBounds().contains (e.getPosition()) && onToggleBypass)
            onToggleBypass();
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (pressed_)
        {
            pressed_ = false;
            repaint();
        }
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
        {
            if (onToggleBypass)
                onToggleBypass();
            return true;
        }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        const auto full = getLocalBounds().toFloat();
        const float w = full.getWidth();
        const float h = full.getHeight();

        // Recessed hinge well
        g.setColour (juce::Colour (0xFF23160E));
        g.fillRoundedRectangle (full, 14.0f);

        const float yShift = pressed_ ? 3.5f : 0.0f;
        const auto plate = full.reduced (4.0f, 4.0f).withTrimmedBottom (10.0f).translated (0.0f, yShift);

        // Drop shadow under moving treadle
        g.setColour (juce::Colour (0xBB050302));
        g.fillRoundedRectangle (plate.translated (0.0f, pressed_ ? 2.0f : 6.0f), 12.0f);

        // Cast bronze treadle lip
        {
            juce::ColourGradient lipGrad (
                juce::Colour (0xFF76553D), plate.getX(), plate.getY(),
                juce::Colour (0xFF342216), plate.getX(), plate.getBottom(),
                false);
            lipGrad.addColour (0.45, juce::Colour (0xFF563C29));
            g.setGradientFill (lipGrad);
            g.fillRoundedRectangle (plate, 12.0f);

            g.setColour (juce::Colour (0xFF9C775B).withAlpha (0.45f));
            g.drawRoundedRectangle (plate, 12.0f, 1.4f);
        }

        // Vulcanized ribbed charcoal rubber pad
        const auto rubber = plate.reduced (10.0f, 10.0f).withTrimmedBottom (26.0f);
        {
            juce::ColourGradient padGrad (
                juce::Colour (0xFF262930), rubber.getX(), rubber.getY(),
                juce::Colour (0xFF101216), rubber.getX(), rubber.getBottom(),
                false);
            padGrad.addColour (0.20, juce::Colour (0xFF1B1E23));
            g.setGradientFill (padGrad);
            g.fillRoundedRectangle (rubber, 9.0f);

            g.setColour (juce::Colour (0xFF090A0D));
            g.drawRoundedRectangle (rubber, 9.0f, 2.0f);
        }

        // Upper & lower traction grooves
        g.setColour (juce::Colour (0xFF2E333D));
        const float grooveX1 = rubber.getX() + 14.0f;
        const float grooveX2 = rubber.getRight() - 14.0f;
        for (int i = 0; i < 5; ++i)
        {
            const float uy = rubber.getY() + 14.0f + static_cast<float> (i) * (rubber.getHeight() * 0.038f);
            const float ly = rubber.getBottom() - 14.0f - static_cast<float> (i) * (rubber.getHeight() * 0.038f);
            g.drawLine (grooveX1, uy, grooveX2, uy, 2.0f);
            g.drawLine (grooveX1, ly, grooveX2, ly, 2.0f);
        }

        // Central recessed rubber nameplate
        const auto nameplate = rubber.withSizeKeepingCentre (rubber.getWidth() * 0.88f, rubber.getHeight() * 0.42f);
        g.setColour (juce::Colour (0xFF14161B));
        g.fillRoundedRectangle (nameplate, 5.0f);
        g.setColour (juce::Colour (0xFF2C313B));
        g.drawRoundedRectangle (nameplate, 5.0f, 1.2f);

        g.setColour (juce::Colour (0xFFE8DFD1));
        g.setFont (juce::FontOptions (nameplate.getHeight() * 0.30f).withStyle ("Bold"));
        g.drawText ("Bass Chorus",
                    nameplate.withTrimmedBottom (nameplate.getHeight() * 0.42f),
                    juce::Justification::centred, false);

        g.setColour (juce::Colour (0xFF8C6549).withAlpha (0.68f));
        const float ruleY = nameplate.getCentreY() + nameplate.getHeight() * 0.05f;
        g.drawLine (nameplate.getX() + 24.0f, ruleY, nameplate.getRight() - 24.0f, ruleY, 1.2f);

        g.setColour (juce::Colour (0xFFA8A29E));
        g.setFont (juce::FontOptions (nameplate.getHeight() * 0.145f).withStyle ("Bold"));
        g.drawText ("LOWTIDE CE-2B  |  MN3007 BBD",
                    nameplate.withTrimmedTop (nameplate.getHeight() * 0.54f),
                    juce::Justification::centred, false);

        // Status silkscreen below rubber pad
        g.setColour (juce::Colour (0xFFE6D8C5).withAlpha (0.62f));
        g.setFont (juce::FontOptions (juce::jmax (9.0f, h * 0.033f)));
        const juce::String statusText = engaged_
            ? "EFFECT ENGAGED - CLICK TO BYPASS"
            : "BUFFERED BYPASS - CLICK TO ENGAGE";
        g.drawText (statusText,
                    juce::Rectangle<float> (plate.getX(), rubber.getBottom() + 4.0f, plate.getWidth(), 18.0f),
                    juce::Justification::centred, false);

        // Signature silver knurled thumbscrew at bottom center
        const float screwW = w * 0.125f;
        const float screwH = 18.0f;
        const auto screw = juce::Rectangle<float> (
            plate.getCentreX() - screwW * 0.5f,
            plate.getBottom() - screwH * 0.45f,
            screwW, screwH);

        juce::ColourGradient screwGrad (
            juce::Colour (0xFF475569), screw.getX(), screw.getY(),
            juce::Colour (0xFF334155), screw.getRight(), screw.getY(),
            false);
        screwGrad.addColour (0.25, juce::Colour (0xFFCBD5E1));
        screwGrad.addColour (0.50, juce::Colour (0xFFF8FAFC));
        screwGrad.addColour (0.76, juce::Colour (0xFF64748B));
        g.setGradientFill (screwGrad);
        g.fillRoundedRectangle (screw, 4.0f);
        g.setColour (juce::Colour (0xFF0F172A));
        g.drawRoundedRectangle (screw, 4.0f, 1.0f);

        g.setColour (juce::Colour (0xFF1E293B).withAlpha (0.48f));
        for (int k = 1; k <= 7; ++k)
        {
            const float kx = screw.getX() + screw.getWidth() * (static_cast<float> (k) / 8.0f);
            g.drawLine (kx, screw.getY() + 2.0f, kx, screw.getBottom() - 2.0f, 1.0f);
        }
    }

private:
    bool engaged_ = true;
    bool pressed_ = false;
};

} // namespace lowtide::ui
