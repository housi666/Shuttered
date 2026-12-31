// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <vector>
#include "ConsoleLookAndFeel.h"

//==============================================================================
// Theme Leiterplatte: Platine, Glasplatten und Schrauben (Entwurf-Leiterplatten-Theme.svg).
// Die Platine ist eine Kachel, die sich waagrecht nahtlos wiederholt. So passt sie zu jeder Fensterbreite.
namespace BoardArt
{
    constexpr int tileW = 1600, tileH = 690;

    // Platine in der gewünschten Auflösung zeichnen (einmal, danach nur noch das fertige Bild anzeigen)
    inline juce::Image makeTile (float scale)
    {
        using namespace juce;
        const int w = roundToInt ((float) tileW * scale), h = roundToInt ((float) tileH * scale);
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.addTransform (AffineTransform::scale ((float) img.getWidth() / (float) tileW, (float) img.getHeight() / (float) tileH));

        ColourGradient base (Colour (0xff23282d), 0.0f, (float) tileH * 0.4f, Colour (0xff12151a), 0.0f, (float) tileH, false);
        g.setGradientFill (base);
        g.fillAll();

        // Alles am Rand zusätzlich um eine Kachelbreite versetzt zeichnen, damit die Wiederholung nahtlos ist
        auto wrapped = [&g] (auto&& draw)
        {
            for (const int dx : { -tileW, 0, tileW })
            {
                Graphics::ScopedSaveState state (g);
                g.addTransform (AffineTransform::translation ((float) dx, 0.0f));
                draw();
            }
        };

        // Leiterbahnen in Bündeln, 45-Grad-Knicke. Fester Startwert: die Platine sieht immer gleich aus.
        Random rnd (666);
        const Point<float> dirs[8] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };
        Path grey, gold;
        std::vector<Point<float>> vias;
        for (int b = 1; b <= 156; ++b)
        {
            const Point<float> start ((float) (8 * rnd.nextInt (tileW / 8)), (float) (8 * rnd.nextInt (tileH / 8)));
            int dir = rnd.nextInt (8);
            const int lines = 2 + rnd.nextInt (5), segments = 1 + rnd.nextInt (3);
            const int side = (dir + 2) % 8;

            std::vector<Point<float>> steps;
            for (int s = 0; s < segments; ++s)
            {
                const float len = (float) (16 + 8 * rnd.nextInt (14));
                steps.push_back (dirs[dir] * (dir % 2 != 0 ? len / 1.414f : len));
                dir = (dir + (rnd.nextBool() ? 1 : 7)) % 8;
            }

            auto& target = b % 6 == 0 ? gold : grey;
            for (int k = 0; k < lines; ++k)
            {
                auto p = start + dirs[side] * (float) (k * 6);
                if (rnd.nextFloat() < 0.5f) vias.push_back (p);
                target.startNewSubPath (p);
                for (const auto& s : steps) { p += s; target.lineTo (p); }
                if (rnd.nextFloat() < 0.7f) vias.push_back (p);
            }
        }
        wrapped ([&]
        {
            g.setColour (Colours::black.withAlpha (0.45f));
            g.strokePath (grey, PathStrokeType (2.6f), AffineTransform::translation (0.8f, 1.0f));
            g.setColour (Colour (0xff424a53));
            g.strokePath (grey, PathStrokeType (1.7f));
            g.setColour (Colour (0xffa5854a).withAlpha (0.8f));
            g.strokePath (gold, PathStrokeType (1.5f));
            for (const auto& v : vias)
            {
                g.setColour (Colour (0xffc09a52));
                g.fillEllipse (Rectangle<float> (5.2f, 5.2f).withCentre (v));
                g.setColour (Colour (0xff08090a));
                g.fillEllipse (Rectangle<float> (2.2f, 2.2f).withCentre (v));
            }
        });

