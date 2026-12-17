#pragma once

#include <string>
#include <vector>

#if defined(JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED) || defined(JucePlugin_Name)
  #include <JuceHeader.h>
  #define NEPI_HAS_JUCE 1
#else
  #define NEPI_HAS_JUCE 0
#endif

class PianoSSMEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

#if NEPI_HAS_JUCE
    void process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi);
#endif

    int loadHeadsFromDirectory (const std::string& modelsDir);
    int getNumHeads() const noexcept { return numHeads_; }
    double getSampleRate() const noexcept { return sampleRate_; }

private:
    double sampleRate_ = 44100.0;
    int maxBlockSize_ = 512;
    int numHeads_ = 0;
    std::vector<std::string> headFiles_;
};
