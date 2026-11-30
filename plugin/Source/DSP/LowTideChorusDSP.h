#pragma once

#include "LinkwitzRiley4.h"
#include "MN3007BBD.h"

#include <algorithm>
#include <cmath>

namespace lowtide::dsp
{

/**
 * Parameter snapshot passed from the audio processor to the DSP engine.
 * All normalized parameters use [0.0 .. 1.0] except crossoverHz [60 .. 280].
 */
struct DSPParameters
{
    double effectLevelNorm = 0.62;  // 0..1 -> Audio Logarithmic (20 dB knee)
    double rateNorm        = 0.38;  // 0..1 -> 0.15 Hz .. 6.00 Hz (40:1 exponential)
    double depthNorm       = 0.58;  // 0..1 -> Modified S-Curve -> +/-0.35 .. +/-4.80 ms
    double crossoverHz     = 120.0; // 60 Hz .. 280 Hz
    bool   bypassed        = false; // false = Engaged, true = Buffered Bypass
    bool   stereoWidening  = true;  // true = Output A (+Wet) / Output B (-Wet), false = Mono Sum
};

inline double rateNormToHz (double norm) noexcept
{
    const double clamped = std::clamp (norm, 0.0, 1.0);
    return 0.15 * std::pow (40.0, clamped);
}

inline double hzToRateNorm (double hz) noexcept
{
    const double clamped = std::clamp (hz, 0.15, 6.0);
    return std::log (clamped / 0.15) / std::log (40.0);
}

inline double depthNormToShaped (double norm) noexcept
{
    const double d = std::clamp (norm, 0.0, 1.0);
    // Modified S-Curve for fine low-depth resolution
    const double smoothstep = d * d * (3.0 - 2.0 * d);
    return 0.60 * d + 0.40 * smoothstep;
}

inline double depthNormToExcursionMs (double norm) noexcept
{
    return MN3007BBD<double>::kMinSweepMs
           + depthNormToShaped (norm) * (MN3007BBD<double>::kMaxSweepMs - MN3007BBD<double>::kMinSweepMs);
}

inline double effectLevelNormToGain (double norm) noexcept
{
    const double n = std::clamp (norm, 0.0, 1.0);
    if (n <= 0.0005)
        return 0.0;
    // Audio logarithmic taper with smooth 20 dB knee
    return std::pow (n, 1.45);
}

/**
 * LowTide CE-2B Complete Lock-Free Bass Chorus DSP Engine.
 *
 * Architecture:
 *   Input -> LR4 24 dB/oct Crossover (fc = 60..280 Hz, default 120 Hz)
 *     ├── Low Band (< fc): Locked mono sub-bass fundamental (unmodulated)
 *     └── High Band (> fc):
 *           ├── Dry High Bus
 *           └── MN3007 BBD Wet Path (NE570 warmth -> Hermite delay -> 4th-order LPF)
 *   Output Matrix:
 *     ├── Output A (L / Mono): LowMono + HighDry + (E.Level * +HighWet)
 *     └── Output B (R):        LowMono + HighDry + (E.Level * -HighWet)  [Stereo A/B]
 *                              LowMono + HighDry + (E.Level * +HighWet)  [Mono Sum]
 *
 * Zero latency (0 samples), zero heap allocations during processing.
 */
template <typename SampleType>
class LowTideChorusDSP
{
public:
    void prepare (double sampleRate)
    {
        sampleRate_ = std::max (8000.0, sampleRate);

        crossover_.prepare (sampleRate_, 120.0);
        bbd_.prepare (sampleRate_);

        levelSmoother_.prepare (sampleRate_, 0.012, SampleType (effectLevelNormToGain (0.62)));
        rateSmoother_.prepare  (sampleRate_, 0.018, SampleType (rateNormToHz (0.38)));
        depthSmoother_.prepare (sampleRate_, 0.015, SampleType (depthNormToShaped (0.58)));
        bypassSmoother_.prepare (sampleRate_, 0.010, SampleType (1)); // 1 = engaged, 0 = bypassed
        crossoverSmoother_.prepare (sampleRate_, 0.025, SampleType (120.0));
        stereoSignSmoother_.prepare (sampleRate_, 0.010, SampleType (-1));

        crossoverUpdateCounter_ = 0;
    }

    void reset() noexcept
    {
        crossover_.reset();
        bbd_.reset();
        crossoverUpdateCounter_ = 0;
    }

