#pragma once

#include "LinkwitzRiley4.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace lowtide::dsp
{

/**
 * One-pole exponential smoother for zipper-free real-time automation.
 */
template <typename SampleType>
class ExponentialSmoother
{
public:
    void prepare (double sampleRate, double timeSeconds, SampleType initialValue = SampleType (0)) noexcept
    {
        sampleRate_ = std::max (8000.0, sampleRate);
        setTimeSeconds (timeSeconds);
        current_ = initialValue;
        target_  = initialValue;
    }

    void setTimeSeconds (double timeSeconds) noexcept
    {
        if (timeSeconds <= 0.0)
        {
            coeff_ = SampleType (1);
        }
        else
        {
            const double samples = timeSeconds * sampleRate_;
            coeff_ = static_cast<SampleType> (1.0 - std::exp (-1.0 / std::max (1.0, samples)));
        }
    }

    void setTarget (SampleType target) noexcept { target_ = target; }

    void snapTo (SampleType value) noexcept
    {
        current_ = value;
        target_  = value;
    }

    inline SampleType getNext() noexcept
    {
        current_ += coeff_ * (target_ - current_);
        return current_;
    }

    SampleType getCurrent() const noexcept { return current_; }

private:
    double sampleRate_ = 48000.0;
    SampleType coeff_   { 1 };
    SampleType current_ { 0 };
    SampleType target_  { 0 };
};

/**
 * MN3007 1024-Stage Analog Bucket-Brigade Device (BBD) Emulation.
 *
 * Includes:
 * - NE570 compander & JFET asymmetric harmonic warmth + DC blocker
 * - 4-point 3rd-order Hermite fractional delay line (zero-allocation ring buffer)
 * - Boss capacitor-rounded triangle LFO (0.15 Hz to 6.00 Hz)
 * - Clock-coupled 4th-order Butterworth reconstruction LPF (3.7 kHz - 5.1 kHz dynamic)
 */
template <typename SampleType>
class MN3007BBD
{
public:
    static constexpr double kNominalDelayMs = 6.8;
    static constexpr double kMinSweepMs     = 0.35;
    static constexpr double kMaxSweepMs     = 4.80;
    static constexpr double kMaxBufferMs    = 32.0;

    void prepare (double sampleRate)
    {
        sampleRate_ = std::max (8000.0, sampleRate);

        const std::size_t requiredSamples = static_cast<std::size_t> (
            std::ceil (sampleRate_ * (kMaxBufferMs * 0.001))) + 16;

        std::size_t pow2Size = 64;
        while (pow2Size < requiredSamples)
            pow2Size <<= 1;

        delayBuffer_.assign (pow2Size, SampleType (0));
        bufferMask_ = pow2Size - 1;
        writeIndex_ = 0;

        reconstructFilter_.prepare (sampleRate_, 4400.0);
        dcBlockerCoeff_ = static_cast<SampleType> (std::exp (-2.0 * std::numbers::pi * 12.0 / sampleRate_));
        reset();
    }

    void reset() noexcept
    {
        std::fill (delayBuffer_.begin(), delayBuffer_.end(), SampleType (0));
        writeIndex_ = 0;
        lfoPhase_ = 0.0;
        lastLfoValue_ = SampleType (0);
        dcPrevIn_  = SampleType (0);
        dcPrevOut_ = SampleType (0);
        filterUpdateCounter_ = 0;
        reconstructFilter_.reset();
    }

    /**
     * Process a single high-band sample through the MN3007 BBD wet path.
     * @param highBandIn  High-passed signal (> crossover_hz)
     * @param rateHz      Smoothed LFO frequency in Hz [0.15 .. 6.00]
     * @param depthCurve  Smoothed shaped depth in [0.0 .. 1.0]
     */
    inline SampleType processSample (SampleType highBandIn, double rateHz, double depthCurve) noexcept
    {
        // 1. NE570 Compander & JFET Asymmetric Warmth (High Band Only)
        const SampleType asym = highBandIn + SampleType (0.08) * highBandIn * highBandIn;
        const SampleType shaped = std::tanh (asym * SampleType (1.42)) * SampleType (0.78);

        // Gentle 12 Hz DC blocker removes even-order quadratic DC bias
        const SampleType driven = shaped - dcPrevIn_ + dcBlockerCoeff_ * dcPrevOut_;
        dcPrevIn_  = shaped;
        dcPrevOut_ = driven;

        // 2. Boss Capacitor-Rounded Triangle LFO
        lfoPhase_ += rateHz / sampleRate_;
        if (lfoPhase_ >= 1.0)
            lfoPhase_ -= std::floor (lfoPhase_);

        // Triangle in [-1, +1], softly rounded at the turnaround apex
        const double rawTri = 1.0 - 4.0 * std::abs (lfoPhase_ - 0.5);
        constexpr double kRoundGain = 1.65;
        static const double kInvTanhRound = 1.0 / std::tanh (kRoundGain);
        const double lfo = std::tanh (rawTri * kRoundGain) * kInvTanhRound;
        lastLfoValue_ = static_cast<SampleType> (lfo);

        // 3. Variable-Clock MN3007 Delay Sweep (6.8 ms +/- 0.35..4.80 ms)
        const double excursionMs = kMinSweepMs + depthCurve * (kMaxSweepMs - kMinSweepMs);
        const double delayMs = std::clamp (kNominalDelayMs + lfo * excursionMs, 1.0, kMaxBufferMs - 2.0);
        const double delaySamples = delayMs * 0.001 * sampleRate_;

        // Write into circular buffer
        delayBuffer_[writeIndex_] = driven;

        // Read with 4-point 3rd-order Hermite fractional interpolation
        const SampleType bbdRaw = readHermite (delaySamples);

        writeIndex_ = (writeIndex_ + 1) & bufferMask_;

        // 4. Clock-Coupled 4th-Order Butterworth Reconstruction LPF (3.7 kHz - 5.1 kHz)
        // Update filter coefficients every 8 samples for minimal CPU overhead while staying smooth
        if ((filterUpdateCounter_++ & 7u) == 0u)
        {
            // Longer delay = lower MN3007 clock = darker, creamier cutoff
            const double normalizedDelay = std::clamp ((delayMs - 2.0) / 9.6, 0.0, 1.0);
            const double cutoffHz = 5100.0 - normalizedDelay * 1400.0;
            reconstructFilter_.setCutoff (cutoffHz);
        }

        return reconstructFilter_.processSample (bbdRaw);
    }

    SampleType getLastLfoValue() const noexcept { return lastLfoValue_; }

private:
    inline SampleType readHermite (double delaySamples) const noexcept
    {
        const double readPos = static_cast<double> (writeIndex_) - delaySamples;
        const std::ptrdiff_t idx0 = static_cast<std::ptrdiff_t> (std::floor (readPos));
        const SampleType frac = static_cast<SampleType> (readPos - static_cast<double> (idx0));

        const std::size_t mask = bufferMask_;
        const SampleType ym1 = delayBuffer_[static_cast<std::size_t> (idx0 - 1) & mask];
        const SampleType y0  = delayBuffer_[static_cast<std::size_t> (idx0)     & mask];
        const SampleType y1  = delayBuffer_[static_cast<std::size_t> (idx0 + 1) & mask];
        const SampleType y2  = delayBuffer_[static_cast<std::size_t> (idx0 + 2) & mask];

        const SampleType c0 = y0;
        const SampleType c1 = SampleType (0.5) * (y1 - ym1);
        const SampleType c2 = ym1 - SampleType (2.5) * y0 + SampleType (2.0) * y1 - SampleType (0.5) * y2;
        const SampleType c3 = SampleType (0.5) * (y2 - ym1) + SampleType (1.5) * (y0 - y1);

        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    double sampleRate_ = 48000.0;
    std::vector<SampleType> delayBuffer_;
    std::size_t bufferMask_ = 0;
    std::size_t writeIndex_ = 0;

    double lfoPhase_ = 0.0;
    SampleType lastLfoValue_ { 0 };

    SampleType dcBlockerCoeff_ { static_cast<SampleType> (0.998) };
    SampleType dcPrevIn_  { 0 };
    SampleType dcPrevOut_ { 0 };

    unsigned int filterUpdateCounter_ = 0;
    ButterworthLPF4<SampleType> reconstructFilter_;
};

} // namespace lowtide::dsp