        // Kleine Bauteile
        const Colour bodies[4] = { Colour (0xff2b2119), Colour (0xff17181b), Colour (0xff3a2f22), Colour (0xff1b1f26) };
        struct Smd { Rectangle<float> r; Colour c; bool upright; };
        std::vector<Smd> smds;
        for (int i = 0; i < 195; ++i)
        {
            const bool upright = rnd.nextBool();
            const auto pos = Point<float> ((float) rnd.nextInt (tileW), (float) rnd.nextInt (tileH - 14));
            smds.push_back ({ Rectangle<float> (upright ? 6.0f : 12.0f, upright ? 12.0f : 6.0f).withPosition (pos), bodies[rnd.nextInt (4)], upright });
        }
        wrapped ([&]
        {
            for (const auto& s : smds)
            {
                g.setColour (Colour (0xffb9b4a6));
                g.fillRoundedRectangle (s.r, 1.0f);
                g.setColour (s.c);
                g.fillRect (s.upright ? s.r.reduced (0.0f, 3.0f) : s.r.reduced (3.0f, 0.0f));
            }
        });

        // Chips
        struct Chip { float x, y, w, h; const char* name; };
        const Chip chips[] = { { 210, 8, 74, 30, "HS-666" }, { 640, 84, 60, 22, "GATE 1" }, { 1080, 84, 78, 20, "CLK" }, { 455, 356, 84, 30, "SHUTTER IC" },
                               { 640, 354, 70, 32, "DSP 50" }, { 90, 358, 70, 28, "IN / OUT" }, { 60, 455, 70, 56, "ADC 24" }, { 185, 560, 62, 40, "VCA" },
                               { 370, 440, 84, 64, "HS-666 A" }, { 560, 560, 72, 44, "ENV 1" }, { 680, 455, 70, 58, "HS-666 B" }, { 850, 560, 84, 40, "ENV 2" },
                               { 940, 430, 60, 44, "LFO" }, { 1110, 420, 74, 50, "" }, { 1060, 590, 60, 34, "CPU" }, { 1300, 86, 70, 22, "MEM" },
                               { 1290, 440, 80, 60, "HS-666 C" }, { 1440, 356, 74, 30, "I / O" }, { 1430, 560, 78, 44, "DAC 24" } };
        for (const auto& c : chips)
        {
            const Rectangle<float> r (c.x, c.y, c.w, c.h);
            g.setColour (Colour (0xffa39d8f));
            for (float x = 6.0f; x < c.w - 3.0f; x += 6.0f) g.fillRect (c.x + x - 1.0f, c.y - 4.0f, 3.0f, c.h + 8.0f);
            for (float y = 6.0f; y < c.h - 3.0f; y += 6.0f) g.fillRect (c.x - 4.0f, c.y + y - 1.0f, c.w + 8.0f, 3.0f);
            g.setGradientFill (ColourGradient (Colour (0xff3a3f46), r.getTopLeft(), Colour (0xff15181b), r.getBottomRight(), false));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (Colour (0xff34373c));
            g.drawRoundedRectangle (r, 2.0f, 0.8f);
            g.setColour (Colour (0xff08090a));
            g.fillEllipse (c.x + 5.0f, c.y + 5.0f, 4.0f, 4.0f);
            g.setColour (Colour (0xffa9afb8));
            g.setFont (UIFont::get (8.0f, UIFont::SemiBold));
            g.drawText (c.name, r, Justification::centred, false);
        }

