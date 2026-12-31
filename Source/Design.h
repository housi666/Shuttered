// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "Lang.h"

//==============================================================================
// Theme der Oberfläche (Einstellungen > Theme): Carbon oder Leiterplatte, dazu die LED-Einstellungen.
// Hell/Dunkel (Einstellungen > Darstellung) steht in Theme::mode(), die Leiterplatte ist immer dunkel.
namespace Design
{
    enum Id { Carbon = 0, Board = 1 };

    struct State
    {
        Id id = Carbon;
        bool knobLed = true;    // leuchtender Ring im Glas der Potis (die LED-Punkte bleiben immer)
        bool faderLed = true;   // Tempo-Fader: leuchtender Griff, sonst Kappe
    };

    inline State& state()
    {
        static State s = []
        {
            juce::PropertiesFile f (Lang::settingsOptions());
            State v;
            v.id       = f.getIntValue ("design", Carbon) == Board ? Board : Carbon;
            v.knobLed  = f.getBoolValue ("knobLed", true);
            v.faderLed = f.getBoolValue ("faderLed", true);
            return v;
        }();
        return s;
    }

    inline void set (State s)
    {
        state() = s;
        Lang::writeSettings ([s] (juce::PropertiesFile& f)
        {
            f.setValue ("design", (int) s.id);
            f.setValue ("knobLed", s.knobLed);
            f.setValue ("faderLed", s.faderLed);
        });
    }

    inline bool isBoard()  { return state().id == Board; }
    inline bool knobLed()  { return state().knobLed; }
    inline bool faderLed() { return state().faderLed; }

    //==========================================================================
    // Weiches Leuchten bzw. weicher Schatten um ein Rechteck
    inline void softGlow (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour c, float radius, float alpha)
    {
        constexpr int layers = 7;
        g.setColour (c.withAlpha (alpha / (float) layers));
        for (int i = 1; i <= layers; ++i)
        {
            const float e = radius * (float) i / (float) layers;
            g.fillRoundedRectangle (r.expanded (e), corner + e);
        }
    }

    // Glanz auf der oberen Hälfte einer Taste
    inline void shine (juce::Graphics& g, juce::Rectangle<float> r, float corner)
    {
        const auto s = r.reduced (3.0f, 2.0f).withHeight (r.getHeight() * 0.42f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x47ffffff), 0.0f, s.getY(), juce::Colour (0x00ffffff), 0.0f, s.getBottom(), false));
        g.fillRoundedRectangle (s, juce::jmax (2.0f, corner - 2.0f));
    }

    // Taste mit Farbverlauf, Rand und Glanz
    inline void fillButton (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour top, juce::Colour bottom, juce::Colour edgeTop, juce::Colour edgeBottom)
    {
        g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bottom, 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, corner);
        g.setGradientFill (juce::ColourGradient (edgeTop, 0.0f, r.getY(), edgeBottom, 0.0f, r.getBottom(), false));
        g.drawRoundedRectangle (r, corner, 1.0f);
        shine (g, r, corner);
    }

    // Heller Glasrand (oben links und unten rechts am hellsten)
    inline juce::ColourGradient glassEdge (juce::Rectangle<float> r)
    {
        juce::ColourGradient e (juce::Colour (0xf2ffffff), r.getX(), r.getY(), juce::Colour (0xccffffff), r.getRight(), r.getBottom(), false);
        e.addColour (0.35, juce::Colour (0x59cdd8e4));
        e.addColour (0.70, juce::Colour (0x40ffffff));
        return e;
    }
}
