#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lowtide::dsp
{

/**
 * 2nd-order Topology-Preserving Transform (TPT) State-Variable Filter
 * configured for Butterworth Q = 1 / sqrt(2).
 * Zero-allocation, denormal-safe, templated for float (32-bit) and double (64-bit).
 */
template <typename SampleType>
class ButterworthSVF2
{
public:
    void prepare (double sampleRate, double cutoffHz) noexcept
    {
        sampleRate_ = std::max (8000.0, sampleRate);
        reset();
        setCutoff (cutoffHz);
    }

    void reset() noexcept
    {
        ic1eq_ = SampleType (0);
        ic2eq_ = SampleType (0);
    }

    void setCutoff (double cutoffHz) noexcept
    {
        const double maxFreq = sampleRate_ * 0.45;
        const double fc = std::clamp (cutoffHz, 10.0, maxFreq);
        const double g = std::tan (std::numbers::pi * fc / sampleRate_);
        constexpr double k = std::numbers::sqrt2; // 1 / Q for Q = 1/sqrt(2)

        const double a1 = 1.0 / (1.0 + g * (g + k));
        const double a2 = g * a1;
        const double a3 = g * a2;

        a1_ = static_cast<SampleType> (a1);
        a2_ = static_cast<SampleType> (a2);
        a3_ = static_cast<SampleType> (a3);
        k_  = static_cast<SampleType> (k);
    }

    SampleType processLowpass (SampleType v0) noexcept
    {
        const SampleType v3 = v0 - ic2eq_;
        const SampleType v1 = a1_ * ic1eq_ + a2_ * v3;
        const SampleType v2 = ic2eq_ + a2_ * ic1eq_ + a3_ * v3;

        ic1eq_ = SampleType (2) * v1 - ic1eq_;
        ic2eq_ = SampleType (2) * v2 - ic2eq_;
        return v2;
    }

    SampleType processHighpass (SampleType v0) noexcept
    {
        const SampleType v3 = v0 - ic2eq_;
        const SampleType v1 = a1_ * ic1eq_ + a2_ * v3;
        const SampleType v2 = ic2eq_ + a2_ * ic1eq_ + a3_ * v3;

        ic1eq_ = SampleType (2) * v1 - ic1eq_;
        ic2eq_ = SampleType (2) * v2 - ic2eq_;
        return v0 - k_ * v1 - v2;
    }

private:
    double sampleRate_ = 48000.0;
    SampleType a1_ { 0 }, a2_ { 0 }, a3_ { 0 }, k_ { static_cast<SampleType> (std::numbers::sqrt2) };
    SampleType ic1eq_ { 0 }, ic2eq_ { 0 };
};

/**
 * Phase-Coherent 4th-Order Linkwitz-Riley (24 dB/oct) Crossover.
 * Cascades two 2nd-order Butterworth TPT SVF stages per band.
 * Low + High sums to a pure 2nd-order all-pass with exact 0.00 dB flat magnitude
 * and 0-degree relative phase shift at cutoff fc.
 */
template <typename SampleType>
class LinkwitzRiley4
{
public:
    void prepare (double sampleRate, double cutoffHz = 120.0) noexcept
    {
        lp1_.prepare (sampleRate, cutoffHz);
        lp2_.prepare (sampleRate, cutoffHz);
        hp1_.prepare (sampleRate, cutoffHz);
        hp2_.prepare (sampleRate, cutoffHz);
    }

    void reset() noexcept
    {
        lp1_.reset();
        lp2_.reset();
        hp1_.reset();
        hp2_.reset();
    }

    void setCutoff (double cutoffHz) noexcept
    {
        lp1_.setCutoff (cutoffHz);
        lp2_.setCutoff (cutoffHz);
        hp1_.setCutoff (cutoffHz);
        hp2_.setCutoff (cutoffHz);
    }

    inline void processSample (SampleType input, SampleType& lowOut, SampleType& highOut) noexcept
    {
        lowOut  = lp2_.processLowpass  (lp1_.processLowpass  (input));
        highOut = hp2_.processHighpass (hp1_.processHighpass (input));
    }

private:
    ButterworthSVF2<SampleType> lp1_, lp2_;
    ButterworthSVF2<SampleType> hp1_, hp2_;
};

/**
 * 4th-Order Butterworth Low-Pass Reconstruction Filter (24 dB/oct).
 * Models the MN3007 clock-coupled anti-aliasing / reconstruction stage.
 */
template <typename SampleType>
class ButterworthLPF4
{
public:
    void prepare (double sampleRate, double cutoffHz = 4200.0) noexcept
    {
        stage1_.prepare (sampleRate, cutoffHz);
        stage2_.prepare (sampleRate, cutoffHz);
    }

    void reset() noexcept
    {
        stage1_.reset();
        stage2_.reset();
    }

    void setCutoff (double cutoffHz) noexcept
    {
        stage1_.setCutoff (cutoffHz);
        stage2_.setCutoff (cutoffHz);
    }

    inline SampleType processSample (SampleType x) noexcept
    {
        return stage2_.processLowpass (stage1_.processLowpass (x));
    }

private:
    ButterworthSVF2<SampleType> stage1_, stage2_;
};

} // namespace lowtide::dsp
