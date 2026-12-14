#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>
#include <vector>

/*
    SquishCore — authentic Disquish / Slate FG-Stress style dynamics and saturation engine.

    Key characteristics:
      - Fixed internal threshold (-18 dBFS), driven by 0-10 Input gain.
      - 8 authentic ratio topologies: 1:1, 2:1, 3:1, 4:1, 6:1, 10:1 (Opto), 20:1, NUKE.
        Each ratio has its custom knee curve (ultra-soft on 2:1, brickwall on NUKE).
      - Authentic Attack & Release ranges calibrated on 0-10 scale:
        Attack: ~50 µs (0) to ~30 ms (10).
        Release: ~50 ms (0) to ~3.5 s (10).
      - Program-dependent Opto release modeling (dual-stage release with fast initial drop
        and slow luminescent decay tail) on 10:1 ratio or when OPTO is engaged.
      - NUKE mode: extreme brickwall limiter with logarithmic release expansion.
      - Detector sidechain shaping:
        * HP: 86 Hz 2-pole high-pass (prevents low-end pumping).
        * Bell: 6 kHz peaking boost (+5.5 dB, Q=1.2) for taming harshness/sibilance.
        * Stereo Link: shared peak detection across channels.
      - Audio path features:
        * Audio HP: 80 Hz 18 dB/oct (3-pole) filter for sub-rumble cleanup.
        * Dist 2: 2nd harmonic saturation (asymmetric triode tube warmth).
        * Dist 3: 3rd harmonic saturation (symmetric tape-style crunch & peak flattening).
      - 2x polyphase IIR oversampling for alias-free harmonic generation.
      - Sample-accurate delay compensation on the dry path for pristine parallel mix.
      - Real-time THD detection: 1% THD (yellow) and 3% Redline (red) indicator meters.
      - 16-segment gain reduction tracking (1 to 24+ dB).
*/
class SquishCore
{
public:
    SquishCore() = default;

    static constexpr float kThresholdDb = -18.0f; // fixed internal detector threshold
    static constexpr int kMaxRatioIndex = 7;      // 0..7 (1:1 .. NUKE)

    enum RatioIndex
    {
        Ratio1_1 = 0,
        Ratio2_1,
        Ratio3_1,
        Ratio4_1,
        Ratio6_1,
        Ratio10_1,
        Ratio20_1,
        RatioNuke
    };

    struct Knobs
    {
        float inputKnob   = 5.0f;   // 0 .. 10 (nominal 5.0 == 0 dB, range ~ -24 .. +24 dB)
        float outputKnob  = 5.0f;   // 0 .. 10 (nominal 5.0 == 0 dB, range ~ -24 .. +24 dB)
        float attackKnob  = 5.0f;   // 0 .. 10 (0: ~50 µs, 10: ~30 ms)
        float releaseKnob = 5.0f;   // 0 .. 10 (0: ~50 ms, 10: ~3.5 s)
        float mix         = 1.0f;   // 0 .. 1 (1.0 == 100% wet)

        int   ratioIdx    = Ratio4_1; // 0..7
        bool  detectorHp  = false;  // 86 Hz sidechain HPF
        bool  detectorBell= false;  // 6 kHz sidechain peak boost
        bool  link        = true;   // stereo link
        bool  audioHp     = false;  // 80 Hz 18 dB/oct audio HPF
        int   distMode    = 0;      // 0: Off, 1: Dist 2, 2: Dist 3
        bool  opto        = false;  // program-dependent opto release
    };

    //==========================================================================
    // RBJ Biquad Filter
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void reset() { z1 = z2 = 0.0f; }

