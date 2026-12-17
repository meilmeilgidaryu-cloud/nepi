#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(NEPI_HAS_ONNXRUNTIME) && NEPI_HAS_ONNXRUNTIME
  #include <onnxruntime_cxx_api.h>
  #define NEPI_ORT_ENABLED 1
#else
  #define NEPI_ORT_ENABLED 0
#endif

/** One Multi-Head model entry from models_manifest.json */
struct ModelHeadInfo
{
    int year = 0;
    std::string label;
    std::string fileName;
    int sampleRate = 44100;
    int frameSize = 512;
    std::string sha256;
};

/** Runtime bundle for a single loaded head (session + SSM hidden state). */
struct HeadRuntime
{
    int year = 0;
    std::string filePath;
    int sampleRate = 44100;
    int frameSize = 512;
    bool isPlaceholder = false;

#if NEPI_ORT_ENABLED
    std::unique_ptr<Ort::Session> session;
    std::vector<std::string> inputNames;
    std::vector<std::string> outputNames;
    std::vector<const char*> inputNamePtrs;
    std::vector<const char*> outputNamePtrs;

    // Persistent diagonal-SSM / recurrent hidden state across audio frames
    std::vector<float> hiddenState;
    std::vector<int64_t> hiddenShape; // e.g. {1, H} or {1, T, H}
    bool hasHiddenIO = false;
    std::string stateInputName;
    std::string stateOutputName;
    std::string audioInputName;
    std::string audioOutputName;
    std::string midiInputName;
#endif

    // Scratch for one process() call (audio thread)
    std::vector<float> midiScratch;   // [frames, 88] or [1, 88] depending on graph
    std::vector<float> audioScratch;  // [frames] mono
};

/**
 * InferenceEngine — Piano-SSM XL (44.1 kHz Multi-Head) ONNX Runtime core.
 *
 * - Keeps SSM hidden state between process() calls
 * - Resolves models from ProgramData / exe-relative / cwd fallbacks
 * - Switches Multi-Head year on a background thread with atomic shared_ptr swap
 *   so the audio callback never blocks on disk I/O
 */
class InferenceEngine
{
public:
    InferenceEngine();
    ~InferenceEngine();

    InferenceEngine (const InferenceEngine&) = delete;
    InferenceEngine& operator= (const InferenceEngine&) = delete;

    /** Search fallback paths, load models_manifest.json, optionally load default head. */
    bool initialise (const std::string& explicitModelsDir = {});

    void shutdown();

    /** Prepare for a given host sample rate / block size (expects 44100). */
    void prepare (double sampleRate, int maxBlockSize);

    void resetState();

    /**
     * Real-time safe process:
     *  midiPlane : row-major [numFrames x 88] velocities/gates in 0..1 (or nullptr → silence)
     *  audioOut  : mono [numFrames] (written)
     */
    void process (const float* midiPlane, float* audioOut, int numFrames);

    /** Request background load of a year head; audio continues on the previous head until swap. */
    bool requestHeadAsync (int year);

    /** Synchronous load (UI / startup). Returns false on failure. */
    bool loadHeadSync (int year);

    int getActiveYear() const;
    int getPendingYear() const;
    bool isLoading() const;
    int getFrameSize() const { return frameSize_; }
    int getSampleRate() const { return sampleRate_; }
    bool isReady() const;

    const std::vector<ModelHeadInfo>& getManifestHeads() const { return heads_; }
    std::string getModelsRoot() const { return modelsRoot_; }
    std::string getLastError() const;

    /** Resolved absolute path to models_manifest.json (empty if not found). */
    std::string getManifestPath() const { return manifestPath_; }

private:
    bool loadManifestFromFile (const std::string& path);
    bool discoverModelsRoot (const std::string& explicitModelsDir);
    static std::vector<std::string> defaultSearchRoots (const std::string& explicitModelsDir);
    static std::string joinPath (const std::string& a, const std::string& b);
    static bool fileExists (const std::string& path);
    static uintmax_t fileSize (const std::string& path);
    static std::string getExecutableDir();

    std::shared_ptr<HeadRuntime> loadHeadFromDisk (const ModelHeadInfo& info);

#if NEPI_ORT_ENABLED
    void inspectSessionIO (HeadRuntime& rt);
    void ensureHiddenState (HeadRuntime& rt);
    void runOrtGraph (HeadRuntime& rt, const float* midiPlane, float* audioOut, int numFrames);
#endif

    void backgroundLoadMain (int year);

    // Manifest
    std::vector<ModelHeadInfo> heads_;
    std::string modelsRoot_;
    std::string manifestPath_;
    int sampleRate_ = 44100;
    int frameSize_ = 512;
    int midiKeys_ = 88;

    // Active / pending heads (audio thread reads via atomic_load)
    std::shared_ptr<HeadRuntime> activeHead_;
    std::atomic<int> activeYear_ { 0 };
    std::atomic<int> pendingYear_ { 0 };
    std::atomic<bool> loading_ { false };
    std::atomic<bool> shutdown_ { false };

    std::mutex loadMutex_;
    std::thread loadThread_;

    mutable std::mutex errorMutex_;
    std::string lastError_;

#if NEPI_ORT_ENABLED
    std::unique_ptr<Ort::Env> ortEnv_;
    Ort::SessionOptions sessionOptions_;
    Ort::AllocatorWithDefaultOptions allocator_;
    Ort::MemoryInfo memoryInfo_ { nullptr };
#endif

    void setError (const std::string& msg);
};
