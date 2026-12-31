// Shuttered v1.7.3 · Build 58 · 2026-12-31
#include "EnvelopeView.h"
#include "ConsoleLookAndFeel.h"
#include "Lang.h"

using namespace juce;

ShutterShape EnvelopeView::shapeNow() const
{
    return proc.computeShape (1000.0, proc.getDisplayBpm()); // in Millisekunden
}

Rectangle<float> EnvelopeView::plotArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 0.0f).withTrimmedTop (32.0f).withTrimmedBottom (32.0f);
}

Point<float> EnvelopeView::handlePoint (int h, const ShutterShape& s) const
{
    const auto r = plotArea();
    const bool inv = proc.param ("invert") > 0.5f;

    auto xAt = [&] (double t) { return r.getX() + (float) (jlimit (0.0, s.C, t) / s.C) * r.getWidth(); };
    const float top    = inv ? r.getBottom() : r.getY();
    const float bottom = inv ? r.getY() : r.getBottom();

    switch (h)
    {
        case SoundAttack:  return { xAt (jmin (s.SA, s.S)), top };
        case SoundRelease: return { xAt (s.S - s.SR), top };
        case Boundary:     return { xAt (s.S), r.getCentreY() };
        case MuteAttack:   return { xAt (s.S + s.MA), bottom };
        case MuteRelease:  return { xAt (s.C - s.MR), bottom };
        default:           return {};
    }
}

int EnvelopeView::findHandle (Point<float> p) const
{
    const auto s = shapeNow();
    const auto r = plotArea();
    int best = None;
    float bestDist = 14.0f;

    for (int h = 0; h < NumHandles; ++h)
    {
        const auto hp = handlePoint (h, s);
        float d = p.getDistanceFrom (hp);

        if (h == Boundary && p.y >= r.getY() - 6.0f && p.y <= r.getBottom() + 6.0f)
            d = jmin (d, std::abs (p.x - hp.x) + 4.0f); // ganze Linie greifbar

        if (d < bestDist) { bestDist = d; best = h; }
    }
    return best;
}

StringArray EnvelopeView::idsFor (int h) const
{
    const bool sync = proc.param ("sync") > 0.5f;
    switch (h)
    {
        case SoundAttack:  return StringArray { "soundAttack" };
        case SoundRelease: return StringArray { "soundRelease" };
        case MuteAttack:   return StringArray { "muteAttack" };
        case MuteRelease:  return StringArray { "muteRelease" };
        case Boundary:     return sync ? StringArray { "soundNote", "muteNote" } : StringArray { "soundMs", "muteMs" };
        default:           return {};
    }
}

String EnvelopeView::handleText (int h, const ShutterShape& s) const
{
    auto ms = [] (double v) { return String (v, v < 10.0 ? 1 : 0) + " ms"; };
    const auto& notes = NoteValues::names();

    switch (h)
    {
        case SoundAttack:  return "Sound Attack " + ms (s.SA);
        case SoundRelease: return "Sound Release " + ms (s.SR);
        case MuteAttack:   return "Mute Attack " + ms (s.MA);
        case MuteRelease:  return "Mute Release " + ms (s.MR);
        case Boundary:
            if (proc.param ("sync") > 0.5f)
                return "Sound " + notes[proc.noteIndex ("soundNote")] + "  |  Mute " + notes[proc.noteIndex ("muteNote")];
            return "Sound " + ms (s.S) + "  |  Mute " + ms (s.M);
        default: return {};
    }
}

void EnvelopeView::setParam (const String& id, double value)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
}

void EnvelopeView::applyDrag (float x)
{
    const auto r = plotArea();
    const auto& s = dragShape;
    double f = jlimit (0.0, 1.0, (double) ((x - r.getX()) / r.getWidth()));
    const double t = f * s.C;

    switch (dragging)
    {
        case SoundAttack:  setParam ("soundAttack",  t); break;
        case SoundRelease: setParam ("soundRelease", s.S - t); break;
        case MuteAttack:   setParam ("muteAttack",   t - s.S); break;
        case MuteRelease:  setParam ("muteRelease",  s.C - t); break;
        case Boundary:
        {
            f = jlimit (0.02, 0.98, f);
            if (dragIds.contains ("soundNote"))
            {
                const double cycleQ = s.C / (60000.0 / jmax (1.0, dragBpm));
                setParam ("soundNote", NoteValues::nearest (f * cycleQ));
                setParam ("muteNote",  NoteValues::nearest ((1.0 - f) * cycleQ));
            }
            else
            {
                setParam ("soundMs", f * s.C);
                setParam ("muteMs",  (1.0 - f) * s.C);
            }
            break;
        }
        default: break;
    }
}

void EnvelopeView::mouseMove (const MouseEvent& e)
{
    const int h = findHandle (e.position);
    if (h != hover)
    {
        hover = h;
        repaint();
    }
}

CursorTheme::Zone EnvelopeView::zoneAt (Point<int> p) const
{
    const int h = findHandle (p.toFloat());
    return h == None ? CursorTheme::Zone::None : (h == Boundary ? CursorTheme::Zone::LeftRight : CursorTheme::Zone::Button);
}

