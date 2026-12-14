#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "SampleBrowserComponent.h"
#include "WaveformComponent.h"

class BangBangAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit BangBangAudioProcessorEditor (BangBangAudioProcessor&);
    ~BangBangAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void setupSlider (juce::Slider& slider, juce::Label& label,
                      const juce::String& name, const juce::String& suffix);

    BangBangAudioProcessor& proc;

    WaveformComponent   waveform;
    TransientMeter      meter;
    SampleBrowserComponent browser;

    juce::Slider thresholdSlider, mixSlider, gainSlider;
    juce::Label  thresholdLabel, mixLabel, gainLabel;
    juce::Label  titleLabel, sampleLabel;

    std::unique_ptr<SliderAttachment> thresholdAttachment, mixAttachment, gainAttachment;

    std::vector<float> pendingSamples;

    struct EditorLookAndFeel;
    std::unique_ptr<EditorLookAndFeel> lookAndFeel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BangBangAudioProcessorEditor)
};
