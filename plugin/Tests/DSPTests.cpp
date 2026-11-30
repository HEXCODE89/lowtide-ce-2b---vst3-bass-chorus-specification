#include "DSP/LowTideChorusDSP.h"

#include <cmath>
#include <iostream>
#include <numbers>
#include <string>
#include <vector>

namespace
{

int gFailures = 0;

void expect (bool condition, const std::string& label, const std::string& detail = {})
{
    if (condition)
    {
        std::cout << "[PASS] " << label << (detail.empty() ? "" : " — " + detail) << '\n';
    }
    else
    {
        ++gFailures;
        std::cerr << "[FAIL] " << label << (detail.empty() ? "" : " — " + detail) << '\n';
    }
}

double rmsDb (const std::vector<double>& buf, std::size_t startIdx = 0)
{
    double sumSq = 0.0;
    const std::size_t count = buf.size() - startIdx;
    for (std::size_t i = startIdx; i < buf.size(); ++i)
        sumSq += buf[i] * buf[i];
    const double rms = std::sqrt (sumSq / static_cast<double> (std::max<std::size_t> (1, count)));
    return 20.0 * std::log10 (std::max (rms, 1e-12));
}

double correlation (const std::vector<double>& a, const std::vector<double>& b, std::size_t startIdx = 0)
{
    double dot = 0.0, magA = 0.0, magB = 0.0;
    for (std::size_t i = startIdx; i < a.size(); ++i)
    {
        dot  += a[i] * b[i];
        magA += a[i] * a[i];
        magB += b[i] * b[i];
    }
    const double denom = std::sqrt (magA * magB);
    return denom > 1e-12 ? (dot / denom) : 0.0;
}

// QA-01: Sub-Bass Phase Integrity (41.2 Hz E1 and 30.9 Hz B0)
void testSubBassPhaseIntegrity()
{
    constexpr double sr = 48000.0;
    constexpr int totalSamples = 48000; // 1.0 second
    constexpr int settleSamples = 12000;

    for (double freqHz : { 30.87, 41.20 })
    {
        lowtide::dsp::LowTideChorusDSP<double> dsp;
        dsp.prepare (sr);

        lowtide::dsp::DSPParameters p;
        p.effectLevelNorm = 1.0; // Max chorus wet level to stress-test sub-bass isolation
        p.rateNorm        = 0.65;
        p.depthNorm       = 1.0;
        p.crossoverHz     = 120.0;
        p.bypassed        = false;
        p.stereoWidening  = true;
        dsp.setParameters (p, true);

        std::vector<double> inBuf (totalSamples), left (totalSamples), right (totalSamples), monoSum (totalSamples);
        for (int n = 0; n < totalSamples; ++n)
        {
            const double s = 0.5 * std::sin (2.0 * std::numbers::pi * freqHz * static_cast<double> (n) / sr);
            inBuf[n] = s;
            left[n]  = s;
            right[n] = s;
        }

        dsp.processBlock (left.data(), right.data(), totalSamples);

        for (int n = 0; n < totalSamples; ++n)
            monoSum[n] = 0.5 * (left[n] + right[n]);

        const double corr = correlation (left, right, settleSamples);
        const double diffDb = std::abs (rmsDb (monoSum, settleSamples) - rmsDb (inBuf, settleSamples));

        expect (corr > 0.985,
                "QA-01 Sub-bass L/R correlation @ " + std::to_string (freqHz) + " Hz",
                "corr=" + std::to_string (corr));
        expect (diffDb < 0.05,
                "QA-01 Sub-bass mono-sum cancellation @ " + std::to_string (freqHz) + " Hz",
                "delta=" + std::to_string (diffDb) + " dB");
    }
}

// QA-02: Dry Calibration & LR4 All-Pass Flatness at 48 kHz and 96 kHz + True Bypass Null
void testDryCalibrationAndBypassNull()
{
    for (double sr : { 48000.0, 96000.0 })
    {
        constexpr int totalSamples = 48000;
        constexpr int settleSamples = 16000;

        lowtide::dsp::LowTideChorusDSP<double> dsp;
        dsp.prepare (sr);

        // 1. E. Level = 0.0%: LR4 low+high sum must be flat 0.00 dB across frequency
        lowtide::dsp::DSPParameters dryParams;
        dryParams.effectLevelNorm = 0.0;
        dryParams.crossoverHz     = 120.0;
        dryParams.bypassed        = false;
        dsp.setParameters (dryParams, true);

        double maxMagnitudeErrorDb = 0.0;
        for (double testHz : { 40.0, 120.0, 440.0, 2000.0 })
        {
            dsp.reset();
            // Measure over an exact integer number of cycles after settling to avoid window truncation bias
            const int measureSamples = static_cast<int> (std::round (std::max (8.0, std::floor (0.5 * testHz)) * (sr / testHz)));
            const int runSamples = settleSamples + measureSamples;
            std::vector<double> inBuf (static_cast<std::size_t> (runSamples)),
                                outL  (static_cast<std::size_t> (runSamples)),
                                outR  (static_cast<std::size_t> (runSamples));
            for (int n = 0; n < runSamples; ++n)
            {
                const double s = 0.5 * std::sin (2.0 * std::numbers::pi * testHz * static_cast<double> (n) / sr);
                inBuf[static_cast<std::size_t> (n)] = s;
                outL[static_cast<std::size_t> (n)]  = s;
                outR[static_cast<std::size_t> (n)]  = s;
            }
            dsp.processBlock (outL.data(), outR.data(), runSamples);
            const double errDb = std::abs (rmsDb (outL, settleSamples) - rmsDb (inBuf, settleSamples));
            maxMagnitudeErrorDb = std::max (maxMagnitudeErrorDb, errDb);
        }

        expect (maxMagnitudeErrorDb < 0.01,
                "QA-02 LR4 all-pass flat magnitude (E.Level=0%) @ " + std::to_string (static_cast<int> (sr)) + " Hz",
                "maxErr=" + std::to_string (maxMagnitudeErrorDb) + " dB");

        // 2. Buffered Bypass Null Test (< -120 dBFS residual)
        lowtide::dsp::DSPParameters bypassParams;
        bypassParams.bypassed = true;
        dsp.setParameters (bypassParams, true);

        std::vector<double> ref (totalSamples), outL (totalSamples), outR (totalSamples), residual (totalSamples);
        for (int n = 0; n < totalSamples; ++n)
        {
            const double s = 0.5 * std::sin (2.0 * std::numbers::pi * 110.0 * static_cast<double> (n) / sr);
            ref[n]  = s;
            outL[n] = s;
            outR[n] = s;
        }
        dsp.processBlock (outL.data(), outR.data(), totalSamples);
        for (int n = 0; n < totalSamples; ++n)
            residual[n] = outL[n] - ref[n];

        const double nullDb = rmsDb (residual, 0);
        expect (nullDb < -120.0,
                "QA-02 Bypass Null Test @ " + std::to_string (static_cast<int> (sr)) + " Hz",
                "residual=" + std::to_string (nullDb) + " dBFS");
    }
}

// QA-03: REAPER Square-Wave Automation & Zipper-Free Smoothing Across Buffer Sizes (32..2048)
void testAutomationSmoothingAndBufferSizes()
{
    constexpr double sr = 48000.0;
    for (int blockSize : { 32, 64, 128, 256, 512, 1024, 2048 })
    {
        lowtide::dsp::LowTideChorusDSP<double> dsp;
        dsp.prepare (sr);

        lowtide::dsp::DSPParameters p;
        dsp.setParameters (p, true);

        bool allFinite = true;
        double maxStepDelta = 0.0;
        double prevL = 0.0;

        std::vector<double> left (static_cast<std::size_t> (blockSize));
        std::vector<double> right (static_cast<std::size_t> (blockSize));

        int sampleCounter = 0;
        for (int b = 0; b < 16; ++b)
        {
            // Abrupt square-wave automation toggles every block
            p.effectLevelNorm = (b % 2 == 0) ? 0.95 : 0.05;
            p.rateNorm        = (b % 2 == 0) ? 0.90 : 0.10;
            p.depthNorm       = (b % 2 == 0) ? 0.95 : 0.15;
            p.crossoverHz     = (b % 2 == 0) ? 240.0 : 80.0;
            dsp.setParameters (p, false);

            for (int n = 0; n < blockSize; ++n)
            {
                const double t = static_cast<double> (sampleCounter++) / sr;
                const double s = 0.35 * std::sin (2.0 * std::numbers::pi * 164.81 * t); // E3
                left[static_cast<std::size_t> (n)]  = s;
                right[static_cast<std::size_t> (n)] = s;
            }

            dsp.processBlock (left.data(), right.data(), blockSize);

            for (int n = 0; n < blockSize; ++n)
            {
                const double l = left[static_cast<std::size_t> (n)];
                const double r = right[static_cast<std::size_t> (n)];
                if (! std::isfinite (l) || ! std::isfinite (r))
                    allFinite = false;
                if (sampleCounter > 1)
                    maxStepDelta = std::max (maxStepDelta, std::abs (l - prevL));
                prevL = l;
            }
        }

        expect (allFinite && maxStepDelta < 0.25,
                "QA-03 Automation stability (block=" + std::to_string (blockSize) + ")",
                "maxDelta=" + std::to_string (maxStepDelta));
    }
}

// QA-04: 64-Bit Double vs 32-Bit Float Parity & Stereo A/B Wet Inversion
void testDoubleFloatParityAndStereoMatrix()
{
    constexpr double sr = 48000.0;
    constexpr int N = 16384;

    lowtide::dsp::LowTideChorusDSP<double> dsp64;
    lowtide::dsp::LowTideChorusDSP<float>  dsp32;
    dsp64.prepare (sr);
    dsp32.prepare (sr);

    lowtide::dsp::DSPParameters p;
    p.effectLevelNorm = 0.75;
    p.rateNorm        = 0.50;
    p.depthNorm       = 0.70;
    p.crossoverHz     = 120.0;
    p.bypassed        = false;
    p.stereoWidening  = true;
    dsp64.setParameters (p, true);
    dsp32.setParameters (p, true);

    std::vector<double> l64 (N), r64 (N);
    std::vector<float>  l32 (N), r32 (N);
    for (int n = 0; n < N; ++n)
    {
        const double s = 0.4 * std::sin (2.0 * std::numbers::pi * 330.0 * static_cast<double> (n) / sr);
        l64[n] = r64[n] = s;
        l32[n] = r32[n] = static_cast<float> (s);
    }

    dsp64.processBlock (l64.data(), r64.data(), N);
    dsp32.processBlock (l32.data(), r32.data(), N);

    double maxDiff = 0.0;
    double sideEnergy = 0.0;
    for (int n = 2048; n < N; ++n)
    {
        maxDiff = std::max (maxDiff, std::abs (l64[n] - static_cast<double> (l32[n])));
        const double side = 0.5 * (l64[n] - r64[n]);
        sideEnergy += side * side;
    }

    const double sideRmsDb = 20.0 * std::log10 (std::sqrt (sideEnergy / static_cast<double> (N - 2048)) + 1e-12);

    expect (maxDiff < 1e-4,
            "QA-04 64-bit double vs 32-bit float parity",
            "maxDiff=" + std::to_string (maxDiff));
    expect (sideRmsDb > -24.0,
            "QA-04 Stereo A/B wet decorrelation energy @ 330 Hz",
            "sideRms=" + std::to_string (sideRmsDb) + " dBFS");
}

} // namespace

int main()
{
    std::cout << "=== LowTide CE-2B — C++20 DSP QA Test Suite ===\n";
    testSubBassPhaseIntegrity();
    testDryCalibrationAndBypassNull();
    testAutomationSmoothingAndBufferSizes();
    testDoubleFloatParityAndStereoMatrix();

    if (gFailures == 0)
    {
        std::cout << "\nALL DSP QA TESTS PASSED (0 failures).\n";
        return 0;
    }

    std::cerr << "\nDSP QA SUITE FAILED (" << gFailures << " failure(s)).\n";
    return 1;
}
