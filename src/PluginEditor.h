#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class NepiAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit NepiAudioProcessorEditor (NepiAudioProcessor&);
    ~NepiAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    NepiAudioProcessor& processor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NepiAudioProcessorEditor)
};
