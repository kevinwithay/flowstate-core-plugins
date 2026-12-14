/*
    SQUISHPreview — offscreen smoke test + UI renderer (no audio device needed).

      1. creates the processor, runs a 440 Hz sine through the DSP
      2. checks for NaN/inf, reports gain reduction and output level
      3. renders the plugin UI to a PNG so we can see the faceplate

    Run:  SQUISHPreview [output.png]
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    SquishAudioProcessor processor;
    processor.setNonRealtime (true);
    processor.prepareToPlay (48000.0, 256);

    // push the settings a demo session would use: input 7.5, 4:1, Dist 3
    auto setParam = [&] (const char* id, float actual)
    {
        auto* par = processor.apvts.getParameter (id);
        par->setValueNotifyingHost (par->convertTo0to1 (actual));
    };
    setParam ("input", 7.5f);
    setParam ("output", 5.0f);
    setParam ("attack", 4.0f);
    setParam ("release", 3.0f);
    setParam ("ratio", 3.0f);
    setParam ("dist_mode", 2.0f);

    const int numBlocks = 80;
    juce::AudioBuffer<float> buffer (2, 256);

    for (int b = 0; b < numBlocks; ++b)
    {
        buffer.clear();
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float s = 0.30f * std::sin (2.0 * juce::MathConstants<double>::pi
                                              * 440.0 * (double) (i + b * 256) / 48000.0);
            buffer.setSample (0, i, s);
            buffer.setSample (1, i, s);
        }
        juce::MidiBuffer midi;
        processor.processBlock (buffer, midi);
    }

    bool bad = false;
    double gr = (double) processor.grDisplayDb.load();
    double outRms = 0.0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float s = buffer.getSample (c, i);
            if (! std::isfinite (s)) bad = true;
            outRms += (double) s * s;
        }
    outRms = std::sqrt (outRms / (double) (2 * buffer.getNumSamples()));

    std::cout << "DSP smoke test:" << std::endl
              << "  gain reduction : " << gr << " dB" << std::endl
              << "  output rms     : " << outRms << std::endl
              << "  NaN/inf found  : " << (bad ? "YES (FAIL)" : "no") << std::endl;

    const bool grOk = (gr > 1.0 && gr < 20.0);
    const bool outOk = (outRms > 0.01 && outRms < 1.5);
    std::cout << "  gr in range    : " << (grOk ? "yes" : "NO (FAIL)") << std::endl
              << "  out in range   : " << (outOk ? "yes" : "NO (FAIL)") << std::endl;

    // ---------------------------------------------------------------- UI
    std::unique_ptr<juce::AudioProcessorEditor> ed (processor.createEditor());
    std::cout << "UI: editor pointer = " << (ed != nullptr ? "ok" : "null") << std::endl;
    juce::File outPng = (argc > 1)
        ? juce::File (juce::String (argv[1]))
        : juce::File::getCurrentWorkingDirectory().getChildFile ("SQUISH_UI_preview.png");

    if (ed != nullptr)
    {
        std::cout << "UI: editor created, size = " << ed->getWidth() << " x " << ed->getHeight() << std::endl;
        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        juce::Graphics g (img);
        ed->paintEntireComponent (g, false);
        std::cout << "UI: painted, writing file..." << std::endl;
        outPng.deleteFile();
        juce::FileOutputStream out (outPng);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::cout << "UI preview      : " << outPng.getFullPathName() << std::endl;
    }

    std::cout << (bad || ! grOk || ! outOk ? "RESULT: FAIL" : "RESULT: PASS") << std::endl;

    processor.releaseResources();
    return (bad || ! grOk || ! outOk) ? 1 : 0;
}