void EnvelopeView::mouseExit (const MouseEvent&)
{
    hover = None;
    repaint();
}

void EnvelopeView::mouseDown (const MouseEvent& e)
{
    dragging = findHandle (e.position);
    if (dragging == None)
        return;

    dragShape = shapeNow();
    dragBpm = proc.getDisplayBpm();
    dragIds = idsFor (dragging);

    for (const auto& id : dragIds)
        if (auto* p = proc.apvts.getParameter (id))
            p->beginChangeGesture();
}

void EnvelopeView::mouseDrag (const MouseEvent& e)
{
    if (dragging != None)
    {
        applyDrag (e.position.x);
        repaint();
    }
}

void EnvelopeView::mouseUp (const MouseEvent&)
{
    for (const auto& id : dragIds)
        if (auto* p = proc.apvts.getParameter (id))
            p->endChangeGesture();

    dragIds.clear();
    dragging = None;
    repaint();
}

void EnvelopeView::mouseDoubleClick (const MouseEvent& e)
{
    // Doppelklick auf einen Punkt = Standardwert
    const int h = findHandle (e.position);
    for (const auto& id : idsFor (h))
        if (auto* p = proc.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
}

void EnvelopeView::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto r = plotArea();
    const auto s = shapeNow();
    const bool inv  = proc.param ("invert") > 0.5f;
    const bool sync = proc.param ("sync") > 0.5f;
    const double bpm = proc.getDisplayBpm();
    const auto& th = Theme::get();

    // Karte (modernes Glas-Panel)
    g.setGradientFill (ColourGradient (th.card1, bounds.getX(), bounds.getY(),
                                       th.card2, bounds.getRight(), bounds.getBottom(), false));
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (th.cardLine);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);

    const float xb = r.getX() + (float) (s.S / s.C) * r.getWidth();

    {
    Graphics::ScopedSaveState clip (g);
    {
        Path cp;
        cp.addRoundedRectangle (r.expanded (1.0f), 8.0f);
        g.reduceClipRegion (cp);
    }

    // Sound- / Mute-Bereiche
    g.setGradientFill (ColourGradient (ConsoleColours::green.withAlpha (0.06f), 0.0f, r.getY(),
                                       ConsoleColours::green.withAlpha (0.0f), 0.0f, r.getBottom(), false));
    g.fillRect (Rectangle<float> (r.getX(), r.getY(), xb - r.getX(), r.getHeight()));
    g.setColour (th.ink.withAlpha (0.02f));
    g.fillRect (Rectangle<float> (xb, r.getY(), r.getRight() - xb, r.getHeight()));

    // Punkt-Raster
    {
        const int cols = sync ? jlimit (1, 64, (int) std::round (s.C / (60000.0 / jmax (1.0, bpm) / 4.0))) : 20;
        for (int i = 0; i <= cols; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) cols;
            const bool beat = sync && (i % 4 == 0);
            for (int k = 0; k <= 8; ++k)
            {
                const float y = r.getY() + r.getHeight() * (float) k / 8.0f;
                g.setColour (th.grid.withAlpha (th.dark ? (beat ? 0.22f : 0.09f) : (beat ? 0.30f : 0.13f)));
                g.fillEllipse (x - 1.0f, y - 1.0f, 2.0f, 2.0f);
            }
        }
    }

    // Hüllkurve simulieren (zweiter Durchgang wird gezeichnet)
    const int n = jmax (2, (int) r.getWidth());
    const double dt = s.C / n;
    const double fallLen = jmax (1.0e-3, s.SR + s.MA);
    const double riseLen = jmax (1.0e-3, s.MR + s.SA);
    const double fallStart = s.S - s.SR;
    const double riseStart = s.C - s.MR;

    Path line, fill;
    double gate = 0.0;
    for (int i = 0; i < 2 * n; ++i)
    {
        const double t = (double) (i % n) * dt;
        bool rising;
        if (t >= fallStart && t < riseStart) { gate = jmax (0.0, gate - dt / fallLen); rising = false; }
        else                                 { gate = jmin (1.0, gate + dt / riseLen); rising = true; }

        if (i >= n)
        {
            const double shaped = shapedGate (gate, rising, s);
            const double v = inv ? 1.0 - shaped : shaped;
            const float x = r.getX() + (float) (i - n);
            const float y = r.getBottom() - (float) v * r.getHeight();
            if (i == n) { line.startNewSubPath (x, y); fill.startNewSubPath (x, r.getBottom()); fill.lineTo (x, y); }
            else        { line.lineTo (x, y); fill.lineTo (x, y); }
        }
    }
    fill.lineTo (r.getRight(), r.getBottom());
    fill.closeSubPath();

    g.setGradientFill (ColourGradient (ConsoleColours::green.withAlpha (0.32f), 0.0f, r.getY(),
                                       ConsoleColours::accent.withAlpha (0.02f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (ConsoleColours::green.withAlpha (0.18f));
    g.strokePath (line, PathStrokeType (8.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (ConsoleColours::green);
    g.strokePath (line, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));

    } // Ende Clip

    // Grenze Sound | Mute
    {
        const bool active = hover == Boundary || dragging == Boundary;
        g.setColour (th.ink.withAlpha (active ? 0.75f : 0.28f));
        g.fillRect (Rectangle<float> (xb - (active ? 1.0f : 0.5f), r.getY(), active ? 2.0f : 1.0f, r.getHeight()));
        const auto gripRect = Rectangle<float> (14.0f, 34.0f).withCentre ({ xb, r.getCentreY() });
        g.setColour (th.dark ? Colour (0xff1e2a3d) : Colour (0xffe6e9ee));
        g.fillRoundedRectangle (gripRect, 7.0f);
        g.setColour (th.ink.withAlpha (active ? 0.9f : 0.45f));
        g.drawRoundedRectangle (gripRect, 7.0f, 1.2f);
        for (int k = -1; k <= 1; ++k)
            g.fillEllipse (xb - 1.5f, r.getCentreY() + (float) k * 6.0f - 1.5f, 3.0f, 3.0f);
    }

    // Ziehpunkte
    for (int h = 0; h < NumHandles; ++h)
    {
        if (h == Boundary) continue;
        const auto p = handlePoint (h, s);
        const bool active = hover == h || dragging == h;
        const float rad = active ? 7.5f : 5.5f;

        g.setColour (ConsoleColours::violet.withAlpha (active ? 0.30f : 0.16f));
        g.fillEllipse (p.x - rad * 2.2f, p.y - rad * 2.2f, rad * 4.4f, rad * 4.4f);
        g.setColour (th.handleFill);
        g.fillEllipse (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f);
        g.setColour (ConsoleColours::violet);
        g.drawEllipse (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f, 2.5f);
    }

    // Playhead (orange, breit)
    {
        const Colour orange (0xffff9a1f);
        const float px = r.getX() + proc.dispPhase.load() * r.getWidth();
        g.setGradientFill (ColourGradient (orange.withAlpha (0.0f), px - 30.0f, 0.0f,
                                           orange.withAlpha (0.28f), px, 0.0f, false));
        g.fillRect (Rectangle<float> (px - 30.0f, r.getY(), 30.0f, r.getHeight()));
        g.setColour (orange.withAlpha (0.35f));
        g.fillRect (Rectangle<float> (px - 4.0f, r.getY(), 8.0f, r.getHeight()));
        g.setColour (orange);
        g.fillRect (Rectangle<float> (px - 2.0f, r.getY(), 4.0f, r.getHeight()));
    }

    // Chips oben
    auto chip = [&g] (Rectangle<float> area, const String& text, Colour c, bool filled)
    {
        g.setColour (filled ? c : c.withAlpha (0.14f));
        g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
        g.setColour (filled ? Colour (0xff0b0f17) : c.darker (Theme::isDark() ? 0.0f : 0.5f));
        g.setFont (UIFont::get (11.0f, UIFont::SemiBold));
        g.drawText (text, area, Justification::centred);
    };

    chip ({ r.getX(), bounds.getY() + 7.0f, 64.0f, 18.0f }, "SOUND", ConsoleColours::green, false);
    chip ({ jmin (xb + 6.0f, r.getRight() - 140.0f), bounds.getY() + 7.0f, 56.0f, 18.0f }, "MUTE", ConsoleColours::red, false);
    if (inv)
        chip ({ r.getRight() - 104.0f, bounds.getY() + 7.0f, 70.0f, 18.0f }, "INVERT", ConsoleColours::yellow, true);

    // Infozeile unten
    const auto& notes = NoteValues::names();
    const String dot = String::fromUTF8 ("   \xc2\xb7   ");
    String info = sync ? ("Sound " + notes[proc.noteIndex ("soundNote")] + dot + "Mute " + notes[proc.noteIndex ("muteNote")])
                       : ("Sound " + String (s.S, 0) + " ms" + dot + "Mute " + String (s.M, 0) + " ms");
    info << dot << Lang::t ("Zyklus ", "Cycle ") << String (s.C, 0) << " ms";
    g.setFont (UIFont::get (12.5f));
    g.setColour (th.textDim);
    g.drawText (info, Rectangle<float> (r.getX(), r.getBottom() + 8.0f, r.getWidth(), 18.0f), Justification::left);

    // Wert beim Ziehen / Überfahren
    const int shown = dragging != None ? dragging : hover;
    if (shown != None)
    {
        const auto text = handleText (shown, s);
        const auto p = handlePoint (shown, s);
        const auto font = UIFont::get (13.0f, UIFont::Medium);
        const float w = GlyphArrangement::getStringWidth (font, text) + 22.0f;
        auto box = Rectangle<float> (w, 26.0f).withCentre ({ p.x, r.getCentreY() - 34.0f });
        box = box.constrainedWithin (r.reduced (2.0f));
        g.setColour (th.tooltip);
        g.fillRoundedRectangle (box, 13.0f);
        g.setColour (th.ink.withAlpha (0.14f));
        g.drawRoundedRectangle (box, 13.0f, 1.0f);
        g.setColour (th.text);
        g.setFont (font);
        g.drawText (text, box, Justification::centred);
    }
}