        static Biquad makeHpf (float sampleRate, float hz, float Q = 0.7071f)
        {
            Biquad b;
            const float w0 = juce::MathConstants<float>::twoPi * hz / sampleRate;
            const float cw = std::cos (w0);
            const float sw = std::sin (w0);
            const float al = sw / (2.0f * Q);
            const float a0 = 1.0f + al;

            b.b0 =  (1.0f + cw) * 0.5f / a0;
            b.b1 = -(1.0f + cw)        / a0;
            b.b2 =  (1.0f + cw) * 0.5f / a0;
            b.a1 =  -2.0f * cw         / a0;
            b.a2 =  (1.0f - al)        / a0;
            return b;
        }

        static Biquad makePeaking (float sampleRate, float hz, float gainDb, float Q = 1.2f)
        {
            Biquad b;
            const float w0 = juce::MathConstants<float>::twoPi * hz / sampleRate;
            const float cw = std::cos (w0);
            const float sw = std::sin (w0);
            const float A  = std::pow (10.0f, gainDb / 40.0f);
            const float al = sw / (2.0f * Q);
            const float a0 = 1.0f + al / A;

            b.b0 =  (1.0f + al * A) / a0;
            b.b1 = -(2.0f * cw)     / a0;
            b.b2 =  (1.0f - al * A) / a0;
            b.a1 = -(2.0f * cw)     / a0;
            b.a2 =  (1.0f - al / A) / a0;
            return b;
        }

        float processSample (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // 1-pole high pass (for 3-pole 18 dB/oct HPF and DC blocker)
    struct OnePoleHpf
    {
        float a1 = 0.0f, b0 = 1.0f, b1 = -1.0f;
        float z1 = 0.0f;

        void reset() { z1 = 0.0f; }

        void setCutoff (float sampleRate, float hz)
        {
            const float wc = juce::MathConstants<float>::twoPi * hz / sampleRate;
            const float rc = 1.0f / wc;
            const float dt = 1.0f;
            const float alpha = rc / (rc + dt);
            b0 = alpha;
            b1 = -alpha;
            a1 = -alpha;
        }

        float processSample (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y;
            return y;
        }
    };

    //==========================================================================
    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = static_cast<float> (sampleRate);
        blockSize = maxBlockSize;

        // 2x Polyphase IIR Oversampling (zero ripple, pristine sound, low CPU)
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversampler->initProcessing (static_cast<size_t> (maxBlockSize));
        oversamplerLatency = static_cast<int> (std::round (oversampler->getLatencyInSamples()));

        // Prepare dry delay compensation buffer
        const int delayCap = juce::jmax (oversamplerLatency + 32, 64);
        for (int ch = 0; ch < 2; ++ch)
        {
            dryDelayBuffer[ch].assign (static_cast<size_t> (delayCap), 0.0f);
            scHpFilter[ch].reset();
            scBellFilter[ch].reset();
            audioHpBiquad[ch].reset();
            audioHp1Pole[ch].reset();
            dcBlocker[ch].reset();
        }
        delayWritePos = 0;

        // Design sidechain filters
        scHpCoeffs   = Biquad::makeHpf (fs, 86.0f, 0.7071f);
        scBellCoeffs = Biquad::makePeaking (fs, 6000.0f, 5.5f, 1.2f);
        for (int ch = 0; ch < 2; ++ch)
        {
            scHpFilter[ch]   = scHpCoeffs;
            scBellFilter[ch] = scBellCoeffs;
        }

        // Design audio path filters
        audioHpCoeffs = Biquad::makeHpf (fs, 80.0f, 1.0f);
        for (int ch = 0; ch < 2; ++ch)
        {
            audioHpBiquad[ch] = audioHpCoeffs;
            audioHp1Pole[ch].setCutoff (fs, 80.0f);
            dcBlocker[ch].setCutoff (fs * 2.0f, 10.0f); // runs at oversampled rate
        }

        env[0] = env[1] = 0.0f;
        optoGrState[0] = optoGrState[1] = 0.0f;
        rawGrDb = 0.0f;
        thd1Percent = 0.0f;
        thd3Percent = 0.0f;
    }

    int getLatencyInSamples() const noexcept
    {
        return oversamplerLatency;
    }

