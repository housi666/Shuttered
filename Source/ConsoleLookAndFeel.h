// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include "Lang.h"
#include "Design.h"
#include <cmath>
#include <functional>
#include <optional>

//==============================================================================
// Farben
namespace ConsoleColours
{
    const juce::Colour red        (0xffff4a4a);
    const juce::Colour green      (0xff3dff7a);
    const juce::Colour violet     (0xffb466ff);
    const juce::Colour yellow     (0xffffd23a);
    const juce::Colour accent     (0xff4dd4ff);
    const juce::Colour text       (0xffeef1f6);
    const juce::Colour textDim    (0xff9aa3b2);
    const juce::Colour silk       (0xffb8bdc6);
    const juce::Colour card       (0xff131a26);
    const juce::Colour cardLine   (0x14ffffff);
    const juce::Colour panel      (0xff26282d);
    const juce::Colour panelEdge  (0xff3b3e45);

    inline juce::Colour fromVar (const juce::var& v, juce::Colour fallback)
    {
        return v.isVoid() ? fallback : juce::Colour ((juce::uint32) (int) v);
    }

    inline juce::var toVar (juce::Colour c) { return (int) c.getARGB(); }

    // Eigene Farbe für jeden Notenwert (Regenbogen)
    inline juce::Colour rainbow (int index, int count)
    {
        const float t = count > 1 ? (float) index / (float) (count - 1) : 0.0f;
        return juce::Colour::fromHSV (0.0f + t * 0.80f, 0.80f, 1.0f, 1.0f);
    }
}

//==============================================================================
// Schrift "Inter" (wie Stagemate), eingebettet
namespace UIFont
{
    enum Weight { Regular = 0, Medium, SemiBold };

    inline juce::Typeface::Ptr typeface (Weight w)
    {
        static juce::Typeface::Ptr faces[3] = {
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf,  (size_t) BinaryData::InterRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf,   (size_t) BinaryData::InterMedium_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, (size_t) BinaryData::InterSemiBold_ttfSize)
        };
        return faces[(int) w];
    }

    inline juce::Font get (float height, Weight w = Regular)
    {
        if (auto tf = typeface (w))
            return juce::Font (juce::FontOptions (tf).withHeight (height));
        return juce::Font (juce::FontOptions (height, w == Regular ? juce::Font::plain : juce::Font::bold));
    }
}

//==============================================================================
// Farbschema: Hell, Dunkel oder Auto (folgt Windows)
namespace Theme
{
    enum Mode { Auto = 0, Light = 1, Dark = 2 };

    struct Palette
    {
        bool dark;
        juce::Colour bodyTop, bodyBottom, bodyLines, bezel, bezelEdge, screen1, screen2;
        juce::Colour card1, card2, cardLine, text, textDim, well, grid, handleFill, tooltip;
        juce::Colour modalBg, modalLine, modalSurface2, muted, combo, popup, editorBg, version, ink;
    };

    inline const Palette& darkPalette()
    {
        static const Palette p { true,
            juce::Colour (0xff35383e), juce::Colour (0xff1a1c1f), juce::Colour (0x03ffffff), juce::Colour (0xff050608), juce::Colour (0xff474b52),
            juce::Colour (0xff0e1522), juce::Colour (0xff070a10),
            juce::Colour (0xff162034), juce::Colour (0xff0c111b), juce::Colour (0x12ffffff), juce::Colour (0xffeef1f6), juce::Colour (0xff9aa3b2),
            juce::Colour (0xff0a0f18), juce::Colour (0xffffffff), juce::Colour (0xff0c111b), juce::Colour (0xf0101722),
            juce::Colour (0xff1a1b22), juce::Colour (0xff2c2e38), juce::Colour (0xff20222b), juce::Colour (0xff9a9daa),
            juce::Colour (0xff161e2b), juce::Colour (0xff121924), juce::Colour (0xff121315), juce::Colour (0xff6b6e7c), juce::Colours::white };
        return p;
    }

    inline const Palette& lightPalette()
    {
        static const Palette p { false,
            juce::Colour (0xffe7e9ed), juce::Colour (0xffc3c7cd), juce::Colour (0x05000000), juce::Colour (0xff2b2d31), juce::Colour (0xff8d9198),
            juce::Colour (0xfff4f6f9), juce::Colour (0xffe2e6ec),
            juce::Colour (0xffffffff), juce::Colour (0xfff1f3f6), juce::Colour (0x18000000), juce::Colour (0xff1b1c22), juce::Colour (0xff6b6e7b),
            juce::Colour (0xfff7f8fa), juce::Colour (0xff000000), juce::Colour (0xffffffff), juce::Colour (0xf7ffffff),
            juce::Colour (0xffffffff), juce::Colour (0xffe4e4ea), juce::Colour (0xfffafafb), juce::Colour (0xff6b6e7b),
            juce::Colour (0xffffffff), juce::Colour (0xffffffff), juce::Colour (0xffcfd2d7), juce::Colour (0xff8a8d9b), juce::Colours::black };
        return p;
    }

