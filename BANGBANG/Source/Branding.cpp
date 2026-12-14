#include "Branding.h"
#include "BinaryData.h"

namespace bangbang::brand
{

juce::Font display (float height)
{
    static juce::Typeface::Ptr archivo = juce::Typeface::createSystemTypefaceFor (
        BinaryData::ArchivoBlackRegular_ttf, (size_t) BinaryData::ArchivoBlackRegular_ttfSize);

    if (archivo != nullptr)
        return juce::Font (juce::FontOptions (archivo)).withHeight (height);

    return juce::Font (juce::FontOptions ("Helvetica Neue", height, juce::Font::bold));
}

void drawMark (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour markColour)
{
    // Geometry is the house SVG's own 1000 x 1000 space.
    const float s = juce::jmin (area.getWidth(), area.getHeight());
    if (s < 2.0f) return;

    const auto box = juce::Rectangle<float> (s, s).withCentre (area.getCentre());

    auto X = [&] (float u) { return box.getX() + u * s / 1000.0f; };
    auto Y = [&] (float v) { return box.getY() + v * s / 1000.0f; };
    auto L = [&] (float u) { return u * s / 1000.0f; };

    juce::Path p;

    // diamond
    p.startNewSubPath (X (500.0f), Y (40.0f));
    p.lineTo (X (960.0f), Y (500.0f));
    p.lineTo (X (500.0f), Y (960.0f));
    p.lineTo (X (40.0f),  Y (500.0f));
    p.closeSubPath();

    // BANGBANG's glyph: an impact — a solid centre and two arcs leaving it.
    p.addEllipse (X (500.0f - 96.0f), Y (500.0f - 96.0f), L (192.0f), L (192.0f));

    auto addBand = [&] (float a0, float a1)
    {
        juce::Path band;
        band.addCentredArc (X (500.0f), Y (500.0f), L (269.0f), L (269.0f), 0.0f, a0, a1, true);
        band.addCentredArc (X (500.0f), Y (500.0f), L (211.0f), L (211.0f), 0.0f, a0, a1, false);
        band.closeSubPath();
        p.addPath (band);
    };

    addBand (juce::MathConstants<float>::pi * 1.25f,  // 225° -> 315°, the left arc
             juce::MathConstants<float>::pi * 1.75f);
    addBand (juce::MathConstants<float>::pi * 0.25f,  // 45° -> 135°, the right arc
             juce::MathConstants<float>::pi * 0.75f);

    p.setUsingNonZeroWinding (false);

    g.setColour (markColour);
    g.fillPath (p);
}



} // namespace bangbang::brand
