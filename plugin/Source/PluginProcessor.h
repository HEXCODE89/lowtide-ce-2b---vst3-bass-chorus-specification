#pragma once

#include <JuceHeader.h>
#include "DSP/LowTideChorusDSP.h"
#include "PluginParameters.h"

#include <atomic>

class LowTideCE2BProcessor final : public juce::AudioProcessor
{
public:
    LowTideCE2BProcessor();
    ~LowTideCE2BProcessor() override = default;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    // Native 32-bit float and 64-bit double (kSample64 for REAPER 7.x)
    bool supportsDoublePrecisionProcessing() const override { return true; }
    void processBlock (juce::AudioBuffer<float>&,  juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return "LowTide CE-2B"; }

    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.025; }

    // Zero latency for live bass tracking in REAPER
    int getLatencySamples() const { return 0; }

    // Bidirectional VST3 kIsBypass flag sync with REAPER FX chain bypass
    juce::AudioProcessorParameter* getBypassParameter() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }

    /** Lock-free LFO value [-1..+1] for CHECK LED subtle rail breathing */
    float getLiveLfoValue() const noexcept { return liveLfoValue_.load (std::memory_order_relaxed); }

private:
    lowtide::dsp::DSPParameters readCurrentDSPParams() const noexcept;

    template <typename SampleType>
    void processBlockInternal (juce::AudioBuffer<SampleType>& buffer,
                               lowtide::dsp::LowTideChorusDSP<SampleType>& dsp);

    juce::AudioProcessorValueTreeState apvts_;

    // Cached atomic parameter pointers (lock-free audio thread access)
    std::atomic<float>* bypassParam_      = nullptr;
    std::atomic<float>* effectLevelParam_ = nullptr;
    std::atomic<float>* rateParam_        = nullptr;
    std::atomic<float>* depthParam_       = nullptr;
    std::atomic<float>* crossoverParam_   = nullptr;
    std::atomic<float>* stereoModeParam_  = nullptr;

    lowtide::dsp::LowTideChorusDSP<float>  dspFloat_;
    lowtide::dsp::LowTideChorusDSP<double> dspDouble_;

    std::atomic<float> liveLfoValue_ { 0.0f };
    int currentProgram_ = 0;

    static constexpr int kStateSchemaVersion = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowTideCE2BProcessor)
};