    // Theme Leiterplatte: immer dunkel, Anzeigen leicht durchsichtig
    inline const Palette& boardPalette()
    {
        static const Palette p = []
        {
            Palette b = darkPalette();
            b.card1    = juce::Colour (0xd6091420);
            b.card2    = juce::Colour (0xd6060c14);
            b.cardLine = juce::Colour (0x479fc7ff);
            b.well     = juce::Colour (0xff050c0c);
            b.combo    = juce::Colour (0xe0171b21);
            b.editorBg = juce::Colour (0xff12151a);
            b.version  = juce::Colour (0xffa4abb4);
            return b;
        }();
        return p;
    }

    inline Mode& mode()
    {
        static Mode m = []
        {
            juce::PropertiesFile f (Lang::settingsOptions());
            const int v = f.getIntValue ("theme", (int) Auto);
            return (Mode) juce::jlimit (0, 2, v);
        }();
        return m;
    }

    inline void setMode (Mode m)
    {
        mode() = m;
        Lang::writeSettings ([m] (juce::PropertiesFile& f) { f.setValue ("theme", (int) m); });
    }

    inline bool isDark()
    {
        if (Design::isBoard())
            return true;
        if (mode() == Auto)
            return juce::Desktop::getInstance().isDarkModeActive();
        return mode() == Dark;
    }

    inline const Palette& get() { return Design::isBoard() ? boardPalette() : isDark() ? darkPalette() : lightPalette(); }

    inline juce::String modeName (Mode m)
    {
        switch (m)
        {
            case Light: return Lang::t ("HELL", "LIGHT");
            case Dark:  return Lang::t ("DUNKEL", "DARK");
            default:    return "AUTO";
        }
    }
}

//==============================================================================
// Carbon-Gewebe als Kachel (doppelte Auflösung, mit scale 0.5 zeichnen)
inline juce::Image makeCarbonTile()
{
    using namespace juce;
    const int cell = 12, n = 4, size = cell * n;
    Image img (Image::RGB, size, size, false);
    Graphics g (img);
    g.fillAll (Colour (0xff141517));

    for (int iy = 0; iy < n; ++iy)
        for (int ix = 0; ix < n; ++ix)
        {
            const auto r = Rectangle<float> ((float) (ix * cell), (float) (iy * cell), (float) cell, (float) cell).reduced (0.6f);
            const bool horizontal = ((ix + iy) % 2) == 0;
            const Colour light (0xff3a3d42), dark (0xff17181b);

            if (horizontal)
                g.setGradientFill (ColourGradient (light, 0.0f, r.getY(), dark, 0.0f, r.getBottom(), false));
            else
                g.setGradientFill (ColourGradient (light, r.getX(), 0.0f, dark, r.getRight(), 0.0f, false));
            g.fillRoundedRectangle (r, 2.0f);

            // Faserlinien
            g.setColour (Colours::white.withAlpha (0.05f));
            for (int k = 1; k < 4; ++k)
            {
                if (horizontal) g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) k / 4.0f), r.getX() + 1.0f, r.getRight() - 1.0f);
                else            g.drawVerticalLine   ((int) (r.getX() + r.getWidth()  * (float) k / 4.0f), r.getY() + 1.0f, r.getBottom() - 1.0f);
            }
        }
    return img;
}

//==============================================================================
// Mischpult-Optik mit modernem Touchscreen.
// Properties pro Komponente:
//   Slider: "led" (Farbe), "active" (false = LEDs aus), "bipolar", "ledCount", "rainbow"
//   Button: "style" = "hw" (Hardware-Taste mit Hintergrundbeleuchtung) oder "screen" (Touchscreen),
//           "primary" (hervorgehoben), "dirty" (gelber Punkt = geändert)
//   ComboBox: "dirty"
//   Powerbutton: "off" = Gerät aus, alle Lichter dunkel. "test" = LED-Test beim Einschalten
//                (Slider: 0..1 = so weit leuchtet der Kranz, Button: true = leuchtet)
//==============================================================================
// Gemeinsamer Glanz-Takt fuer alle Tasten (ein Rhythmus, Streifen laeuft ueber den Bildschirm)
class ShineClock : private juce::Timer, private juce::DeletedAtShutdown
{
public:
    static ShineClock& get() { auto*& p = instance(); if (p == nullptr) p = new ShineClock(); return *p; }
    static inline bool enabled = true;   // false = kein Glanz-Streifen (z. B. reduzierte Bewegung)

