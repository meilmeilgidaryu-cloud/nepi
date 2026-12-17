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
    interleavedScratch.resize (static_cast<size_t> (samplesPerBlock * 2), 0.0f);
}

void NepiAudioProcessor::releaseResources()
{
    engine.reset();
}

void NepiAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midi);

    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    const int n = buffer.getNumSamples();
    if (static_cast<int> (interleavedScratch.size()) < n * 2)
        interleavedScratch.resize (static_cast<size_t> (n * 2), 0.0f);

    engine.process (interleavedScratch.data(), n);

    // De-interleave stereo silence (stage 1)
    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < n; ++i)
    {
        left[i] = interleavedScratch[static_cast<size_t> (i * 2)];
        if (right != nullptr)
            right[i] = interleavedScratch[static_cast<size_t> (i * 2 + 1)];
    }
}

juce::AudioProcessorEditor* NepiAudioProcessor::createEditor()
{
    return new NepiAudioProcessorEditor (*this);
}

void NepiAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream mos (destData, true);
    mos.writeFloat (1.0f);
}

void NepiAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::ignoreUnused (data, sizeInBytes);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NepiAudioProcessor();
}
