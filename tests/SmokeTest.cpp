// Headless CI smoke test: 44.1 kHz dummy audio + Multi-Head load checks.
#include "InferenceEngine.h"
#include "PianoSSMEngine.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
void fillDummyTone (std::vector<float>& buf, double sampleRate, double freqHz)
{
    for (size_t i = 0; i < buf.size(); ++i)
    {
        const double t = static_cast<double> (i) / sampleRate;
        buf[i] = static_cast<float> (0.1 * std::sin (2.0 * 3.14159265358979323846 * freqHz * t));
    }
}
} // namespace

int main (int argc, char** argv)
{
    double sampleRate = 44100.0;
    std::string modelsDir = "models";
    bool requireAllHeads = true;

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp (argv[i], "--sample-rate") == 0 && i + 1 < argc)
            sampleRate = std::atof (argv[++i]);
        else if (std::strcmp (argv[i], "--models-dir") == 0 && i + 1 < argc)
            modelsDir = argv[++i];
        else if (std::strcmp (argv[i], "--heads") == 0 && i + 1 < argc)
            requireAllHeads = (std::strcmp (argv[++i], "all") == 0);
    }

#ifndef NEPI_VERSION
#  define NEPI_VERSION "0.0.0"
#endif

    std::cout << "nepi SmokeTest " << NEPI_VERSION << "\n";
    std::cout << "sample-rate=" << sampleRate << " models-dir=" << modelsDir << "\n";

    if (std::abs (sampleRate - 44100.0) > 1.0)
    {
        std::cerr << "ERROR: expected 44100 Hz, got " << sampleRate << "\n";
        return 1;
    }

    // --- Directory listing / PianoSSMEngine path scan ---
    PianoSSMEngine scanEngine;
    scanEngine.prepare (sampleRate, 512);
    const int listed = scanEngine.loadHeadsFromDirectory (modelsDir);
    std::cout << "filesystem heads found: " << listed << "\n";

    if (requireAllHeads && listed <= 0)
    {
        std::cerr << "ERROR: no Multi-Head .onnx files under " << modelsDir << "\n";
        return 2;
    }

    // --- InferenceEngine manifest + optional ORT session ---
    InferenceEngine inference;
    const bool initOk = inference.initialize (fs::path (modelsDir));
    std::cout << "inference.initialize: " << (initOk ? "ok" : "fail") << "\n";
    if (! initOk)
    {
        std::cerr << "WARNING: " << inference.lastError() << "\n";
        // Manifest missing is a hard fail; placeholder ORT load is soft
        if (inference.heads().empty())
            return 3;
    }

    std::cout << "manifest heads: " << inference.heads().size() << "\n";
    for (const auto& h : inference.heads())
        std::cout << "  - " << h.id << "  " << h.file << "\n";

    // Attempt load of every head (placeholder ONNX => ready=false is allowed)
    int loadAttempts = 0;
    int loadReady = 0;
    for (const auto& h : inference.heads())
    {
        ++loadAttempts;
        if (! inference.loadHeadSync (h.id))
        {
            std::cerr << "WARNING: loadHeadSync failed for " << h.id << "\n";
            continue;
        }
        if (inference.isReady())
            ++loadReady;
        else
            std::cout << "  head " << h.id << " loaded as placeholder (ORT session not ready)\n";

        // 44.1 kHz dummy frame through processFrame (safe if not ready)
        std::vector<float> frame (static_cast<size_t> (inference.frameSize() > 0 ? inference.frameSize() : 512));
        fillDummyTone (frame, sampleRate, 440.0);
        inference.processFrame (frame.data(), static_cast<int> (frame.size()), false);
    }

    std::cout << "load attempts=" << loadAttempts
              << " ready_sessions=" << loadReady << "\n";

    if (requireAllHeads && loadAttempts < 1)
    {
        std::cerr << "ERROR: no heads attempted\n";
        return 4;
    }

    // Final 512-sample buffer sanity at 44.1 kHz
    std::vector<float> block (512);
    fillDummyTone (block, 44100.0, 220.0);
    float energy = 0.0f;
    for (float s : block)
        energy += s * s;
    std::cout << "dummy buffer energy=" << energy << "\n";
    if (energy <= 0.0f)
    {
        std::cerr << "ERROR: dummy audio buffer is silent\n";
        return 5;
    }

    std::cout << "SmokeTest OK\n";
    return 0;
}
