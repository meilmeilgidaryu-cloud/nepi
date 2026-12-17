#include "PluginEditor.h"

NepiAudioProcessorEditor::NepiAudioProcessorEditor (NepiAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p)
{
    setSize (400, 200);
    title.setText ("nepi / Piano-SSM XL (Stage 1)", juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (title);
}

void NepiAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff12121a));
}

void NepiAudioProcessorEditor::resized()
{
    title.setBounds (getLocalBounds().reduced (20));
}
