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

void PianoSSMEngine::processInterleavedStereo (float* interleavedStereo, int numFrames)
{
    if (interleavedStereo == nullptr || numFrames <= 0)
        return;

    // Stage 1: silence (real Piano-SSM inference comes in stage 2+)
    const int n = numFrames * 2;
    for (int i = 0; i < n; ++i)
        interleavedStereo[i] = 0.0f;
}
