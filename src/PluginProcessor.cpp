#include "PluginProcessor.h"
#include "PluginEditor.h"

NepiAudioProcessor::NepiAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

NepiAudioProcessor::~NepiAudioProcessor() = default;

void NepiAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
}

void NepiAudioProcessor::releaseResources()
{
    engine.reset();
}

void NepiAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    engine.process (buffer, midi);
}

juce::AudioProcessorEditor* NepiAudioProcessor::createEditor()
{
    return new NepiAudioProcessorEditor (*this);
}

void NepiAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream mos (destData, true);
    mos.writeFloat (1.0f); // placeholder state version
}

void NepiAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::ignoreUnused (data, sizeInBytes);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NepiAudioProcessor();
}
