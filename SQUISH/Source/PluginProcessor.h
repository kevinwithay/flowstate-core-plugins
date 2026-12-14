#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "SquishCore.h"

class SquishAudioProcessor : public juce::AudioProcessor
{
public:
    SquishAudioProcessor();
    ~SquishAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SQUISH"; }
    bool acceptsMidi()  const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Smoothed visual metrics for the editor
    std::atomic<float> grDisplayDb { 0.0f };
    std::atomic<float> thd1Percent { 0.0f };
    std::atomic<float> thd3Percent { 0.0f };
    std::atomic<bool>  optoActive  { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void updateSmoothedValues();
    void updateEngineKnobs();

    std::atomic<float>* inputKnobParam    = nullptr;
    std::atomic<float>* outputKnobParam   = nullptr;
    std::atomic<float>* attackKnobParam   = nullptr;
    std::atomic<float>* releaseKnobParam  = nullptr;
    std::atomic<float>* mixPctParam       = nullptr;
    std::atomic<float>* ratioParam        = nullptr;
    std::atomic<float>* detectorHpParam   = nullptr;
    std::atomic<float>* detectorBellParam = nullptr;
    std::atomic<float>* linkParam         = nullptr;
    std::atomic<float>* audioHpParam      = nullptr;
    std::atomic<float>* distModeParam     = nullptr;
    std::atomic<float>* optoParam         = nullptr;

    juce::SmoothedValue<float> inputSm, outputSm, attackSm, releaseSm, mixSm;
    SquishCore engine;
    int currentProgramIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SquishAudioProcessor)
};
