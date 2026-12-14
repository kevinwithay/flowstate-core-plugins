#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>

namespace squish
{

/**
    2A-style opto compressor.

    The T4 cell is the whole sound: a fast attack, then a release that starts quick and
    keeps going — the harder it is working, the longer and slower the tail gets. That
    program dependence is modelled here with two release rates and a depth-dependent
    slow constant, rather than a single release knob.

    Peak Reduction is drive into the cell, Gain is makeup, and Limit tightens the ratio.
    HF emphasis leans the detector on the top end so cymbals and sibilance pull it down
    the way the hardware's pre-emphasis does.
*/
class OptoCompressor
{
public:
    struct Params
    {
        float peakReduction = 50.0f;   // 0 .. 100 -> up to ~30 dB of drive
        float gainDb        = 0.0f;
        bool  limit         = false;   // compress ~3:1, limit ~10:1
        float hfEmphasis    = 0.0f;    // 0 .. 100
        float mix           = 1.0f;
    };

    void prepare (double newSampleRate, int channels)
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        numChannels = juce::jlimit (1, 8, channels);
        reset();
    }

    void reset()
    {
        cell = 1.0f;
        detector = 0.0f;
        shelf.fill (0.0f);
    }

    void process (juce::AudioBuffer<float>& buffer, int channels, int numSamples, const Params& p)
    {
        const int ch = juce::jmin (channels, numChannels);
        if (numSamples <= 0 || ch <= 0)
            return;

        const float drive   = std::pow (10.0f, juce::jlimit (0.0f, 100.0f, p.peakReduction) * 0.003f);
        const float makeup  = std::pow (10.0f, p.gainDb * 0.05f);
        const float mix     = juce::jlimit (0.0f, 1.0f, p.mix);
        const float hf      = juce::jlimit (0.0f, 1.0f, p.hfEmphasis * 0.01f);
        const float ratio   = p.limit ? 10.0f : 3.0f;
        const float slope   = 1.0f / ratio - 1.0f;

        const float atk     = 1.0f - std::exp (-1.0f / (float) (0.010 * sampleRate));
        const float relFast = 1.0f - std::exp (-1.0f / (float) (0.060 * sampleRate));

        // one-pole for the detector's pre-emphasis shelf (about 1.8 kHz)
        const float shelfCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 1800.0f
                                                  / (float) sampleRate);

        constexpr float threshold = 0.25f;

        for (int i = 0; i < numSamples; ++i)
        {
            float peak = 0.0f;

            for (int c = 0; c < ch; ++c)
            {
                const auto* data = buffer.getReadPointer (c);
                const float x = data[i] * drive;

                shelf[(size_t) c] += shelfCoef * (x - shelf[(size_t) c]);
                const float emphasised = x + hf * 2.0f * (x - shelf[(size_t) c]);

                peak = juce::jmax (peak, std::abs (emphasised));
            }

            detector += atk * (peak - detector);

            const float target = detector > threshold ? std::pow (detector / threshold, slope) : 1.0f;

            if (target < cell)
            {
                cell += (target - cell) * atk;
            }
            else
            {
                // T4 release: quick first, then slow — slower the harder it was working.
                const float depth = juce::jlimit (0.0f, 1.0f, 1.0f - cell);
                const float slowSec = 0.35f + 3.2f * depth;
                const float relSlow = 1.0f - std::exp (-1.0f / (float) (slowSec * sampleRate));
                const float rel = cell < 0.55f ? relFast : relSlow;
                cell += (target - cell) * rel;
            }

            cell = juce::jlimit (0.0f, 1.0f, cell);

            for (int c = 0; c < ch; ++c)
            {
                const float dry = buffer.getSample (c, i);
                const float wet = tube (dry * drive * cell) * makeup;
                buffer.setSample (c, i, dry + (wet - dry) * mix);
            }
        }
    }

    float getReductionDb() const noexcept { return -20.0f * std::log10 (juce::jmax (1.0e-4f, cell)); }

private:
    /** Valve stage: soft, asymmetric, unity for normal levels. */
    static float tube (float x) noexcept
    {
        const float shaped = std::tanh (x * 1.25f) * 0.8f;
        return shaped + 0.05f * (shaped * shaped - 0.15f);
    }

    double sampleRate = 48000.0;
    int numChannels = 2;

    float cell = 1.0f;
    float detector = 0.0f;
    std::array<float, 8> shelf {};
};

} // namespace squish
