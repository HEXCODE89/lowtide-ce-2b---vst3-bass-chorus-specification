#include "PluginProcessor.h"
#include "PluginEditor.h"

LowTideCE2BProcessor::LowTideCE2BProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_ (*this, nullptr, "LowTideCE2BState", lowtide::params::createParameterLayout())
{
    bypassParam_      = apvts_.getRawParameterValue (lowtide::params::kBypassId);
    effectLevelParam_ = apvts_.getRawParameterValue (lowtide::params::kEffectLevelId);
    rateParam_        = apvts_.getRawParameterValue (lowtide::params::kRateId);
    depthParam_       = apvts_.getRawParameterValue (lowtide::params::kDepthId);
    crossoverParam_   = apvts_.getRawParameterValue (lowtide::params::kCrossoverHzId);
    stereoModeParam_  = apvts_.getRawParameterValue (lowtide::params::kStereoModeId);

    setLatencySamples (0);
}

void LowTideCE2BProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    dspFloat_.prepare (sampleRate);
    dspDouble_.prepare (sampleRate);

    const auto params = readCurrentDSPParams();
    dspFloat_.setParameters (params, true);
    dspDouble_.setParameters (params, true);
    setLatencySamples (0);
}

void LowTideCE2BProcessor::releaseResources()
{
    dspFloat_.reset();
    dspDouble_.reset();
}

bool LowTideCE2BProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& inSet  = layouts.getMainInputChannelSet();
    const auto& outSet = layouts.getMainOutputChannelSet();

    // Support Mono->Mono, Mono->Stereo (classic bass pedal mono-in / stereo A+B out), and Stereo->Stereo
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;

    if (inSet != juce::AudioChannelSet::mono() && inSet != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

lowtide::dsp::DSPParameters LowTideCE2BProcessor::readCurrentDSPParams() const noexcept
{
    lowtide::dsp::DSPParameters p;
    p.bypassed        = bypassParam_      != nullptr && (bypassParam_->load (std::memory_order_relaxed) >= 0.5f);
    p.effectLevelNorm = effectLevelParam_ != nullptr ? static_cast<double> (effectLevelParam_->load (std::memory_order_relaxed)) : 0.62;
    p.rateNorm        = rateParam_        != nullptr ? static_cast<double> (rateParam_->load (std::memory_order_relaxed))        : 0.4915;
    p.depthNorm       = depthParam_       != nullptr ? static_cast<double> (depthParam_->load (std::memory_order_relaxed))       : 0.58;
    p.crossoverHz     = crossoverParam_   != nullptr ? static_cast<double> (crossoverParam_->load (std::memory_order_relaxed))   : 120.0;
    p.stereoWidening  = stereoModeParam_  != nullptr ? (stereoModeParam_->load (std::memory_order_relaxed) < 0.5f) : true;
    return p;
}

template <typename SampleType>
void LowTideCE2BProcessor::processBlockInternal (juce::AudioBuffer<SampleType>& buffer,
                                                 lowtide::dsp::LowTideChorusDSP<SampleType>& dsp)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numInCh     = getTotalNumInputChannels();
    const int numOutCh    = getTotalNumOutputChannels();

    // Clear any unused output channels
    for (int ch = numInCh; ch < numOutCh; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numSamples <= 0 || numOutCh <= 0)
        return;

    // If Mono->Stereo, copy input channel 0 to channel 1 before processing so bypass is stereo-safe
    if (numInCh == 1 && numOutCh >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    dsp.setParameters (readCurrentDSPParams(), false);

    auto* left  = buffer.getWritePointer (0);
    auto* right = (numOutCh >= 2) ? buffer.getWritePointer (1) : nullptr;

    dsp.processBlock (left, right, numSamples);

    liveLfoValue_.store (static_cast<float> (dsp.getLastLfoValue()), std::memory_order_relaxed);
}

void LowTideCE2BProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    processBlockInternal<float> (buffer, dspFloat_);
}

void LowTideCE2BProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer&)
{
    processBlockInternal<double> (buffer, dspDouble_);
}

juce::AudioProcessorParameter* LowTideCE2BProcessor::getBypassParameter() const
{
    return apvts_.getParameter (lowtide::params::kBypassId);
}

juce::AudioProcessorEditor* LowTideCE2BProcessor::createEditor()
{
    return new LowTideCE2BEditor (*this);
}

int LowTideCE2BProcessor::getNumPrograms()
{
    return static_cast<int> (lowtide::params::kFactoryPresets.size());
}

int LowTideCE2BProcessor::getCurrentProgram()
{
    return currentProgram_;
}

void LowTideCE2BProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms())
        return;

    currentProgram_ = index;
    const auto& preset = lowtide::params::kFactoryPresets[static_cast<std::size_t> (index)];

    auto setParam = [this] (const char* id, float plainValue)
    {
        if (auto* p = apvts_.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
    };

    setParam (lowtide::params::kEffectLevelId, preset.effectLevel);
    setParam (lowtide::params::kRateId,        preset.rateNorm);
    setParam (lowtide::params::kDepthId,       preset.depth);
    setParam (lowtide::params::kCrossoverHzId, preset.crossoverHz);
    setParam (lowtide::params::kStereoModeId,  preset.stereoWidening ? 0.0f : 1.0f);
}

const juce::String LowTideCE2BProcessor::getProgramName (int index)
{
    if (index >= 0 && index < getNumPrograms())
        return lowtide::params::kFactoryPresets[static_cast<std::size_t> (index)].name;
    return {};
}

void LowTideCE2BProcessor::changeProgramName (int, const juce::String&)
{
    // Factory presets are immutable
}

void LowTideCE2BProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    state.setProperty ("schemaVersion", kStateSchemaVersion, nullptr);
    state.setProperty ("currentProgram", currentProgram_, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void LowTideCE2BProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts_.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            if (tree.isValid())
            {
                currentProgram_ = static_cast<int> (tree.getProperty ("currentProgram", 0));
                apvts_.replaceState (tree);
            }
        }
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LowTideCE2BProcessor();
}
