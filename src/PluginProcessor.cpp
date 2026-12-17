#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace
{
juce::StringArray headChoicesFromEngine (const InferenceEngine& eng)
{
    juce::StringArray ids;
    for (const auto& h : eng.heads())
        ids.add (h.id);
    if (ids.isEmpty())
    {
        ids.add ("2004");
        ids.add ("2006");
        ids.add ("2008");
        ids.add ("2009");
        ids.add ("2011");
        ids.add ("2013");
        ids.add ("2014");
        ids.add ("2015");
        ids.add ("2017");
        ids.add ("2018");
    }
    return ids;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout NepiAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray headIds;
    headIds.add ("2004");
    headIds.add ("2006");
    headIds.add ("2008");
    headIds.add ("2009");
    headIds.add ("2011");
    headIds.add ("2013");
    headIds.add ("2014");
    headIds.add ("2015");
    headIds.add ("2017");
    headIds.add ("2018");

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "head", 1 },
        "Multi-Head Year",
        headIds,
        9)); // default 2018

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "inputGain", 1 },
        "Input Gain",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 },
        "Dry/Wet",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        1.0f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 },
        "Bypass",
        false));

    return { params.begin(), params.end() };
}

NepiAudioProcessor::NepiAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NEPI", createParameterLayout())
{
    inference.initialize ({});

    const auto choices = headChoicesFromEngine (inference);
    juce::ignoreUnused (choices);

    workerRunning.store (true);
    workerThread = std::thread ([this] { workerLoop(); });
}

NepiAudioProcessor::~NepiAudioProcessor()
{
    workerRunning.store (false);
    if (workerThread.joinable())
        workerThread.join();
}

bool NepiAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void NepiAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);
    currentBlockSize.store (samplesPerBlock);

    monoScratch.assign (static_cast<size_t> (samplesPerBlock), 0.0f);
    dryScratch.assign (static_cast<size_t> (samplesPerBlock), 0.0f);
    fifoWritePos = 0;
    fifoGather.fill (0.0f);

    requestRing.clear();
    responseRing.clear();

    fallbackEngine.prepare (sampleRate, samplesPerBlock);
    inference.resetState();
    applyHeadFromParameter();
}

void NepiAudioProcessor::releaseResources()
{
    requestRing.clear();
    responseRing.clear();
    fallbackEngine.reset();
}

void NepiAudioProcessor::applyHeadFromParameter()
{
    if (auto* p = apvts.getParameter ("head"))
    {
        const int idx = static_cast<int> (p->convertFrom0to1 (p->getValue()) + 0.5f);
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p))
        {
            const auto id = choice->choices[idx];
            if (id.isNotEmpty() && id != lastHeadId)
            {
                inference.requestHeadSwitch (id.toStdString());
                lastHeadId = id;
            }
        }
    }
}

void NepiAudioProcessor::workerLoop()
{
    AudioFrame req;
    AudioFrame resp;

    while (workerRunning.load (std::memory_order_acquire))
    {
        bool didWork = false;

        while (requestRing.pop (req))
        {
            didWork = true;
            resp = req;

            if (inference.isReady())
            {
                inference.processFrame (resp.samples.data(), resp.valid, false);
            }
            // else keep input as mild passthrough content already in resp

            // Drop oldest response if full to avoid blocking audio thread forever
            if (! responseRing.push (resp))
            {
                AudioFrame discard;
                responseRing.pop (discard);
                responseRing.push (resp);
            }
        }

        if (! didWork)
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
    }
}

void NepiAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    applyHeadFromParameter();

    const bool bypass = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    const float gainDb = apvts.getRawParameterValue ("inputGain")->load();
    const float mix = apvts.getRawParameterValue ("mix")->load();
    const float gainLin = juce::Decibels::decibelsToGain (gainDb);

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    if (bypass || numCh < 1)
    {
        midi.clear();
        return;
    }

    // Build mono from output bus (synth: silence in, generate/process)
    // For synth we synthesize/process into monoScratch from zeros + MIDI later.
    for (int i = 0; i < numSamples; ++i)
    {
        float m = 0.0f;
        if (getTotalNumInputChannels() > 0)
        {
            for (int c = 0; c < getTotalNumInputChannels(); ++c)
                m += buffer.getSample (c, i);
            m /= static_cast<float> (getTotalNumInputChannels());
        }
        monoScratch[static_cast<size_t> (i)] = m * gainLin;
        dryScratch[static_cast<size_t> (i)] = monoScratch[static_cast<size_t> (i)];
    }

    // Gather into 512-sample frames → request ring; pull responses when available
    std::vector<float> wet (static_cast<size_t> (numSamples), 0.0f);
    int outPos = 0;

    for (int i = 0; i < numSamples; ++i)
    {
        fifoGather[static_cast<size_t> (fifoWritePos++)] = monoScratch[static_cast<size_t> (i)];

        if (fifoWritePos >= kFrameSize)
        {
            AudioFrame frame;
            frame.valid = kFrameSize;
            std::memcpy (frame.samples.data(), fifoGather.data(), sizeof (float) * kFrameSize);
            fifoWritePos = 0;

            if (! requestRing.push (frame))
            {
                // Ring full: drop frame to avoid blocking (prevent XRun)
            }
        }

        // Non-blocking consume of finished frames for continuous output
        AudioFrame resp;
        if (responseRing.pop (resp))
        {
            const int n = juce::jmin (resp.valid, kFrameSize);
            for (int s = 0; s < n && outPos < numSamples; ++s, ++outPos)
                wet[static_cast<size_t> (outPos)] = resp.samples[static_cast<size_t> (s)];
        }
    }

    // If no wet yet (warmup), use dry to avoid dropouts
    for (int i = 0; i < numSamples; ++i)
    {
        const float d = dryScratch[static_cast<size_t> (i)];
        const float w = (i < outPos) ? wet[static_cast<size_t> (i)] : d;
        const float y = d * (1.0f - mix) + w * mix;

        if (numCh >= 1)
            buffer.setSample (0, i, y);
        if (numCh >= 2)
            buffer.setSample (1, i, y);
    }

    lastActiveYear.store (inference.activeYear());
    midi.clear();
}

juce::String NepiAudioProcessor::getStatusText() const
{
    juce::String s;
    s << "SR " << juce::String (currentSampleRate.load(), 1) << " Hz";
    if (! isSampleRateOk())
        s << " (want 44100)";

    s << "  |  Head " << inference.activeHeadId();
    if (inference.isLoading())
        s << " (loading)";
    else if (inference.isReady())
        s << " ready";
    else
        s << " placeholder";

    const auto err = inference.lastError();
    if (! err.empty())
        s << "  |  " << err;

    return s;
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
