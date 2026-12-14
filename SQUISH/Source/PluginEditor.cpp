#include "PluginEditor.h"

namespace
{
    static const juce::Colour kRackDark    (0xff121417);
    static const juce::Colour kRackPanel   (0xff1e2227);
    static const juce::Colour kMachined    (0xff2d323a);
    static const juce::Colour kCream       (0xffede8d8);
    static const juce::Colour kMutedCol    (0xff98a0ab);
    static const juce::Colour kDistRed     (0xffe62a1e);
    static const juce::Colour kDistRedGlow (0xffff4f42);
    static const juce::Colour kAmber       (0xfff0a828);
    static const juce::Colour kAmberGlow   (0xffffc857);
    static const juce::Colour kGreen       (0xff30d158);
    static const juce::Colour kLedOffRed   (0xff2d1716);
    static const juce::Colour kLedOffDark  (0xff24272d);

    // 16 Gain reduction LED thresholds on classic Disquish
    static const float kGrThresholds[] = {
        1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f,
        9.0f, 10.0f, 12.0f, 14.0f, 16.0f, 18.0f, 20.0f, 24.0f
    };

    static const char* kGrLabels[] = {
        "1", "2", "3", "4", "5", "6", "7", "8",
        "9", "10", "12", "14", "16", "18", "20", "24"
    };

    static const char* kRatioNames[] = {
        "1:1", "2:1", "3:1", "4:1", "6:1", "10:1", "20:1", "NUKE"
    };

    static juce::String fmtInputVal (double v)
    {
        const double db = (v - 5.0) * 4.8;
        return juce::String (v, 1) + "  (" + (db > 0.0 ? "+" : "") + juce::String (db, 1) + " dB)";
    }

    static juce::String fmtOutputVal (double v)
    {
        const double db = (v - 5.0) * 4.8;
        return juce::String (v, 1) + "  (" + (db > 0.0 ? "+" : "") + juce::String (db, 1) + " dB)";
    }

    static juce::String fmtAttackVal (double v)
    {
        const double ms = 0.05 * std::pow (600.0, v / 10.0);
        if (ms < 1.0)
            return juce::String (v, 1) + "  (" + juce::String (juce::roundToInt (ms * 1000.0)) + " \xC2\xB5s)";
        if (ms < 10.0)
            return juce::String (v, 1) + "  (" + juce::String (ms, 1) + " ms)";
        return juce::String (v, 1) + "  (" + juce::String (juce::roundToInt (ms)) + " ms)";
    }

    static juce::String fmtReleaseVal (double v)
    {
        const double ms = 50.0 * std::pow (70.0, v / 10.0);
        if (ms < 1000.0)
            return juce::String (v, 1) + "  (" + juce::String (juce::roundToInt (ms)) + " ms)";
        return juce::String (v, 1) + "  (" + juce::String (ms / 1000.0, 2) + " s)";
    }

    static juce::String fmtMixVal (double v)
    {
        return juce::String (v, 0) + " %";
    }
}

//==============================================================================
SquishLookAndFeel::SquishLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1a1c21));
    setColour (juce::ComboBox::textColourId, kCream);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3d434d));
    setColour (juce::ComboBox::arrowColourId, kCream);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1c1f24));
    setColour (juce::PopupMenu::textColourId, kCream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kDistRed);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

void SquishLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                            float sliderPos, float startAngle, float endAngle,
                                            juce::Slider&)
{
    auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                          static_cast<float> (w), static_cast<float> (h)).reduced (4.0f);
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    // Outer fluted skirt ring
    g.setColour (juce::Colour (0xff0d0f12));
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    // Bevel ring
    g.setColour (juce::Colour (0xff32373f));
    g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.2f);

    // Ribbed teeth around skirt
    const int numTeeth = 32;
    for (int i = 0; i < numTeeth; ++i)
    {
        const float angle = i * (juce::MathConstants<float>::twoPi / static_cast<float> (numTeeth));
        juce::Line<float> tooth (centre.getPointOnCircumference (radius - 5.0f, angle),
                                 centre.getPointOnCircumference (radius - 1.0f, angle));
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawLine (tooth, 1.5f);
    }

    // Inner knob body
    const float innerRadius = radius * 0.74f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff383d46), centre.x, centre.y - innerRadius * 0.6f,
                                             juce::Colour (0xff16181d), centre.x, centre.y + innerRadius * 0.8f, false));
    g.fillEllipse (centre.x - innerRadius, centre.y - innerRadius, innerRadius * 2.0f, innerRadius * 2.0f);

    // Inner rim reflection
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawEllipse (centre.x - innerRadius + 1.0f, centre.y - innerRadius + 1.0f,
                   (innerRadius - 1.0f) * 2.0f, (innerRadius - 1.0f) * 2.0f, 1.0f);

    // Indicator pointer notch
    const float currentAngle = startAngle + (endAngle - startAngle) * sliderPos;
    juce::Line<float> pointerLine (centre.getPointOnCircumference (innerRadius * 0.25f, currentAngle),
                                   centre.getPointOnCircumference (innerRadius * 0.88f, currentAngle));

    // Pointer shadow
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    juce::Line<float> shadowLine (pointerLine.getStart() + juce::Point<float> (0.8f, 0.8f),
                                  pointerLine.getEnd() + juce::Point<float> (0.8f, 0.8f));
    g.drawLine (shadowLine, 3.2f);

    // Crisp white pointer
    g.setColour (juce::Colour (0xfffcfbf8));
    g.drawLine (pointerLine, 2.5f);

    // Central cap screw
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff25282f), centre.x, centre.y - 4.0f,
                                             juce::Colour (0xff0f1013), centre.x, centre.y + 4.0f, false));
    g.fillEllipse (centre.x - 5.0f, centre.y - 5.0f, 10.0f, 10.0f);
}

void SquishLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                                const juce::Colour&, bool highlighted, bool down)
{
    const bool on = b.getToggleState();
    auto bounds = b.getLocalBounds().toFloat().reduced (1.0f);

    // Pushbutton chassis
    juce::Colour fillCol = on ? juce::Colour (0xff2c3038) : juce::Colour (0xff1a1d22);
    if (down) fillCol = fillCol.darker (0.2f);
    else if (highlighted) fillCol = fillCol.brighter (0.1f);

    g.setColour (fillCol);
    g.fillRoundedRectangle (bounds, 3.0f);

    // Button outline
    g.setColour (on ? kCream.withAlpha (0.4f) : juce::Colour (0xff3a3f49));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    // Built-in LED pill in the button
    auto ledPill = bounds.removeFromTop (4.0f).reduced (4.0f, 0.0f);
    if (on)
    {
        g.setColour (kDistRedGlow);
        g.fillRoundedRectangle (ledPill, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.fillRect (ledPill.reduced (1.0f, 0.5f));
    }
    else
    {
        g.setColour (juce::Colour (0xff17191d));
        g.fillRoundedRectangle (ledPill, 1.5f);
    }
}

void SquishLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
    g.setColour (b.getToggleState() ? kCream : kMutedCol);
    g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedTop (3), juce::Justification::centred, false);
}

void SquishLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                        int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float> (0, 0, static_cast<float> (width), static_cast<float> (height));
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 3.0f);

    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    // Arrow
    const float arrowX = static_cast<float> (width) - 14.0f;
    const float arrowY = static_cast<float> (height) * 0.5f;
    juce::Path arrow;
    arrow.addTriangle (arrowX - 4.0f, arrowY - 2.0f, arrowX + 4.0f, arrowY - 2.0f, arrowX, arrowY + 3.0f);
    g.setColour (kMutedCol);
    g.fillPath (arrow);
}

