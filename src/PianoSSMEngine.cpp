#include "PianoSSMEngine.h"

#include <filesystem>
#include <algorithm>
#include <cmath>

namespace fs = std::filesystem;

void PianoSSMEngine::prepare (double sr, int blockSize)
{
    sampleRate_ = sr;
    maxBlockSize_ = blockSize;
    reset();
}

void PianoSSMEngine::reset()
{
}

int PianoSSMEngine::loadHeadsFromDirectory (const std::string& modelsDir)
{
    headFiles.clear();

    std::error_code ec;
    if (! fs::is_directory (modelsDir, ec))
        return 0;

    for (const auto& entry : fs::directory_iterator (modelsDir, ec))
    {
        if (ec)
            break;
        if (! entry.is_regular_file())
            continue;

        const auto ext = entry.path().extension().string();
        std::string lower = ext;
        std::transform (lower.begin(), lower.end(), lower.begin(),
                        [] (unsigned char c) { return static_cast<char> (std::tolower (c)); });

        if (lower == ".onnx" || lower == ".bin" || lower == ".pth")
            headFiles.push_back (entry.path().string());
    }

    return static_cast<int> (headFiles.size());
}

void PianoSSMEngine::process (float* interleavedStereo, int numFrames)
{
    if (interleavedStereo == nullptr || numFrames <= 0)
        return;

    // Stage 1: silence (real SSM inference in later stages)
    const int n = numFrames * 2;
    for (int i = 0; i < n; ++i)
        interleavedStereo[i] = 0.0f;
}
