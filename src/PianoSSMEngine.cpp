#include "PianoSSMEngine.h"

#include <algorithm>
#include <cmath>

void PianoSSMEngine::prepare (double sr, int blockSize)
{
    sampleRate_ = sr;
    maxBlockSize_ = blockSize;
    midiPlane_.assign (static_cast<size_t> (blockSize * 88), 0.0f);
    monoOut_.assign (static_cast<size_t> (blockSize), 0.0f);
    inference_.prepare (sr, blockSize);
    reset();
}

void PianoSSMEngine::reset()
{
    inference_.resetState();
}

int PianoSSMEngine::loadHeadsFromDirectory (const std::string& modelsDir)
{
    headFiles_.clear();
    initialised_ = inference_.initialise (modelsDir);

    for (const auto& h : inference_.getManifestHeads())
    {
        const std::string path = modelsDir.empty()
            ? h.fileName
            : (modelsDir + "/" + h.fileName);
        headFiles_.push_back (path);
    }

    return static_cast<int> (inference_.getManifestHeads().size());
}

bool PianoSSMEngine::requestYear (int year)
{
    return inference_.requestHeadAsync (year);
}

int PianoSSMEngine::getActiveYear() const
{
    return inference_.getActiveYear();
}

int PianoSSMEngine::getNumHeads() const noexcept
{
    return static_cast<int> (inference_.getManifestHeads().size());
}

void PianoSSMEngine::process (float* interleavedStereo, int numFrames)
{
    if (interleavedStereo == nullptr || numFrames <= 0)
        return;

    if (static_cast<int> (midiPlane_.size()) < numFrames * 88)
        midiPlane_.assign (static_cast<size_t> (numFrames * 88), 0.0f);
    if (static_cast<int> (monoOut_.size()) < numFrames)
        monoOut_.assign (static_cast<size_t> (numFrames), 0.0f);

    // Stage 2: MIDI plane is filled by processor in stage 3; zeros → silence
    std::fill (midiPlane_.begin(), midiPlane_.begin() + numFrames * 88, 0.0f);

    inference_.process (midiPlane_.data(), monoOut_.data(), numFrames);

    for (int i = 0; i < numFrames; ++i)
    {
        const float s = monoOut_[static_cast<size_t> (i)];
        interleavedStereo[i * 2]     = s;
        interleavedStereo[i * 2 + 1] = s;
    }
}
