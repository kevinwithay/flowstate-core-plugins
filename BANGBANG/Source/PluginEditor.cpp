#include "PluginEditor.h"
#include "Branding.h"
#include "Theme.h"

// ---------------------------------------------------------------------------
// Look and feel: dark, minimal, amber accent
// ---------------------------------------------------------------------------
struct BangBangAudioProcessorEditor::EditorLookAndFeel : juce::LookAndFeel_V4
{
    EditorLookAndFeel()
    {
        setColour (juce::Slider::thumbColourId,          accent);
        setColour (juce::Slider::trackColourId,          accent.withAlpha (0.30f));
        setColour (juce::Slider::backgroundColourId,     juce::Colour (0xff122628));
        setColour (juce::Slider::textBoxTextColourId,    textColour);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId,            textColour);
        setColour (juce::TextButton::buttonColourId,     juce::Colour (0xff0e1d1f));
        setColour (juce::TextButton::textColourOffId,    textColour);
        setColour (juce::TextButton::buttonOnColourId,   accent);
    }

    inline static const juce::Colour accent     { 0xff58c3be };  // petrol cyan
    inline static const juce::Colour textColour { 0xffe6efec };  // bone

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h,
                           float sliderPos, float, float,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearHorizontal)
        {
            juce::LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, 0.0f, 0.0f, style, s);
            return;
        }

        const float x0 = (float) x + 9.0f;
        const float x1 = (float) x + (float) w - 9.0f;
        const float cy = (float) y + (float) h * 0.5f;
        const float pos = juce::jlimit (x0, x1, sliderPos);

        g.setColour (juce::Colour (0xff122628));
        g.fillRoundedRectangle (x0, cy - 2.0f, x1 - x0, 4.0f, 2.0f);

        g.setColour (accent.withAlpha (0.80f));
        g.fillRoundedRectangle (x0, cy - 2.0f, pos - x0, 4.0f, 2.0f);

        g.setColour (accent);
        g.fillEllipse (pos - 6.0f, cy - 6.0f, 12.0f, 12.0f);

        g.setColour (juce::Colour (0xff05090a));
        g.fillEllipse (pos - 2.0f, cy - 2.0f, 4.0f, 4.0f);
    }
};

// ---------------------------------------------------------------------------
// Editor
// ---------------------------------------------------------------------------
BangBangAudioProcessorEditor::BangBangAudioProcessorEditor (BangBangAudioProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      waveform (p.getSampleRate() > 0.0 ? p.getSampleRate() : 48000.0)
{
    lookAndFeel = std::make_unique<EditorLookAndFeel>();
    setLookAndFeel (lookAndFeel.get());

    titleLabel.setText ("BANGBANG", juce::dontSendNotification);
    titleLabel.setFont (bangbang::brand::display (19.0f));
    titleLabel.setColour (juce::Label::textColourId, bangbang::theme::text);
    addAndMakeVisible (titleLabel);

    sampleLabel.setText ("Built-in hit", juce::dontSendNotification);
    sampleLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (sampleLabel);

    // Sample library side panel
    addAndMakeVisible (browser);
    browser.onFileSelected = [this] (const juce::File& file)
    {
        proc.loadSampleFile (file);
    };
    browser.onRootsChanged = [this]
    {
        proc.setRootFolders (browser.getRootFolders());
    };
    browser.setRootFolders (proc.getRootFolders());

    addAndMakeVisible (waveform);
    addAndMakeVisible (meter);

    setupSlider (thresholdSlider, thresholdLabel, "Threshold", "%");
    setupSlider (mixSlider,       mixLabel,       "Mix",       "%");
    setupSlider (gainSlider,      gainLabel,      "Gain",      " dB");

    thresholdAttachment = std::make_unique<SliderAttachment> (proc.apvts, "threshold", thresholdSlider);
    mixAttachment       = std::make_unique<SliderAttachment> (proc.apvts, "mix",       mixSlider);
    gainAttachment      = std::make_unique<SliderAttachment> (proc.apvts, "gain",      gainSlider);

    setSize (940, 470);
    startTimerHz (30);
}

BangBangAudioProcessorEditor::~BangBangAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void BangBangAudioProcessorEditor::setupSlider (juce::Slider& slider, juce::Label& label,
                                               const juce::String& name, const juce::String& suffix)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
    slider.setTextValueSuffix (suffix);
    addAndMakeVisible (slider);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centredLeft);
    label.setFont (juce::Font (juce::FontOptions (12.0f)));
    addAndMakeVisible (label);
}

