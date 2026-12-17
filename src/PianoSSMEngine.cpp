#include "PianoSSMEngine.h"

void PianoSSMEngine::prepare (double sr, int blockSize)
{
    sampleRate = sr;
    maxBlockSize = blockSize;
    reset();
}

void PianoSSMEngine::reset()
{
    // Stage 1: nothing to clear yet
}

int PianoSSMEngine::loadHeadsFromDirectory (const juce::File& modelsDir)
{
    headFiles.clear();

    if (! modelsDir.isDirectory())
        return 0;

    for (const auto& entry : juce::RangedDirectoryIterator (modelsDir, false, "*.onnx;*.bin;*.pth"))
    {
        headFiles.push_back (entry.getFile());
    }

    return static_cast<int> (headFiles.size());
}

void PianoSSMEngine::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ignoreUnused (midi);

    // Stage 1: silence (real SSM inference in later stages)
    buffer.clear();
}
