// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>
#include <functional>
#include <algorithm>
#include <cmath>
#include "BinaryData.h"
#include "Lang.h"

//==============================================================================
// Mauszeiger-Stile: Hand (über Tasten Zeigefinger oder Mittelfinger), Fadenkreuz (mit Hitmarker beim Klicken) oder Standard.
// Die Symbole liegen als SVG in Resources/Cursors und sind ins Programm eingebettet.
namespace CursorTheme
{
    enum Mode { Hand = 0, Crosshair = 1, Standard = 2, HandMiddle = 3 };   // Zahlen stehen in den Einstellungen, nicht ändern

    inline bool isHand (Mode m) { return m == Hand || m == HandMiddle; }

    // Komponenten mit eigenen Klickflächen (ohne juce::Button) sagen hier, was unter der Maus liegt.
    // Welcher Mauszeiger daraus wird, entscheidet allein MainPanel::cursorFor.
    enum class Zone { None, Button, LeftRight };
    struct Zones
    {
        virtual ~Zones() = default;
        virtual Zone zoneAt (juce::Point<int>) const = 0;
    };

    inline Mode mode()
    {
        juce::PropertiesFile f (Lang::settingsOptions());
        return (Mode) juce::jlimit (0, 3, f.getIntValue ("cursorMode", (int) Hand));
    }

    inline void setMode (Mode m)
    {
        Lang::writeSettings ([m] (juce::PropertiesFile& f) { f.setValue ("cursorMode", (int) m); });
    }

    inline std::unique_ptr<juce::Drawable> loadSvg (const char* data, int size)
    {
        if (auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (data, size)))
            return juce::Drawable::createFromSVG (*xml);
        return nullptr;
    }

    // SVG in ein Bild zeichnen (1:1, damit der Klickpunkt exakt stimmt)
    // outline = weisses Symbol mit dunklem Rand (für das schwarze Fadenkreuz)
    inline juce::Image render (const char* data, int size, juce::Rectangle<float> viewBox, int logicalSize, bool outline)
    {
        using namespace juce;
        const int px = logicalSize;
        Image img (Image::ARGB, px, px, true);
        auto d = loadSvg (data, size);
        if (d == nullptr)
            return img;

        if (viewBox.isEmpty())
            viewBox = d->getDrawableBounds();   // ganze Zeichnung

        const auto pad = outline ? 1.5f : 0.0f;
        const auto tf = RectanglePlacement (RectanglePlacement::centred)
                            .getTransformToFit (viewBox, Rectangle<float> (pad, pad, (float) px - 2 * pad, (float) px - 2 * pad));

        if (! outline)
        {
            Graphics g (img);
            d->draw (g, 1.0f, tf);
            return img;
        }

        // Maske zeichnen, dann dunkler Rand + weisse Füllung
        Image mask (Image::ARGB, px, px, true);
        {
            Graphics gm (mask);
            d->draw (gm, 1.0f, tf);
        }

        Graphics g (img);
        g.setColour (Colours::black.withAlpha (0.85f));
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
                if (dx != 0 || dy != 0)
                    g.drawImage (mask, dx, dy, px, px, 0, 0, px, px, true);
        g.setColour (Colours::white);
        g.drawImage (mask, 0, 0, px, px, 0, 0, px, px, true);
        return img;
    }

    struct Set
    {
        juce::MouseCursor normal, pressed, pointer;
    };

    inline Set cursorsFor (Mode m)
    {
        using namespace juce;
        Set s;

        if (m == Standard)
        {
            // überall und immer der normale Windows-Pfeil
            s.normal = s.pressed = s.pointer = MouseCursor (MouseCursor::NormalCursor);
            return s;
        }

        if (m == Crosshair)
        {
            // ungerade Grösse -> exakter Mittelpunkt
            const auto img = render (BinaryData::crosshair_svg, BinaryData::crosshair_svgSize, {}, 27, true);
            s.normal = s.pressed = s.pointer = MouseCursor (img, img.getWidth() / 2, img.getHeight() / 2);
            return s;
        }

        // Hand: offen, geschlossen (gedrückt), zeigend (über Tasten)
        // Ausschnitt 20x20 der 32er Zeichnung -> Hand gut 1.5x grösser
        const Rectangle<float> vb (7, 6, 20, 20);
        const auto open   = render (BinaryData::hand_open_svg,   BinaryData::hand_open_svgSize,   vb, 32, false);
        const auto closed = render (BinaryData::hand_closed_svg, BinaryData::hand_closed_svgSize, vb, 32, false);
        const auto point  = m == HandMiddle ? render (BinaryData::hand_point_middle_svg, BinaryData::hand_point_middle_svgSize, vb, 32, false)
                                            : render (BinaryData::hand_point_svg, BinaryData::hand_point_svgSize, vb, 32, false);
        s.normal  = MouseCursor (open,   14, 18);   // Handmitte
        s.pressed = MouseCursor (closed, 15, 19);
        s.pointer = MouseCursor (point,  13, 3);    // Fingerspitze (bei beiden gleich)
        return s;
    }

    // Teile des Hitmarkers (4 Striche + Mittelpunkt) für die Animation
    struct HitShape
    {
        std::vector<juce::Path> rays;
        juce::Path centre;
        juce::Point<float> middle;
        float size = 1.0f;
    };

    inline const HitShape& hitShape()
    {
        static const HitShape shape = []
        {
            using namespace juce;
            HitShape h;
            auto d = loadSvg (BinaryData::hitmarker_svg, BinaryData::hitmarker_svgSize);
            if (d == nullptr)
                return h;

            std::vector<Path> parts;
            std::function<void (Component&)> collect = [&] (Component& c)
            {
                if (auto* dp = dynamic_cast<DrawablePath*> (&c))
                    parts.push_back (dp->getPath());
                for (auto* child : c.getChildren())
                    collect (*child);
            };
            collect (*d);

            Rectangle<float> all;
            for (auto& p : parts)
                all = all.isEmpty() ? p.getBounds() : all.getUnion (p.getBounds());
            h.middle = all.getCentre();
            h.size = jmax (1.0f, jmax (all.getWidth(), all.getHeight()));

            for (auto& p : parts)
            {
                if (p.getBounds().getCentre().getDistanceFrom (h.middle) < h.size * 0.1f)
                    h.centre.addPath (p);
                else
                    h.rays.push_back (p);
            }
            return h;
        }();
        return shape;
    }
}

