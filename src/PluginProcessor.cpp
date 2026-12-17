#include "PluginProcessor.h"
#include "PluginEditor.h"

NepiAudioProcessor::NepiAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool NepiAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void NepiAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void NepiAudioProcessor::releaseResources()
{
    engine.reset();
}

void NepiAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    engine.process (buffer, midi);
    midi.clear();
}

void NepiAudioProcessor::getStateInformation (juce::MemoryBlock&)
{
}

void NepiAudioProcessor::setStateInformation (const void*, int)
{
}

juce::AudioProcessorEditor* NepiAudioProcessor::createEditor()
{
    return new NepiAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NepiAudioProcessor();
}
