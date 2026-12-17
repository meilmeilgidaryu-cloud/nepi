#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::StringArray buildYearChoices()
{
    // Keep in sync with models_manifest.json Multi-Head years
    return { "2004", "2006", "2008", "2009", "2011", "2013", "2014", "2015", "2017", "2018" };
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout NepiAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "year", 1 },
        "Model Year",
        buildYearChoices(),
        9)); // default 2018 (last index)

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "inputGain", 1 },
        "Input Gain",
        juce::NormalisableRange<float> { 0.0f, 2.0f, 0.001f, 0.5f },
        1.0f,
        juce::AudioParameterFloatAttributes().withLabel ("x")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 },
        "Dry/Wet",
        juce::NormalisableRange<float> { 0.0f, 1.0f, 0.001f },
        1.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 },
        "Bypass",
        false));

    return { params.begin(), params.end() };
}

NepiAudioProcessor::NepiAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NEPI_PARAMS", createParameterLayout())
{
    apvts.addParameterListener ("year", this);
    apvts.addParameterListener ("bypass", this);

    setStatus ("Constructed — waiting for prepareToPlay");
}

NepiAudioProcessor::~NepiAudioProcessor()
{
    apvts.removeParameterListener ("year", this);
    apvts.removeParameterListener ("bypass", this);
    stopWorker();
    engine.getInference().shutdown();
}

void NepiAudioProcessor::setStatus (const juce::String& s)
{
    const juce::SpinLock::ScopedLockType lock (statusLock_);
    statusMessage_ = s;
}

juce::String NepiAudioProcessor::getStatusMessage() const
{
    const juce::SpinLock::ScopedLockType lock (statusLock_);
    return statusMessage_;
}

bool NepiAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::disabled())
        return false;

    return true;
}

void NepiAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    reportedSampleRate = static_cast<int> (std::lround (sampleRate));
    sampleRateOk = std::abs (sampleRate - kTargetSampleRate) < 1.0;

    midiPlaneScratch_.assign (static_cast<size_t> (samplesPerBlock * kMidiKeys), 0.0f);
    wetScratch_.assign (static_cast<size_t> (samplesPerBlock), 0.0f);
    dryScratch_.assign (static_cast<size_t> (samplesPerBlock), 0.0f);

    for (int i = 0; i < kMidiKeys; ++i)
    {
        keyLevel_[i] = 0.0f;
        keyTarget_[i] = 0.0f;
    }

    requestRing_.clear();
    responseRing_.clear();

    // Resolve models: ProgramData → exe-relative → ./models
    const juce::File programData ("C:/ProgramData/Piano-SSM XL/models");
    const juce::File exeModels = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                                     .getParentDirectory()
                                     .getChildFile ("models");
    const juce::File cwdModels = juce::File::getCurrentWorkingDirectory().getChildFile ("models");

    juce::String modelsDir;
    if (programData.getChildFile ("models_manifest.json").existsAsFile()
        || programData.getChildFile ("PianoSSM_XL_MH_2018_44100.onnx").existsAsFile())
        modelsDir = programData.getFullPathName();
    else if (exeModels.getChildFile ("models_manifest.json").existsAsFile()
             || exeModels.getChildFile ("PianoSSM_XL_MH_2018_44100.onnx").existsAsFile())
        modelsDir = exeModels.getFullPathName();
    else
        modelsDir = cwdModels.getFullPathName();

    const int heads = engine.loadHeadsFromDirectory (modelsDir.toStdString());
    engine.prepare (sampleRate, samplesPerBlock);
    engineReady = (heads > 0);
    activeModelYear = engine.getActiveYear();

    if (! sampleRateOk)
        setStatus ("WARN: host SR " + juce::String (sampleRate, 1)
                   + " Hz — model expects 44100 Hz | models: " + modelsDir
                   + " | heads=" + juce::String (heads));
    else
        setStatus ("Ready | 44.1 kHz | models: " + modelsDir
                   + " | heads=" + juce::String (heads)
                   + " | year=" + juce::String (activeModelYear.load()));

    // Apply current year choice from APVTS
    if (auto* yearParam = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("year")))
    {
        const int idx = yearParam->getIndex();
        const int year = yearParam->choices[idx].getIntValue();
        engine.requestYear (year);
        activeModelYear = year;
    }

    startWorker();
}

void NepiAudioProcessor::releaseResources()
{
    stopWorker();
    engine.reset();
    requestRing_.clear();
    responseRing_.clear();
    setStatus ("Released");
}

void NepiAudioProcessor::startWorker()
{
    stopWorker();
    workerShouldExit_ = false;
    workerRunning_ = true;
    workerThread_ = std::thread ([this]() { workerLoop(); });
}

void NepiAudioProcessor::stopWorker()
{
    workerShouldExit_ = true;
    if (workerThread_.joinable())
        workerThread_.join();
    workerRunning_ = false;
}

void NepiAudioProcessor::workerLoop()
{
    NepiAudioFrame frame;

    while (! workerShouldExit_.load (std::memory_order_acquire))
    {
        if (! requestRing_.pop (frame))
        {
            std::this_thread::sleep_for (std::chrono::microseconds (100));
            continue;
        }

        // Heavy path: ONNX / SSM inference off the audio thread
        engine.getInference().process (frame.midiPlane, frame.audioMono, frame.numFrames);

        // Drop if consumer is behind (keep latest)
        NepiAudioFrame discarded;
        while (responseRing_.full() && responseRing_.pop (discarded))
        {
        }

        responseRing_.push (frame);
        activeModelYear = engine.getActiveYear();
    }
}

