#include "InferenceEngine.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

#if defined(_WIN32)
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif

namespace fs = std::filesystem;

namespace
{
fs::path executableDirectory()
{
#if defined(_WIN32)
    wchar_t buf[MAX_PATH] {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return fs::current_path();
    return fs::path(buf).parent_path();
#else
    std::error_code ec;
    auto p = fs::read_symlink("/proc/self/exe", ec);
    if (! ec)
        return p.parent_path();
    return fs::current_path();
#endif
}

std::string jsonStringField(const std::string& json, const std::string& key)
{
    const std::string pattern = "\"" + key + "\"";
    const auto keyPos = json.find(pattern);
    if (keyPos == std::string::npos)
        return {};

    const auto colon = json.find(':', keyPos + pattern.size());
    if (colon == std::string::npos)
        return {};

    const auto firstQuote = json.find('"', colon + 1);
    if (firstQuote == std::string::npos)
        return {};

    const auto secondQuote = json.find('"', firstQuote + 1);
    if (secondQuote == std::string::npos)
        return {};

    return json.substr(firstQuote + 1, secondQuote - firstQuote - 1);
}

int jsonIntField(const std::string& json, const std::string& key, int fallback)
{
    const std::string pattern = "\"" + key + "\"";
    const auto keyPos = json.find(pattern);
    if (keyPos == std::string::npos)
        return fallback;

    const auto colon = json.find(':', keyPos + pattern.size());
    if (colon == std::string::npos)
        return fallback;

    size_t i = colon + 1;
    while (i < json.size() && (json[i] == ' ' || json[i] == '\t'))
        ++i;

    try
    {
        return std::stoi(json.substr(i));
    }
    catch (...)
    {
        return fallback;
    }
}

std::vector<std::string> splitHeadObjects(const std::string& json)
{
    std::vector<std::string> out;
    const auto headsKey = json.find("\"heads\"");
    if (headsKey == std::string::npos)
        return out;

    const auto arrStart = json.find('[', headsKey);
    if (arrStart == std::string::npos)
        return out;

    int depth = 0;
    size_t objStart = std::string::npos;
    for (size_t i = arrStart; i < json.size(); ++i)
    {
        const char c = json[i];
        if (c == '{')
        {
            if (depth == 0)
                objStart = i;
            ++depth;
        }
        else if (c == '}')
        {
            --depth;
            if (depth == 0 && objStart != std::string::npos)
            {
                out.push_back(json.substr(objStart, i - objStart + 1));
                objStart = std::string::npos;
            }
        }
        else if (c == ']' && depth == 0)
        {
            break;
        }
    }
    return out;
}
} // namespace

InferenceEngine::InferenceEngine()
{
    // Zero ORT API calls here (no Ort::Env, no AllocatorWithDefaultOptions).
    active_.store(std::shared_ptr<HeadRuntime>{}, std::memory_order_release);
}

InferenceEngine::~InferenceEngine()
{
    stopLoader_.store(true, std::memory_order_release);
    if (loaderThread_.joinable())
        loaderThread_.join();

#if defined(NEPI_HAS_ONNXRUNTIME) && NEPI_HAS_ONNXRUNTIME
    // Drop sessions before env
    active_.store(std::shared_ptr<HeadRuntime>{}, std::memory_order_release);
    allocator_.reset();
    sessionOptions_.reset();
    env_.reset();
#endif
}

void InferenceEngine::ensureOrtEnv()
{
#if defined(NEPI_HAS_ONNXRUNTIME) && NEPI_HAS_ONNXRUNTIME
    if (env_)
        return;

    env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "nepi-InferenceEngine");
    sessionOptions_ = std::make_unique<Ort::SessionOptions>();
    sessionOptions_->SetIntraOpNumThreads(1);
    sessionOptions_->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_EXTENDED);
    allocator_ = std::make_unique<Ort::AllocatorWithDefaultOptions>();
#endif
}

