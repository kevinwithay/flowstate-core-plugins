#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>

namespace squish
{

/**
    76-style FET compressor.

    Feedback topology: the detector reads the *output* of the gain cell, so the knee
    and the attack sharpness come from the loop rather than a feed-forward curve. The
    threshold is fixed — INPUT is what drives the FET — and RATIO decides how hard the
    cell pulls back. All-buttons drops it into the fast, ugly, useful setting.

    Everything is stereo-linked off the loudest channel, which is how the hardware
    behaves when it is strapped.
*/
class FetCompressor
{
public:
    struct Params
    {
        float inputDb    = 0.0f;
        float outputDb   = 0.0f;
        float attackMs   = 0.2f;     // 0.02 .. 5
        float releaseMs  = 120.0f;   // 20 .. 2000
        float ratio      = 4.0f;     // 4, 8, 12, 20
        bool  allButtons = false;    // 40:1, fastest attack, fixed fast release
        float mix        = 1.0f;     // 0 .. 1
    };

    void prepare (double newSampleRate, int channels)
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        numChannels = juce::jlimit (1, 8, channels);
        reset();
    }

    void reset()
    {
        env = 0.0f;
        gain = 1.0f;
        yPrev.fill (0.0f);
    }

    void process (juce::AudioBuffer<float>& buffer, int channels, int numSamples, const Params& p)
    {
        const int ch = juce::jmin (channels, numChannels);
        if (numSamples <= 0 || ch <= 0)
            return;

        const float inputGain  = std::pow (10.0f, p.inputDb * 0.05f);
        const float outputGain = std::pow (10.0f, p.outputDb * 0.05f);
        const float mix        = juce::jlimit (0.0f, 1.0f, p.mix);

        const float ratio = p.allButtons ? 40.0f : juce::jmax (1.0f, p.ratio);
        const float atkMs = p.allButtons ? 0.02f : juce::jlimit (0.02f, 5.0f, p.attackMs);
        const float relMs = p.allButtons ? 80.0f : juce::jlimit (20.0f, 2000.0f, p.releaseMs);

        const float atk = 1.0f - std::exp (-1.0f / (float) (atkMs * 0.001 * sampleRate));
        const float rel = 1.0f - std::exp (-1.0f / (float) (relMs * 0.001 * sampleRate));

        constexpr float threshold = 0.30f;              // fixed, driven from the input
        const float slope = 1.0f / ratio - 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            // Feedback: detect the loudest of what the cell produced last sample.
            float level = 0.0f;
            for (int c = 0; c < ch; ++c)
                level = juce::jmax (level, std::abs (yPrev[(size_t) c]));

            env += (level > env ? atk : rel) * (level - env);

            const float target = env > threshold ? std::pow (env / threshold, slope) : 1.0f;
            gain = juce::jlimit (0.0f, 1.0f, target);

            for (int c = 0; c < ch; ++c)
            {
                const float dry = buffer.getSample (c, i);
                const float in  = fetCurve (dry * inputGain) * gain;
                yPrev[(size_t) c] = in;

                buffer.setSample (c, i, (dry + (in * outputGain - dry) * mix));
            }
        }
    }

    /** Roughly the current gain reduction in dB, for the meter. */
    float getReductionDb() const noexcept { return -20.0f * std::log10 (juce::jmax (1.0e-4f, gain)); }

private:
    /** FET transfer: unity at small signals, soft and slightly asymmetric when hit. */
    static float fetCurve (float x) noexcept
    {
        const float shaped = std::tanh (x * 1.6f) * 0.625f;
        return shaped + 0.035f * (shaped * shaped - 0.12f);   // a little second harmonic
    }

    double sampleRate = 48000.0;
    int numChannels = 2;

    float env = 0.0f;
    float gain = 1.0f;
    std::array<float, 8> yPrev {};
};

} // namespace squish
