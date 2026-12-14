#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

//==============================================================================
class SquishLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SquishLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float rotStartAngle, float rotEndAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
};

//==============================================================================
class SquishAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SquishAudioProcessorEditor (SquishAudioProcessor&);
    ~SquishAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    class HorizontalGrMeter;
    class FlutedKnob;

    void timerCallback() override;
    void buildBackground (int w, int h);

    SquishAudioProcessor& processor;
    SquishLookAndFeel lookAndFeel;

    // Preset selector
    juce::ComboBox presetBox;

    // 16-Segment Gain Reduction meter
    std::unique_ptr<HorizontalGrMeter> grMeter;

    // Distortion LEDs (1% THD and 3% Redline)
    bool thd1On = false;
    bool thd3On = false;
    juce::Rectangle<int> thd1LedBounds;
    juce::Rectangle<int> thd3LedBounds;

    // 4 Main Knobs + Mix
    std::vector<std::unique_ptr<FlutedKnob>> knobs;
    std::vector<std::unique_ptr<juce::Label>> knobLabels;
    std::vector<std::unique_ptr<juce::Label>> valueLabels;

    // Ratio Section
    std::vector<juce::Rectangle<int>> ratioLedBounds;
    std::unique_ptr<juce::TextButton> ratioStepButton;
    int currentRatioIndex = 3;

    // Detector Section
    std::unique_ptr<juce::TextButton> detHpBtn;
    std::unique_ptr<juce::TextButton> detBellBtn;
    std::unique_ptr<juce::TextButton> detLinkBtn;

    // Audio Section
    std::unique_ptr<juce::TextButton> audHpBtn;
    std::unique_ptr<juce::TextButton> audDist2Btn;
    std::unique_ptr<juce::TextButton> audDist3Btn;

    // Opto Switch
    std::unique_ptr<juce::TextButton> optoBtn;

    // APVTS Attachments
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;

    juce::Image panelImage;

    void selectRatio (int index);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SquishAudioProcessorEditor)
};
