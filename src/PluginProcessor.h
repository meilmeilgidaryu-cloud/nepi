#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "InferenceEngine.h"
#include "LockFreeRingBuffer.h"
#include "PianoSSMEngine.h"

#include <array>
#include <atomic>
#include <cmath>
#include <thread>
#include <vector>

class NepiAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kFrameSize = 512;
    static constexpr int kTargetSampleRate = 44100;

    struct AudioFrame
    {
        std::array<float, kFrameSize> samples {};
        int valid = 0;
    };

    NepiAudioProcessor();
    ~NepiAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "nepi"; }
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
    const juce::AudioProcessorValueTreeState& getAPVTS() const noexcept { return apvts; }

    InferenceEngine& getInferenceEngine() noexcept { return inference; }
    const InferenceEngine& getInferenceEngine() const noexcept { return inference; }

    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(); }
    bool isSampleRateOk() const noexcept
    {
        return std::abs (currentSampleRate.load() - static_cast<double> (kTargetSampleRate)) < 1.0;
    }

    juce::String getStatusText() const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void workerLoop();
    void applyHeadFromParameter();

    juce::AudioProcessorValueTreeState apvts;

    InferenceEngine inference;
    PianoSSMEngine fallbackEngine;

    LockFreeRingBuffer<AudioFrame> requestRing { 32 };
    LockFreeRingBuffer<AudioFrame> responseRing { 32 };

    std::vector<float> monoScratch;
    std::vector<float> dryScratch;
    int fifoWritePos = 0;
    std::array<float, kFrameSize> fifoGather {};

    std::thread workerThread;
    std::atomic<bool> workerRunning { false };

    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<int> currentBlockSize { 512 };

    std::atomic<int> lastActiveYear { 0 };
    juce::String lastHeadId;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NepiAudioProcessor)
};
