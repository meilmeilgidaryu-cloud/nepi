#pragma once

#include <JuceHeader.h>
#include <string>
#include <vector>

/** Stage-1 skeleton engine.
 *  Later stages will load real Piano-SSM XL Multi-Head ONNX weights
 *  and run causal 44.1 kHz inference from MIDI.
 */
class PianoSSMEngine
{
public:
    PianoSSMEngine() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi);

    /** Load Multi-Head weight files from a directory.
     *  Returns number of heads successfully registered (placeholders OK in stage 1).
     */
    int loadHeadsFromDirectory (const juce::File& modelsDir);

    int getNumHeads() const noexcept { return static_cast<int> (headFiles.size()); }
    double getSampleRate() const noexcept { return sampleRate; }

private:
    double sampleRate = 44100.0;
    int maxBlockSize = 512;
    std::vector<juce::File> headFiles;
};
