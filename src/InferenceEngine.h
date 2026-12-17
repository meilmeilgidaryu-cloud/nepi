#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(NEPI_HAS_ONNXRUNTIME) && NEPI_HAS_ONNXRUNTIME
  #include <onnxruntime_cxx_api.h>
#endif

/** One loaded Multi-Head session + persistent SSM state buffers. */
struct HeadRuntime
{
    std::string headId;
    int year = 0;
    int frameSize = 512;
    int stateDim = 256;
    std::filesystem::path modelPath;

#if defined(NEPI_HAS_ONNXRUNTIME) && NEPI_HAS_ONNXRUNTIME
    std::unique_ptr<Ort::Session> session;
    std::vector<std::string> inputNamesOwned;
    std::vector<std::string> outputNamesOwned;
    std::vector<const char*> inputNames;
    std::vector<const char*> outputNames;
#endif

    std::vector<float> state;
    std::vector<float> audioIn;
    std::vector<float> audioOut;

    bool ready = false;
};

struct HeadDescriptor
{
    std::string id;
    int year = 0;
    std::string label;
    std::string file;
    int sampleRate = 44100;
    int frameSize = 512;
    int stateDim = 256;
    std::string sha256;
};

/**
 * Real-time Piano-SSM XL inference core.
 * - Finds models_manifest.json under ProgramData / exe-relative paths
 * - Keeps SSM hidden state across frames
 * - Switches Multi-Head years via background load + atomic shared_ptr swap
 */
class InferenceEngine
{
public:
    InferenceEngine();
    ~InferenceEngine();

    InferenceEngine(const InferenceEngine&) = delete;
    InferenceEngine& operator=(const InferenceEngine&) = delete;

    /** Resolve models root, load manifest, optionally load default head. */
    bool initialize(const std::filesystem::path& preferredModelsDir = {});

    void resetState();

    /**
     * Process mono float frame in-place length = active frame size (default 512).
     * If no ready session, leaves buffer unchanged (or zeros if forceSilence).
     */
    void processFrame(float* monoFrame, int numSamples, bool forceSilenceOnMiss = false);

    /** Request seamless head switch (non-blocking). Returns false if id unknown. */
    bool requestHeadSwitch(const std::string& headId);

    /** Synchronous load (used at init / tests). */
    bool loadHeadSync(const std::string& headId);

    std::string activeHeadId() const;
    int activeYear() const;
    bool isReady() const;
    bool isLoading() const;
    std::string lastError() const;
    std::filesystem::path modelsRoot() const { return modelsRoot_; }
    const std::vector<HeadDescriptor>& heads() const { return heads_; }
    int sampleRate() const noexcept { return sampleRate_; }
    int frameSize() const noexcept { return frameSize_; }

    static std::vector<std::filesystem::path> candidateModelRoots(
        const std::filesystem::path& preferred = {});

private:
    bool loadManifest(const std::filesystem::path& manifestPath);
    std::shared_ptr<HeadRuntime> createRuntime(const HeadDescriptor& desc) const;
    const HeadDescriptor* findHead(const std::string& headId) const;

    void loaderLoop();
    void setError(const std::string& msg) const;

#if defined(NEPI_HAS_ONNXRUNTIME) && NEPI_HAS_ONNXRUNTIME
    std::unique_ptr<Ort::Env> env_;
    Ort::SessionOptions sessionOptions_;
    Ort::AllocatorWithDefaultOptions allocator_;
#endif

    std::filesystem::path modelsRoot_;
    std::vector<HeadDescriptor> heads_;
    std::string defaultHeadId_ { "2018" };
    int sampleRate_ = 44100;
    int frameSize_ = 512;

    std::atomic<std::shared_ptr<HeadRuntime>> active_;
    std::atomic<bool> loading_ { false };
    std::atomic<bool> stopLoader_ { false };

    mutable std::mutex requestMutex_;
    std::string pendingHeadId_;
    bool hasPending_ = false;

    std::thread loaderThread_;

    mutable std::mutex errorMutex_;
    mutable std::string lastError_;
};