    void setParameters (const DSPParameters& params, bool snapImmediately = false) noexcept
    {
        const SampleType targetLevel  = static_cast<SampleType> (effectLevelNormToGain (params.effectLevelNorm));
        const SampleType targetRate   = static_cast<SampleType> (rateNormToHz (params.rateNorm));
        const SampleType targetDepth  = static_cast<SampleType> (depthNormToShaped (params.depthNorm));
        const SampleType targetBypass = params.bypassed ? SampleType (0) : SampleType (1);
        const SampleType targetFc     = static_cast<SampleType> (std::clamp (params.crossoverHz, 60.0, 280.0));
        const SampleType targetSign   = params.stereoWidening ? SampleType (-1) : SampleType (1);

        if (snapImmediately)
        {
            levelSmoother_.snapTo (targetLevel);
            rateSmoother_.snapTo (targetRate);
            depthSmoother_.snapTo (targetDepth);
            bypassSmoother_.snapTo (targetBypass);
            crossoverSmoother_.snapTo (targetFc);
            stereoSignSmoother_.snapTo (targetSign);
            crossover_.setCutoff (static_cast<double> (targetFc));
        }
        else
        {
            levelSmoother_.setTarget (targetLevel);
            rateSmoother_.setTarget (targetRate);
            depthSmoother_.setTarget (targetDepth);
            bypassSmoother_.setTarget (targetBypass);
            crossoverSmoother_.setTarget (targetFc);
            stereoSignSmoother_.setTarget (targetSign);
        }
    }

    /**
     * Process an in-place mono or stereo block.
     * @param left       Pointer to Left / Mono channel samples (required)
     * @param right      Pointer to Right channel samples (optional, nullptr for mono)
     * @param numSamples Number of samples in this block
     */
    void processBlock (SampleType* left, SampleType* right, int numSamples) noexcept
    {
        if (left == nullptr || numSamples <= 0)
            return;

        for (int n = 0; n < numSamples; ++n)
        {
            const SampleType inL = left[n];
            const SampleType inR = (right != nullptr) ? right[n] : inL;

            // Bass chorus input is summed mono before the LR4 crossover (matching Boss CE-2B mono input)
            const SampleType inMono = (right != nullptr)
                ? SampleType (0.5) * (inL + inR)
                : inL;

            // Smooth crossover cutoff update every 4 samples when ramping
            const SampleType fc = crossoverSmoother_.getNext();
            if ((crossoverUpdateCounter_++ & 3u) == 0u)
                crossover_.setCutoff (static_cast<double> (fc));

            // 1. Phase-Coherent LR4 Split
            SampleType lowBand  = SampleType (0);
            SampleType highBand = SampleType (0);
            crossover_.processSample (inMono, lowBand, highBand);

            // 2. MN3007 Analog BBD Wet Path (High Band Only)
            const double rateHz    = static_cast<double> (rateSmoother_.getNext());
            const double depthCrv  = static_cast<double> (depthSmoother_.getNext());
            const SampleType wet   = bbd_.processSample (highBand, rateHz, depthCrv);

            // 3. Equal-Power / Smooth Bypass & E. Level Blend
            const SampleType engagedMix = bypassSmoother_.getNext();
            const SampleType wetGain    = levelSmoother_.getNext() * engagedMix;
            const SampleType rightSign  = stereoSignSmoother_.getNext();

            // 4. Hardware Stereo Widening Matrix
            // Dry sum = lowBand + highBand (exact 0 dB all-pass magnitude)
            const SampleType drySum = lowBand + highBand;

            // When fully bypassed, crossfade seamlessly to true buffered dry input
            const SampleType wetOutL = drySum + wetGain * wet;
            const SampleType wetOutR = drySum + wetGain * rightSign * wet;

            // Smooth blend between unprocessed input (bypassed) and LR4+wet signal (engaged)
            left[n] = inL + engagedMix * (wetOutL - inL);
            if (right != nullptr)
                right[n] = inR + engagedMix * (wetOutR - inR);
        }
    }

    SampleType getLastLfoValue() const noexcept { return bbd_.getLastLfoValue(); }

private:
    double sampleRate_ = 48000.0;
    LinkwitzRiley4<SampleType> crossover_;
    MN3007BBD<SampleType> bbd_;

    ExponentialSmoother<SampleType> levelSmoother_;
    ExponentialSmoother<SampleType> rateSmoother_;
    ExponentialSmoother<SampleType> depthSmoother_;
    ExponentialSmoother<SampleType> bypassSmoother_;
    ExponentialSmoother<SampleType> crossoverSmoother_;
    ExponentialSmoother<SampleType> stereoSignSmoother_;

    unsigned int crossoverUpdateCounter_ = 0;
};

} // namespace lowtide::dsp