std::vector<fs::path> InferenceEngine::candidateModelRoots(const fs::path& preferred)
{
    std::vector<fs::path> roots;
    auto add = [&roots](const fs::path& p)
    {
        if (p.empty())
            return;
        std::error_code ec;
        const auto canon = fs::weakly_canonical(p, ec);
        const fs::path& use = ec ? p : canon;
        if (std::find(roots.begin(), roots.end(), use) == roots.end())
            roots.push_back(use);
    };

    if (! preferred.empty())
        add(preferred);

#if defined(_WIN32)
    add(fs::path("C:\\ProgramData") / "Piano-SSM XL" / "models");
#endif

    const fs::path exeDir = executableDirectory();
    add(exeDir / "models");
    add(exeDir.parent_path() / "models");
    add(fs::current_path() / "models");
    add(fs::path("models"));

    return roots;
}

bool InferenceEngine::loadManifest(const fs::path& manifestPath)
{
    std::ifstream in(manifestPath, std::ios::binary);
    if (! in)
    {
        setError("Cannot open manifest: " + manifestPath.string());
        return false;
    }

    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string json = ss.str();

    sampleRate_ = jsonIntField(json, "sample_rate", 44100);
    frameSize_ = jsonIntField(json, "frame_size", 512);
    const auto defId = jsonStringField(json, "default_head_id");
    if (! defId.empty())
        defaultHeadId_ = defId;

    heads_.clear();
    for (const auto& obj : splitHeadObjects(json))
    {
        HeadDescriptor d;
        d.id = jsonStringField(obj, "id");
        d.label = jsonStringField(obj, "label");
        d.file = jsonStringField(obj, "file");
        d.sha256 = jsonStringField(obj, "sha256");
        d.year = jsonIntField(obj, "year", 0);
        d.sampleRate = jsonIntField(obj, "sample_rate", sampleRate_);
        d.frameSize = jsonIntField(obj, "frame_size", frameSize_);
        d.stateDim = jsonIntField(obj, "state_dim", 256);
        if (d.id.empty() || d.file.empty())
            continue;
        if (d.label.empty())
            d.label = d.id;
        heads_.push_back(std::move(d));
    }

    if (heads_.empty())
    {
        setError("Manifest has no heads: " + manifestPath.string());
        return false;
    }

    return true;
}

bool InferenceEngine::initialize(const fs::path& preferredModelsDir)
{
    if (initialized_)
        return true;

    const auto roots = candidateModelRoots(preferredModelsDir);
    fs::path foundManifest;
    for (const auto& root : roots)
    {
        const auto man = root / "models_manifest.json";
        std::error_code ec;
        if (fs::is_regular_file(man, ec))
        {
            foundManifest = man;
            modelsRoot_ = root;
            break;
        }
    }

    if (foundManifest.empty())
    {
        setError("models_manifest.json not found in candidate roots");
        return false;
    }

    if (! loadManifest(foundManifest))
        return false;

    // ORT env only after manifest is OK (still not during moduleinfo if prepareToPlay-only)
    ensureOrtEnv();

    stopLoader_.store(false, std::memory_order_release);
    if (! loaderThread_.joinable())
        loaderThread_ = std::thread([this] { loaderLoop(); });

    if (! loadHeadSync(defaultHeadId_))
    {
        if (! heads_.empty())
            loadHeadSync(heads_.front().id);
    }

    initialized_ = true;
    return true;
}

const HeadDescriptor* InferenceEngine::findHead(const std::string& headId) const
{
    for (const auto& h : heads_)
    {
        if (h.id == headId || h.label == headId)
            return &h;
    }
    return nullptr;
}

