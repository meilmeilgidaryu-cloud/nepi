#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class NepiLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NepiLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (0xff12121a));
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1e1e2a));
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3d5afe));
        setColour (juce::ComboBox::textColourId, juce::Colours::white);
        setColour (juce::ComboBox::arrowColourId, juce::Colour (0xff82b1ff));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1e1e2a));
        setColour (juce::PopupMenu::textColourId, juce::Colours::white);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3d5afe));
        setColour (juce::Label::textColourId, juce::Colour (0xffe0e0e0));
        setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff3d5afe));
        setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2a2a3a));
        setColour (juce::Slider::thumbColourId, juce::Colour (0xff82b1ff));
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a2a3a));
        setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3d5afe));
        setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    }
};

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

    NepiAudioProcessor& processor;
    NepiLookAndFeel lnf;

    juce::Label titleLabel;
    juce::Label subtitleLabel;

    juce::Label yearLabel;
    juce::ComboBox yearBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> yearAttachment;

    juce::Slider gainKnob;
    juce::Label gainLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;

    juce::Slider mixKnob;
    juce::Label mixLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;

    juce::ToggleButton bypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    juce::Label srLabel;
    juce::Label modelLabel;
    juce::Label statusLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NepiAudioProcessorEditor)
};
