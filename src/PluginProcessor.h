#pragma once

#include <JuceHeader.h>
#include "PianoSSMEngine.h"
#include "LockFreeRingBuffer.h"

#include <atomic>
#include <thread>
#include <vector>

class NepiAudioProcessor : public juce::AudioProcessor,
                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    NepiAudioProcessor();
    ~NepiAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    PianoSSMEngine& getEngine() noexcept { return engine; }

    /** UI status (message thread). */
    juce::String getStatusMessage() const;
    int getReportedSampleRate() const { return reportedSampleRate.load(); }
    int getActiveModelYear() const { return activeModelYear.load(); }
    bool isEngineReady() const { return engineReady.load(); }

    static constexpr int kMidiKeys = 88;
    static constexpr double kTargetSampleRate = 44100.0;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    void startWorker();
    void stopWorker();
    void workerLoop();

    void buildMidiPlaneFromBuffer (const juce::MidiBuffer& midi, int numFrames);
    void applyGainAndMix (juce::AudioBuffer<float>& buffer,
                          const float* wetMono,
                          int numFrames,
                          float inputGain,
                          float mix,
                          bool bypassed);

    juce::AudioProcessorValueTreeState apvts;
    PianoSSMEngine engine;

    // --- lock-free queues (audio <-> worker) ---
    LockFreeRingBuffer<NepiAudioFrame> requestRing_ { 32 };
    LockFreeRingBuffer<NepiAudioFrame> responseRing_ { 32 };

    std::thread workerThread_;
    std::atomic<bool> workerRunning_ { false };
    std::atomic<bool> workerShouldExit_ { false };
    std::atomic<uint64_t> frameSequence_ { 0 };

    // Voice state for MIDI → continuous plane (audio thread only)
    float keyLevel_[kMidiKeys] {};
    float keyTarget_[kMidiKeys] {};

    std::vector<float> midiPlaneScratch_;
    std::vector<float> wetScratch_;
    std::vector<float> dryScratch_;

    std::atomic<int> reportedSampleRate { 44100 };
    std::atomic<int> activeModelYear { 0 };
    std::atomic<bool> engineReady { false };
    std::atomic<bool> sampleRateOk { true };

    mutable juce::SpinLock statusLock_;
    juce::String statusMessage_ { "Idle" };

    void setStatus (const juce::String& s);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NepiAudioProcessor)
};
