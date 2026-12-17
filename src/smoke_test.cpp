// PianoSSM_SmokeTest — headless CI validation for nepi / Piano-SSM XL
// Usage:
//   PianoSSM_SmokeTest.exe --sample-rate 44100 --models-dir <path> --heads all

#include "PianoSSMEngine.h"

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <cmath>
#include <cstdlib>

#ifndef NEPI_VERSION
#define NEPI_VERSION "0.0.0"
#endif

#ifndef NEPI_HAS_ONNXRUNTIME
#define NEPI_HAS_ONNXRUNTIME 0
#endif

#if NEPI_HAS_ONNXRUNTIME
  #if defined(__has_include)
    #if __has_include(<onnxruntime_cxx_api.h>)
      #include <onnxruntime_cxx_api.h>
      #define NEPI_ORT_HEADER 1
    #else
      #define NEPI_ORT_HEADER 0
    #endif
  #else
    #define NEPI_ORT_HEADER 0
  #endif
#else
  #define NEPI_ORT_HEADER 0
#endif

static void printUsage()
{
    std::cout << "PianoSSM_SmokeTest --sample-rate 44100 --models-dir <dir> --heads all\n";
}

int main (int argc, char** argv)
{
    double sampleRate = 44100.0;
    std::string modelsDir = "models";
    std::string heads = "all";

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp (argv[i], "--sample-rate") == 0 && i + 1 < argc)
            sampleRate = std::atof (argv[++i]);
        else if (std::strcmp (argv[i], "--models-dir") == 0 && i + 1 < argc)
            modelsDir = argv[++i];
        else if (std::strcmp (argv[i], "--heads") == 0 && i + 1 < argc)
            heads = argv[++i];
        else if (std::strcmp (argv[i], "--help") == 0)
        {
            printUsage();
            return 0;
        }
    }

    std::cout << "=== PianoSSM_SmokeTest ===\n";
    std::cout << "nepi version : " << NEPI_VERSION << "\n";
    std::cout << "sample rate  : " << sampleRate << "\n";
    std::cout << "models dir   : " << modelsDir << "\n";
    std::cout << "heads        : " << heads << "\n";
    std::cout << "ORT linked   : " << (NEPI_HAS_ONNXRUNTIME ? "yes" : "no") << "\n";
    std::cout << "ORT header   : " << (NEPI_ORT_HEADER ? "yes" : "no") << "\n";

    if (sampleRate < 44099.0 || sampleRate > 44101.0)
    {
        std::cerr << "ERROR: expected 44.1 kHz sample rate for XL model path\n";
        return 2;
    }

    PianoSSMEngine engine;
    engine.prepare (sampleRate, 512);

    const int nHeads = engine.loadHeadsFromDirectory (modelsDir);
    std::cout << "heads loaded : " << nHeads << "\n";
    for (const auto& f : engine.getHeadFiles())
        std::cout << "  - " << f << "\n";

    if (nHeads <= 0)
    {
        std::cerr << "ERROR: no Multi-Head weight files found under " << modelsDir << "\n";
        return 3;
    }

    // Dummy 44.1 kHz stereo block
    const int frames = 512;
    std::vector<float> interleaved (static_cast<size_t> (frames * 2), 1.0f);
    engine.process (interleaved.data(), frames);

    for (int i = 0; i < frames * 2; ++i)
    {
        if (! std::isfinite (interleaved[static_cast<size_t> (i)]))
        {
            std::cerr << "ERROR: non-finite sample in output\n";
            return 4;
        }
    }

#if NEPI_ORT_HEADER
    try
    {
        Ort::Env env (ORT_LOGGING_LEVEL_WARNING, "nepi_smoke");
        std::cout << "ORT Env created OK\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << "WARNING: ORT Env failed: " << e.what() << "\n";
    }
#endif

    std::cout << "SmokeTest PASSED\n";
    return 0;
}
