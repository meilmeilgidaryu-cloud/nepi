#include "InferenceEngine.h"

#include <algorithm>
#include <cmath>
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

namespace
{

std::string trimCopy (std::string s)
{
    auto notSpace = [] (unsigned char c) { return ! std::isspace (c); };
    s.erase (s.begin(), std::find_if (s.begin(), s.end(), notSpace));
    s.erase (std::find_if (s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

// Minimal JSON string field extractor: "key" : "value" or "key": number
bool extractStringField (const std::string& json, const std::string& key, std::string& out)
{
    const std::string pattern = "\"" + key + "\"";
    auto pos = json.find (pattern);
    if (pos == std::string::npos)
        return false;
    pos = json.find (':', pos + pattern.size());
    if (pos == std::string::npos)
        return false;
    ++pos;
    while (pos < json.size() && std::isspace (static_cast<unsigned char> (json[pos])))
        ++pos;
    if (pos >= json.size() || json[pos] != '"')
        return false;
    ++pos;
    std::string value;
    while (pos < json.size() && json[pos] != '"')
    {
        if (json[pos] == '\\' && pos + 1 < json.size())
        {
            value.push_back (json[pos + 1]);
            pos += 2;
            continue;
        }
        value.push_back (json[pos++]);
    }
    out = value;
    return true;
}

bool extractIntField (const std::string& json, const std::string& key, int& out)
{
    const std::string pattern = "\"" + key + "\"";
    auto pos = json.find (pattern);
    if (pos == std::string::npos)
        return false;
    pos = json.find (':', pos + pattern.size());
    if (pos == std::string::npos)
        return false;
    ++pos;
    while (pos < json.size() && std::isspace (static_cast<unsigned char> (json[pos])))
        ++pos;
    try
    {
        size_t consumed = 0;
        int v = std::stoi (json.substr (pos), &consumed);
        out = v;
        return true;
    }
    catch (...)
    {
        return false;
    }
}

std::vector<std::string> splitHeadObjects (const std::string& json)
{
    std::vector<std::string> objects;
    const std::string key = "\"heads\"";
    auto pos = json.find (key);
    if (pos == std::string::npos)
        return objects;
    pos = json.find ('[', pos);
    if (pos == std::string::npos)
        return objects;

    int depth = 0;
    size_t start = std::string::npos;
    for (size_t i = pos + 1; i < json.size(); ++i)
    {
        const char c = json[i];
        if (c == '{')
        {
            if (depth == 0)
                start = i;
            ++depth;
        }
        else if (c == '}')
        {
            --depth;
            if (depth == 0 && start != std::string::npos)
            {
                objects.push_back (json.substr (start, i - start + 1));
                start = std::string::npos;
            }
        }
        else if (c == ']' && depth == 0)
        {
            break;
        }
    }
    return objects;
}

#if defined(_WIN32)
std::wstring utf8ToWide (const std::string& s)
{
    if (s.empty())
        return {};
    const int n = MultiByteToWideChar (CP_UTF8, 0, s.c_str(), (int) s.size(), nullptr, 0);
    std::wstring w (static_cast<size_t> (n), L'\0');
    MultiByteToWideChar (CP_UTF8, 0, s.c_str(), (int) s.size(), w.data(), n);
    return w;
}
#endif

} // namespace

// ---------------------------------------------------------------------------

InferenceEngine::InferenceEngine()
{
#if NEPI_ORT_ENABLED
    ortEnv_ = std::make_unique<Ort::Env> (ORT_LOGGING_LEVEL_WARNING, "nepi_piano_ssm");
    sessionOptions_.SetIntraOpNumThreads (1);
    sessionOptions_.SetGraphOptimizationLevel (GraphOptimizationLevel::ORT_ENABLE_ALL);
    memoryInfo_ = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
#endif
}

InferenceEngine::~InferenceEngine()
{
    shutdown();
}

void InferenceEngine::setError (const std::string& msg)
{
    std::lock_guard<std::mutex> lock (errorMutex_);
    lastError_ = msg;
    std::cerr << "[InferenceEngine] " << msg << std::endl;
}

std::string InferenceEngine::getLastError() const
{
    std::lock_guard<std::mutex> lock (errorMutex_);
    return lastError_;
}

bool InferenceEngine::fileExists (const std::string& path)
{
    std::ifstream f (path, std::ios::binary);
    return f.good();
}

uintmax_t InferenceEngine::fileSize (const std::string& path)
{
    std::ifstream f (path, std::ios::binary | std::ios::ate);
    if (! f.good())
        return 0;
    return static_cast<uintmax_t> (f.tellg());
}

std::string InferenceEngine::joinPath (const std::string& a, const std::string& b)
{
    if (a.empty())
        return b;
    if (b.empty())
        return a;
    const char last = a.back();
    if (last == '/' || last == '\\')
        return a + b;
    return a + "/" + b;
}

std::string InferenceEngine::getExecutableDir()
{
#if defined(_WIN32)
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW (nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return ".";
    std::wstring w (buf, n);
    const auto slash = w.find_last_of (L"\\/");
    if (slash == std::wstring::npos)
        return ".";
    w.resize (slash);
    const int bytes = WideCharToMultiByte (CP_UTF8, 0, w.c_str(), (int) w.size(), nullptr, 0, nullptr, nullptr);
    std::string out (static_cast<size_t> (bytes), '\0');
    WideCharToMultiByte (CP_UTF8, 0, w.c_str(), (int) w.size(), out.data(), bytes, nullptr, nullptr);
    return out;
#else
    return ".";
#endif
}

std::vector<std::string> InferenceEngine::defaultSearchRoots (const std::string& explicitModelsDir)
{
    std::vector<std::string> roots;
    if (! explicitModelsDir.empty())
        roots.push_back (explicitModelsDir);

    roots.push_back ("C:/ProgramData/Piano-SSM XL/models");
    roots.push_back ("C:/ProgramData/Piano-SSM XL/models/");

    const std::string exeDir = getExecutableDir();
    roots.push_back (joinPath (exeDir, "models"));
    roots.push_back (joinPath (exeDir, "../models"));
    roots.push_back (joinPath (exeDir, "../../models"));

    roots.push_back ("./models");
    roots.push_back ("models");

    return roots;
}

bool InferenceEngine::discoverModelsRoot (const std::string& explicitModelsDir)
{
    const auto roots = defaultSearchRoots (explicitModelsDir);
    for (const auto& root : roots)
    {
        const std::string manifest = joinPath (root, "models_manifest.json");
        if (fileExists (manifest))
        {
            modelsRoot_ = root;
            // normalize trailing slash removal for joinPath
            while (! modelsRoot_.empty()
                   && (modelsRoot_.back() == '/' || modelsRoot_.back() == '\\'))
                modelsRoot_.pop_back();
            manifestPath_ = joinPath (modelsRoot_, "models_manifest.json");
            return true;
        }
    }

    // Fallback: directory that contains any PianoSSM_XL_MH_*.onnx
    for (const auto& root : roots)
    {
        // Try 2018 head as probe
        if (fileExists (joinPath (root, "PianoSSM_XL_MH_2018_44100.onnx")))
        {
            modelsRoot_ = root;
            while (! modelsRoot_.empty()
                   && (modelsRoot_.back() == '/' || modelsRoot_.back() == '\\'))
                modelsRoot_.pop_back();
            manifestPath_.clear();
            return true;
        }
    }

    setError ("Could not locate models_manifest.json or Multi-Head weights in search paths");
    return false;
}

bool InferenceEngine::loadManifestFromFile (const std::string& path)
{
    std::ifstream in (path, std::ios::binary);
    if (! in)
    {
        setError ("Failed to open manifest: " + path);
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string json = ss.str();

    extractIntField (json, "sample_rate", sampleRate_);
    extractIntField (json, "frame_size", frameSize_);
    extractIntField (json, "midi_keys", midiKeys_);

    heads_.clear();
    for (const auto& obj : splitHeadObjects (json))
    {
        ModelHeadInfo h;
        extractIntField (obj, "year", h.year);
        extractStringField (obj, "label", h.label);
        extractStringField (obj, "file", h.fileName);
        extractIntField (obj, "sample_rate", h.sampleRate);
        extractIntField (obj, "frame_size", h.frameSize);
        extractStringField (obj, "sha256", h.sha256);
        if (h.fileName.empty() && h.year > 0)
            h.fileName = "PianoSSM_XL_MH_" + std::to_string (h.year) + "_44100.onnx";
        if (h.sampleRate <= 0)
            h.sampleRate = sampleRate_;
        if (h.frameSize <= 0)
            h.frameSize = frameSize_;
        heads_.push_back (std::move (h));
    }

    if (heads_.empty())
    {
        // Synthesize default MAESTRO years if manifest parse failed partially
        const int years[] = { 2004, 2006, 2008, 2009, 2011, 2013, 2014, 2015, 2017, 2018 };
        for (int y : years)
        {
            ModelHeadInfo h;
            h.year = y;
            h.label = "MAESTRO " + std::to_string (y);
            h.fileName = "PianoSSM_XL_MH_" + std::to_string (y) + "_44100.onnx";
            h.sampleRate = 44100;
            h.frameSize = 512;
            heads_.push_back (std::move (h));
        }
    }

    return ! heads_.empty();
}

bool InferenceEngine::initialise (const std::string& explicitModelsDir)
{
    shutdown_ = false;

    if (! discoverModelsRoot (explicitModelsDir))
        return false;

    if (! manifestPath_.empty())
    {
        if (! loadManifestFromFile (manifestPath_))
            return false;
    }
    else
    {
        // No manifest file — use built-in year list
        loadManifestFromFile (""); // fills defaults when empty parse
        heads_.clear();
        const int years[] = { 2004, 2006, 2008, 2009, 2011, 2013, 2014, 2015, 2017, 2018 };
        for (int y : years)
        {
            ModelHeadInfo h;
            h.year = y;
            h.label = "MAESTRO " + std::to_string (y);
            h.fileName = "PianoSSM_XL_MH_" + std::to_string (y) + "_44100.onnx";
            h.sampleRate = 44100;
            h.frameSize = 512;
            heads_.push_back (std::move (h));
        }
    }

    // Prefer 2018 or first available on disk
    int defaultYear = heads_.back().year;
    for (const auto& h : heads_)
    {
        if (fileExists (joinPath (modelsRoot_, h.fileName)))
        {
            defaultYear = h.year;
            break;
        }
    }

    return loadHeadSync (defaultYear);
}

void InferenceEngine::shutdown()
{
    shutdown_ = true;
    if (loadThread_.joinable())
        loadThread_.join();

    std::atomic_store (&activeHead_, std::shared_ptr<HeadRuntime>{});
    activeYear_ = 0;
    pendingYear_ = 0;
    loading_ = false;
}

void InferenceEngine::prepare (double sampleRate, int maxBlockSize)
{
    if (std::abs (sampleRate - 44100.0) > 1.0)
        setError ("Warning: host sample rate is not 44.1 kHz (got "
                  + std::to_string (sampleRate) + ")");

    sampleRate_ = static_cast<int> (std::lround (sampleRate));
    if (maxBlockSize > 0)
        frameSize_ = maxBlockSize;

    resetState();
}

void InferenceEngine::resetState()
{
    auto head = std::atomic_load (&activeHead_);
    if (! head)
        return;

#if NEPI_ORT_ENABLED
    std::fill (head->hiddenState.begin(), head->hiddenState.end(), 0.0f);
#endif
}

bool InferenceEngine::isReady() const
{
    return static_cast<bool> (std::atomic_load (&activeHead_));
}

int InferenceEngine::getActiveYear() const
{
    return activeYear_.load();
}

int InferenceEngine::getPendingYear() const
{
    return pendingYear_.load();
}

bool InferenceEngine::isLoading() const
{
    return loading_.load();
}

std::shared_ptr<HeadRuntime> InferenceEngine::loadHeadFromDisk (const ModelHeadInfo& info)
{
    const std::string path = joinPath (modelsRoot_, info.fileName);
    if (! fileExists (path))
    {
        setError ("Weight file not found: " + path);
        return nullptr;
    }

    auto rt = std::make_shared<HeadRuntime>();
    rt->year = info.year;
    rt->filePath = path;
    rt->sampleRate = info.sampleRate > 0 ? info.sampleRate : 44100;
    rt->frameSize = info.frameSize > 0 ? info.frameSize : 512;

    const auto sz = fileSize (path);
    rt->isPlaceholder = (sz < 1024);

    if (rt->isPlaceholder)
    {
        // CI / stage-1 placeholders — engine stays usable (silence path)
        std::cerr << "[InferenceEngine] Placeholder weights for year " << info.year
                  << " (" << path << ", " << sz << " bytes). Inference disabled for this head.\n";
        return rt;
    }

#if NEPI_ORT_ENABLED
    try
    {
#if defined(_WIN32)
        const std::wstring wpath = utf8ToWide (path);
        rt->session = std::make_unique<Ort::Session> (*ortEnv_, wpath.c_str(), sessionOptions_);
#else
        rt->session = std::make_unique<Ort::Session> (*ortEnv_, path.c_str(), sessionOptions_);
#endif
        inspectSessionIO (*rt);
        ensureHiddenState (*rt);
    }
    catch (const Ort::Exception& e)
    {
        setError (std::string ("ORT load failed: ") + e.what());
        return nullptr;
    }
    catch (const std::exception& e)
    {
        setError (std::string ("Load failed: ") + e.what());
        return nullptr;
    }
#else
    setError ("Built without ONNX Runtime (NEPI_HAS_ONNXRUNTIME=0)");
    return rt; // still return placeholder-capable runtime
#endif

    return rt;
}

#if NEPI_ORT_ENABLED
void InferenceEngine::inspectSessionIO (HeadRuntime& rt)
{
    if (! rt.session)
        return;

    const size_t nIn = rt.session->GetInputCount();
    const size_t nOut = rt.session->GetOutputCount();

    rt.inputNames.clear();
    rt.outputNames.clear();
    rt.inputNamePtrs.clear();
    rt.outputNamePtrs.clear();

    for (size_t i = 0; i < nIn; ++i)
    {
        auto nameAlloc = rt.session->GetInputNameAllocated (i, allocator_);
        rt.inputNames.emplace_back (nameAlloc.get());
    }
    for (size_t i = 0; i < nOut; ++i)
    {
        auto nameAlloc = rt.session->GetOutputNameAllocated (i, allocator_);
        rt.outputNames.emplace_back (nameAlloc.get());
    }

    for (auto& s : rt.inputNames)
        rt.inputNamePtrs.push_back (s.c_str());
    for (auto& s : rt.outputNames)
        rt.outputNamePtrs.push_back (s.c_str());

    auto matchName = [] (const std::string& n, std::initializer_list<const char*> keys) -> bool
    {
        std::string lower = n;
        std::transform (lower.begin(), lower.end(), lower.begin(),
                        [] (unsigned char c) { return static_cast<char> (std::tolower (c)); });
        for (auto* k : keys)
        {
            if (lower.find (k) != std::string::npos)
                return true;
        }
        return false;
    };

    for (const auto& n : rt.inputNames)
    {
        if (matchName (n, { "state", "hidden", "h_in", "carry" }))
            rt.stateInputName = n;
        else if (matchName (n, { "midi", "note", "keyboard" }))
            rt.midiInputName = n;
        else if (matchName (n, { "audio", "input", "x" }))
            rt.audioInputName = n;
    }
    for (const auto& n : rt.outputNames)
    {
        if (matchName (n, { "state", "hidden", "h_out", "carry" }))
            rt.stateOutputName = n;
        else if (matchName (n, { "audio", "output", "y", "wave" }))
            rt.audioOutputName = n;
    }

    // Fallbacks by index if names are opaque
    if (rt.midiInputName.empty() && ! rt.inputNames.empty())
        rt.midiInputName = rt.inputNames.front();
    if (rt.audioOutputName.empty() && ! rt.outputNames.empty())
        rt.audioOutputName = rt.outputNames.front();

    rt.hasHiddenIO = ! rt.stateInputName.empty() && ! rt.stateOutputName.empty();
}

void InferenceEngine::ensureHiddenState (HeadRuntime& rt)
{
    if (! rt.session || ! rt.hasHiddenIO)
    {
        // Default XL-ish hidden size placeholder (H=256 style) for future graphs
        rt.hiddenShape = { 1, 256 };
        rt.hiddenState.assign (256, 0.0f);
        return;
    }

    for (size_t i = 0; i < rt.inputNames.size(); ++i)
    {
        if (rt.inputNames[i] != rt.stateInputName)
            continue;

        auto info = rt.session->GetInputTypeInfo (i);
        auto tinfo = info.GetTensorTypeAndShapeInfo();
        rt.hiddenShape = tinfo.GetShape();

        size_t count = 1;
        for (auto& d : rt.hiddenShape)
        {
            if (d < 0)
                d = 1; // replace dynamic dim
            count *= static_cast<size_t> (d);
        }
        rt.hiddenState.assign (count, 0.0f);
        return;
    }

    rt.hiddenShape = { 1, 256 };
    rt.hiddenState.assign (256, 0.0f);
}

void InferenceEngine::runOrtGraph (HeadRuntime& rt, const float* midiPlane, float* audioOut, int numFrames)
{
    if (! rt.session || rt.isPlaceholder)
    {
        if (audioOut != nullptr && numFrames > 0)
            std::fill (audioOut, audioOut + numFrames, 0.0f);
        return;
    }

    // Build tensors based on discovered I/O. Conservative layout:
    //   midi:  [1, numFrames, 88] or [numFrames, 88]
    //   state: rt.hiddenShape
    //   audio: [1, numFrames] or [numFrames]

    try
    {
        std::vector<Ort::Value> inputs;
        inputs.reserve (rt.inputNamePtrs.size());

        for (const auto& name : rt.inputNames)
        {
            if (! rt.stateInputName.empty() && name == rt.stateInputName)
            {
                inputs.push_back (Ort::Value::CreateTensor<float> (
                    memoryInfo_,
                    rt.hiddenState.data(),
                    rt.hiddenState.size(),
                    rt.hiddenShape.data(),
                    rt.hiddenShape.size()));
            }
            else if (! rt.midiInputName.empty() && name == rt.midiInputName)
            {
                const size_t elems = static_cast<size_t> (numFrames) * static_cast<size_t> (midiKeys_);
                rt.midiScratch.resize (elems, 0.0f);
                if (midiPlane != nullptr)
                    std::memcpy (rt.midiScratch.data(), midiPlane, elems * sizeof (float));

                std::vector<int64_t> shape = { 1, static_cast<int64_t> (numFrames), static_cast<int64_t> (midiKeys_) };
                inputs.push_back (Ort::Value::CreateTensor<float> (
                    memoryInfo_,
                    rt.midiScratch.data(),
                    rt.midiScratch.size(),
                    shape.data(),
                    shape.size()));
            }
            else
            {
                // Unknown extra input — feed zeros with rank-1 size 1
                static float zero = 0.0f;
                std::vector<int64_t> shape = { 1 };
                inputs.push_back (Ort::Value::CreateTensor<float> (
                    memoryInfo_, &zero, 1, shape.data(), shape.size()));
            }
        }

        auto outputs = rt.session->Run (Ort::RunOptions{ nullptr },
                                        rt.inputNamePtrs.data(),
                                        inputs.data(),
                                        inputs.size(),
                                        rt.outputNamePtrs.data(),
                                        rt.outputNamePtrs.size());

        for (size_t oi = 0; oi < outputs.size(); ++oi)
        {
            const auto& oname = rt.outputNames[oi];
            float* data = outputs[oi].GetTensorMutableData<float>();
            const auto count = outputs[oi].GetTensorTypeAndShapeInfo().GetElementCount();

            if (! rt.stateOutputName.empty() && oname == rt.stateOutputName)
            {
                const size_t n = std::min (count, rt.hiddenState.size());
                std::memcpy (rt.hiddenState.data(), data, n * sizeof (float));
            }
            else if (! rt.audioOutputName.empty() && oname == rt.audioOutputName)
            {
                if (audioOut != nullptr)
                {
                    const int n = std::min (numFrames, static_cast<int> (count));
                    std::memcpy (audioOut, data, static_cast<size_t> (n) * sizeof (float));
                    if (n < numFrames)
                        std::fill (audioOut + n, audioOut + numFrames, 0.0f);
                }
            }
        }
    }
    catch (const Ort::Exception& e)
    {
        setError (std::string ("ORT Run failed: ") + e.what());
        if (audioOut != nullptr && numFrames > 0)
            std::fill (audioOut, audioOut + numFrames, 0.0f);
    }
}
#endif // NEPI_ORT_ENABLED

bool InferenceEngine::loadHeadSync (int year)
{
    const ModelHeadInfo* info = nullptr;
    for (const auto& h : heads_)
    {
        if (h.year == year)
        {
            info = &h;
            break;
        }
    }
    if (info == nullptr)
    {
        setError ("Year not in manifest: " + std::to_string (year));
        return false;
    }

    auto rt = loadHeadFromDisk (*info);
    if (! rt)
        return false;

    std::atomic_store (&activeHead_, rt);
    activeYear_ = year;
    pendingYear_ = year;
    return true;
}

void InferenceEngine::backgroundLoadMain (int year)
{
    loading_ = true;
    pendingYear_ = year;

    const ModelHeadInfo* info = nullptr;
    for (const auto& h : heads_)
    {
        if (h.year == year)
        {
            info = &h;
            break;
        }
    }

    std::shared_ptr<HeadRuntime> rt;
    if (info != nullptr)
        rt = loadHeadFromDisk (*info);

    if (rt && ! shutdown_.load())
    {
        // Atomic swap — audio thread picks this up on next process()
        std::atomic_store (&activeHead_, rt);
        activeYear_ = year;
    }

    loading_ = false;
}

bool InferenceEngine::requestHeadAsync (int year)
{
    if (shutdown_.load())
        return false;

    if (year == activeYear_.load() && ! loading_.load())
        return true;

    std::lock_guard<std::mutex> lock (loadMutex_);

    if (loadThread_.joinable())
    {
        // If already loading same year, ignore; else wait for previous job
        if (loading_.load() && pendingYear_.load() == year)
            return true;
        loadThread_.join();
    }

    pendingYear_ = year;
    loadThread_ = std::thread ([this, year]() { backgroundLoadMain (year); });
    return true;
}

void InferenceEngine::process (const float* midiPlane, float* audioOut, int numFrames)
{
    if (audioOut == nullptr || numFrames <= 0)
        return;

    auto head = std::atomic_load (&activeHead_);
    if (! head)
    {
        std::fill (audioOut, audioOut + numFrames, 0.0f);
        return;
    }

#if NEPI_ORT_ENABLED
    if (head->session && ! head->isPlaceholder)
    {
        runOrtGraph (*head, midiPlane, audioOut, numFrames);
        return;
    }
#endif

    // Placeholder / no-ORT path: keep API warm, output silence, preserve "state" length
    std::fill (audioOut, audioOut + numFrames, 0.0f);
}