//==============================================================================
// 16-Segment Horizontal Gain Reduction LED Ladder
class SquishAudioProcessorEditor::HorizontalGrMeter : public juce::Component
{
public:
    void setLevel (float grDb)
    {
        if (! juce::approximatelyEqual (level, grDb))
        {
            level = grDb;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        const int nLeds = 16;
        const float gap = 4.0f;
        const float ledW = (bounds.getWidth() - (nLeds - 1) * gap) / static_cast<float> (nLeds);
        const float ledH = 13.0f;
        const float ledY = bounds.getY() + 13.0f;

        g.setFont (juce::FontOptions (8.5f).withStyle ("Bold"));

        for (int i = 0; i < nLeds; ++i)
        {
            const float ledX = bounds.getX() + i * (ledW + gap);
            auto ledRect = juce::Rectangle<float> (ledX, ledY, ledW, ledH);

            const bool lit = (level >= kGrThresholds[i]);

            // Label above LED
            g.setColour (lit ? kCream : kMutedCol.withAlpha (0.7f));
            g.drawText (kGrLabels[i], static_cast<int> (ledX - 4.0f), static_cast<int> (bounds.getY()),
                        static_cast<int> (ledW + 8.0f), 11, juce::Justification::centred, false);

            // LED Socket
            g.setColour (juce::Colour (0xff0a0b0d));
            g.fillRoundedRectangle (ledRect.expanded (1.0f), 1.5f);

            if (lit)
            {
                // Vibrant lit red LED with glow
                g.setColour (kDistRedGlow.withAlpha (0.4f));
                g.fillRoundedRectangle (ledRect.expanded (2.5f), 3.0f);

                g.setGradientFill (juce::ColourGradient (kDistRedGlow, ledX, ledY,
                                                         kDistRed, ledX, ledY + ledH, false));
                g.fillRoundedRectangle (ledRect, 1.5f);

                // LED highlight stripe
                g.setColour (juce::Colours::white.withAlpha (0.7f));
                g.fillRect (ledRect.getX() + 1.5f, ledRect.getY() + 1.5f, ledW - 3.0f, 2.0f);
            }
            else
            {
                // Dark unlit LED
                g.setColour (kLedOffRed);
                g.fillRoundedRectangle (ledRect, 1.5f);
                g.setColour (juce::Colours::black.withAlpha (0.4f));
                g.drawRoundedRectangle (ledRect, 1.5f, 0.8f);
            }
        }
    }

private:
    float level = 0.0f;
};

//==============================================================================
class SquishAudioProcessorEditor::FlutedKnob : public juce::Slider
{
public:
    FlutedKnob (SquishAudioProcessor& ap, const juce::String& paramID,
                std::function<juce::String (double)> formatter)
        : formatter (std::move (formatter)),
          attachment (ap.apvts, paramID, *this)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                             juce::MathConstants<float>::pi * 2.75f, true);
    }

    juce::String getFormattedValue() const
    {
        return formatter (getValue());
    }

private:
    std::function<juce::String (double)> formatter;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

//==============================================================================
SquishAudioProcessorEditor::SquishAudioProcessorEditor (SquishAudioProcessor& ap)
    : AudioProcessorEditor (&ap), processor (ap)
{
    setResizable (false, false);
    setLookAndFeel (&lookAndFeel);

    // --- Preset Selector ---
    presetBox.setTextWhenNothingSelected ("Preset: Default");
    for (int i = 0; i < processor.getNumPrograms(); ++i)
        presetBox.addItem (processor.getProgramName (i), i + 1);
    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
            processor.setCurrentProgram (idx);
    };
    addAndMakeVisible (presetBox);

    // --- 16-Segment Gain Reduction Meter ---
    grMeter = std::make_unique<HorizontalGrMeter>();
    addAndMakeVisible (*grMeter);

    // --- Knobs ---
    auto makeKnob = [this, &ap] (const char* paramID, const juce::String& name,
                                 std::function<juce::String (double)> fmt)
    {
        auto lbl = std::make_unique<juce::Label> (name, name);
        lbl->setFont (juce::FontOptions (12.0f).withStyle ("Bold"));
        lbl->setColour (juce::Label::textColourId, kCream);
        lbl->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (*lbl);
        knobLabels.push_back (std::move (lbl));

        auto k = std::make_unique<FlutedKnob> (ap, paramID, std::move (fmt));
        addAndMakeVisible (*k);
        knobs.push_back (std::move (k));

        auto val = std::make_unique<juce::Label> ("val_" + juce::String (paramID), "");
        val->setFont (juce::FontOptions (11.0f).withStyle ("Plain"));
        val->setColour (juce::Label::textColourId, kAmber);
        val->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (*val);
        valueLabels.push_back (std::move (val));
    };

    makeKnob ("input",   "INPUT",   fmtInputVal);
    makeKnob ("attack",  "ATTACK",  fmtAttackVal);
    makeKnob ("release", "RELEASE", fmtReleaseVal);
    makeKnob ("output",  "OUTPUT",  fmtOutputVal);
    makeKnob ("mix",     "MIX",     fmtMixVal);

    // --- Ratio Section ---
    ratioStepButton = std::make_unique<juce::TextButton> ("RATIO");
    ratioStepButton->onClick = [this]
    {
        int next = (currentRatioIndex + 1) % 8;
        selectRatio (next);
    };
    addAndMakeVisible (*ratioStepButton);

    // --- Detector Section ---
    auto makeToggle = [this, &ap] (const char* paramID, const juce::String& text,
                                   std::unique_ptr<juce::TextButton>& btn)
    {
        btn = std::make_unique<juce::TextButton> (text);
        btn->setClickingTogglesState (true);
        addAndMakeVisible (*btn);

        if (auto* param = ap.apvts.getParameter (paramID))
        {
            buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                ap.apvts, paramID, *btn));
        }
    };

    makeToggle ("detector_hp",   "HP (86)", detHpBtn);
    makeToggle ("detector_bell", "BELL (6k)", detBellBtn);
    makeToggle ("link",          "LINK", detLinkBtn);

    // --- Audio Section ---
    makeToggle ("audio_hp", "HP (80)", audHpBtn);

    audDist2Btn = std::make_unique<juce::TextButton> ("DIST 2");
    audDist2Btn->setClickingTogglesState (true);
    audDist2Btn->onClick = [this, &ap]
    {
        auto* par = ap.apvts.getParameter ("dist_mode");
        if (audDist2Btn->getToggleState())
            par->setValueNotifyingHost (par->convertTo0to1 (1.0f)); // Dist 2
        else
            par->setValueNotifyingHost (par->convertTo0to1 (0.0f)); // Off
    };
    addAndMakeVisible (*audDist2Btn);

    audDist3Btn = std::make_unique<juce::TextButton> ("DIST 3");
    audDist3Btn->setClickingTogglesState (true);
    audDist3Btn->onClick = [this, &ap]
    {
        auto* par = ap.apvts.getParameter ("dist_mode");
        if (audDist3Btn->getToggleState())
            par->setValueNotifyingHost (par->convertTo0to1 (2.0f)); // Dist 3
        else
            par->setValueNotifyingHost (par->convertTo0to1 (0.0f)); // Off
    };
    addAndMakeVisible (*audDist3Btn);

    // --- Opto Switch ---
    makeToggle ("opto", "OPTO", optoBtn);

    // Set size and build static background
    setSize (840, 350);
    buildBackground (840, 350);

    startTimerHz (30);
    timerCallback();
}