std::shared_ptr<HeadRuntime> InferenceEngine::createRuntime(const HeadDescriptor& desc)
{
    ensureOrtEnv();

    auto rt = std::make_shared<HeadRuntime>();
    rt->headId = desc.id;
    rt->year = desc.year;
    rt->frameSize = desc.frameSize;
    rt->stateDim = desc.stateDim;
    rt->modelPath = modelsRoot_ / desc.file;
    rt->state.assign(static_cast<size_t>(desc.stateDim), 0.0f);
    rt->audioIn.assign(static_cast<size_t>(desc.frameSize), 0.0f);
    rt->audioOut.assign(static_cast<size_t>(desc.frameSize), 0.0f);

    std::error_code ec;
    if (! fs::is_regular_file(rt->modelPath, ec))
    {
        setError("Model file missing: " + rt->modelPath.string());
        return rt;
    }

#if defined(NEPI_HAS_ONNXRUNTIME) && NEPI_HAS_ONNXRUNTIME
    try
    {
        if (! env_ || ! sessionOptions_ || ! allocator_)
        {
            setError("ORT env not ready");
            return rt;
        }

  #if defined(_WIN32)
        const std::wstring wpath = rt->modelPath.wstring();
        rt->session = std::make_unique<Ort::Session>(*env_, wpath.c_str(), *sessionOptions_);
  #else
        rt->session = std::make_unique<Ort::Session>(*env_, rt->modelPath.string().c_str(), *sessionOptions_);
  #endif

        const size_t inCount = rt->session->GetInputCount();
        const size_t outCount = rt->session->GetOutputCount();
        rt->inputNamesOwned.reserve(inCount);
        rt->outputNamesOwned.reserve(outCount);

        for (size_t i = 0; i < inCount; ++i)
        {
            auto name = rt->session->GetInputNameAllocated(i, *allocator_);
            rt->inputNamesOwned.emplace_back(name.get());
        }
        for (size_t i = 0; i < outCount; ++i)
        {
            auto name = rt->session->GetOutputNameAllocated(i, *allocator_);
            rt->outputNamesOwned.emplace_back(name.get());
        }
        for (const auto& s : rt->inputNamesOwned)
            rt->inputNames.push_back(s.c_str());
        for (const auto& s : rt->outputNamesOwned)
            rt->outputNames.push_back(s.c_str());

        rt->ready = true;
    }
    catch (const Ort::Exception& ex)
    {
        setError(std::string("ORT session failed for ") + desc.file + ": " + ex.what());
        rt->session.reset();
        rt->ready = false;
    }
    catch (const std::exception& ex)
    {
        setError(std::string("Head load exception: ") + ex.what());
        rt->ready = false;
    }
#else
    setError("Built without ONNX Runtime");
    rt->ready = false;
#endif

    return rt;
}

bool InferenceEngine::loadHeadSync(const std::string& headId)
{
    const HeadDescriptor* desc = findHead(headId);
    if (desc == nullptr)
    {
        setError("Unknown head id: " + headId);
        return false;
    }

    loading_.store(true, std::memory_order_release);
    auto rt = createRuntime(*desc);
    active_.store(rt, std::memory_order_release);
    loading_.store(false, std::memory_order_release);
    return rt != nullptr;
}

bool InferenceEngine::requestHeadSwitch(const std::string& headId)
{
    if (findHead(headId) == nullptr)
    {
        setError("Unknown head id: " + headId);
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(requestMutex_);
        pendingHeadId_ = headId;
        hasPending_ = true;
    }
    return true;
}

