#pragma once

#include <juce_core/juce_core.h>

namespace squish
{

//------------------------------------------------------------------------------
/** One hover card: a short name, one line of what it does, one line of how to use it. */
struct HelpEntry
{
    const char* title = "";
    const char* body  = "";
};

/** Which circuit is loaded. GRIT/Stress is the original engine. */
enum class Model { fet76 = 0, opto2a, stress };

//------------------------------------------------------------------------------
inline juce::String modelName (Model m)
{
    switch (m)
    {
        case Model::fet76:  return "76";
        case Model::opto2a: return "2A";
        case Model::stress: return "STRESS";
    }
    return "76";
}

/** The "which one should I use" line under the model switch. */
inline juce::String modelUseCase (Model m)
{
    switch (m)
    {
        case Model::fet76:
            return "Fast and forward. Grabs the transient, adds bite as you push it. "
                   "Reach for it on drums, room mics, or anything that needs to feel closer.";

        case Model::opto2a:
            return "Slow and forgiving. Leans on the level rather than the peaks, so it smooths "
                   "without flattening. Reach for it on vocals, bass, or a whole mix.";

        case Model::stress:
            return "Character. FET speed with an opto release and harmonics you can dial in. "
                   "Reach for it when a part needs attitude, not just control.";
    }
    return {};
}

/** Slightly longer, shown under the use case. */
inline juce::String modelDetail (Model m)
{
    switch (m)
    {
        case Model::fet76:
            return "Fixed threshold — input does the work. No release curve, no program dependence: "
                   "what you set is what it does.";

        case Model::opto2a:
            return "The cell lets go quickly at first and then slowly, and the harder it works the "
                   "longer it takes. That is why it sounds like a performance and not a maths problem.";

        case Model::stress:
            return "Detector filters, opto release and two flavours of distortion on top of a "
                   "fast FET stage. The one to reach for when you care about the colour.";
    }
    return {};
}

//------------------------------------------------------------------------------
inline HelpEntry helpFor (Model m, const juce::String& id)
{
    // --- shared across models -------------------------------------------------
    if (id == "output" || id == "gain")
    {
        if (m == Model::opto2a)
            return { "Gain", "Makeup after the cell. Match the bypassed level so you are judging tone, not loudness." };

        return { "Output", "Makeup after compression. Match the bypassed level so you hear the tone change, not the volume change." };
    }

    if (id == "mix")
        return { "Mix", "Blend the compressed signal back against the dry. Halfway is parallel punch without a second track." };

    // --- 76 -------------------------------------------------------------------
    if (m == Model::fet76)
    {
        if (id == "input")
            return { "Input", "How hard you hit the FET. The threshold is fixed, so more input means more compression and more edge." };

        if (id == "attack")
            return { "Attack", "Left is faster and clamps the transient; right lets the first hit through, which reads as punch." };

        if (id == "release")
            return { "Release", "Left is tighter and more controlled; right breathes. Too far right pumps on busy material." };

        if (id == "ratio")
            return { "Ratio", "4 for glue, 8 and 12 for control, 20 for holding something down. ALL is the all-buttons setting: fastest attack, hardest ratio." };
    }

    // --- 2A -------------------------------------------------------------------
    if (m == Model::opto2a)
    {
        if (id == "peak")
            return { "Peak Reduction", "Drive into the cell. This is the compression amount — there is no threshold knob." };

        if (id == "limit")
            return { "Limit / Compress", "Compress is a gentle 3:1 lean. Limit tightens it to about 10:1 for peaks you do not want through." };

        if (id == "hf")
            return { "HF Emphasis", "Makes the detector listen more to the top end. Up if sibilance or cymbals should pull the level down more." };
    }

    // --- STRESS ---------------------------------------------------------------
    if (m == Model::stress)
    {
        if (id == "input")
            return { "Input", "Gain into the circuit. This is the compression amount and the amount of colour at the same time." };

        if (id == "attack")
            return { "Attack", "Left is faster and keeps transients in check; right lets them past for punch." };

        if (id == "release")
            return { "Release", "Left is tighter and more controlled; right is looser and more natural, at the risk of pumping." };

        if (id == "ratio")
            return { "Ratio", "How hard it holds the level. Low for glue, high for control, NUKE for making a point." };

        if (id == "opto")
            return { "Opto", "Swaps the fixed release for a program-dependent curve: lets go fast, then slow. More musical on vocals and bass." };

        if (id == "detHp")
            return { "Detector HP", "Filters what the detector hears, not the audio. Stops bass from triggering everything." };

        if (id == "detBell")
            return { "Detector Bell", "Pushes the detector's attention up to the harsh range. Useful when sibilance is setting the level." };

        if (id == "audioHp")
            return { "Audio HP", "Rolls low end out of the signal itself. Handy on a bus where the sub is already handled." };

        if (id == "dist")
            return { "Distortion", "Adds harmonic saturation after compression. 2 is warm and thick, 3 is harder and more forward." };

        if (id == "link")
            return { "Stereo Link", "How much both channels share one detector. Fully linked keeps the image still; lower lets loud panned parts breathe." };
    }

    return { "Not set", "" };
}

} // namespace squish
