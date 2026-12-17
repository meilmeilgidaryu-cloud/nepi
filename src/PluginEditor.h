#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class NepiAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit NepiAudioProcessorEditor (NepiAudioProcessor&);
    ~NepiAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    NepiAudioProcessor& processor;
    juce::Label title;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NepiAudioProcessorEditor)
};
