#pragma once

#include <string>
#include <vector>

/** Pure C++ engine core — no JUCE includes (shared by plugin + SmokeTest). */
class PianoSSMEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Process interleaved stereo float buffer in-place. MIDI plane is stage-2+. */
    void processInterleavedStereo (float* interleavedStereo, int numFrames);

    int loadHeadsFromDirectory (const std::string& modelsDir);
    int getNumHeads() const noexcept { return numHeads_; }
    double getSampleRate() const noexcept { return sampleRate_; }

private:
    double sampleRate_ = 44100.0;
    int maxBlockSize_ = 512;
    int numHeads_ = 0;
    std::vector<std::string> headFiles_;
};