        // Elkos von oben
        const Rectangle<float> caps[] = { { 291, 357, 18, 18 }, { 323, 361, 14, 14 }, { 751, 359, 18, 18 }, { 1112, 362, 16, 16 }, { 252, 458, 20, 20 },
                                          { 531, 471, 18, 18 }, { 632, 632, 16, 16 }, { 861, 461, 18, 18 }, { 1183, 593, 14, 14 }, { 1390, 470, 18, 18 }, { 1540, 620, 16, 16 } };
        for (const auto& r : caps)
        {
            g.setGradientFill (ColourGradient (Colour (0xffaeb3b9), r.getCentre(), Colour (0xff5a5e64), r.getCentre().translated (r.getWidth() * 0.5f, 0.0f), true));
            g.fillEllipse (r);
            g.setColour (Colour (0xff4d5157));
            const auto i = r.reduced (r.getWidth() * 0.2f);
            g.drawLine (i.getX(), i.getCentreY(), i.getRight(), i.getCentreY(), 0.8f);
            g.drawLine (i.getCentreX(), i.getY(), i.getCentreX(), i.getBottom(), 0.8f);
        }
        return img;
    }

    // Durchsichtige Glasplatte über der Platine
    inline void drawPlate (juce::Graphics& g, juce::Rectangle<float> r, float corner)
    {
        using namespace juce;
        Design::softGlow (g, r.translated (0.0f, 4.0f), corner, Colours::black, 7.0f, 0.55f);

        g.setColour (Colour (0xff0a0c10).withAlpha (0.42f));
        g.fillRoundedRectangle (r, corner);
        ColourGradient glass (Colour (0x21ffffff), r.getX(), r.getY(), Colour (0x14cfe6ff), r.getX() + r.getWidth() * 0.6f, r.getBottom(), false);
        glass.addColour (0.45, Colour (0x08ffffff));
        g.setGradientFill (glass);
        g.fillRoundedRectangle (r, corner);

        // Lichtreflexe schräg über die Platte
        {
            Graphics::ScopedSaveState state (g);
            Path clip;
            clip.addRoundedRectangle (r, corner);
            g.reduceClipRegion (clip);
            for (const auto& s : { std::pair<float, float> (0.16f, 0.13f), std::pair<float, float> (0.32f, 0.03f) })
            {
                const float x = r.getX() + r.getWidth() * s.first, w = r.getWidth() * s.second, slant = r.getHeight() * 0.55f;
                Path band;
                band.addQuadrilateral (x, r.getY(), x + w, r.getY(), x + w - slant, r.getBottom(), x - slant, r.getBottom());
                g.setColour (Colours::white.withAlpha (0.04f));
                g.fillPath (band);
            }
        }

        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawRoundedRectangle (r.reduced (3.5f), corner - 3.0f, 1.0f);
        g.setGradientFill (Design::glassEdge (r));
        g.drawRoundedRectangle (r.reduced (0.9f), corner, 1.8f);
    }

    inline void drawScrew (juce::Graphics& g, juce::Point<float> c, float angle)
    {
        using namespace juce;
        auto disc = [&c] (float radius) { return Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c); };

        g.setColour (Colours::black.withAlpha (0.16f));
        for (const float e : { 12.0f, 13.5f, 15.0f })
            g.fillEllipse (disc (e).translated (0.0f, 2.5f));

        const auto washer = disc (12.0f);
        ColourGradient ring (Colour (0xe6f4f6f8), washer.getTopLeft(), Colour (0xd9e3e7eb), washer.getBottomRight(), false);
        ring.addColour (0.5, Colour (0xb3767c84));
        g.setGradientFill (ring);
        g.fillEllipse (washer);
        g.setColour (Colours::white.withAlpha (0.5f));
        g.drawEllipse (washer, 0.8f);

        const auto head = disc (8.2f);
        ColourGradient metal (Colour (0xfff7f8fa), c.translated (-2.5f, -3.3f), Colour (0xff4b5057), c.translated (6.5f, 5.0f), true);
        metal.addColour (0.6, Colour (0xff9aa0a7));
        g.setGradientFill (metal);
        g.fillEllipse (head);
        g.setColour (Colour (0xff1b1d20));
        g.drawEllipse (head, 0.8f);

        Path hex;
        hex.addPolygon (c, 6, 4.2f, angle);
        g.setColour (Colour (0xff0b0c0e));
        g.fillPath (hex);
        g.setColour (Colour (0xffd5d9de).withAlpha (0.5f));
        g.strokePath (hex, PathStrokeType (0.6f));
    }
}
