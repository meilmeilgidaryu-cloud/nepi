#pragma once

#include <string>
#include <vector>
#include <cstdint>

/** Stage-1 skeleton engine.
 *  Later stages will load real Piano-SSM XL Multi-Head ONNX weights
 *  and run causal 44.1 kHz inference from MIDI.
 *
 *  Header is intentionally free of JUCE so PianoSSM_SmokeTest can
 *  link without the full plugin framework.
 */
class PianoSSMEngine
{
public:
    PianoSSMEngine() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Process interleaved stereo float buffer in-place (clears to silence in stage 1). */
    void process (float* interleavedStereo, int numFrames);

    /** Load Multi-Head weight file paths from a directory (*.onnx, *.bin, *.pth).
     *  Returns number of heads registered.
     */
    int loadHeadsFromDirectory (const std::string& modelsDir);

    int getNumHeads() const noexcept { return static_cast<int> (headFiles.size()); }
    double getSampleRate() const noexcept { return sampleRate_; }
    const std::vector<std::string>& getHeadFiles() const noexcept { return headFiles; }

private:
    double sampleRate_ = 44100.0;
    int maxBlockSize_ = 512;
    std::vector<std::string> headFiles;
};
