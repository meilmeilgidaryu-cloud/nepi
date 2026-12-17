#include "PluginEditor.h"

NepiAudioProcessorEditor::NepiAudioProcessorEditor (NepiAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p)
{
    setLookAndFeel (&lnf);
    setSize (520, 360);
    setResizable (false, false);

    titleLabel.setText ("nepi", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (28.0f).withStyle ("Bold")));
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);

    subtitleLabel.setText ("Piano-SSM XL  ·  44.1 kHz Multi-Head", juce::dontSendNotification);
    subtitleLabel.setFont (juce::Font (juce::FontOptions (14.0f)));
    subtitleLabel.setColour (juce::Label::textColourId, juce::Colour (0xff90a4ae));
    subtitleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (subtitleLabel);

    yearLabel.setText ("Model Year (Multi-Head)", juce::dontSendNotification);
    yearLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (yearLabel);

    // Populate from APVTS choice parameter
    if (auto* yearParam = dynamic_cast<juce::AudioParameterChoice*> (processor.getAPVTS().getParameter ("year")))
    {
        yearBox.addItemList (yearParam->choices, 1);
        yearBox.setSelectedItemIndex (yearParam->getIndex(), juce::dontSendNotification);
    }
    yearBox.setTooltip ("Select MAESTRO-year Multi-Head weights. Loads on a background thread.");
    addAndMakeVisible (yearBox);
    yearAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.getAPVTS(), "year", yearBox);

    auto setupKnob = [this] (juce::Slider& s, juce::Label& lab, const juce::String& text)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
        s.setRotaryParameters (juce::degreesToRadians (225.0f),
                               juce::degreesToRadians (495.0f),
                               true);
        addAndMakeVisible (s);

        lab.setText (text, juce::dontSendNotification);
        lab.setJustificationType (juce::Justification::centred);
        lab.attachToComponent (&s, false);
        addAndMakeVisible (lab);
    };

    setupKnob (gainKnob, gainLabel, "Input Gain");
    gainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getAPVTS(), "inputGain", gainKnob);

    setupKnob (mixKnob, mixLabel, "Dry / Wet");
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getAPVTS(), "mix", mixKnob);

    bypassButton.setButtonText ("Bypass");
    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getAPVTS(), "bypass", bypassButton);

    srLabel.setJustificationType (juce::Justification::centredLeft);
    srLabel.setFont (juce::Font (juce::FontOptions (13.0f)));
    addAndMakeVisible (srLabel);

    modelLabel.setJustificationType (juce::Justification::centredLeft);
    modelLabel.setFont (juce::Font (juce::FontOptions (13.0f)));
    addAndMakeVisible (modelLabel);

    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setFont (juce::Font (juce::FontOptions (12.0f)));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffb0bec5));
    addAndMakeVisible (statusLabel);

    startTimerHz (8);
    timerCallback();
}

NepiAudioProcessorEditor::~NepiAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void NepiAudioProcessorEditor::timerCallback()
{
    const int sr = processor.getReportedSampleRate();
    const bool srOk = (sr == 44100);
    srLabel.setText ("Sample Rate: " + juce::String (sr) + " Hz"
                         + (srOk ? "  ✓  (model native)" : "  ⚠  expected 44100 Hz"),
                     juce::dontSendNotification);
    srLabel.setColour (juce::Label::textColourId,
                       srOk ? juce::Colour (0xff69f0ae) : juce::Colour (0xffffab40));

    const int year = processor.getActiveModelYear();
    const bool ready = processor.isEngineReady();
    modelLabel.setText ("Active Head: " + (year > 0 ? juce::String (year) : juce::String ("—"))
                            + (ready ? "  ·  engine ready" : "  ·  engine not ready"),
                        juce::dontSendNotification);
    modelLabel.setColour (juce::Label::textColourId,
                          ready ? juce::Colour (0xff82b1ff) : juce::Colour (0xffff8a80));

    statusLabel.setText ("Status: " + processor.getStatusMessage(), juce::dontSendNotification);
}

void NepiAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff12121a));

    // Header bar
    g.setColour (juce::Colour (0xff1a1a28));
    g.fillRect (0, 0, getWidth(), 64);

    g.setColour (juce::Colour (0xff3d5afe));
    g.fillRect (0, 64, getWidth(), 2);

    // Status panel background
    g.setColour (juce::Colour (0xff181822));
    g.fillRoundedRectangle (16.0f, (float) getHeight() - 110.0f,
                            (float) getWidth() - 32.0f, 94.0f, 8.0f);

    g.setColour (juce::Colour (0xff2a2a3a));
    g.drawRoundedRectangle (16.0f, (float) getHeight() - 110.0f,
                            (float) getWidth() - 32.0f, 94.0f, 8.0f, 1.0f);
}

void NepiAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (16);

    auto header = r.removeFromTop (48);
    titleLabel.setBounds (header.removeFromLeft (90));
    subtitleLabel.setBounds (header.withTrimmedLeft (8));

    r.removeFromTop (16);

    auto yearRow = r.removeFromTop (28);
    yearLabel.setBounds (yearRow.removeFromLeft (180));
    yearBox.setBounds (yearRow.removeFromLeft (160).reduced (0, 2));
    bypassButton.setBounds (yearRow.removeFromRight (100).reduced (4, 2));

    r.removeFromTop (28);

    auto knobs = r.removeFromTop (140);
    const int knobW = 120;
    auto gainArea = knobs.removeFromLeft (knobW);
    gainLabel.setBounds (gainArea.removeFromTop (20));
    gainKnob.setBounds (gainArea);

    knobs.removeFromLeft (24);
    auto mixArea = knobs.removeFromLeft (knobW);
    mixLabel.setBounds (mixArea.removeFromTop (20));
    mixKnob.setBounds (mixArea);

    auto status = getLocalBounds().reduced (24);
    status = status.removeFromBottom (94).reduced (8);
    srLabel.setBounds (status.removeFromTop (22));
    modelLabel.setBounds (status.removeFromTop (22));
    statusLabel.setBounds (status);
}
