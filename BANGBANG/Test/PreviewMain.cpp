/*
    BANGBANGPreview - offscreen smoke test + UI renderer (no DAW, no audio device).

    Phase A: run the trigger with nobody listening and count the hits it emits.
    Phase B: open the editor and process again, pumping the message loop so the
             30 Hz editor timer pulls the waveform and the hit markers, then
             render the faceplate to a PNG.

    Run:  BANGBANGPreview [output.png] [scale]
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <iostream>

namespace
{
    void fillClicks (juce::AudioBuffer<float>& buf, int blockIndex)
    {
        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            const int n = blockIndex * buf.getNumSamples() + i;
            const double t = (double) n / 48000.0;

            float s = 0.02f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t);

            if (std::fmod (t, 0.5) < 0.0015)
                s += 0.8f;   // a hard hit every half second

            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    BangBangAudioProcessor proc;
    proc.setNonRealtime (true);
    proc.prepareToPlay (48000.0, 256);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, 256);

    // ---- phase A: count triggers -------------------------------------------
    int hits = 0;
    bool finite = true;
    float outPeak = 0.0f;

    for (int b = 0; b < 800; ++b)
    {
        fillClicks (buf, b);
        proc.processBlock (buf, midi);

        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 256; ++i)
            {
                const float v = buf.getSample (c, i);
                if (! std::isfinite (v)) finite = false;
                outPeak = juce::jmax (outPeak, std::abs (v));
            }

        BangBangAudioProcessor::Hit hit;
        while (proc.hitRing.pop (hit))
            ++hits;
    }

    const bool triggered = hits > 0;
    const bool audible = outPeak > 0.001f;

    std::cout << "BANGBANG build check\n";
    std::cout << "  triggers detected: " << hits << (triggered ? "  PASS" : "  FAIL") << "\n";
    std::cout << "  output peak      : " << juce::String (outPeak, 4) << (audible ? "  PASS" : "  FAIL") << "\n";
    std::cout << "  audio finite     : " << (finite ? "yes  PASS" : "NO  FAIL") << "\n";

    // ---- phase B: editor live ------------------------------------------------
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::File outPng = (argc > 1) ? juce::File (juce::String (argv[1]))
                                   : juce::File::getCurrentWorkingDirectory().getChildFile ("BANGBANG_UI.png");

    bool editorOk = false;

    if (ed != nullptr)
    {
        if (argc > 2)
        {
            const int scale = juce::jlimit (1, 3, juce::String (argv[2]).getIntValue());
            if (scale > 1)
                ed->setSize (ed->getWidth() * scale, ed->getHeight() * scale);
        }

        // process and pump timers together, the way a host would
        for (int b = 0; b < 300; ++b)
        {
            fillClicks (buf, 800 + b);
            proc.processBlock (buf, midi);

            if (b % 2 == 0)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (25);
        }

        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);

        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        juce::Graphics g (img);

        ed->paintEntireComponent (g, false);

        const int frames = 40;
        const auto t0 = juce::Time::getHighResolutionTicks();
        for (int i = 0; i < frames; ++i)
            ed->paintEntireComponent (g, false);
        const auto t1 = juce::Time::getHighResolutionTicks();

        const double ms = juce::Time::highResolutionTicksToSeconds (t1 - t0) / frames * 1000.0;
        std::cout << "  editor size      : " << ed->getWidth() << " x " << ed->getHeight() << "\n";
        std::cout << "  repaint cost     : " << juce::String (ms, 2) << " ms/frame\n";

        outPng.deleteFile();
        juce::FileOutputStream out (outPng);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::cout << "  UI preview       : " << outPng.getFullPathName() << "\n";

        editorOk = true;
    }

    const bool pass = finite && triggered && audible && editorOk;
    std::cout << (pass ? "RESULT: PASS\n" : "RESULT: FAIL\n");

    proc.releaseResources();
    return pass ? 0 : 1;
}
