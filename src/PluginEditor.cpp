#include "PluginEditor.h"

NepiAudioProcessorEditor::NepiAudioProcessorEditor (NepiAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (480, 240);
}

NepiAudioProcessorEditor::~NepiAudioProcessorEditor() = default;

void NepiAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1a2e));
    g.setColour (juce::Colours::white);
    g.setFont (18.0f);
    g.drawFittedText ("nepi — Piano-SSM XL (44.1 kHz Multi-Head)\nStage 1 skeleton",
                      getLocalBounds().reduced (16),
                      juce::Justification::centred, 3);
}

void NepiAudioProcessorEditor::resized()
{
}
