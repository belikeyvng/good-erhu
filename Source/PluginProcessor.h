#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "ErhuEngine.h"

class ErhuProcessor : public juce::AudioProcessor
{
public:
    // Keyswitches: MIDI notes 24..28  (C2, C#2, D2, D#2, E2 in FL Studio's naming, where C5 = middle C)
    static constexpr int kKeyswitchBase = 24;

    ErhuProcessor();
    ~ErhuProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.6; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // UI <-> audio thread communication (lock-free)
    std::atomic<int> activeArticulation { 0 };     // written by audio thread, read by UI
    std::atomic<int> uiArticulationRequest { -1 }; // written by UI, consumed by audio thread

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi (const juce::MidiMessage& m);
    void pullParameters();

    erhu::Engine engine;

    std::atomic<float>* pMaster = nullptr; std::atomic<float>* pVibAuto = nullptr; std::atomic<float>* pVibRate = nullptr;
    std::atomic<float>* pVibDelay = nullptr; std::atomic<float>* pPressure = nullptr; std::atomic<float>* pBowPos = nullptr;
    std::atomic<float>* pBright = nullptr; std::atomic<float>* pBody = nullptr; std::atomic<float>* pNoise = nullptr;
    std::atomic<float>* pHuman = nullptr; std::atomic<float>* pPorta = nullptr; std::atomic<float>* pScoopC = nullptr;
    std::atomic<float>* pScoopT = nullptr; std::atomic<float>* pTrem = nullptr; std::atomic<float>* pBend = nullptr;
    std::atomic<float>* pAttack = nullptr; std::atomic<float>* pRelease = nullptr; std::atomic<float>* pLegato = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ErhuProcessor)
};