//==============================================================================
// Hitmarker-Animation beim Klicken im Fadenkreuz-Modus (liegt über allem)
class HitmarkerOverlay : public juce::Component, private juce::Timer
{
public:
    HitmarkerOverlay()
    {
        setInterceptsMouseClicks (false, false);
        setAlwaysOnTop (true);
    }

    // pos in Koordinaten dieser Komponente, sizePx = Grösse in diesen Koordinaten
    void hit (juce::Point<float> pos, float sizePx)
    {
        hits.push_back ({ pos, sizePx, 0 });
        toFront (false);
        if (! isTimerRunning())
            startTimerHz (60);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto& shape = CursorTheme::hitShape();
        if (shape.rays.empty())
            return;

        for (auto& h : hits)
        {
            const float t = (float) h.frame / (float) lifeFrames;            // 0..1
            const float open = 1.0f - std::pow (1.0f - jmin (1.0f, t * 2.2f), 3.0f); // schnell auf, dann stehen
            const float alpha = t < 0.45f ? 1.0f : jmax (0.0f, 1.0f - (t - 0.45f) / 0.55f);

            // weiss -> rot (Treffer) -> ausblenden
            const auto red = Colour (0xffff2a2a);
            const auto col = (t < 0.12f ? Colours::white.interpolatedWith (red, t / 0.12f) : red).withAlpha (alpha);

            const float scale = h.size / shape.size;
            const float push  = h.size * (0.02f + 0.16f * open) / scale;   // Striche gehen auseinander

            for (auto& ray : shape.rays)
            {
                const auto dir = ray.getBounds().getCentre() - shape.middle;
                const auto len = jmax (1.0f, dir.getDistanceFromOrigin());
                const auto off = dir / len * push;

                auto tf = AffineTransform::translation (off.x - shape.middle.x, off.y - shape.middle.y)
                              .scaled (scale)
                              .translated (h.pos.x, h.pos.y);

                g.setColour (Colours::black.withAlpha (alpha * 0.55f));
                g.strokePath (ray, PathStrokeType (1.6f / scale), tf);
                g.setColour (col);
                g.fillPath (ray, tf);
            }

            if (t < 0.5f)
            {
                auto tf = AffineTransform::translation (-shape.middle.x, -shape.middle.y)
                              .scaled (scale * (1.0f - t))
                              .translated (h.pos.x, h.pos.y);
                g.setColour (col);
                g.fillPath (shape.centre, tf);
            }
        }
    }

private:
    struct Hit { juce::Point<float> pos; float size; int frame; };
    std::vector<Hit> hits;
    static constexpr int lifeFrames = 20;

    void timerCallback() override
    {
        for (auto& h : hits)
            ++h.frame;
        hits.erase (std::remove_if (hits.begin(), hits.end(), [] (const Hit& h) { return h.frame > lifeFrames; }), hits.end());
        repaint();
        if (hits.empty())
            stopTimer();
    }
};
