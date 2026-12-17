#pragma once

#include "InferenceEngine.h"

#include <string>
#include <vector>
#include <cstdint>

/** High-level wrapper used by the JUCE processor and smoke test. */
class PianoSSMEngine
{
public:
    PianoSSMEngine() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Process interleaved stereo float buffer in-place. */
    void process (float* interleavedStereo, int numFrames);

    /** Load Multi-Head weight file paths / initialise InferenceEngine. */
    int loadHeadsFromDirectory (const std::string& modelsDir);

    bool requestYear (int year);
    int getActiveYear() const;

    int getNumHeads() const noexcept;
    double getSampleRate() const noexcept { return sampleRate_; }
    const std::vector<std::string>& getHeadFiles() const noexcept { return headFiles_; }
    InferenceEngine& getInference() noexcept { return inference_; }

private:
    InferenceEngine inference_;
    double sampleRate_ = 44100.0;
    int maxBlockSize_ = 512;
    std::vector<std::string> headFiles_;
    std::vector<float> midiPlane_;
    std::vector<float> monoOut_;
    bool initialised_ = false;
};