SquishAudioProcessorEditor::~SquishAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void SquishAudioProcessorEditor::selectRatio (int index)
{
    currentRatioIndex = juce::jlimit (0, 7, index);
    if (auto* par = processor.apvts.getParameter ("ratio"))
        par->setValueNotifyingHost (par->convertTo0to1 (static_cast<float> (currentRatioIndex)));
    repaint();
}

void SquishAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();

    // Check direct click on any of the 8 ratio rows
    for (int i = 0; i < static_cast<int> (ratioLedBounds.size()); ++i)
    {
        auto rowRect = ratioLedBounds[static_cast<size_t> (i)].withLeft (514).withRight (648).expanded (0, 5);
        if (rowRect.contains (pos))
        {
            // Slate FG-Stress shortcut: Shift + Click on 10:1 auto-snaps to Opto preset (Attack 10, Release 0)
            if (i == 5 && e.mods.isShiftDown())
            {
                if (auto* atk = processor.apvts.getParameter ("attack"))
                    atk->setValueNotifyingHost (atk->convertTo0to1 (10.0f));
                if (auto* rel = processor.apvts.getParameter ("release"))
                    rel->setValueNotifyingHost (rel->convertTo0to1 (0.0f));
                if (auto* opt = processor.apvts.getParameter ("opto"))
                    opt->setValueNotifyingHost (1.0f);
            }

            selectRatio (i);
            return;
        }
    }
}

