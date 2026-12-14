#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

// Adaptive transient detector.
//
// Runs a fast envelope follower and a slow (background) envelope follower over
// the input. The ratio between them is the "transient score": a drum hit makes
// the fast envelope jump while the slow one lags, producing a large score.
// When the score crosses the threshold (and the absolute level is above the
// noise floor) a hit is emitted with a velocity derived from the peak level.
class TransientDetector
{
public:
    // Maps the 0..100 UI threshold to a fast/slow envelope ratio (1.15x .. 10.15x).
    static float thresholdToRatio (float threshold01) noexcept
    {
        const float t = std::clamp (threshold01, 0.0f, 1.0f);
        return 1.15f + t * t * 9.0f;
    }

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;

        fastAtk  = coef (0.0006, sampleRate); // 0.6 ms attack
        fastRel  = coef (0.012,  sampleRate); // 12 ms release
        slowAtk  = coef (0.050,  sampleRate); // 50 ms attack
        slowRel  = coef (0.300,  sampleRate); // 300 ms release
        refractory = static_cast<int64_t> (0.035 * sampleRate); // 35 ms min gap

        reset();
    }

    void reset() noexcept
    {
        fastEnv = 0.0f;
        slowEnv = 0.0f;
        lastHit = std::numeric_limits<int64_t>::min() / 4;
    }

    // Process one sample. Returns true when a hit starts at this sample.
    bool process (float x, int64_t samplePos, float thresholdRatio,
                  float& scoreOut, float& velocityOut) noexcept
    {
        const float a = std::fabs (x);

        fastEnv = a > fastEnv ? fastAtk * fastEnv + (1.0f - fastAtk) * a
                              : fastRel * fastEnv + (1.0f - fastRel) * a;
        slowEnv = a > slowEnv ? slowAtk * slowEnv + (1.0f - slowAtk) * a
                              : slowRel * slowEnv + (1.0f - slowRel) * a;

        const float score = fastEnv / (slowEnv + 1.0e-4f);
        scoreOut = score;
        velocityOut = 0.0f;

        if (score > thresholdRatio
            && fastEnv > 1.0e-4f                     // -80 dBFS noise floor
            && samplePos - lastHit >= refractory)    // debounce
        {
            lastHit   = samplePos;
            velocityOut = std::min (1.0f, fastEnv * 2.5f);
            return true;
        }

        return false;
    }

private:
    static float coef (double timeConstantSec, double sr) noexcept
    {
        return static_cast<float> (std::exp (-1.0 / (timeConstantSec * sr)));
    }

    double sampleRate = 48000.0;
    float fastAtk = 0.99f, fastRel = 0.99f, slowAtk = 0.999f, slowRel = 0.999f;
    float fastEnv = 0.0f, slowEnv = 0.0f;
    int64_t refractory = 1680;
    int64_t lastHit = std::numeric_limits<int64_t>::min() / 4;
};
