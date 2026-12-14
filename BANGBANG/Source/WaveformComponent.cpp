#include "WaveformComponent.h"
#include "Theme.h"

const juce::Colour WaveformComponent::bgColor   { 0xff0a1416 };
const juce::Colour WaveformComponent::waveColor { 0xff58c3be };
const juce::Colour WaveformComponent::hitColor  { 0xffbef23c };

WaveformComponent::WaveformComponent (double sr)
{
    setSampleRate (sr);
    wave.reserve (120000);
}

void WaveformComponent::setSampleRate (double sr)
{
    sampleRate    = sr > 0.0 ? sr : 48000.0;
    windowSamples = static_cast<int> (2.0 * sampleRate); // 2 second window
}

void WaveformComponent::appendSamples (const float* samples, int num)
{
    if (num <= 0)
        return;

    wave.insert (wave.end(), samples, samples + num);
    prune();
}

void WaveformComponent::setEndPosition (int64_t pos)
{
    endPos = pos;
    prune();
}

void WaveformComponent::addHit (int64_t samplePos, float velocity)
{
    hits.emplace_back (samplePos, velocity);
    prune();
}

void WaveformComponent::prune()
{
    if (static_cast<int> (wave.size()) > windowSamples)
    {
        const auto excess = wave.size() - static_cast<size_t> (windowSamples);
        wave.erase (wave.begin(), wave.begin() + static_cast<std::ptrdiff_t> (excess));
    }

    while (! hits.empty() && endPos - hits.front().first > windowSamples)
        hits.erase (hits.begin());
}

void WaveformComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.fillAll (bgColor);

    g.setColour (bangbang::theme::edge);
    g.drawRect (bounds.reduced (0.5f), 1.0f);

    const float width  = bounds.getWidth();
    const float height = bounds.getHeight();
    const float midY   = height * 0.5f;

    if (wave.size() < 2)
    {
        g.setColour (juce::Colour (0xff6b8485));
        g.setFont (juce::Font (juce::FontOptions ("Helvetica Neue", 15.0f, juce::Font::plain)));
        g.drawText ("Waiting for input...", getLocalBounds(), juce::Justification::centred);
        return;
    }

    // Waveform, right-aligned in a fixed time window so it shares one clock with
    // the hit markers. Stretching whatever history exists across the full width
    // (the old behaviour) put the markers in the wrong place.
    const float fillFrac = juce::jmin (1.0f - 1.0f / width,
                                       static_cast<float> (wave.size()) / static_cast<float> (windowSamples));
    const float x0 = width * (1.0f - fillFrac);
    const float drawW = juce::jmax (1.0f, width - x0);
    const float spp = static_cast<float> (wave.size()) / drawW;

    g.setColour (waveColor);

    for (int x = static_cast<int> (x0); x < static_cast<int> (width); ++x)
    {
        const auto i0 = static_cast<size_t> (static_cast<float> (x) - x0) * static_cast<size_t> (spp);
        const auto i1 = juce::jmax (i0 + 1,
                          static_cast<size_t> ((static_cast<float> (x) + 1.0f - x0) * spp));

        float lo = 0.0f, hi = 0.0f;
        for (size_t i = i0; i < i1 && i < wave.size(); ++i)
        {
            lo = juce::jmin (lo, wave[i]);
            hi = juce::jmax (hi, wave[i]);
        }

        const float yTop = midY - hi * midY * 0.92f;
        const float yBot = midY - lo * midY * 0.92f;
        g.fillRect (static_cast<float> (x), yTop, 1.0f, juce::jmax (1.0f, yBot - yTop));
    }

    // Centre line
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.fillRect (0.0f, midY, width, 1.0f);

    // Hit markers
    for (const auto& [hitPos, velocity] : hits)
    {
        const float dxFromRight = static_cast<float> (endPos - hitPos)
                                  / static_cast<float> (windowSamples) * width;
        const float x = width - dxFromRight;

        if (x < 0.0f || x > width)
            continue;

        const float half = midY * 0.92f * juce::jlimit (0.05f, 1.0f, velocity);

        g.setColour (hitColor.withAlpha (0.28f));
        g.fillRect (x, 0.0f, 1.0f, height);

        g.setColour (hitColor);
        g.fillRect (x - 0.5f, midY - half, 2.0f, half * 2.0f);
        g.fillEllipse (x - 2.5f, midY - half - 2.5f, 5.0f, 5.0f);
    }
}

// ---------------------------------------------------------------------------

float TransientMeter::positionOf (float score)
{
    if (score <= 1.0f)
        return 0.0f;

    return juce::jlimit (0.0f, 1.0f, std::log (score) / std::log (12.0f));
}

void TransientMeter::paint (juce::Graphics& g)
{
    const auto area  = getLocalBounds().toFloat().reduced (0.0f, 3.0f);
    const float width = area.getWidth();

    g.setColour (juce::Colour (0xff122628));
    g.fillRoundedRectangle (area, 4.0f);

    const float over = positionOf (threshold) * width;
    const float fill = positionOf (score) * width;

    if (fill > 1.0f)
    {
        const float safeOver = juce::jmin (over, fill);

        g.setColour (juce::Colour (0xffbef23c));
        g.fillRoundedRectangle (juce::Rectangle<float> (area.getX(), area.getY(),
                                                        safeOver, area.getHeight()), 4.0f);

        if (fill > safeOver + 1.0f)
        {
            g.setColour (juce::Colour (0xffd2604f));
            g.fillRoundedRectangle (juce::Rectangle<float> (area.getX() + safeOver,
                                                            area.getY(),
                                                            fill - safeOver,
                                                            area.getHeight()), 4.0f);
        }
    }

    // Threshold tick
    const float tickX = positionOf (threshold) * width;
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.fillRect (tickX - 1.0f, 0.0f, 2.0f, static_cast<float> (getHeight()));

    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("TRANSIENT LEVEL", getLocalBounds().reduced (8, 0),
                juce::Justification::centredLeft, false);
}
