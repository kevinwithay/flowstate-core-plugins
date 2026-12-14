#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "SpscRing.h"
#include "TransientDetector.h"

class BangBangAudioProcessor : public juce::AudioProcessor
{
public:
    BangBangAudioProcessor();
    ~BangBangAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi()  const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int size) override;

    // ---- Display data shared with the editor (lock-free) ----
    struct Hit
    {
        int64_t samplePos;
        float   velocity;
    };

    juce::AudioProcessorValueTreeState apvts;

    SpscRing<float> waveformRing { 1u << 16 };  // raw input samples for the display
    SpscRing<Hit>   hitRing      { 512 };       // detected hits for the markers

    std::atomic<float> transientScore   { 0.0f };  // max fast/slow score of last block
    std::atomic<int64_t> totalSamplesPlayed { 0 };

    // ---- Sample management (message thread loads, audio thread plays) ----
    void loadSampleFile (const juce::File& file);
    juce::String getLoadedSampleName() const;
    juce::String getLoadedSamplePath() const;   // empty for the built-in hit

    // ---- Sample library root folders (persisted in plugin state) ----
    void setRootFolders (const juce::StringArray& folders);
    juce::StringArray getRootFolders() const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void makeDefaultSample (double sampleRate);
    void setSample (std::unique_ptr<juce::AudioBuffer<float>> buffer,
                    double fileRate, const juce::String& name,
                    const juce::String& path, bool isDefault);

    TransientDetector detector;
    juce::SmoothedValue<float> gainSmoothed;
    juce::SmoothedValue<float> mixSmoothed;

    // Sample buffer guarded by a spin lock (held only for a pointer swap).
    mutable juce::SpinLock sampleLock;
    std::unique_ptr<juce::AudioBuffer<float>> ownedSample; // owns the current buffer
    juce::AudioBuffer<float>* sampleBuf  = nullptr;        // alias for the audio thread
    int         sampleLen       = 0;
    double      sampleFileRate  = 48000.0;
    bool        sampleIsDefault = true;
    juce::String sampleName { "Built-in hit" };
    juce::String samplePath;                       // guarded by sampleLock
    juce::String rootFoldersCsv;                   // guarded by sampleLock, newline-separated
    std::vector<std::unique_ptr<juce::AudioBuffer<float>>> retiredBuffers;

    // Audio-thread-only playback state
    double playPos  = -1.0;
    float  playVel  = 0.0f;

    juce::AudioFormatManager formatManager;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BangBangAudioProcessor)
};
