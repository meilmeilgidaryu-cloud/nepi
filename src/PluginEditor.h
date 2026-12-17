#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

class NepiAudioProcessorEditor : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit NepiAudioProcessorEditor (NepiAudioProcessor&);
    ~NepiAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupLabel (juce::Label& label, const juce::String& text, float fontSize = 14.0f);

    NepiAudioProcessor& processor;

    juce::Label titleLabel;
    juce::Label headLabel;
    juce::Label gainLabel;
    juce::Label mixLabel;
    juce::Label statusLabel;
    juce::Label sampleRateLabel;

    juce::ComboBox headBox;
    juce::Slider gainSlider;
    juce::Slider mixSlider;
    juce::ToggleButton bypassButton;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> headAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NepiAudioProcessorEditor)
};