void InferenceEngine::loaderLoop()
{
    while (! stopLoader_.load(std::memory_order_acquire))
    {
        std::string toLoad;
        {
            std::lock_guard<std::mutex> lock(requestMutex_);
            if (hasPending_)
            {
                toLoad = pendingHeadId_;
                hasPending_ = false;
            }
        }

        if (! toLoad.empty())
        {
            const auto current = active_.load(std::memory_order_acquire);
            if (! (current && current->headId == toLoad))
            {
                loading_.store(true, std::memory_order_release);
                const HeadDescriptor* desc = findHead(toLoad);
                if (desc != nullptr)
                {
                    auto rt = createRuntime(*desc);
                    active_.store(rt, std::memory_order_release);
                }
                loading_.store(false, std::memory_order_release);
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

void InferenceEngine::resetState()
{
    auto rt = active_.load(std::memory_order_acquire);
    if (rt)
        std::fill(rt->state.begin(), rt->state.end(), 0.0f);
}

void InferenceEngine::processFrame(float* monoFrame, int numSamples, bool forceSilenceOnMiss)
{
    if (monoFrame == nullptr || numSamples <= 0)
        return;

    auto rt = active_.load(std::memory_order_acquire);
    if (! rt || ! rt->ready)
    {
        if (forceSilenceOnMiss)
            std::fill(monoFrame, monoFrame + numSamples, 0.0f);
        return;
    }

    const int n = std::min(numSamples, rt->frameSize);
    std::memcpy(rt->audioIn.data(), monoFrame, static_cast<size_t>(n) * sizeof(float));
    if (n < rt->frameSize)
        std::fill(rt->audioIn.begin() + n, rt->audioIn.end(), 0.0f);

#if defined(NEPI_HAS_ONNXRUNTIME) && NEPI_HAS_ONNXRUNTIME
    try
    {
        if (! rt->session)
        {
            if (forceSilenceOnMiss)
                std::fill(monoFrame, monoFrame + numSamples, 0.0f);
            return;
        }

        const std::array<int64_t, 2> audioShape { 1, static_cast<int64_t>(rt->frameSize) };
        const std::array<int64_t, 2> stateShape { 1, static_cast<int64_t>(rt->stateDim) };

        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

        std::vector<Ort::Value> inputs;
        inputs.reserve(rt->inputNames.size() > 0 ? rt->inputNames.size() : 2);

        auto makeAudio = [&]()
        {
            return Ort::Value::CreateTensor<float>(
                mem,
                rt->audioIn.data(),
                rt->audioIn.size(),
                audioShape.data(),
                audioShape.size());
        };
        auto makeState = [&]()
        {
            return Ort::Value::CreateTensor<float>(
                mem,
                rt->state.data(),
                rt->state.size(),
                stateShape.data(),
                stateShape.size());
        };

        if (rt->inputNames.size() >= 2)
        {
            for (const char* name : rt->inputNames)
            {
                const std::string s(name != nullptr ? name : "");
                if (s.find("state") != std::string::npos)
                    inputs.push_back(makeState());
                else
                    inputs.push_back(makeAudio());
            }
            while (inputs.size() < rt->inputNames.size())
                inputs.push_back(makeAudio());
        }
        else if (rt->inputNames.size() == 1)
        {
            inputs.push_back(makeAudio());
        }
        else
        {
            return;
        }

        auto outputs = rt->session->Run(
            Ort::RunOptions{ nullptr },
            rt->inputNames.data(),
            inputs.data(),
            inputs.size(),
            rt->outputNames.data(),
            rt->outputNames.size());

        for (size_t oi = 0; oi < outputs.size(); ++oi)
        {
            if (! outputs[oi].IsTensor())
                continue;
            float* data = outputs[oi].GetTensorMutableData<float>();
            const auto info = outputs[oi].GetTensorTypeAndShapeInfo();
            const size_t count = info.GetElementCount();
            const std::string oname =
                (oi < rt->outputNamesOwned.size()) ? rt->outputNamesOwned[oi] : std::string();

            if (oname.find("state") != std::string::npos
                || (count == static_cast<size_t>(rt->stateDim)
                    && oname.find("audio") == std::string::npos))
            {
                const size_t copyN = std::min(count, rt->state.size());
                std::memcpy(rt->state.data(), data, copyN * sizeof(float));
            }
            else
            {
                const size_t copyN = std::min(count, rt->audioOut.size());
                std::memcpy(rt->audioOut.data(), data, copyN * sizeof(float));
            }
        }

        std::memcpy(monoFrame, rt->audioOut.data(), static_cast<size_t>(n) * sizeof(float));
    }
    catch (const Ort::Exception&)
    {
        if (forceSilenceOnMiss)
            std::fill(monoFrame, monoFrame + numSamples, 0.0f);
    }
#else
    (void) forceSilenceOnMiss;
#endif
}

std::string InferenceEngine::activeHeadId() const
{
    auto rt = active_.load(std::memory_order_acquire);
    return rt ? rt->headId : std::string();
}

int InferenceEngine::activeYear() const
{
    auto rt = active_.load(std::memory_order_acquire);
    return rt ? rt->year : 0;
}

bool InferenceEngine::isReady() const
{
    auto rt = active_.load(std::memory_order_acquire);
    return rt && rt->ready;
}

bool InferenceEngine::isLoading() const
{
    return loading_.load(std::memory_order_acquire);
}

std::string InferenceEngine::lastError() const
{
    std::lock_guard<std::mutex> lock(errorMutex_);
    return lastError_;
}

void InferenceEngine::setError(const std::string& msg) const
{
    {
        std::lock_guard<std::mutex> lock(errorMutex_);
        lastError_ = msg;
    }
    std::cerr << "[InferenceEngine] " << msg << '\n';
}
