#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdint>
#include <utility>
#include <vector>

// Scrolling waveform view with velocity-scaled hit markers.
class WaveformComponent : public juce::Component
{
public:
    explicit WaveformComponent (double sampleRate = 48000.0);

    void setSampleRate (double sampleRate);
    void appendSamples (const float* samples, int num);
    /** Absolute sample position of the newest sample. Hit markers use the same
        clock, so this must come from the processor, not from a local counter. */
    void setEndPosition (int64_t pos);
    void addHit (int64_t samplePos, float velocity);
    void paint (juce::Graphics& g) override;

private:
    void prune();

    std::vector<float> wave;
    std::vector<std::pair<int64_t, float>> hits; // sorted by position
    int64_t  endPos       = 0;
    double   sampleRate   = 48000.0;
    int      windowSamples = 96000;

    static const juce::Colour bgColor;
    static const juce::Colour waveColor;
    static const juce::Colour hitColor;
};

// Horizontal bar showing the live transient score with a threshold tick.
class TransientMeter : public juce::Component
{
public:
    void setLevel (float score)      { this->score = score; repaint(); }
    void setThreshold (float ratio)  { this->threshold = ratio; repaint(); }
    void paint (juce::Graphics& g) override;

    // Score 1x..12x maps logarithmically to 0..1
    static float positionOf (float score);

private:
    float score     = 1.0f;
    float threshold = 4.0f;
};