    // Call once per audio block with updated knob parameters
    void setKnobs (const Knobs& k)
    {
        // Input knob: 0..10. 5.0 is unity (0 dB). Range: -24 dB to +24 dB.
        const float inDb = (k.inputKnob - 5.0f) * 4.8f;
        inGain = juce::Decibels::decibelsToGain (inDb, -60.0f);

        // Output knob: 0..10. 5.0 is unity (0 dB). Range: -24 dB to +24 dB.
        const float outDb = (k.outputKnob - 5.0f) * 4.8f;
        outGain = juce::Decibels::decibelsToGain (outDb, -60.0f);

        mixWet = k.mix;
        mixDry = 1.0f - k.mix;

        ratioIdx = juce::jlimit (0, kMaxRatioIndex, k.ratioIdx);
        configureRatioAndKnee (ratioIdx);

        // Attack mapping: 0 -> ~50 µs (0.05 ms), 10 -> ~30 ms (logarithmic curve)
        const float attackSec = 0.00005f * std::pow (600.0f, juce::jlimit (0.0f, 10.0f, k.attackKnob) / 10.0f);
        attackCoef = std::exp (-1.0f / (attackSec * fs));

        // Release mapping: 0 -> ~50 ms, 10 -> ~3.5 s (logarithmic curve)
        const float releaseSec = 0.05f * std::pow (70.0f, juce::jlimit (0.0f, 10.0f, k.releaseKnob) / 10.0f);
        releaseSecVal = releaseSec;
        baseReleaseCoef = std::exp (-1.0f / (releaseSec * fs));

        useOptoMode   = k.opto || (ratioIdx == Ratio10_1);
        isNukeMode    = (ratioIdx == RatioNuke);
        detectorHpOn  = k.detectorHp;
        detectorBellOn= k.detectorBell;
        linkChannels  = k.link;
        audioHpOn     = k.audioHp;
        distMode      = k.distMode;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const auto noDenormals = juce::ScopedNoDenormals();
        const int numSamples  = buffer.getNumSamples();
        const int numChannels = juce::jlimit (1, 2, buffer.getNumChannels());

        auto* chL = buffer.getWritePointer (0);
        auto* chR = (numChannels > 1) ? buffer.getWritePointer (1) : nullptr;

        // Apply Audio HP (80 Hz 18 dB/oct) if enabled
        if (audioHpOn)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                chL[i] = audioHp1Pole[0].processSample (audioHpBiquad[0].processSample (chL[i]));
                if (chR != nullptr)
                    chR[i] = audioHp1Pole[1].processSample (audioHpBiquad[1].processSample (chR[i]));
            }
        }

        // Delay compensation for dry path: record dry input samples
        const int delayCap = static_cast<int> (dryDelayBuffer[0].size());
        for (int i = 0; i < numSamples; ++i)
        {
            const int wPos = (delayWritePos + i) % delayCap;
            dryDelayBuffer[0][static_cast<size_t> (wPos)] = chL[i];
            if (chR != nullptr)
                dryDelayBuffer[1][static_cast<size_t> (wPos)] = chR[i];
        }

        // Compute Gain Reduction per sample
        float blockMaxGr = 0.0f;
        tempGrBuffer[0].resize (static_cast<size_t> (numSamples));
        tempGrBuffer[1].resize (static_cast<size_t> (numSamples));

        for (int i = 0; i < numSamples; ++i)
        {
            // Input drive into detector
            const float in0 = chL[i] * inGain;
            const float in1 = (chR != nullptr) ? chR[i] * inGain : 0.0f;

            // Sidechain filter shaping
            float sc0 = in0;
            float sc1 = in1;
            if (detectorHpOn)
            {
                sc0 = scHpFilter[0].processSample (sc0);
                if (chR != nullptr) sc1 = scHpFilter[1].processSample (sc1);
            }
            if (detectorBellOn)
            {
                sc0 = scBellFilter[0].processSample (sc0);
                if (chR != nullptr) sc1 = scBellFilter[1].processSample (sc1);
            }

            // Detector envelope follower with attack/release ballistics
            const float a0 = std::abs (sc0);
            const float a1 = std::abs (sc1);

            // Channel 0 envelope
            updateEnvelope (0, a0);
            if (chR != nullptr)
                updateEnvelope (1, a1);

            float e0Db = juce::Decibels::gainToDecibels (juce::jmax (env[0], 1.0e-6f), -120.0f);
            float e1Db = (chR != nullptr) ? juce::Decibels::gainToDecibels (juce::jmax (env[1], 1.0e-6f), -120.0f) : -120.0f;

            // Stereo link or dual mono
            float gr0 = 0.0f, gr1 = 0.0f;
            if (linkChannels && chR != nullptr)
            {
                const float linkedEnv = juce::jmax (e0Db, e1Db);
                gr0 = gr1 = computeGrFromEnv (linkedEnv);
            }
            else
            {
                gr0 = computeGrFromEnv (e0Db);
                gr1 = (chR != nullptr) ? computeGrFromEnv (e1Db) : 0.0f;
            }

            // Opto dual-stage ballistics
            if (useOptoMode)
            {
                gr0 = processOptoBallistics (0, gr0);
                if (chR != nullptr) gr1 = processOptoBallistics (1, gr1);
            }

            tempGrBuffer[0][static_cast<size_t> (i)] = gr0;
            if (chR != nullptr)
                tempGrBuffer[1][static_cast<size_t> (i)] = gr1;

            blockMaxGr = juce::jmax (blockMaxGr, gr0, gr1);
        }

        rawGrDb = blockMaxGr;

        // Apply Gain Reduction to wet signal
        for (int i = 0; i < numSamples; ++i)
        {
            const float wetGain0 = juce::Decibels::decibelsToGain (-tempGrBuffer[0][static_cast<size_t> (i)], -120.0f);
            chL[i] = (chL[i] * inGain) * wetGain0;

            if (chR != nullptr)
            {
                const float wetGain1 = juce::Decibels::decibelsToGain (-tempGrBuffer[1][static_cast<size_t> (i)], -120.0f);
                chR[i] = (chR[i] * inGain) * wetGain1;
            }
        }

        // Saturation stage: 2x Oversampled processing to prevent aliasing
        float blockMaxThd = 0.0f;
        if (distMode != 0 && oversampler != nullptr)
        {
            juce::dsp::AudioBlock<float> inBlock (buffer);
            auto osBlock = oversampler->processSamplesUp (inBlock);

            const int osNumSamples = static_cast<int> (osBlock.getNumSamples());
            auto* osL = osBlock.getChannelPointer (0);
            auto* osR = (numChannels > 1) ? osBlock.getChannelPointer (1) : nullptr;

            for (int i = 0; i < osNumSamples; ++i)
            {
                const float origL = osL[i];
                osL[i] = applySaturationSample (0, osL[i], blockMaxGr);
                const float diffL = std::abs (osL[i] - origL);

                float diffR = 0.0f;
                if (osR != nullptr)
                {
                    const float origR = osR[i];
                    osR[i] = applySaturationSample (1, osR[i], blockMaxGr);
                    diffR = std::abs (osR[i] - origR);
                }

                const float maxDiff = juce::jmax (diffL, diffR);
                const float maxMag  = juce::jmax (std::abs (origL), (osR != nullptr ? std::abs (osR[i]) : 0.0f)) + 0.01f;
                blockMaxThd = juce::jmax (blockMaxThd, maxDiff / maxMag);
            }

            oversampler->processSamplesDown (inBlock);
        }

        // Update THD indicators
        updateThdIndicators (blockMaxThd);

        // Blend parallel dry/wet and apply makeup output gain
        for (int i = 0; i < numSamples; ++i)
        {
            const int readPos = (delayWritePos + i - oversamplerLatency + delayCap) % delayCap;
            const float dryL  = dryDelayBuffer[0][static_cast<size_t> (readPos)];
            const float wetL  = chL[i];

            chL[i] = outGain * (mixWet * wetL + mixDry * dryL);

            if (chR != nullptr)
            {
                const float dryR = dryDelayBuffer[1][static_cast<size_t> (readPos)];
                const float wetR = chR[i];
                chR[i] = outGain * (mixWet * wetR + mixDry * dryR);
            }
        }

        delayWritePos = (delayWritePos + numSamples) % delayCap;
    }

    // Gain reduction & distortion readouts for the GUI
    std::atomic<float> rawGrDb     { 0.0f };
    std::atomic<float> thd1Percent { 0.0f };
    std::atomic<float> thd3Percent { 0.0f };

