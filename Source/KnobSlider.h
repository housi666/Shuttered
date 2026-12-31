// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <memory>
#include "CursorTheme.h"

//==============================================================================
// Rechnet die Mausposition um die Poti-Mitte in eine Stellung 0..1 um (Drehbereich 270 Grad, unten 90 Grad frei).
// Wer unten durch den freien Bereich fährt, bleibt am Anschlag: kein Sprung zwischen Minimum und Maximum.
class KnobAngle
{
public:
    // p = Mausposition relativ zur Mitte
    void start (juce::Point<float> p, double proportion)
    {
        last = p;
        over = 0;
        if (tooClose (p))
            return;

        // Im freien Bereich gepackt: der Anschlag, der näher am aktuellen Wert liegt
        const double raw = rawProportion (p);
        if (raw < 0.0 && proportion > 0.5) over = 1;
        if (raw > 1.0 && proportion < 0.5) over = -1;
    }

    // Stellung, bei der der Strich zur Maus zeigt. false = zu nah an der Mitte, keine klare Richtung
    bool move (juce::Point<float> p, double& proportion)
    {
        if (tooClose (p))
            return false;

        // Hat die Maus die Linie von der Mitte senkrecht nach unten überquert?
        if ((last.x >= 0.0f) != (p.x >= 0.0f))
        {
            const float t = last.x / (last.x - p.x);
            if (last.y + t * (p.y - last.y) > minRadius)
            {
                if (p.x < 0.0f) over = over < 0 ? 0 : 1;    // im Uhrzeigersinn über das Maximum
                else            over = over > 0 ? 0 : -1;   // gegen den Uhrzeigersinn unter das Minimum
            }
        }
        last = p;

        const double raw = rawProportion (p);
        if ((over > 0 && raw >= 1.0) || (over < 0 && raw <= 0.0))
            over = 0;                                       // ganze Runde gemacht, wieder am Anschlag

        proportion = over > 0 ? 1.0 : (over < 0 ? 0.0 : juce::jlimit (0.0, 1.0, raw));
        return true;
    }

    // Gedrehter Weg zwischen zwei Mauspositionen als Anteil des Drehbereichs (für die Feineinstellung)
    static double travel (juce::Point<float> from, juce::Point<float> to)
    {
        if (tooClose (from) || tooClose (to))
            return 0.0;
        double d = turn (to) - turn (from);
        if (d >  juce::MathConstants<double>::pi) d -= juce::MathConstants<double>::twoPi;
        if (d < -juce::MathConstants<double>::pi) d += juce::MathConstants<double>::twoPi;
        return d / range;
    }

private:
    static constexpr float minRadius = 6.0f;
    static constexpr double range = juce::MathConstants<double>::pi * 1.5;

    static bool tooClose (juce::Point<float> p) { return p.getDistanceFromOrigin() < minRadius; }

    // Winkel im Uhrzeigersinn ab unten, 0 < Winkel <= 2 Pi. Genau senkrecht nach unten zählt zur rechten Seite
    // (2 Pi), gleich wie x >= 0 in move(), sonst springt der Wert dort von Maximum auf Minimum.
    static double turn (juce::Point<float> p)
    {
        const double a = std::atan2 ((double) -p.x, (double) p.y);
        return a <= 0.0 ? a + juce::MathConstants<double>::twoPi : a;
    }
    static double rawProportion (juce::Point<float> p) { return (turn (p) - juce::MathConstants<double>::pi * 0.25) / range; }

    juce::Point<float> last;
    int over = 0;   // 1 = über das Maximum hinaus gedreht, -1 = unter das Minimum
};

//==============================================================================
// Drehregler: beim Ziehen zeigt der Strich zur Maus. Shift oder Ctrl = fein (ein Zehntel).
// Ein Klick ohne Ziehen ändert nichts.
class KnobSlider : public juce::Slider, public CursorTheme::Zones
{
public:
    // Finger über dem Poti, beim Packen die Faust (gesperrte Potis nicht)
    CursorTheme::Zone zoneAt (juce::Point<int> p) const override
    {
        auto& self = const_cast<KnobSlider&> (*this);   // getSliderLayout verlangt eine nicht-konstante Referenz
        return isEnabled() && getLookAndFeel().getSliderLayout (self).sliderBounds.contains (p) ? CursorTheme::Zone::Button : CursorTheme::Zone::None;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        gesture.reset();
        ready = isEnabled() && e.mods.isLeftButtonDown() && ! e.mods.isAltDown();
        if (! ready)
        {
            if (e.mods.isAltDown())
                juce::Slider::mouseDown (e);   // Alt + Klick = Standardwert (JUCE)
            return;
        }
        hideTextBox (true);
        relative = false;
        lastPos = fromCentre (e);
        angle.start (lastPos, valueToProportionOfLength (getValue()));
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! ready || (gesture == nullptr && e.getDistanceFromDragStart() < 3))
            return;

        if (gesture == nullptr)
            gesture = std::make_unique<ScopedDragNotification> (*this);

        const auto pos = fromCentre (e);
        const bool fine = e.mods.isShiftDown() || e.mods.isCtrlDown() || e.mods.isCommandDown();
        if (fine && ! relative)
        {
            relative = true;   // bis zum Loslassen, sonst springt der Wert beim Loslassen der Taste
            fineProportion = valueToProportionOfLength (getValue());
        }

        double p = 0.0;
        if (relative)
        {
            fineProportion = juce::jlimit (0.0, 1.0, fineProportion + KnobAngle::travel (lastPos, pos) * (fine ? 0.1 : 1.0));
            p = fineProportion;
        }
        else if (! angle.move (pos, p))
            return;

        lastPos = pos;
        // Der Strich folgt der Maus auch dort, wo der Wert grobe Stufen hat (LEDs und Zahl zeigen den echten Wert)
        getProperties().set ("dragPos", p);
        repaint();
        setValue (proportionOfLengthToValue (p), juce::sendNotificationSync);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        gesture.reset();
        ready = false;
        getProperties().remove ("dragPos");
        repaint();
    }

private:
    juce::Point<float> fromCentre (const juce::MouseEvent& e)
    {
        return e.position - getLookAndFeel().getSliderLayout (*this).sliderBounds.toFloat().getCentre();
    }

    KnobAngle angle;
    juce::Point<float> lastPos;
    std::unique_ptr<ScopedDragNotification> gesture;
    double fineProportion = 0.0;
    bool ready = false, relative = false;
};
