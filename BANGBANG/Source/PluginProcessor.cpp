#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr const char* kThresholdId = "threshold";
    constexpr const char* kMixId       = "mix";
    constexpr const char* kGainId      = "gain";
}

BangBangAudioProcessor::BangBangAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formatManager.registerBasicFormats();
    makeDefaultSample (48000.0);
}

juce::AudioProcessorValueTreeState::ParameterLayout BangBangAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kThresholdId, 1 }, "Threshold",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kMixId, 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kGainId, 1 }, "Gain",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));

    return layout;
}

void BangBangAudioProcessor::prepareToPlay (double sampleRate, int)
{
    detector.prepare (sampleRate);
    gainSmoothed.reset (sampleRate, 0.02);
    mixSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (
        apvts.getRawParameterValue (kGainId)->load()));
    mixSmoothed.setCurrentAndTargetValue (
        apvts.getRawParameterValue (kMixId)->load() * 0.01f);

    playPos = -1.0;
    playVel = 0.0f;

    if (sampleIsDefault)
        makeDefaultSample (sampleRate);
}

bool BangBangAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void BangBangAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples == 0 || numChannels == 0)
        return;

    const float* input = buffer.getReadPointer (0);
    const int64_t pos  = totalSamplesPlayed.load (std::memory_order_relaxed);

    // --- Parameters ---
    const float threshold01 = apvts.getRawParameterValue (kThresholdId)->load() * 0.01f;
    const float thrRatio    = TransientDetector::thresholdToRatio (threshold01);

    mixSmoothed.setTargetValue (apvts.getRawParameterValue (kMixId)->load() * 0.01f);
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (
        apvts.getRawParameterValue (kGainId)->load()));

    // --- Feed the waveform display ---
    for (int i = 0; i < numSamples; ++i)
        waveformRing.push (input[i]);

    // --- Transient detection ---
    struct HitOffset { int offset; float velocity; };
    HitOffset hits[64];
    int numHits = 0;
    float maxScore = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float score = 0.0f, velocity = 0.0f;
        if (detector.process (input[i], pos + i, thrRatio, score, velocity))
        {
            if (numHits < 64)
                hits[numHits++] = { i, velocity };
        }
        maxScore = std::max (maxScore, score);
    }

    transientScore.store (maxScore, std::memory_order_relaxed);

    // Publish the hits for the editor. (HitDeck detected these but never sent
    // them to the display ring, so the waveform markers never appeared.)
    for (int hh = 0; hh < numHits; ++hh)
        hitRing.push ({ pos + hits[hh].offset, hits[hh].velocity });

    // --- Grab the current sample (pointer swap under lock) ---
    juce::AudioBuffer<float>* sBuf = nullptr;
    int sLen = 0;
    double sRate = 48000.0;
    {
        const juce::SpinLock::ScopedLockType lock (sampleLock);
        sBuf   = sampleBuf;
        sLen   = sampleLen;
        sRate  = sampleFileRate;
    }

    const double hostRate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const double step     = sRate / hostRate;

    // --- Trigger sample playback and mix with dry input ---
    int h = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        while (h < numHits && hits[h].offset == i)
        {
            playPos = 0.0;
            playVel = hits[h].velocity;
            ++h;
        }

        float wet = 0.0f;
        if (playPos >= 0.0 && sBuf != nullptr && sLen > 0)
        {
            const int idx = static_cast<int> (playPos);
            if (idx < sLen)
            {
                wet = sBuf->getSample (0, idx) * playVel;
                playPos += step;
            }
            else
            {
                playPos = -1.0;
            }
        }

        const float mix  = mixSmoothed.getNextValue();
        const float gain = gainSmoothed.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            const float dry = data[i];
            data[i] = (dry * (1.0f - mix) + wet * mix) * gain;
        }
    }

    totalSamplesPlayed.store (pos + numSamples, std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------
// Sample management
// ---------------------------------------------------------------------------

void BangBangAudioProcessor::setSample (std::unique_ptr<juce::AudioBuffer<float>> buffer,
                                       double fileRate, const juce::String& name,
                                       const juce::String& path, bool isDefault)
{
    if (buffer == nullptr)
        return;

    const juce::SpinLock::ScopedLockType lock (sampleLock);

    // The audio thread may still be reading the previous buffer for the rest
    // of its current block, so retire it for one generation before freeing.
    retiredBuffers.clear();
    if (ownedSample != nullptr)
        retiredBuffers.push_back (std::move (ownedSample));

    ownedSample    = std::move (buffer);
    sampleBuf      = ownedSample.get();
    sampleLen      = ownedSample->getNumSamples();
    sampleFileRate = fileRate;
    sampleIsDefault = isDefault;
    sampleName     = name;
    samplePath     = path;
    // playPos is left alone (audio-thread owned); processBlock clamps it.
}

void BangBangAudioProcessor::loadSampleFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
        return;

    const double fileRate = reader->sampleRate;
    const int length = static_cast<int> (reader->lengthInSamples);

    auto buffer = std::make_unique<juce::AudioBuffer<float>> (1, juce::jmax (1, length));
    reader->read (buffer.get(), 0, length, 0, true, false);

    setSample (std::move (buffer), fileRate, file.getFileName(),
               file.getFullPathName(), false);
}

void BangBangAudioProcessor::makeDefaultSample (double sampleRate)
{
    const int length = juce::jmax (1, static_cast<int> (sampleRate * 0.30));
    auto buffer = std::make_unique<juce::AudioBuffer<float>> (1, length);
    float* data = buffer->getWritePointer (0);

    juce::Random rng;
    for (int i = 0; i < length; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (sampleRate);

        // Low thump body
        const float body = std::sin (juce::MathConstants<float>::twoPi * 165.0f * t)
                           * std::exp (-t * 18.0f);
        // Noisy click transient
        const float click = rng.nextFloat() * 2.0f - 1.0f;
        const float clickEnv = std::exp (-t * 220.0f);

        data[i] = 0.75f * body + 0.45f * click * clickEnv;
    }

    // Tiny fade-out at the end to avoid a click
    const int fade = juce::jmin (256, length);
    for (int i = 0; i < fade; ++i)
        data[length - fade + i] *= 1.0f - static_cast<float> (i) / static_cast<float> (fade);

    setSample (std::move (buffer), sampleRate, "Built-in hit", {}, true);
}

juce::String BangBangAudioProcessor::getLoadedSampleName() const
{
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    return sampleName;
}

juce::String BangBangAudioProcessor::getLoadedSamplePath() const
{
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    return samplePath;
}

void BangBangAudioProcessor::setRootFolders (const juce::StringArray& folders)
{
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    rootFoldersCsv = folders.joinIntoString ("\n");
}

juce::StringArray BangBangAudioProcessor::getRootFolders() const
{
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    juce::StringArray folders;
    folders.addLines (rootFoldersCsv);
    return folders;
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

void BangBangAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    {
        const juce::SpinLock::ScopedLockType lock (sampleLock);
        state.setProperty ("rootFolders", rootFoldersCsv, nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BangBangAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            const juce::SpinLock::ScopedLockType lock (sampleLock);
            rootFoldersCsv = xml->getStringAttribute ("rootFolders");
        }
}

juce::AudioProcessorEditor* BangBangAudioProcessor::createEditor()
{
    return new BangBangAudioProcessorEditor (*this);
}

// This creates new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BangBangAudioProcessor();
}