void BangBangAudioProcessorEditor::timerCallback()
{
    // Pull raw input samples for the waveform
    pendingSamples.clear();
    float sample = 0.0f;
    int pulled = 0;
    while (pulled < 16384 && proc.waveformRing.pop (sample))
    {
        pendingSamples.push_back (sample);
        ++pulled;
    }
    if (! pendingSamples.empty())
        waveform.appendSamples (pendingSamples.data(), static_cast<int> (pendingSamples.size()));

    // Align the display clock with the processor so hit markers land on their
    // transients even when the editor opens mid-session.
    waveform.setEndPosition (proc.totalSamplesPlayed.load());

    // Pull detected hits for the markers
    BangBangAudioProcessor::Hit hit;
    while (proc.hitRing.pop (hit))
        waveform.addHit (hit.samplePos, hit.velocity);

    waveform.repaint();

    // Transient meter
    meter.setLevel (proc.transientScore.load());
    const float threshold01 = proc.apvts.getRawParameterValue ("threshold")->load() * 0.01f;
    meter.setThreshold (TransientDetector::thresholdToRatio (threshold01));

    // Sample name + library sync
    sampleLabel.setText (proc.getLoadedSampleName(), juce::dontSendNotification);

    const auto procRoots = proc.getRootFolders();
    if (procRoots != browser.getRootFolders())
        browser.setRootFolders (procRoots);

    browser.setCurrentFile (proc.getLoadedSamplePath());
}

void BangBangAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bangbang::theme::bg);

    // House mark + house line; the product name is the title label beside it.
    bangbang::brand::drawMark (g, juce::Rectangle<float> (12.0f, 16.0f, 26.0f, 26.0f),
                               bangbang::theme::mark);

    g.setFont (bangbang::theme::ui (6.8f, true, 0.30f));
    g.setColour (bangbang::theme::dimmer);
    g.drawText (juce::String::fromUTF8 ("FLOWSTATE \xe2\x97\x86 CORE"), 47, 39, 230, 10,
                juce::Justification::centredLeft, false);

    // Header rule
    g.setColour (bangbang::theme::edge);
    g.fillRect (12, 55, getWidth() - 24, 1);
}

void BangBangAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (12);

    // Sample library panel on the right
    auto right = area.removeFromRight (250);
    browser.setBounds (right);
    area.removeFromRight (14);

    // Header: mark at x=12, product name beside it, loaded sample on the right
    auto header = area.removeFromTop (43);
    titleLabel.setBounds (header.getX() + 34, header.getY() - 3, 210, 26);
    sampleLabel.setBounds (header.withTrimmedLeft (262));

    area.removeFromTop (11);

    // Transient meter
    meter.setBounds (area.removeFromTop (16));
    area.removeFromTop (10);

    // Controls at the bottom
    auto controls = area.removeFromBottom (76);
    const int totalWidth = controls.getWidth();
    const int colWidth = (totalWidth - 24) / 3;

    auto place = [&controls, colWidth] (juce::Label& label, juce::Slider& slider)
    {
        auto col = controls.removeFromLeft (colWidth);
        label.setBounds (col.removeFromTop (16));
        slider.setBounds (col.reduced (0, 6));
        controls.removeFromLeft (12);
    };

    place (thresholdLabel, thresholdSlider);
    place (mixLabel,       mixSlider);
    place (gainLabel,      gainSlider);

    // Waveform takes the rest
    waveform.setBounds (area);
}
