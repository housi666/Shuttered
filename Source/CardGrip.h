// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "ConsoleLookAndFeel.h"
#include "CursorTheme.h"

// Griff (⋮⋮) zum Verschieben einer Anzeige im Bildschirm
class CardGrip : public juce::Component, public CursorTheme::Zones
{
public:
    CursorTheme::Zone zoneAt (juce::Point<int>) const override { return CursorTheme::Zone::Button; }

    std::function<void (const juce::MouseEvent&)> onDown, onDrag, onUp;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (Theme::get().ink.withAlpha (isMouseOverOrDragging() ? 0.12f : 0.0f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (Theme::get().ink.withAlpha (isMouseOverOrDragging() ? 0.85f : 0.4f));
        for (int ix = 0; ix < 2; ++ix)
            for (int iy = 0; iy < 3; ++iy)
                g.fillEllipse (r.getCentreX() - 4.0f + (float) ix * 6.0f, r.getCentreY() - 7.0f + (float) iy * 6.0f, 2.6f, 2.6f);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { repaint(); }
    void mouseDown  (const juce::MouseEvent& e) override { if (onDown) onDown (e); }
    void mouseDrag  (const juce::MouseEvent& e) override { if (onDrag) onDrag (e); }
    void mouseUp    (const juce::MouseEvent& e) override { if (onUp) onUp (e); repaint(); }
};