void NepiAudioProcessor::parameterChanged (const juce::String& parameterID, float /*newValue*/)
{
    if (parameterID == "year")
    {
        if (auto* yearParam = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("year")))
        {
            const int year = yearParam->choices[yearParam->getIndex()].getIntValue();
            engine.requestYear (year);
            setStatus ("Head switch requested → " + juce::String (year)
                       + (engine.getInference().isLoading() ? " (loading…)" : ""));
        }
    }
}

void NepiAudioProcessor::buildMidiPlaneFromBuffer (const juce::MidiBuffer& midi, int numFrames)
{
    // Update key targets from MIDI events
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            const int key = juce::jlimit (0, kMidiKeys - 1, msg.getNoteNumber() - 21); // A0=21
            keyTarget_[key] = juce::jlimit (0.0f, 1.0f, msg.getFloatVelocity());
        }
        else if (msg.isNoteOff())
        {
            const int key = juce::jlimit (0, kMidiKeys - 1, msg.getNoteNumber() - 21);
            keyTarget_[key] = 0.0f;
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            for (int k = 0; k < kMidiKeys; ++k)
                keyTarget_[k] = 0.0f;
        }
    }

    // Smooth gate envelope per sample into plane [frame, key]
    constexpr float attack = 0.002f;
    constexpr float release = 0.001f;

    if ((int) midiPlaneScratch_.size() < numFrames * kMidiKeys)
        midiPlaneScratch_.assign ((size_t) numFrames * kMidiKeys, 0.0f);

    for (int f = 0; f < numFrames; ++f)
    {
        for (int k = 0; k < kMidiKeys; ++k)
        {
            const float target = keyTarget_[k];
            float& level = keyLevel_[k];
            const float coeff = (target > level) ? attack : release;
            level += (target - level) * coeff * 64.0f; // scale vs block density
            if (level < 1.0e-5f)
                level = 0.0f;
            midiPlaneScratch_[(size_t) f * kMidiKeys + (size_t) k] = level;
        }
    }
}

void NepiAudioProcessor::applyGainAndMix (juce::AudioBuffer<float>& buffer,
                                          const float* wetMono,
                                          int numFrames,
                                          float inputGain,
                                          float mix,
                                          bool bypassed)
{
    const int numCh = buffer.getNumChannels();

    if (bypassed)
    {
        // Synth: bypass → silence (no audio input bus)
        buffer.clear();
        return;
    }

    const float wetGain = juce::jlimit (0.0f, 1.0f, mix) * inputGain;
    const float dryGain = (1.0f - juce::jlimit (0.0f, 1.0f, mix));

    // Dry path for a synth is silence; keep formula for future side-chain
    for (int ch = 0; ch < numCh; ++ch)
    {
        auto* out = buffer.getWritePointer (ch);
        for (int i = 0; i < numFrames; ++i)
        {
            const float wet = wetMono != nullptr ? wetMono[i] : 0.0f;
            out[i] = wet * wetGain; // dry=0 for pure synth
            juce::ignoreUnused (dryGain);
        }
    }
}

void NepiAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numFrames = buffer.getNumSamples();
    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numFrames);

    const bool bypassed = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    const float inputGain = apvts.getRawParameterValue ("inputGain")->load();
    const float mix = apvts.getRawParameterValue ("mix")->load();

    if (bypassed || numFrames <= 0 || numFrames > NepiAudioFrame::maxFrames)
    {
        buffer.clear();
        midi.clear();
        return;
    }

    buildMidiPlaneFromBuffer (midi, numFrames);
    midi.clear();

    // --- push work to inference worker (non-blocking) ---
    NepiAudioFrame req;
    req.numFrames = numFrames;
    req.sequence = frameSequence_.fetch_add (1, std::memory_order_relaxed) + 1;
    const size_t planeBytes = (size_t) numFrames * kMidiKeys * sizeof (float);
    std::memcpy (req.midiPlane, midiPlaneScratch_.data(), planeBytes);
    std::memset (req.audioMono, 0, (size_t) numFrames * sizeof (float));

    // If ring is full, drop oldest request to avoid blocking audio thread
    NepiAudioFrame discarded;
    while (requestRing_.full() && requestRing_.pop (discarded))
    {
    }
    requestRing_.push (req);

    // --- pull latest completed response (lock-free) ---
    NepiAudioFrame resp;
    bool got = false;
    while (responseRing_.pop (resp))
        got = true;

    if ((int) wetScratch_.size() < numFrames)
        wetScratch_.assign ((size_t) numFrames, 0.0f);

    if (got && resp.numFrames > 0)
    {
        const int n = juce::jmin (numFrames, resp.numFrames);
        std::memcpy (wetScratch_.data(), resp.audioMono, (size_t) n * sizeof (float));
        if (n < numFrames)
            std::fill (wetScratch_.begin() + n, wetScratch_.begin() + numFrames, 0.0f);
    }
    else
    {
        // Underrun: silence (worker still warming / placeholder weights)
        std::fill (wetScratch_.begin(), wetScratch_.begin() + numFrames, 0.0f);
    }

    applyGainAndMix (buffer, wetScratch_.data(), numFrames, inputGain, mix, false);

    activeModelYear = engine.getActiveYear();
}

void NepiAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void NepiAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* NepiAudioProcessor::createEditor()
{
    return new NepiAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NepiAudioProcessor();
}