    // Lage des gemeinsamen Glanzbandes in Bildschirmkoordinaten (Stil RoutedMidi):
    // ca. 11 Sekunden pro Durchgang, danach kurze Pause, ein Band fuer alle Tasten
    static float sweep()
    {
        constexpr float bandW = 150.0f, slope = 0.7f, designW = 1920.0f, designH = 1080.0f;
        const double t = std::fmod (juce::Time::getMillisecondCounterHiRes() / 11000.0, 1.25);
        return -bandW + (float) juce::jmin (1.0, t) * (designW + slope * designH + bandW);
    }

    void watch (juce::Component* c)
    {
        if (c == nullptr || ! enabled) return;
        for (auto& s : list) if (s.getComponent() == c) return;
        list.add (juce::Component::SafePointer<juce::Component> (c));
        if (! isTimerRunning()) startTimerHz (20);
    }

private:
    static ShineClock*& instance() { static ShineClock* p = nullptr; return p; }
    ShineClock() = default;
    ~ShineClock() override { stopTimer(); instance() = nullptr; }
    void timerCallback() override
    {
        for (int i = list.size(); --i >= 0;)
        {
            auto* c = list.getReference (i).getComponent();
            if (c == nullptr || ! c->isShowing()) list.remove (i);
            else c->repaint();
        }
        if (list.isEmpty()) stopTimer();
    }
    juce::Array<juce::Component::SafePointer<juce::Component>> list;
};

class ConsoleLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ConsoleLookAndFeel() { applyTheme(); }

    // Farben je nach Theme setzen (bei Wechsel erneut aufrufen)
    void applyTheme()
    {
        using namespace juce;
        const auto& t = Theme::get();
        setColour (Slider::textBoxTextColourId, ConsoleColours::text);
        setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (Slider::textBoxHighlightColourId, ConsoleColours::accent.withAlpha (0.35f));
        setColour (Label::textColourId, ConsoleColours::silk);
        setColour (TextEditor::backgroundColourId, t.dark ? Colour (0xff0e1520) : Colours::white);
        setColour (TextEditor::textColourId, t.text);
        setColour (TextEditor::outlineColourId, t.cardLine);
        setColour (TextEditor::focusedOutlineColourId, ConsoleColours::accent.withAlpha (0.8f));
        setColour (TextEditor::highlightColourId, ConsoleColours::accent.withAlpha (0.35f));
        setColour (TextEditor::highlightedTextColourId, t.text);
        setColour (CaretComponent::caretColourId, t.dark ? ConsoleColours::accent : Colour (0xff1f6fb2));
        setColour (ComboBox::backgroundColourId, t.combo);
        setColour (ComboBox::textColourId, t.text);
        setColour (ComboBox::outlineColourId, t.cardLine);
        setColour (ComboBox::arrowColourId, t.textDim);
        setColour (PopupMenu::backgroundColourId, t.popup);
        setColour (PopupMenu::textColourId, t.text);
        setColour (PopupMenu::headerTextColourId, t.textDim);
        setColour (PopupMenu::highlightedBackgroundColourId, ConsoleColours::accent.withAlpha (t.dark ? 0.22f : 0.30f));
        setColour (PopupMenu::highlightedTextColourId, t.dark ? Colours::white : Colours::black);
        setColour (ResizableWindow::backgroundColourId, t.editorBg);
        setColour (DocumentWindow::textColourId, t.text);
    }

    //==========================================================================
    // Drehknopf mit eckigem LED-Kranz
    // Mauszeiger: MainPanel entscheidet zentral für alle Flächen (leer = wie JUCE)
    std::function<std::optional<juce::MouseCursor> (juce::Component&)> cursorFor;
    juce::MouseCursor getMouseCursorFor (juce::Component& c) override
    {
        if (cursorFor)
            if (auto cursor = cursorFor (c))
                return *cursor;
        return LookAndFeel_V4::getMouseCursorFor (c);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        using namespace juce;

        const auto area = Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
        const float size = jmin (area.getWidth(), area.getHeight());
        const auto c = area.getCentre();
        auto& props = s.getProperties();

        const Colour led    = ConsoleColours::fromVar (props["led"], ConsoleColours::green);
        const bool testing  = props.contains ("test");
        const bool off      = (bool) props["off"] && ! testing;
        const float testTo  = testing ? (float) (double) props["test"] : 0.0f;
        const bool active   = testing || (! off && (props.contains ("active") ? (bool) props["active"] : true));
        const bool dimmed   = ! active && ! off;   // gesperrt (falscher Modus): blass. Aus: nur dunkel
        const bool bipolar  = props.contains ("bipolar") && (bool) props["bipolar"];
        const bool rainbow  = props.contains ("rainbow") && (bool) props["rainbow"];
        const int n         = jmax (2, props.contains ("ledCount") ? (int) props["ledCount"] : 21);

        // Farbiger Schein auf der Platte (nur mit Potentiometer LED)
        const bool ringOn = Design::knobLed() && ! off && (! testing || testTo > 0.0f);
        if (ringOn && active)
        {
            const float gr = jmin (area.getWidth() * 0.5f, size * 0.62f);
            ColourGradient halo (led.withAlpha (0.30f), c.x, c.y, led.withAlpha (0.0f), c.x + gr, c.y, true);
            halo.addColour (0.6, led.withAlpha (0.16f));
            g.setGradientFill (halo);
            g.fillEllipse (c.x - gr, c.y - gr, gr * 2.0f, gr * 2.0f);
        }

        const float ringR = size * 0.45f;
        const float ledW  = jmax (3.0f, jmin (size * 0.065f, ringR * (a1 - a0) / (float) n * 0.62f));
        const float ledH  = jmax (3.0f, size * 0.057f);

        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) (n - 1);
            const float ang = a0 + t * (a1 - a0);
            const Point<float> p (c.x + ringR * std::sin (ang), c.y - ringR * std::cos (ang));

            const float half = 0.5f / (float) (n - 1);
            bool lit = bipolar ? (t >= jmin (0.5f, pos) - half && t <= jmax (0.5f, pos) + half)
                               : (t <= pos + half * 0.5f);
            if (testing) lit = testTo > 0.0f && t <= testTo;
            lit = lit && active;

            // Blitz (SYNC KNOBS eingeschaltet): alle LEDs kurz grün
            const int flashMode = ! testing && ! off && props.contains ("flash") ? (int) props["flash"] : 0;
            const bool flash = flashMode == 1;
            if (flashMode == 1) lit = true;
            if (flashMode == 2) lit = false;

            Path cube;
            cube.addRoundedRectangle (-ledW * 0.5f, -ledH * 0.5f, ledW, ledH, 1.2f);
            const auto tf = AffineTransform::rotation (ang).translated (p.x, p.y);

            const Colour col = flash ? ConsoleColours::green : (rainbow ? ConsoleColours::rainbow (i, n) : led);

            if (lit)
            {
                Path glow;
                glow.addRoundedRectangle (-ledW, -ledH, ledW * 2.0f, ledH * 2.0f, 3.0f);
                g.setColour (col.withAlpha (0.20f));
                g.fillPath (glow, tf);
                g.setColour (col);
                g.fillPath (cube, tf);
                Path shine;
                shine.addRectangle (-ledW * 0.35f, -ledH * 0.35f, ledW * 0.7f, ledH * 0.22f);
                g.setColour (Colours::white.withAlpha (0.45f));
                g.fillPath (shine, tf);
            }
            else
            {
                // aus: bei aktivem Sync-Regler schwarz, sonst dunkelgrau
                const bool blackOff = (rainbow && active) || flashMode == 2;
                g.setColour (blackOff ? Colour (0xff030304) : Colour (0xff15161a));
                g.fillPath (cube, tf);
                g.setColour (blackOff ? Colour (0xff222327) : Colour (0xff383b41));
                g.strokePath (cube, PathStrokeType (0.7f), tf);
            }
        }

        // Knopf aus Glas (Entwurf von Housi, 30.12.2026): Glasscheibe, leuchtender Ring, dunkle Kappe
        const float u = size / 82.0f;
        auto circle = [&c, u] (float radius) { return Rectangle<float> (radius * 2.0f * u, radius * 2.0f * u).withCentre (c); };

        g.setColour (Colours::black.withAlpha (active ? 0.11f : 0.06f));
        for (int k = 0; k < 4; ++k)
            g.fillEllipse (circle (30.0f + (float) k * 1.5f).translated (0.0f, 3.5f * u));

        if (dimmed)
            g.beginTransparencyLayer (0.45f);

        const auto glass = circle (30.0f);
        g.setColour (Colour (0xff101216).withAlpha (Design::isBoard() ? 0.35f : 0.75f));
        g.fillEllipse (glass);
        if (ringOn)
        {
            g.setColour (led.withAlpha (0.10f));
            g.fillEllipse (glass);
        }
        {
            const Point<float> light (c.x - 9.0f * u, c.y - 15.0f * u);
            ColourGradient shade (Colours::white.withAlpha (0.30f), light, Colours::white.withAlpha (0.16f), light.translated (54.0f * u, 0.0f), true);
            shade.addColour (0.5, Colours::white.withAlpha (0.05f));
            g.setGradientFill (shade);
            g.fillEllipse (glass);
            g.setGradientFill (Design::glassEdge (glass));
            g.drawEllipse (glass, 1.4f * u);
        }

        // Ring im Glas
        const auto ring = circle (25.5f);
        if (ringOn)
        {
            for (const float w : { 7.0f, 4.5f })
            {
                g.setColour (led.withAlpha (active ? 0.16f : 0.06f));
                g.drawEllipse (ring, w * u);
            }
            g.setColour (led.withAlpha (active ? 0.95f : 0.35f));
        }
        else
            g.setColour (Colour (0xff8d949c).withAlpha (0.30f));
        g.drawEllipse (ring, 1.6f * u);

        g.setColour (Colours::white.withAlpha (0.22f));
        for (int k = 0; k < 36; ++k)
        {
            const float t = MathConstants<float>::twoPi * (float) k / 36.0f;
            const Point<float> d (std::sin (t) * u, -std::cos (t) * u);
            g.drawLine (Line<float> (c + d * 21.0f, c + d * 23.5f), 0.8f * u);
        }

        // Kappe
        const auto cap = circle (19.5f);
        ColourGradient capFill (Colour (0xff4a5059), cap.getX() + cap.getWidth() * 0.2f, cap.getY(), Colour (0xff0c0e10), cap.getX() + cap.getWidth() * 0.6f, cap.getBottom(), false);
        capFill.addColour (0.5, Colour (0xff1c1f24));
        g.setGradientFill (capFill);
        g.fillEllipse (cap);
        g.setColour (Colours::white.withAlpha (0.28f));
        g.drawEllipse (cap, 0.9f * u);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.14f), c.x, cap.getY(), Colours::white.withAlpha (0.03f), c.x, c.y, false));
        g.fillEllipse (Rectangle<float> (30.0f * u, 18.0f * u).withCentre ({ c.x, c.y - 9.0f * u }));

        // Lichtreflex am Glasrand oben links
        Path reflex;
        reflex.addCentredArc (c.x, c.y, 27.7f * u, 27.7f * u, 0.0f, -1.25f, -0.25f, true);
        g.setColour (Colours::white.withAlpha (0.50f));
        g.strokePath (reflex, PathStrokeType (1.8f * u, PathStrokeType::curved, PathStrokeType::rounded));

        // Strich
        const float linePos = props.contains ("dragPos") ? (float) (double) props["dragPos"] : pos;   // beim Ziehen zur Maus
        const float ang = a0 + linePos * (a1 - a0);
        const Point<float> dir (std::sin (ang) * u, -std::cos (ang) * u);
        Path line;
        line.startNewSubPath (c + dir * 5.0f);
        line.lineTo (c + dir * 23.0f);
        if (ringOn)
        {
            g.setColour (led.withAlpha (0.35f));
            g.strokePath (line, PathStrokeType (5.5f * u, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (off ? Colour (0xff8d949c) : Colours::white);
        g.strokePath (line, PathStrokeType (2.6f * u, PathStrokeType::curved, PathStrokeType::rounded));

        if (dimmed)
            g.endTransparencyLayer();
    }

    //==========================================================================
    // Wertefeld unter dem Drehknopf: weich abgerundet
    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        using namespace juce;

        if (dynamic_cast<Slider*> (label.getParentComponent()) == nullptr)
        {
            LookAndFeel_V4::drawLabel (g, label);
            return;
        }

        const auto r = label.getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        const float rad = r.getHeight() * 0.5f;

        g.setGradientFill (ColourGradient (Colour (0xff1a1d23), 0.0f, r.getY(), Colour (0xff111317), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (r.expanded (0.5f), rad + 0.5f, 1.0f);

        if (! label.isBeingEdited())
        {
            g.setColour (label.findColour (Label::textColourId));
            g.setFont (getLabelFont (label));
            g.drawFittedText (label.getText(), r.toNearestInt(), Justification::centred, 1, 1.0f);
        }
    }

    juce::Font getLabelFont (juce::Label& label) override
    {
        if (dynamic_cast<juce::Slider*> (label.getParentComponent()) != nullptr)
            return UIFont::get (13.0f, UIFont::Medium);
        return label.getFont();
    }

    // Glasfarbe einer Taste (Stil RoutedMidi: jede Taste leuchtet in ihrer Farbe)
    //   Property "glass" ueberschreibt; sonst: Danger rot, Hardware-Taste = LED-Farbe, Primary gelb, Rest Cyan
    static juce::Colour glassColourFor (juce::Button& b)
    {
        auto& p = b.getProperties();
        if ((bool) p["off"] && ! (bool) p["test"]) return juce::Colour (0xff59616b);
        if (p.contains ("glass")) return ConsoleColours::fromVar (p["glass"], ConsoleColours::accent);
        if ((bool) p["danger"]) return ConsoleColours::red;
        if (p["style"].toString() == "hw") return ConsoleColours::fromVar (p["led"], ConsoleColours::green);
        if ((bool) p["primary"]) return ConsoleColours::yellow;
        return ConsoleColours::accent;
    }

    // Dunkles Glas in der Farbe der Taste mit weichem Leuchten (wie DisplayStyle.h in RoutedMidi)
    static void drawGlassSurface (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour glow)
    {
        using namespace juce;
        g.setColour (Colour (0xff050608));
        g.fillRoundedRectangle (r.expanded (1.0f), corner + 1.0f);

        ColourGradient glass (glow.withMultipliedBrightness (0.40f), 0.0f, r.getY(),
                              glow.withMultipliedBrightness (0.09f), 0.0f, r.getBottom(), false);
        g.setGradientFill (glass);
        g.fillRoundedRectangle (r, corner);

        const float rad = jmax (r.getHeight() * 1.2f, r.getWidth() * 0.3f);
        ColourGradient halo (glow.withAlpha (0.20f), r.getCentreX(), r.getY() + r.getHeight() * 0.4f,
                             glow.withAlpha (0.0f), r.getCentreX() + rad, r.getY() + r.getHeight() * 0.4f, true);
        g.setGradientFill (halo);
        g.fillRoundedRectangle (r, corner);

        g.setColour (glow.withAlpha (0.45f));
        g.drawRoundedRectangle (r, corner, 1.0f);
    }

    // Theme Leiterplatte: neutrale Glas-Tasten, eingeschaltete leuchten in ihrer Farbe
    static bool boardButtonLit (juce::Button& b)
    {
        auto& p = b.getProperties();
        return b.isEnabled() && (b.getToggleState() || (bool) p["test"] || (bool) p["primary"] || (bool) p["danger"]);
    }

    static juce::Colour boardButtonColour (juce::Button& b)
    {
        auto& p = b.getProperties();
        if (p["style"].toString() == "hw") return ConsoleColours::fromVar (p["led"], ConsoleColours::green);
        if ((bool) p["danger"])            return ConsoleColours::red;
        return juce::Colour (0xff25b4ec);
    }

    static void drawBoardButton (juce::Graphics& g, juce::Button& b, juce::Rectangle<float> r, float corner)
    {
        using namespace juce;
        if (boardButtonLit (b))
        {
            const auto c = boardButtonColour (b);
            const bool danger = (bool) b.getProperties()["danger"];
            Design::softGlow (g, r, corner, c, 2.0f, 0.5f);
            Design::fillButton (g, r, corner, c.withMultipliedBrightness (danger ? 0.70f : 0.95f), c.withMultipliedBrightness (danger ? 0.32f : 0.58f),
                                c.interpolatedWith (Colours::white, 0.5f), c.interpolatedWith (Colours::white, 0.2f));
            return;
        }
        const float a = b.isEnabled() ? 1.0f : 0.5f;
        Design::fillButton (g, r, corner, Colour (0xff3a4049).withAlpha (0.88f * a), Colour (0xff14171c).withAlpha (0.88f * a),
                            Colours::white.withAlpha (0.55f * a), Colours::white.withAlpha (0.14f * a));
    }

    // Glanz: festes Licht oben + schraeges Lichtband (Steigung 0.7), gemeinsam fuer alle Tasten
    static void drawGloss (juce::Graphics& g, juce::Component& comp, juce::Rectangle<float> r, float corner)
    {
        using namespace juce;
        ShineClock::get().watch (&comp);

        Graphics::ScopedSaveState state (g);
        Path clip; clip.addRoundedRectangle (r, corner);
        g.reduceClipRegion (clip);

        const auto e = Rectangle<float> (r.getX() - r.getWidth() * 0.25f, r.getY() - r.getHeight() * 0.85f,
                                         r.getWidth() * 1.5f, r.getHeight() * 1.35f);
        ColourGradient top (Colour (0x1cffffff), 0.0f, r.getY(), Colour (0x03ffffff), 0.0f, r.getY() + r.getHeight() * 0.5f, false);
        g.setGradientFill (top);
        g.fillEllipse (e);

        if (ShineClock::enabled)
        {
            constexpr float bw = 150.0f, sl = 0.7f;
            const auto sp = comp.getScreenPosition();
            // Bandlage in Tastenkoordinaten: gleiche Linie fuer alle Tasten auf dem Bildschirm
            const float sweepX = ShineClock::sweep() - (float) sp.x - sl * (float) sp.y;
            const float xTop = sweepX - sl * r.getY(), xBot = sweepX - sl * r.getBottom();
            if (xBot < r.getRight() && xTop + bw > r.getX())
            {
                Path band;
                band.startNewSubPath (xTop, r.getY());
                band.lineTo (xTop + bw, r.getY());
                band.lineTo (xBot + bw, r.getBottom());
                band.lineTo (xBot, r.getBottom());
                band.closeSubPath();

                const float cy = r.getCentreY();
                const Point<float> p1 (sweepX - sl * cy, cy);
                const Point<float> p2 = p1 + Point<float> (1.0f, sl) * (bw / (1.0f + sl * sl));
                ColourGradient beam (Colour (0x00ffffff), p1, Colour (0x00ffffff), p2, false);
                beam.addColour (0.5, Colour (0x3cffffff));
                g.setGradientFill (beam);
                g.fillPath (band);
            }
        }

        g.setColour (Colour (0x30ffffff));
        g.drawLine (r.getX() + corner, r.getY() + 1.2f, r.getRight() - corner, r.getY() + 1.2f, 1.0f);
    }

    //==========================================================================
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool, bool down) override
    {
        using namespace juce;
        auto& props = b.getProperties();
        const bool hw = props["style"].toString() == "hw";
        auto r = b.getLocalBounds().toFloat().reduced (hw ? 1.5f : 2.0f);
        const float corner = jmin (8.0f, r.getHeight() * 0.3f);
        const bool enabled = b.isEnabled();

        // Kurzes Aufleuchten (z. B. Hinweis auf Support-Tasten)
        const float flash = props.contains ("glow") ? (float) (double) props["glow"] : 0.0f;
        if (flash > 0.01f)
        {
            const Colour amber (0xffe8a33d);
            g.setColour (amber.withAlpha (0.35f * flash));
            g.fillRoundedRectangle (r.expanded (4.0f * flash), corner + 4.0f);
            g.setColour (amber.withAlpha (0.9f * flash));
            g.drawRoundedRectangle (r.expanded (1.0f), corner + 1.0f, 2.0f);
        }

        // Farbe: Umschalter im Zustand "aus" dunkler, gesperrt abgedunkelt
        auto col = glassColourFor (b);
        if (! enabled)
            col = col.withMultipliedBrightness (0.35f).withMultipliedSaturation (0.5f);
        else if ((hw || b.getClickingTogglesState()) && ! b.getToggleState() && ! (bool) props["test"])
            col = col.withMultipliedBrightness (0.5f);

        if ((bool) props["petrol"] && enabled)   // Preset-Tasten: in beiden Themes gleich
            Design::fillButton (g, r, corner, Colour (0xff2f7f95), Colour (0xff12404f), Colour (0xff6fc6dc), Colour (0xff6fc6dc));
        else if (Design::isBoard())
            drawBoardButton (g, b, r, corner);
        else
            drawGlassSurface (g, r, corner, col);

        if (down && enabled)   // Klick-Animation: Rahmen in Akzentfarbe
        {
            g.setColour (ConsoleColours::accent.withAlpha (0.8f));
            g.drawRoundedRectangle (r, corner, 1.5f);
        }

        if (enabled)
            drawGloss (g, b, r, corner);

        if (hw && (bool) props["dirty"] && ! (bool) props["off"])
        {
            g.setColour (ConsoleColours::yellow);
            g.fillEllipse (r.getRight() - 11.0f, r.getY() + 5.0f, 6.0f, 6.0f);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool highlighted, bool down) override
    {
        using namespace juce;
        const bool hw = b.getProperties()["style"].toString() == "hw";
        const bool lit = ! (hw || b.getClickingTogglesState()) || b.getToggleState();

        Colour c = ! b.isEnabled()      ? Colour (0xff6b6e7c)
                 : (highlighted || down) ? ConsoleColours::accent
                 : lit                   ? Colour (0xffeef1f6)
                                         : ConsoleColours::silk;
        // Helle Leuchtfarben (Grün, Gelb) im Theme Leiterplatte: dunkle Schrift
        if (hw && Design::isBoard() && boardButtonLit (b) && boardButtonColour (b).getPerceivedBrightness() > 0.75f)
            c = Colour (0xff04210d);
        g.setColour (c);
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4).translated (0, down ? 1 : 0), Justification::centred, 1);
    }

    juce::Font getTextButtonFont (juce::TextButton& b, int buttonHeight) override
    {
        const bool hw = b.getProperties()["style"].toString() == "hw";
        // "fontSize": von der Preset-Leiste gesetzt, wenn sie bei schmalem Fenster enger wird
        const float size = b.getProperties().contains ("fontSize") ? (float) b.getProperties()["fontSize"]
                                                                   : (hw ? 15.0f : 13.0f);
        return UIFont::get (juce::jmin (size, (float) buttonHeight * 0.5f), UIFont::SemiBold);
    }

    //==========================================================================
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace juce;
        const auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (1.0f);
        const float rad = jmin (9.0f, r.getHeight() * 0.5f);
        const bool off = (bool) box.getProperties()["off"];   // Gerät aus: Anzeige dunkel
        const bool dirty = (bool) box.getProperties()["dirty"] && ! off;
        const bool onPanel = (bool) box.getProperties()["onPanel"]; // auf dem dunklen Pult
        const Colour ink = onPanel ? Colours::white : Theme::get().ink;

        g.setColour (box.findColour (ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, rad);
        g.setColour (dirty ? ConsoleColours::yellow.withAlpha (0.85f)
                           : (box.hasKeyboardFocus (true) ? ConsoleColours::accent.withAlpha (0.6f) : onPanel && box.isEnabled() ? ConsoleColours::accent.withAlpha (0.55f) : ink.withAlpha (onPanel ? 0.10f : 0.14f)));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);

        // Pfeil
        const float ax = r.getRight() - 14.0f, ay = r.getCentreY();
        Path arrow;
        arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
        arrow.lineTo (ax, ay + 2.5f);
        arrow.lineTo (ax + 4.0f, ay - 2.0f);
        g.setColour (box.findColour (ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 0.9f : off ? 0.12f : 0.3f));
        g.strokePath (arrow, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override
    {
        return UIFont::get (juce::jmin (14.0f, (float) box.getHeight() * 0.55f), UIFont::Medium);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    //==========================================================================
    // Infofenster beim Darüberschweben
    static juce::TextLayout infoLayout (const juce::String& text)
    {
        juce::AttributedString as;
        as.setWordWrap (juce::AttributedString::byWord);
        as.setLineSpacing (3.0f);           // ein Tipp pro Zeile
        as.append (text, UIFont::get (13.0f), Theme::get().text);
        juce::TextLayout layout;
        layout.createLayout (as, 420.0f);   // breit genug, damit ein Tipp auf einer Zeile bleibt
        return layout;
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> mouse, juce::Rectangle<int> area) override
    {
        const auto layout = infoLayout (text);
        const int w = (int) std::ceil (layout.getWidth()) + 24, h = (int) std::ceil (layout.getHeight()) + 18;
        // unter dem Mauszeiger, am unteren Rand darüber
        const int y = mouse.y + 26 + h > area.getBottom() - 6 ? mouse.y - h - 14 : mouse.y + 26;
        return juce::Rectangle<int> (mouse.x + 10, y, w, h).constrainedWithin (area.reduced (6));
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        const auto r = juce::Rectangle<float> ((float) width, (float) height).reduced (0.5f);
        g.setColour (Theme::get().tooltip);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (ConsoleColours::accent.withAlpha (0.55f));
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
        infoLayout (text).draw (g, juce::Rectangle<float> ((float) width, (float) height).reduced (12.0f, 9.0f));
    }

    juce::Font getPopupMenuFont() override { return UIFont::get (15.0f); }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
        g.setColour (Theme::get().ink.withAlpha (0.10f));
        g.drawRect (0, 0, width, height, 1);
    }
};
