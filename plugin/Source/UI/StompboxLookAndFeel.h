#pragma once

#include <JuceHeader.h>
#include <cmath>

namespace lowtide::ui
{

class StompboxLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    StompboxLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xFFF5EFE6));
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float> (
            static_cast<float> (x), static_cast<float> (y),
            static_cast<float> (width), static_cast<float> (height));

        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float outerR = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.48f;
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // 1. Calibrated 11-tick radial scale around knob (-135 deg to +135 deg)
        for (int i = 0; i < 11; ++i)
        {
            const float tickNorm = static_cast<float> (i) / 10.0f;
            const float tickAngle = rotaryStartAngle + tickNorm * (rotaryEndAngle - rotaryStartAngle);
            const bool major = (i == 0 || i == 5 || i == 10);

            const float rInner = outerR * 0.80f;
            const float rOuter = outerR * (major ? 0.96f : 0.90f);

            const float sx = cx + std::sin (tickAngle) * rInner;
            const float sy = cy - std::cos (tickAngle) * rInner;
            const float ex = cx + std::sin (tickAngle) * rOuter;
            const float ey = cy - std::cos (tickAngle) * rOuter;

            g.setColour (juce::Colour (0xFFF3ECE1).withAlpha (major ? 0.86f : 0.44f));
            g.drawLine (sx, sy, ex, ey, major ? 1.6f : 1.0f);
        }

        // 2. Focus / Hover precision ring
        if (slider.isMouseOverOrDragging() || slider.hasKeyboardFocus (true))
        {
            g.setColour (juce::Colour (0xFFF59E0B).withAlpha (0.68f));
            juce::Path ring;
            ring.addEllipse (cx - outerR * 0.98f, cy - outerR * 0.98f, outerR * 1.96f, outerR * 1.96f);
            const float dashLengths[2] = { 3.5f, 3.5f };
            juce::PathStrokeType stroke (1.4f);
            juce::Path dashed;
            stroke.createDashedStroke (dashed, ring, dashLengths, 2);
            g.fillPath (dashed);
        }

        const float knobR = outerR * 0.70f;

        // 3. Grounded 35-degree studio drop shadow
        {
            juce::ColourGradient shadowGrad (
                juce::Colour (0xCC060402), cx + knobR * 0.14f, cy + knobR * 0.24f,
                juce::Colours::transparentBlack, cx + knobR * 0.14f + knobR * 1.25f, cy + knobR * 0.24f + knobR * 1.25f,
                true);
            g.setGradientFill (shadowGrad);
            g.fillEllipse (cx - knobR * 1.05f + knobR * 0.12f,
                           cy - knobR * 1.05f + knobR * 0.22f,
                           knobR * 2.25f, knobR * 2.25f);
        }

        // 4. Base contact skirt ring
        g.setColour (juce::Colour (0xFF0B0C0E));
        g.fillEllipse (cx - knobR * 1.05f, cy - knobR * 1.05f, knobR * 2.10f, knobR * 2.10f);

        // 5. 24-Flute Knurled Obsidian Skirt
        {
            juce::ColourGradient skirtGrad (
                juce::Colour (0xFF3A3F4A), cx - knobR * 0.35f, cy - knobR * 0.35f,
                juce::Colour (0xFF0D0F12), cx + knobR, cy + knobR,
                true);
            g.setGradientFill (skirtGrad);
            g.fillEllipse (cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

            g.setColour (juce::Colour (0xFF475569).withAlpha (0.45f));
            for (int f = 0; f < 24; ++f)
            {
                const float fAngle = angle + static_cast<float> (f) * (juce::MathConstants<float>::twoPi / 24.0f);
                const float r1 = knobR * 0.74f;
                const float r2 = knobR * 0.98f;
                g.drawLine (cx + std::sin (fAngle) * r1, cy - std::cos (fAngle) * r1,
                            cx + std::sin (fAngle) * r2, cy - std::cos (fAngle) * r2,
                            1.6f);
            }
        }

        // 6. Inner Machined Chamfer Ring
        const float chamferR = knobR * 0.73f;
        g.setColour (juce::Colour (0xFF121418));
        g.fillEllipse (cx - chamferR, cy - chamferR, chamferR * 2.0f, chamferR * 2.0f);
        g.setColour (juce::Colour (0xFF334155));
        g.drawEllipse (cx - chamferR, cy - chamferR, chamferR * 2.0f, chamferR * 2.0f, 1.0f);

        // 7. Spun Brushed-Aluminum Top Cap
        const float capR = knobR * 0.64f;
        {
            juce::ColourGradient capGrad (
                juce::Colour (0xFFF1F5F9), cx - capR * 0.32f, cy - capR * 0.35f,
                juce::Colour (0xFF475569), cx + capR * 0.9f, cy + capR * 0.9f,
                true);
            capGrad.addColour (0.40, juce::Colour (0xFFCBD5E1));
            capGrad.addColour (0.74, juce::Colour (0xFF8592A4));
            g.setGradientFill (capGrad);
            g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

            g.setColour (juce::Colour (0xFFE2E8F0).withAlpha (0.65f));
            g.drawEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.9f);

            // Subtle spun lathe concentric grooves
            g.setColour (juce::Colour (0xFF64748B).withAlpha (0.24f));
            g.drawEllipse (cx - capR * 0.68f, cy - capR * 0.68f, capR * 1.36f, capR * 1.36f, 0.65f);
            g.drawEllipse (cx - capR * 0.38f, cy - capR * 0.38f, capR * 0.76f, capR * 0.76f, 0.60f);
        }

        // 8. Signature Engraved White Silkscreen Pointer Line
        {
            const float pInner = knobR * 0.24f;
            const float pOuter = knobR * 0.92f;
            const float px1 = cx + std::sin (angle) * pInner;
            const float py1 = cy - std::cos (angle) * pInner;
            const float px2 = cx + std::sin (angle) * pOuter;
            const float py2 = cy - std::cos (angle) * pOuter;

            juce::Path pointer;
            pointer.startNewSubPath (px1, py1);
            pointer.lineTo (px2, py2);

            g.setColour (juce::Colours::white);
            g.strokePath (pointer, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
};

} // namespace lowtide::ui
