#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "HelpText.h"

namespace squish
{

/**
    Hover card, in the plug-in's own faceplate language rather than an OS tooltip.

    The editor hands it a HelpEntry and the hovered control's bounds; it places itself
    on whichever side has room, paints the title and the body, and hides on its own.
*/
class HelpOverlay : public juce::Component
{
public:
    HelpOverlay()
    {
        setInterceptsMouseClicks (false, false);
        setAlwaysOnTop (true);
        setVisible (false);
    }

    void show (const HelpEntry& entry, juce::Rectangle<int> anchor, juce::Rectangle<int> bounds)
    {
        if (entry.title == nullptr || entry.title[0] == 0 || entry.body == nullptr || entry.body[0] == 0)
            return;

        title = entry.title;
        bodyText = entry.body;

        body.setFont (juce::Font (juce::FontOptions ("Helvetica Neue", 11.5f, juce::Font::plain)));
        body.setColour (juce::Colour (0xff2a2d33));
        body.setText (bodyText);

        constexpr int width = 252;
        juce::TextLayout layout;
        layout.createLayout (body, (float) width - 24.0f);
        const int bodyHeight = (int) std::ceil (layout.getHeight());
        const int height = bodyHeight + 44;

        int x = anchor.getRight() + 12;
        if (x + width > bounds.getRight())
            x = anchor.getX() - width - 12;

        int y = anchor.getCentreY() - height / 2;

        x = juce::jlimit (bounds.getX() + 8, bounds.getRight() - width - 8, x);
        y = juce::jlimit (bounds.getY() + 8, bounds.getBottom() - height - 8, y);

        setBounds (x, y, width, height);
        setVisible (true);
        toFront (false);
        repaint();
    }

    void hide()
    {
        if (isVisible())
        {
            setVisible (false);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced (0.5f);

        g.setColour (juce::Colour (0xff14161a));
        g.fillRoundedRectangle (area, 4.0f);
        g.setColour (juce::Colour (0xff3a3f49));
        g.drawRoundedRectangle (area, 4.0f, 1.0f);

        g.setColour (juce::Colour (0xffe62a1e));   // SQUISH red
        g.fillRect (juce::Rectangle<float> (area.getX() + 12.0f, area.getY() + 12.0f, 22.0f, 2.0f));

        g.setColour (juce::Colour (0xffede8d8));
        g.setFont (juce::Font (juce::FontOptions ("Helvetica Neue", 12.5f, juce::Font::bold)));
        g.drawText (title, 12, 19, getWidth() - 24, 16, juce::Justification::centredLeft, false);

        juce::TextLayout layout;
        layout.createLayout (body, (float) getWidth() - 24.0f);
        layout.draw (g, juce::Rectangle<float> (12.0f, 38.0f,
                                                (float) getWidth() - 24.0f,
                                                (float) getHeight() - 44.0f));
    }

private:
    juce::String title, bodyText;
    juce::AttributedString body;
};

} // namespace squish
