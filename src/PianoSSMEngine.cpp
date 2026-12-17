#include "PianoSSMEngine.h"

#include <cmath>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

void PianoSSMEngine::prepare (double sampleRate, int maxBlockSize)
{
    sampleRate_ = sampleRate;
    maxBlockSize_ = maxBlockSize;
    reset();
}

void PianoSSMEngine::reset()
{
}

int PianoSSMEngine::loadHeadsFromDirectory (const std::string& modelsDir)
{
    headFiles_.clear();
    numHeads_ = 0;

    std::error_code ec;
    if (! fs::exists (modelsDir, ec))
        return 0;

    for (const auto& entry : fs::directory_iterator (modelsDir, ec))
    {
        if (! entry.is_regular_file())
            continue;
        const auto name = entry.path().filename().string();
        if (name.find ("PianoSSM_XL_MH_") != std::string::npos
            && entry.path().extension() == ".onnx")
        {
            headFiles_.push_back (entry.path().string());
        }
    }

    numHeads_ = static_cast<int> (headFiles_.size());
    return numHeads_;
}

#if NEPI_HAS_JUCE
void PianoSSMEngine::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Stage 1: silence (real inference in later stages)
    buffer.clear();
}
#endif
