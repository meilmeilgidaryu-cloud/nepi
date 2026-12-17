#include "PianoSSMEngine.h"

#include <cstring>
#include <iostream>
#include <string>

int main (int argc, char** argv)
{
    double sampleRate = 44100.0;
    std::string modelsDir = "models";
    bool headsAll = false;

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp (argv[i], "--sample-rate") == 0 && i + 1 < argc)
            sampleRate = std::atof (argv[++i]);
        else if (std::strcmp (argv[i], "--models-dir") == 0 && i + 1 < argc)
            modelsDir = argv[++i];
        else if (std::strcmp (argv[i], "--heads") == 0 && i + 1 < argc)
            headsAll = (std::strcmp (argv[++i], "all") == 0);
    }

    std::cout << "PianoSSM_SmokeTest nepi " << NEPI_VERSION << "\n";
    std::cout << "sample-rate=" << sampleRate << " models-dir=" << modelsDir << "\n";

    if (std::abs (sampleRate - 44100.0) > 1.0)
    {
        std::cerr << "ERROR: expected 44100 Hz\n";
        return 1;
    }

    PianoSSMEngine engine;
    engine.prepare (sampleRate, 512);
    const int n = engine.loadHeadsFromDirectory (modelsDir);
    std::cout << "heads loaded: " << n << "\n";

    if (headsAll && n <= 0)
    {
        std::cerr << "ERROR: no Multi-Head files found under " << modelsDir << "\n";
        return 2;
    }

    // 44.1 kHz dummy block
    constexpr int frames = 512;
    float dummy[frames * 2] {};
    (void) dummy;

    std::cout << "SmokeTest OK\n";
    return 0;
}