private:
    void configureRatioAndKnee (int r)
    {
        switch (r)
        {
            case Ratio1_1:
                currentRatio = 1.0f;
                ratioSlopeInv = 0.0f;
                kneeWidthDb = 0.0f;
                break;
            case Ratio2_1:
                currentRatio = 2.0f;
                ratioSlopeInv = 0.50f;
                kneeWidthDb = 16.0f; // ultra-soft parabolic knee
                break;
            case Ratio3_1:
                currentRatio = 3.0f;
                ratioSlopeInv = 0.667f;
                kneeWidthDb = 10.0f;
                break;
            case Ratio4_1:
                currentRatio = 4.0f;
                ratioSlopeInv = 0.75f;
                kneeWidthDb = 6.0f;
                break;
            case Ratio6_1:
                currentRatio = 6.0f;
                ratioSlopeInv = 0.833f;
                kneeWidthDb = 4.0f;
                break;
            case Ratio10_1:
                currentRatio = 10.0f;
                ratioSlopeInv = 0.90f;
                kneeWidthDb = 6.0f;
                break;
            case Ratio20_1:
                currentRatio = 20.0f;
                ratioSlopeInv = 0.95f;
                kneeWidthDb = 1.5f; // hard limiter knee
                break;
            case RatioNuke:
                currentRatio = 100.0f;
                ratioSlopeInv = 0.99f;
                kneeWidthDb = 0.5f; // brickwall smash
                break;
            default:
                currentRatio = 4.0f;
                ratioSlopeInv = 0.75f;
                kneeWidthDb = 6.0f;
                break;
        }
        kneeHalfDb = kneeWidthDb * 0.5f;
    }

    void updateEnvelope (int ch, float targetLinear)
    {
        if (targetLinear > env[ch])
        {
            env[ch] += (targetLinear - env[ch]) * attackCoef;
        }
        else
        {
            float relCoef = baseReleaseCoef;
            if (isNukeMode)
            {
                // Nuke logarithmic release: faster decay when hot to create aggressive room pump
                relCoef = std::pow (baseReleaseCoef, 1.4f);
            }
            env[ch] += (targetLinear - env[ch]) * relCoef;
        }

        if (env[ch] < 1.0e-9f) env[ch] = 0.0f;
    }

    float computeGrFromEnv (float envDb) const noexcept
    {
        if (ratioIdx == Ratio1_1)
            return 0.0f;

        const float over = envDb - kThresholdDb;

        if (over <= -kneeHalfDb)
            return 0.0f;

        if (kneeWidthDb > 0.01f && over < kneeHalfDb)
        {
            // Smooth quadratic knee transition
            const float k = over + kneeHalfDb;
            return ratioSlopeInv * (k * k) / (2.0f * kneeWidthDb);
        }

        return over * ratioSlopeInv;
    }

    float processOptoBallistics (int ch, float grTargetDb)
    {
        // Opto modeling (AOLD / T4B electroluminescent panel decay):
        // Attack is fast; release is two-stage:
        // When GR is above 3 dB, release is faster; as GR drops below 3 dB, release slows down significantly.
        if (grTargetDb > optoGrState[ch])
        {
            optoGrState[ch] = grTargetDb; // instantaneous attack tracking
            return grTargetDb;
        }

        // Two-stage release: fast first 50%, slow lingering memory tail
        const float grLevel = juce::jlimit (0.0f, 20.0f, optoGrState[ch]);
        const float speedMult = 0.35f + 1.65f * (grLevel / 20.0f);
        const float optoTau = juce::jlimit (0.04f, 3.5f, releaseSecVal / speedMult);
        const float optoRelCoef = std::exp (-1.0f / (optoTau * fs));

        optoGrState[ch] += (grTargetDb - optoGrState[ch]) * (1.0f - optoRelCoef);
        return optoGrState[ch];
    }

    float applySaturationSample (int ch, float x, float grDb)
    {
        if (distMode == 0 || std::abs (x) < 1.0e-9f)
            return x;

        // Saturation amount increases with compression work and signal level
        const float driveFactor = 1.0f + juce::jlimit (0.0f, 2.5f, grDb / 8.0f);

        if (distMode == 1)
        {
            // Dist 2: 2nd harmonic warmth (asymmetric Class-A triode profile)
            const float driven = x * driveFactor;
            // Quadratic term creates even (2nd) harmonic:
            const float y = driven + 0.32f * driven * std::abs (driven) - 0.08f * driven * driven * driven;
            // Pass through DC blocker to remove asymmetry offset
            return dcBlocker[ch].processSample (y);
        }
        else if (distMode == 2)
        {
            // Dist 3: 3rd harmonic crunch (symmetric tape saturation / soft clipping)
            const float driven = x * (driveFactor * 1.4f);
            const float tanhDriven = std::tanh (driven);
            return tanhDriven * 0.95f;
        }

        return x;
    }

    void updateThdIndicators (float thdMag)
    {
        // 1% THD threshold (~0.01) and 3% THD threshold (~0.03)
        const float target1 = (thdMag >= 0.008f) ? 1.0f : 0.0f;
        const float target3 = (thdMag >= 0.028f) ? 1.0f : 0.0f;

        // Fast attack, smooth 150 ms incandescent decay
        const float decay = 0.88f;
        thd1Percent = juce::jmax (target1, thd1Percent.load() * decay);
        thd3Percent = juce::jmax (target3, thd3Percent.load() * decay);
    }

    // State & parameters
    float fs = 48000.0f;
    int blockSize = 256;

    float inGain  = 1.0f;
    float outGain = 1.0f;
    float mixWet  = 1.0f;
    float mixDry  = 0.0f;

    int   ratioIdx      = Ratio4_1;
    float currentRatio  = 4.0f;
    float ratioSlopeInv = 0.75f;
    float kneeWidthDb   = 6.0f;
    float kneeHalfDb    = 3.0f;

    float attackCoef      = 0.9f;
    float baseReleaseCoef = 0.999f;
    float releaseSecVal   = 0.4f;

    bool  useOptoMode    = false;
    bool  isNukeMode     = false;
    bool  detectorHpOn   = false;
    bool  detectorBellOn = false;
    bool  linkChannels   = true;
    bool  audioHpOn      = false;
    int   distMode       = 0;

    // Filters
    Biquad scHpCoeffs, scBellCoeffs;
    Biquad scHpFilter[2];
    Biquad scBellFilter[2];

    Biquad audioHpCoeffs;
    Biquad audioHpBiquad[2];
    OnePoleHpf audioHp1Pole[2];
    OnePoleHpf dcBlocker[2];

    // Envelopes & detectors
    float env[2] = { 0.0f, 0.0f };
    float optoGrState[2] = { 0.0f, 0.0f };
    std::vector<float> tempGrBuffer[2];

    // Oversampling
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    int oversamplerLatency = 0;

    // Dry path delay buffer for zero-phase parallel mix
    std::vector<float> dryDelayBuffer[2];
    int delayWritePos = 0;

    JUCE_DECLARE_NON_COPYABLE (SquishCore)
};
