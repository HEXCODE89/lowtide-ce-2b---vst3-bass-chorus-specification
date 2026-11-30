#pragma once

#include <JuceHeader.h>
#include "DSP/LowTideChorusDSP.h"

#include <array>
#include <cmath>

namespace lowtide::params
{

inline constexpr const char* kBypassId      = "bypass";
inline constexpr const char* kEffectLevelId = "effect_level";
inline constexpr const char* kRateId        = "rate";
inline constexpr const char* kDepthId       = "depth";
inline constexpr const char* kCrossoverHzId = "crossover_hz";
inline constexpr const char* kStereoModeId  = "stereo_mode";

inline constexpr float kDefaultEffectLevel = 0.62f; // 62% (-4.2 dB)
inline constexpr float kDefaultRateNorm    = 0.4915f; // ~0.92 Hz on 0.15..6.00 Hz 40:1 log scale (0.15 * 40^0.4915 = 0.92 Hz)
inline constexpr float kDefaultDepth       = 0.58f; // 58% (+/- 2.93 ms)
inline constexpr float kDefaultCrossoverHz = 120.0f;

struct FactoryPreset
{
    const char* name;
    float effectLevel;
    float rateNorm;
    float depth;
    float crossoverHz;
    bool  stereoWidening;
};

inline constexpr std::array<FactoryPreset, 6> kFactoryPresets {{
    { "Classic CE-2B",        0.62f, 0.4915f, 0.58f, 120.0f, true  },
    { "Post-Punk Shimmer",    0.76f, 0.62f,   0.72f, 135.0f, true  },
    { "Sub-Locked Studio",    0.48f, 0.36f,   0.45f, 150.0f, true  },
    { "Fretless Liquid",      0.72f, 0.28f,   0.82f, 100.0f, true  },
    { "5-String Low B Safe",  0.65f, 0.45f,   0.60f, 165.0f, true  },
    { "80s Slap Wide",        0.58f, 0.54f,   0.52f, 180.0f, true  },
}};

inline juce::String formatEffectLevel (float norm, int)
{
    const double gain = lowtide::dsp::effectLevelNormToGain (static_cast<double> (norm));
    const int pct = juce::roundToInt (norm * 100.0f);
    if (gain <= 0.0005)
        return juce::String (pct) + "% (-inf dB)";
    const double db = 20.0 * std::log10 (gain);
    return juce::String (pct) + "% (" + juce::String (db, 1) + " dB)";
}

inline juce::String formatRate (float norm, int)
{
    const double hz = lowtide::dsp::rateNormToHz (static_cast<double> (norm));
    return juce::String (hz, 2) + " Hz";
}

inline juce::String formatDepth (float norm, int)
{
    const int pct = juce::roundToInt (norm * 100.0f);
    const double ms = lowtide::dsp::depthNormToExcursionMs (static_cast<double> (norm));
    return juce::String (pct) + "% (+/-" + juce::String (ms, 2) + " ms)";
}

inline juce::String formatCrossover (float hz, int)
{
    return juce::String (juce::roundToInt (hz)) + " Hz";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.reserve (6);

    // 0x0000 — Bypass (Footswitch), exposed as VST3 kIsBypass via getBypassParameter()
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { kBypassId, 1 },
        "Bypass",
        false,
        juce::AudioParameterBoolAttributes {}
            .withStringFromValueFunction ([] (bool v, int) { return v ? "Bypassed" : "Engaged"; })
            .withValueFromStringFunction ([] (const juce::String& s) {
                return s.equalsIgnoreCase ("bypassed") || s.equalsIgnoreCase ("true") || s == "1";
            })));

    // 0x0001 — E. Level (0..100%)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kEffectLevelId, 1 },
        "E. Level",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        kDefaultEffectLevel,
        juce::AudioParameterFloatAttributes {}
            .withStringFromValueFunction (formatEffectLevel)));

    // 0x0002 — Rate (0.15 Hz .. 6.00 Hz, 40:1 exponential taper)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kRateId, 1 },
        "Rate",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        kDefaultRateNorm,
        juce::AudioParameterFloatAttributes {}
            .withStringFromValueFunction (formatRate)));

    // 0x0003 — Depth (0..100% -> +/-0.35 .. +/-4.80 ms)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kDepthId, 1 },
        "Depth",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        kDefaultDepth,
        juce::AudioParameterFloatAttributes {}
            .withStringFromValueFunction (formatDepth)));

    // 0x0004 — Low Crossover Trim (60 Hz .. 280 Hz, logarithmic skew)
    juce::NormalisableRange<float> xoverRange (60.0f, 280.0f, 1.0f);
    xoverRange.setSkewForCentre (120.0f);
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kCrossoverHzId, 1 },
        "Low Crossover",
        xoverRange,
        kDefaultCrossoverHz,
        juce::AudioParameterFloatAttributes {}
            .withStringFromValueFunction (formatCrossover)));

    // 0x0005 — Output Routing (Stereo A/B Inverted vs Mono Sum)
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kStereoModeId, 1 },
        "Output Routing",
        juce::StringArray { "Stereo A/B (Inv)", "Mono Sum" },
        0));

    return { params.begin(), params.end() };
}

} // namespace lowtide::params
