#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <vector>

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

    const int numFrames = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    // Convert to interleaved stereo for the pure-C++ engine
    std::vector<float> interleaved (static_cast<size_t> (numFrames * 2), 0.0f);
    engine.processInterleavedStereo (interleaved.data(), numFrames);

    for (int i = 0; i < numFrames; ++i)
    {
        const float s = interleaved[static_cast<size_t> (i * 2)];
        if (numCh >= 1)
            buffer.setSample (0, i, s);
        if (numCh >= 2)
            buffer.setSample (1, i, s);
    }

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
