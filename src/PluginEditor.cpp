#include "PluginEditor.h"

NepiAudioProcessorEditor::NepiAudioProcessorEditor (NepiAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p)
{
    setSize (480, 320);

    setupLabel (titleLabel, "nepi  ·  Piano-SSM XL", 18.0f);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);

    setupLabel (headLabel, "Multi-Head Year");
    addAndMakeVisible (headLabel);

    headBox.setTextWhenNothingSelected ("Year");
    // Populate from APVTS choice parameter
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (processor.getAPVTS().getParameter ("head")))
    {
        headBox.clear (juce::dontSendNotification);
        for (int i = 0; i < param->choices.size(); ++i)
            headBox.addItem (param->choices[i], i + 1);
    }
    addAndMakeVisible (headBox);
    headAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.getAPVTS(), "head", headBox);

    setupLabel (gainLabel, "Input Gain (dB)");
    addAndMakeVisible (gainLabel);

    gainSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    gainSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    gainSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                    juce::MathConstants<float>::pi * 2.8f,
                                    true);
    addAndMakeVisible (gainSlider);
    gainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getAPVTS(), "inputGain", gainSlider);

    setupLabel (mixLabel, "Dry / Wet");
    addAndMakeVisible (mixLabel);

    mixSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    mixSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    mixSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                   juce::MathConstants<float>::pi * 2.8f,
                                   true);
    addAndMakeVisible (mixSlider);
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getAPVTS(), "mix", mixSlider);

    bypassButton.setButtonText ("Bypass");
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getAPVTS(), "bypass", bypassButton);

    setupLabel (sampleRateLabel, "Sample rate: --");
    sampleRateLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (sampleRateLabel);

    setupLabel (statusLabel, "Status: --", 13.0f);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);

    startTimerHz (10);
}

NepiAudioProcessorEditor::~NepiAudioProcessorEditor()
{
    stopTimer();
}

void NepiAudioProcessorEditor::setupLabel (juce::Label& label, const juce::String& text, float fontSize)
{
    label.setText (text, juce::dontSendNotification);
    label.setFont (juce::FontOptions (fontSize));
    label.setColour (juce::Label::textColourId, juce::Colours::whitesmoke);
}

void NepiAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff101018));

    g.setColour (juce::Colour (0xff1c1c28));
    g.fillRoundedRectangle (getLocalBounds().reduced (10).toFloat(), 10.0f);

    g.setColour (juce::Colour (0xff2a2a3a));
    g.drawRoundedRectangle (getLocalBounds().reduced (10).toFloat(), 10.0f, 1.0f);
}

void NepiAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (24);

    titleLabel.setBounds (area.removeFromTop (28));
    area.removeFromTop (8);

    auto headRow = area.removeFromTop (52);
    headLabel.setBounds (headRow.removeFromTop (18));
    headBox.setBounds (headRow.removeFromTop (28).removeFromLeft (160));

    area.removeFromTop (8);
    auto knobs = area.removeFromTop (130);
    auto gainArea = knobs.removeFromLeft (knobs.getWidth() / 2).reduced (4);
    auto mixArea = knobs.reduced (4);

    gainLabel.setBounds (gainArea.removeFromTop (18));
    gainSlider.setBounds (gainArea);

    mixLabel.setBounds (mixArea.removeFromTop (18));
    mixSlider.setBounds (mixArea);

    area.removeFromTop (4);
    bypassButton.setBounds (area.removeFromTop (24).removeFromLeft (100));

    area.removeFromTop (8);
    sampleRateLabel.setBounds (area.removeFromTop (22));
    statusLabel.setBounds (area.removeFromTop (40));
}

void NepiAudioProcessorEditor::timerCallback()
{
    const double sr = processor.getCurrentSampleRate();
    juce::String srText;
    srText << "Sample rate: " << juce::String (sr, 1) << " Hz";
    if (processor.isSampleRateOk())
        srText << "  ✓  44.1 kHz";
    else
        srText << "  ⚠ host is not 44.1 kHz";
    sampleRateLabel.setText (srText, juce::dontSendNotification);

    statusLabel.setText ("Status: " + processor.getStatusText(), juce::dontSendNotification);
}