//==============================================================================
void SquishAudioProcessorEditor::buildBackground (int w, int h)
{
    panelImage = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (panelImage);

    auto b = juce::Rectangle<float> (0, 0, static_cast<float> (w), static_cast<float> (h));

    // Outer rack chassis dark surround
    g.fillAll (kRackDark);

    // Rack faceplate
    auto faceplate = b.reduced (4.0f, 3.0f);
    g.setGradientFill (juce::ColourGradient (kRackPanel.brighter (0.06f), 0.0f, 0.0f,
                                             kRackPanel.darker (0.12f), 0.0f, static_cast<float> (h), false));
    g.fillRoundedRectangle (faceplate, 6.0f);

    // Brushed metal fine horizontal texture
    juce::Random rng (44100);
    for (float yy = 5.0f; yy < static_cast<float> (h) - 5.0f; yy += 2.0f)
    {
        const float a = rng.nextFloat() * 0.035f;
        g.setColour (juce::Colours::white.withAlpha (a));
        g.drawHorizontalLine (static_cast<int> (yy), 8.0f, static_cast<float> (w) - 8.0f);
        g.setColour (juce::Colours::black.withAlpha (a * 0.7f));
        g.drawHorizontalLine (static_cast<int> (yy) + 1, 8.0f, static_cast<float> (w) - 8.0f);
    }

    // Machined faceplate bevel
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (faceplate, 6.0f, 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawRoundedRectangle (faceplate.reduced (1.0f), 5.0f, 1.0f);

    // Rack ears and mounting screws on left and right
    auto drawRackEarScrew = [&] (float cx, float cy)
    {
        // Screw hole recess
        g.setColour (juce::Colour (0xff0a0b0d));
        g.fillEllipse (cx - 7.0f, cy - 7.0f, 14.0f, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        g.drawEllipse (cx - 7.0f, cy - 7.0f, 14.0f, 14.0f, 1.0f);

        // Stainless screw
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc4c8cd), cx - 2.0f, cy - 4.0f,
                                                 juce::Colour (0xff404449), cx + 2.0f, cy + 4.0f, false));
        g.fillEllipse (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawLine (cx - 2.5f, cy - 2.5f, cx + 2.5f, cy + 2.5f, 1.5f);
    };

    drawRackEarScrew (14.0f, 18.0f);
    drawRackEarScrew (14.0f, static_cast<float> (h) - 18.0f);
    drawRackEarScrew (static_cast<float> (w) - 14.0f, 18.0f);
    drawRackEarScrew (static_cast<float> (w) - 14.0f, static_cast<float> (h) - 18.0f);

    // Left/Right rack ear dividing groove
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawVerticalLine (28, 4.0f, static_cast<float> (h) - 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawVerticalLine (29, 4.0f, static_cast<float> (h) - 4.0f);

    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawVerticalLine (w - 28, 4.0f, static_cast<float> (h) - 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawVerticalLine (w - 27, 4.0f, static_cast<float> (h) - 4.0f);

    // Header: Logo "SQUISH" in iconic bold red with white subtext
    g.setFont (juce::FontOptions (22.0f).withStyle ("Bold"));
    g.setColour (kDistRed);
    g.drawText ("SQUISH", 42, 10, 150, 24, juce::Justification::centredLeft, false);

    g.setFont (juce::FontOptions (9.0f).withStyle ("Plain"));
    g.setColour (kMutedCol);
#ifndef JucePlugin_VersionString
    #define JucePlugin_VersionString "1.0.0"
#endif
    g.drawText ("CHARACTER COMPRESSOR - FLOWSTATE.CORE v" JucePlugin_VersionString, 44, 32, 320, 12, juce::Justification::centredLeft, false);

    // Silkscreen section headers
    g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
    g.setColour (kCream.withAlpha (0.9f));

    g.drawText ("GAIN REDUCTION (dB)", 205, 8, 360, 13, juce::Justification::centred, false);
    g.drawText ("DISTORTION", 576, 8, 88, 13, juce::Justification::centred, false);

    // 1% and 3% silkscreen labels
    g.setFont (juce::FontOptions (8.5f).withStyle ("Bold"));
    g.setColour (kMutedCol);
    g.drawText ("1% THD", 574, 22, 40, 10, juce::Justification::centred, false);
    g.drawText ("3% RED", 620, 22, 40, 10, juce::Justification::centred, false);

    // Silkscreen dial ticks and numbers around 4 main knobs
    const float knobRadius = 37.0f;
    const int cellXs[4] = { 45, 155, 265, 375 };
    const float knobCenterY = 177.0f;

    for (int k = 0; k < 4; ++k)
    {
        const float cx = static_cast<float> (cellXs[k] + 42);
        const float cy = knobCenterY;

        for (int i = 0; i <= 10; ++i)
        {
            const float t = static_cast<float> (i) / 10.0f;
            const float angle = juce::MathConstants<float>::pi * 1.25f + juce::MathConstants<float>::pi * 1.5f * t;

            juce::Line<float> tick (cx + std::cos (angle) * (knobRadius + 4.0f),
                                    cy + std::sin (angle) * (knobRadius + 4.0f),
                                    cx + std::cos (angle) * (knobRadius + 8.5f),
                                    cy + std::sin (angle) * (knobRadius + 8.5f));

            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.drawLine (tick, (i == 0 || i == 5 || i == 10) ? 1.5f : 1.0f);

            // Numbers at 0, 2, 4, 6, 8, 10
            if (i % 2 == 0)
            {
                const float textR = knobRadius + 15.0f;
                const float tx = cx + std::cos (angle) * textR;
                const float ty = cy + std::sin (angle) * textR;
                g.setFont (juce::FontOptions (8.5f).withStyle ("Plain"));
                g.setColour (kCream.withAlpha (0.8f));
                g.drawText (juce::String (i), static_cast<int> (tx - 8.0f), static_cast<int> (ty - 6.0f),
                            16, 12, juce::Justification::centred, false);
            }
        }
    }

    // Divider line before right-hand control module
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawVerticalLine (500, 56.0f, static_cast<float> (h) - 20.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawVerticalLine (501, 56.0f, static_cast<float> (h) - 20.0f);

    // Section frames on right rack
    auto drawSectionBox = [&] (int x, int y, int bw, int bh, const char* title)
    {
        auto r = juce::Rectangle<int> (x, y, bw, bh);
        g.setColour (juce::Colour (0xff17191e));
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
        g.setColour (juce::Colour (0xff313640));
        g.drawRoundedRectangle (r.toFloat(), 4.0f, 1.0f);

        g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
        g.setColour (kCream);
        g.drawText (title, x + 8, y + 4, bw - 16, 12, juce::Justification::centredLeft, false);
    };

    drawSectionBox (512, 60, 140, 266, "RATIO");
    drawSectionBox (662, 60, 148, 105, "DETECTOR");
    drawSectionBox (662, 173, 148, 105, "AUDIO");

    // Mix & Opto section label
    g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
    g.setColour (kCream);
    g.drawText ("PARALLEL & OPTO", 662, 286, 148, 12, juce::Justification::centredLeft, false);
}

void SquishAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.drawImage (panelImage, getLocalBounds().toFloat());

    // Paint THD distortion LEDs
    auto drawLed = [&] (juce::Rectangle<int> r, bool on, juce::Colour onCol, juce::Colour glowCol)
    {
        g.setColour (juce::Colour (0xff0a0b0d));
        g.fillEllipse (r.toFloat().expanded (1.0f));

        if (on)
        {
            g.setColour (glowCol.withAlpha (0.4f));
            g.fillEllipse (r.toFloat().expanded (3.0f));

            g.setGradientFill (juce::ColourGradient (glowCol, static_cast<float> (r.getCentreX()), static_cast<float> (r.getY()),
                                                     onCol, static_cast<float> (r.getCentreX()), static_cast<float> (r.getBottom()), false));
            g.fillEllipse (r.toFloat());

            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.fillEllipse (static_cast<float> (r.getCentreX() - 1), static_cast<float> (r.getY() + 1), 3.0f, 2.0f);
        }
        else
        {
            g.setColour (kLedOffDark);
            g.fillEllipse (r.toFloat());
            g.setColour (juce::Colours::black.withAlpha (0.4f));
            g.drawEllipse (r.toFloat(), 0.8f);
        }
    };

    drawLed (thd1LedBounds, thd1On, kAmber, kAmberGlow);
    drawLed (thd3LedBounds, thd3On, kDistRed, kDistRedGlow);

    // Paint Ratio LED column
    for (int i = 0; i < 8; ++i)
    {
        if (i >= static_cast<int> (ratioLedBounds.size())) break;

        const auto ledR = ratioLedBounds[static_cast<size_t> (i)];
        const bool active = (i == currentRatioIndex);

        // LED dot
        const juce::Colour litColor = (i == 7) ? kDistRed : ((i == 5) ? kAmber : kGreen);
        const juce::Colour glowColor = (i == 7) ? kDistRedGlow : ((i == 5) ? kAmberGlow : juce::Colour (0xff48ff7b));

        drawLed (ledR, active, litColor, glowColor);

        // Ratio label text
        g.setFont (juce::FontOptions (10.0f).withStyle (active ? "Bold" : "Plain"));
        g.setColour (active ? kCream : kMutedCol);

        juce::String labelStr = kRatioNames[i];
        if (i == 5) labelStr += " (OPTO)";
        g.drawText (labelStr, ledR.getRight() + 8, ledR.getY() - 4, 85, 16, juce::Justification::centredLeft, false);
    }
}

void SquishAudioProcessorEditor::resized()
{
    // Preset dropdown at top right
    presetBox.setBounds (676, 11, 134, 22);

    // 16-Segment Gain Reduction meter
    grMeter->setBounds (205, 23, 360, 27);

    // Distortion LEDs
    thd1LedBounds = juce::Rectangle<int> (590, 33, 8, 8);
    thd3LedBounds = juce::Rectangle<int> (636, 33, 8, 8);

    // 4 Main Knobs (Input, Attack, Release, Output)
    const int knobW = 84;
    const int cellXs[4] = { 45, 155, 265, 375 };
    const int knobY = 135;

    for (int i = 0; i < 4; ++i)
    {
        knobLabels[static_cast<size_t> (i)]->setBounds (cellXs[i] - 10, 100, knobW + 20, 18);
        knobs[static_cast<size_t> (i)]->setBounds (cellXs[i], knobY, knobW, knobW);
        valueLabels[static_cast<size_t> (i)]->setBounds (cellXs[i] - 15, 230, knobW + 30, 16);
    }

    // Ratio column: 8 items inside the RATIO box (512, 60, 140, 266)
    ratioLedBounds.clear();
    const int ratioStartY = 84;
    const int ratioSpacing = 24;

    for (int i = 0; i < 8; ++i)
    {
        ratioLedBounds.push_back (juce::Rectangle<int> (524, ratioStartY + i * ratioSpacing, 8, 8));
    }
    ratioStepButton->setBounds (522, 285, 120, 24);

    // Detector section buttons inside (662, 60, 148, 105)
    detHpBtn->setBounds (672, 85, 128, 20);
    detBellBtn->setBounds (672, 110, 128, 20);
    detLinkBtn->setBounds (672, 135, 128, 20);

    // Audio section buttons inside (662, 173, 148, 105)
    audHpBtn->setBounds (672, 198, 128, 20);
    audDist2Btn->setBounds (672, 223, 128, 20);
    audDist3Btn->setBounds (672, 248, 128, 20);

    // Mix knob & Opto button in bottom right
    optoBtn->setBounds (672, 306, 56, 26);

    // Mix Knob (5th knob)
    knobLabels[4]->setBounds (734, 275, 70, 14);
    knobs[4]->setBounds (744, 292, 50, 50);
    valueLabels[4]->setBounds (734, 332, 70, 14);
}

void SquishAudioProcessorEditor::timerCallback()
{
    // Update gain reduction display
    const float gr = processor.grDisplayDb.load();
    grMeter->setLevel (gr);

    // Update distortion LEDs
    const bool newThd1 = (processor.thd1Percent.load() > 0.05f);
    const bool newThd3 = (processor.thd3Percent.load() > 0.05f);
    if (newThd1 != thd1On || newThd3 != thd3On)
    {
        thd1On = newThd1;
        thd3On = newThd3;
        repaint (thd1LedBounds.expanded (4));
        repaint (thd3LedBounds.expanded (4));
    }

    // Update active ratio
    if (auto* ratioPar = processor.apvts.getRawParameterValue ("ratio"))
    {
        const int rIdx = juce::jlimit (0, 7, static_cast<int> (ratioPar->load()));
        if (rIdx != currentRatioIndex)
        {
            currentRatioIndex = rIdx;
            repaint();
        }
    }

    // Update Dist 2 and Dist 3 button states from dist_mode param
    if (auto* distPar = processor.apvts.getRawParameterValue ("dist_mode"))
    {
        const int dist = static_cast<int> (distPar->load());
        audDist2Btn->setToggleState (dist == 1, juce::dontSendNotification);
        audDist3Btn->setToggleState (dist == 2, juce::dontSendNotification);
    }

    // Update knob value readout text
    for (size_t i = 0; i < knobs.size() && i < valueLabels.size(); ++i)
    {
        valueLabels[i]->setText (knobs[i]->getFormattedValue(), juce::dontSendNotification);
    }

    // Update preset dropdown selection if program changed
    const int curProg = processor.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != curProg)
        presetBox.setSelectedId (curProg, juce::dontSendNotification);
}
