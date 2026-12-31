// Shuttered v1.7.3 · Build 58 · 2026-12-31
#include "PluginEditor.h"
#include "Version.h"

#if JucePlugin_Build_Standalone
 juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace juce;

namespace
{
    // Umlaute sicher als UTF-8
    String de (const char* s) { return String::fromUTF8 (s); }

    const float zoomValues[] = { 0.5f, 0.67f, 0.75f, 0.9f, 1.0f, 1.1f, 1.25f, 1.5f, 1.75f, 2.0f };
    constexpr int numZoomValues = (int) (sizeof (zoomValues) / sizeof (zoomValues[0]));
    constexpr int fitZoomId = 100;

    const Colour amber (0xffe8a33d);


    void styleScreenButton (TextButton& b, bool primary = false)
    {
        b.getProperties().set ("style", "screen");
        b.getProperties().set ("primary", primary);
    }

    float smooth (float t) { return t * t * (3.0f - 2.0f * t); }

    PropertiesFile::Options settingsOptions() { return Lang::settingsOptions(); }

    // Einstellungsdatei der Standalone-App (nullptr im Plugin), siehe Lang::sharedSettings
    PropertiesFile* standaloneSettings()
    {
       #if JucePlugin_Build_Standalone
        if (auto* holder = StandalonePluginHolder::getInstance())
            if (auto* f = dynamic_cast<PropertiesFile*> (holder->settings.get()))
                if (f->getFile() == settingsOptions().getDefaultFile())
                    return f;
       #endif
        return nullptr;
    }

    const bool sharedSettingsReady = [] { Lang::sharedSettings() = &standaloneSettings; return true; }();

    bool getSetting (const String& key)
    {
        PropertiesFile f (settingsOptions());
        return f.getBoolValue (key, false);
    }

    void setSetting (const String& key, bool value)
    {
        Lang::writeSettings ([&] (PropertiesFile& f) { f.setValue (key, value); });
    }

    String getSettingString (const String& key, const String& fallback = {})
    {
        PropertiesFile f (settingsOptions());
        return f.getValue (key, fallback);
    }

    void setSettingString (const String& key, const String& value)
    {
        Lang::writeSettings ([&] (PropertiesFile& f) { f.setValue (key, value); });
    }

    void drawCard (Graphics& g, Rectangle<float> r)
    {
        const auto& th = Theme::get();
        g.setGradientFill (ColourGradient (th.card1, r.getX(), r.getY(), th.card2, r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (th.cardLine);
        g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
    }
}

//==============================================================================
// BpmDisplay
//==============================================================================
BpmDisplay::BpmDisplay (HousiShutterAudioProcessor& p) : proc (p)
{
    addChildComponent (editor);
    editor.setFont (UIFont::get (30.0f, UIFont::SemiBold));
    editor.setJustification (Justification::centred);
    editor.setInputRestrictions (6, "0123456789.,");
    editor.onReturnKey = [this] { closeEditor (true); };
    editor.onEscapeKey = [this] { closeEditor (false); };
    editor.onFocusLost = [this] { closeEditor (true); };
}

bool BpmDisplay::editable() const
{
    return proc.param ("sync") > 0.5f && ! proc.hasHostTempo();
}

Rectangle<float> BpmDisplay::boxBounds() const
{
    // Kasten so hoch wie der BPM-Wert, mittig im verf\xc3\xbcgbaren Platz (Statuszeile darunter)
    auto area = getLocalBounds().toFloat().reduced (3.0f, 0.0f);
    area.removeFromBottom (27.0f);
    const float hgt = jmin (area.getHeight(), 54.0f);
    return area.withSizeKeepingCentre (area.getWidth(), hgt);
}

void BpmDisplay::resized()
{
    editor.setBounds (boxBounds().reduced (8.0f, 5.0f).toNearestInt());
}

void BpmDisplay::paint (Graphics& g)
{
    const auto r = boxBounds();
    const bool host = proc.hasHostTempo();
    const bool sync = proc.param ("sync") > 0.5f;
    const float alpha = sync ? 1.0f : 0.35f;
    const auto& th = Theme::get();

    g.setColour (th.well);
    g.fillRoundedRectangle (r, 10.0f);

    // Rand leuchtet, wenn aktiv
    if (sync)
    {
        const Colour c = host ? ConsoleColours::accent : ConsoleColours::green;
        g.setColour (c.withAlpha (0.18f));
        g.drawRoundedRectangle (r.expanded (1.5f), 11.5f, 4.0f);
        g.setColour (c.withAlpha (0.9f));
        g.drawRoundedRectangle (r, 10.0f, 1.6f);
    }
    else
    {
        g.setColour (th.ink.withAlpha (0.10f));
        g.drawRoundedRectangle (r, 10.0f, 1.0f);
    }

    if (! editor.isVisible())
    {
        g.setColour (th.text.withAlpha (alpha));
        g.setFont (UIFont::get (36.0f, UIFont::SemiBold));
        g.drawText (String (proc.getDisplayBpm(), 1), r, Justification::centred);
    }

    String status; Colour sc;
    const bool freeTempo = proc.param ("bpmSync") > 0.5f && proc.wrapperType != AudioProcessor::wrapperType_Standalone;
    if (! sync)          { status = Lang::t ("Nur mit DAW/BPM SYNC", "Only with DAW/BPM SYNC"); sc = th.textDim; }
    else if (host)       { status = Lang::t ("Tempo aus dem Projekt", "Tempo from project");                   sc = th.dark ? ConsoleColours::accent : Colour (0xff1f6fb2); }
    else if (freeTempo)  { status = Lang::t ("Freies Tempo \xe2\x80\x93 anklicken", "Free tempo \xe2\x80\x93 click to type"); sc = th.dark ? ConsoleColours::green : Colour (0xff178a3e); }
    else                 { status = Lang::t ("Anklicken zum Eintippen", "Click to type a value");               sc = th.dark ? ConsoleColours::green : Colour (0xff178a3e); }

    // Kleines Status-Display unter dem BPM-Wert
    const auto sb = Rectangle<float> (r.getX() + 6.0f, r.getBottom() + 6.0f, r.getWidth() - 12.0f, 20.0f);
    g.setColour (th.well);
    g.fillRoundedRectangle (sb, 6.0f);
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawHorizontalLine ((int) sb.getY() + 1, sb.getX() + 4.0f, sb.getRight() - 4.0f);
    if (sync)
    {
        g.setColour (sc.withAlpha (0.12f));
        g.fillRoundedRectangle (sb, 6.0f);
        g.setColour (sc.withAlpha (0.65f));
        g.drawRoundedRectangle (sb, 6.0f, 1.0f);

        // kleine Status-LED
        const auto led = Rectangle<float> (sb.getX() + 8.0f, sb.getCentreY() - 2.5f, 5.0f, 5.0f);
        g.setColour (sc.withAlpha (0.3f));
        g.fillEllipse (led.expanded (2.0f));
        g.setColour (sc);
        g.fillEllipse (led);
    }
    else
    {
        g.setColour (th.ink.withAlpha (0.10f));
        g.drawRoundedRectangle (sb, 6.0f, 1.0f);
    }

    g.setColour (sc.withAlpha (sync ? 0.95f : 0.5f));
    g.setFont (UIFont::get (10.5f, UIFont::SemiBold));
    g.drawFittedText (status, sb.withTrimmedLeft (15.0f).withTrimmedRight (5.0f).toNearestInt(), Justification::centred, 1, 0.75f);
}

void BpmDisplay::mouseUp (const MouseEvent&)
{
    if (editable() && ! editor.isVisible())
        openEditor();
}

void BpmDisplay::openEditor()
{
    editor.setText (String (proc.param ("tempo"), 1), false);
    editor.setVisible (true);
    editor.grabKeyboardFocus();
    editor.selectAll();
    repaint();
}

void BpmDisplay::closeEditor (bool apply)
{
    if (! editor.isVisible())
        return;

    const auto text = editor.getText().replaceCharacter (',', '.');
    editor.setVisible (false);

    const double v = text.getDoubleValue();
    if (apply && v > 0.0)
        if (auto* p = proc.apvts.getParameter ("tempo"))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) v));
            p->endChangeGesture();
        }
    repaint();
}

//==============================================================================
// TempoFader
//==============================================================================
void TempoFader::setTempo (double bpm)
{
    if (auto* p = proc.apvts.getParameter ("tempo"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) bpm));
}

void TempoFader::paint (Graphics& g)
{
    const bool enabled = isEnabledFn ? isEnabledFn() : true;
    const auto r = getLocalBounds().toFloat().reduced (1.0f);

    // Feld
    g.setColour (Colour (0xff05070a).withAlpha (Theme::isDark() ? 0.55f : 0.92f));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);

    if (! enabled)
        g.beginTransparencyLayer (0.4f);

    const float cx = r.getX() + r.getWidth() * 0.61f, cy = r.getCentreY();
    const float top = cy - travel(), bottom = cy + travel();

    // Schiene
    const auto slot = Rectangle<float> (cx - 4.5f, top - 4.0f, 9.0f, bottom - top + 8.0f);
    g.setColour (Colour (0xff020304));
    g.fillRoundedRectangle (slot, 4.5f);
    g.setColour (Colours::white.withAlpha (0.14f));
    g.drawRoundedRectangle (slot, 4.5f, 1.0f);
    g.setColour (Colour (0xff23272d));
    g.fillRoundedRectangle (Rectangle<float> (cx - 1.0f, top, 2.0f, bottom - top), 1.0f);

    // Feine Striche links, Mitte länger
    g.setColour (Colour (0xff8d949c).withAlpha (0.6f));
    const float tickRight = cx - 19.0f;
    for (int i = 0; i <= 8; ++i)
    {
        const float w = i == 4 ? 10.0f : 6.0f;
        g.fillRect (Rectangle<float> (tickRight - w, top + (bottom - top) * (float) i / 8.0f - 0.55f, w, 1.1f));
    }

    const float y = cy - pull * travel();
    if (Design::faderLed())
    {
        // Leuchtender LED-Griff
        const Colour led = ConsoleColours::accent;
        const auto h = Rectangle<float> (34.0f, 28.0f).withCentre ({ cx, y });
        if (enabled)
            Design::softGlow (g, h, 7.0f, led, dragging ? 9.0f : 7.0f, dragging ? 0.75f : 0.5f);
        g.setColour (Colour (0xff07222d));
        g.fillRoundedRectangle (h, 7.0f);
        g.setColour (led.withAlpha (dragging ? 0.50f : 0.35f));
        g.fillRoundedRectangle (h, 7.0f);
        Design::shine (g, h, 7.0f);
        g.setColour (Colour (0xffc9f3ff));
        g.drawRoundedRectangle (h.reduced (0.6f), 7.0f, 1.3f);
        const auto bar = Rectangle<float> (22.0f, 3.6f).withCentre (h.getCentre());
        Design::softGlow (g, bar, 1.8f, led, 3.5f, 0.9f);
        g.setColour (Colours::white);
        g.fillRoundedRectangle (bar, 1.8f);
    }
    else
    {
        // Kappe wie in Shifted
        const auto cap = Rectangle<float> (36.0f, 25.0f).withCentre ({ cx, y });
        Design::softGlow (g, cap.translated (0.0f, 3.0f), 4.0f, Colours::black, 4.0f, 0.7f);
        g.setGradientFill (ColourGradient (Colour (0xff565a61), 0.0f, cap.getY(), Colour (0xff141518), 0.0f, cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 4.0f);
        const auto inner = cap.reduced (3.0f);
        g.setGradientFill (ColourGradient (Colour (0xff44484f), 0.0f, inner.getY(), Colour (0xff1c1e22), 0.0f, inner.getBottom(), false));
        g.fillRoundedRectangle (inner, 3.0f);
        g.setColour (Colours::white.withAlpha (dragging ? 0.35f : 0.16f));
        g.drawRoundedRectangle (inner, 3.0f, 1.0f);
        g.setColour (Colours::white);
        g.fillRect (Rectangle<float> (24.0f, 2.0f).withCentre (cap.getCentre()));
    }

    if (! enabled)
        g.endTransparencyLayer();
}

void TempoFader::mouseDown (const MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown() || (isEnabledFn && ! isEnabledFn()))
        return;

    exact = proc.param ("tempo");
    pull = 0.0f;
    dragging = true;
    moving = false;
    if (auto* p = proc.apvts.getParameter ("tempo"))
        p->beginChangeGesture();
    startTimerHz (60);
    repaint();
}

void TempoFader::mouseDrag (const MouseEvent& e)
{
    if (! dragging)
        return;

    // Relativ zum Klick, damit der Griff nicht zur Maus springt
    pull = jlimit (-1.0f, 1.0f, (float) -e.getDistanceFromDragStartY() / travel());
    fine = e.mods.isShiftDown();
    repaint();
}

void TempoFader::timerCallback()
{
    if (! dragging)
    {
        pull *= 0.62f;   // zurück in die Mitte
        if (std::abs (pull) < 0.01f)
        {
            pull = 0.0f;
            stopTimer();
        }
        repaint();
        return;
    }

    if (isEnabledFn && ! isEnabledFn())   // Sync wurde inzwischen umgeschaltet
    {
        release();
        return;
    }

    constexpr double rest = 0.06;   // kleiner Bereich um die Mitte ohne Wirkung
    const double amount = (std::abs ((double) pull) - rest) / (1.0 - rest);
    if (amount <= 0.0)
    {
        moving = false;
        return;
    }

    const double dir = pull > 0.0f ? 1.0 : -1.0;
    const double step = proc.tempoFine ? 0.1 : 1.0;
    if (! moving)
    {
        // Antippen: sofort genau ein Schritt
        moving = true;
        exact = std::round (exact / step) * step + dir * step;
    }
    else
    {
        // BPM pro Sekunde: nahe der Mitte langsam, am Anschlag schnell
        const double slow = proc.tempoFine ? 0.3 : 1.0;
        exact += dir * (slow + 45.0 * amount * amount * amount) * (fine ? 0.1 : 1.0) / 60.0;
    }

    exact = jlimit (40.0, 240.0, exact);
    const double value = std::round (exact / step) * step;
    if (std::abs (value - (double) proc.param ("tempo")) > 0.001)
        setTempo (value);
}

void TempoFader::release()
{
    if (! dragging)
        return;

    dragging = moving = false;   // Timer läuft weiter und führt den Griff in die Mitte
    if (auto* p = proc.apvts.getParameter ("tempo"))
        p->endChangeGesture();
}

void TempoFader::mouseUp (const MouseEvent&)
{
    release();
}

void TempoFader::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    if (dragging || (isEnabledFn && ! isEnabledFn()))
        return;

    const double dir = w.deltaY > 0 ? 1.0 : (w.deltaY < 0 ? -1.0 : 0.0);
    if (dir == 0.0)
        return;

    const double cur = proc.param ("tempo");
    if (auto* p = proc.apvts.getParameter ("tempo"))
    {
        p->beginChangeGesture();
        setTempo (proc.tempoFine ? cur + dir * 0.1 : std::round (cur) + dir);
        p->endChangeGesture();
    }
}

//==============================================================================
// TempoCard
//==============================================================================
TempoCard::TempoCard (HousiShutterAudioProcessor& p) : proc (p), bpm (p), fader (p)
{
    addAndMakeVisible (bpm);
    addAndMakeVisible (fader);
    addAndMakeVisible (fineButton);
    addAndMakeVisible (grip);

    fader.isEnabledFn = [this] { return bpm.editable(); };

    styleScreenButton (fineButton);
    fineButton.setButtonText (Lang::t ("STUFENLOS", "FINE"));
    fineButton.setClickingTogglesState (true);
    fineButton.setToggleState (proc.tempoFine, dontSendNotification);
    fineButton.onClick = [this] { proc.tempoFine = fineButton.getToggleState(); };
}

void TempoCard::paint (Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat());
    g.setColour (Theme::get().textDim);
    g.setFont (UIFont::get (11.0f, UIFont::SemiBold));
    g.drawText (de ("TEMPO  \xc2\xb7  BPM"), Rectangle<int> (14, 9, getWidth() - 50, 18), Justification::centredLeft);
}

void TempoCard::resized()
{
    grip.setBounds (getWidth() - 32, 6, 24, 24);

    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (24);
    fader.setBounds (r.removeFromRight (52).withTrimmedRight (-5));
    r.removeFromRight (9);

    fineButton.setBounds (r.removeFromBottom (28));
    r.removeFromBottom (8);
    bpm.setBounds (r);
}

void TempoCard::refresh()
{
    const auto fineText = Lang::t ("STUFENLOS", "FINE");
    if (fineButton.getButtonText() != fineText)
        fineButton.setButtonText (fineText);

    fineButton.setEnabled (bpm.editable());
    fineButton.setAlpha (bpm.editable() ? 1.0f : 0.4f);
    if (fineButton.getToggleState() != proc.tempoFine)
        fineButton.setToggleState (proc.tempoFine, dontSendNotification);
    bpm.repaint();
    fader.repaint();
}

//==============================================================================
// CurveButton
//==============================================================================
void CurveButton::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const int type = proc.noteIndex (paramID.toRawUTF8());

    const Colour over = Colours::white.withAlpha (isMouseOver() ? 0.12f : 0.0f);
    Design::fillButton (g, r, 8.0f, Colour (0xff2c3037).overlaidWith (over), Colour (0xff14161a).overlaidWith (over),
                        Colours::white.withAlpha (0.55f), Colours::white.withAlpha (0.14f));
    if (! isEnabled())
        return;   // Gerät aus: Anzeige dunkel
    if (dirty)
    {
        g.setColour (ConsoleColours::yellow.withAlpha (0.9f));
        g.drawRoundedRectangle (r, 8.0f, 1.2f);
    }

    // kleines Kurven-Symbol
    const auto icon = Rectangle<float> (r.getX() + 9.0f, r.getY() + 5.0f, 16.0f, r.getHeight() - 10.0f);
    Path p;
    for (int i = 0; i <= 20; ++i)
    {
        const float x = (float) i / 20.0f;
        const float y = (float) Curves::shape (type, x);
        const Point<float> pt (icon.getX() + x * icon.getWidth(), icon.getBottom() - y * icon.getHeight());
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (ConsoleColours::violet);
    g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour (ConsoleColours::silk);
    g.setFont (UIFont::get (10.5f, UIFont::Medium));
    g.drawFittedText (Lang::curveName (type), r.withTrimmedLeft (30.0f).withTrimmedRight (6.0f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
}

void CurveButton::mouseDown (const MouseEvent&)
{
    if (! isEnabled())
        return;
    PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());   // gleiches Aussehen und gleicher Mauszeiger wie die anderen Menüs
    const int current = proc.noteIndex (paramID.toRawUTF8());
    m.addSectionHeader (Lang::t ("Kurve", "Curve"));
    const bool falling = paramID.containsIgnoreCase ("Release");
    for (int i = 0; i < Curves::count; ++i)
    {
        // Beispielsymbol der Kurve
        Path path;
        const float w = 30.0f, hgt = 16.0f;
        for (int k = 0; k <= 40; ++k)
        {
            const double x = (double) k / 40.0;
            const double y = Curves::shape (i, falling ? 1.0 - x : x);
            const float px = (float) x * w, py = hgt - (float) y * hgt;
            if (k == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
        }
        auto icon = std::make_unique<DrawablePath>();
        icon->setPath (path);
        icon->setFill (FillType (Colours::transparentBlack));
        icon->setStrokeFill (FillType (i == current ? ConsoleColours::yellow : ConsoleColours::violet));
        icon->setStrokeType (PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));

        PopupMenu::Item item (Lang::curveName (i));
        item.itemID = i + 1;
        item.isTicked = (i == current);
        item.image = std::move (icon);
        m.addItem (std::move (item));
    }

    Component::SafePointer<CurveButton> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this),
                     [safe] (int result)
                     {
                         if (safe == nullptr || result <= 0)
                             return;
                         if (auto* p = safe->proc.apvts.getParameter (safe->paramID))
                         {
                             p->beginChangeGesture();
                             p->setValueNotifyingHost (p->convertTo0to1 ((float) (result - 1)));
                             p->endChangeGesture();
                         }
                         safe->repaint();
                     });
}

//==============================================================================
// TransportButton
//==============================================================================
void TransportButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    getLookAndFeel().drawButtonBackground (g, *this, Colour(), highlighted, down);

    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (14.0f, 14.0f);
    g.setColour (getToggleState() ? Colour (0xffeef1f6) : ConsoleColours::silk);

    Path p;
    switch (kind)
    {
        case PlayKind:
            p.addTriangle (r.getX() + 1.0f, r.getY(), r.getX() + 1.0f, r.getBottom(), r.getRight(), r.getCentreY());
            break;
        case PauseKind:
            p.addRoundedRectangle (r.getX() + 1.0f, r.getY(), 4.5f, r.getHeight(), 1.0f);
            p.addRoundedRectangle (r.getRight() - 5.5f, r.getY(), 4.5f, r.getHeight(), 1.0f);
            break;
        case StopKind:
            p.addRoundedRectangle (r.reduced (1.0f), 1.5f);
            break;
        case RecordKind:
            p.addEllipse (r.reduced (0.5f));
            break;
    }
    if (! isEnabled())
        g.setColour (ConsoleColours::silk.withAlpha (0.3f));
    g.fillPath (p);
}

//==============================================================================
// PowerButton
//==============================================================================
void PowerButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const Colour led = ! getToggleState() ? ConsoleColours::red : (killed ? ConsoleColours::violet : ConsoleColours::green);
    auto circle = [&c] (float rad) { return Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (c); };

    // Schein auf der Platte
    const float gr = (float) getWidth() * 0.5f;
    ColourGradient halo (led.withAlpha (0.42f), c.x, c.y, led.withAlpha (0.0f), c.x + gr, c.y, true);
    halo.addColour (0.8, led.withAlpha (0.20f));
    g.setGradientFill (halo);
    g.fillEllipse (circle (gr));

    // Glasscheibe
    const auto glass = circle (radius);
    g.setColour (Colour (0xff101216).withAlpha (Design::isBoard() ? 0.45f : 0.75f));
    g.fillEllipse (glass);
    g.setColour (led.withAlpha (highlighted ? 0.20f : 0.12f));
    g.fillEllipse (glass);
    ColourGradient shade (Colours::white.withAlpha (0.30f), c.x - 9.0f, c.y - 15.0f, Colours::white.withAlpha (0.14f), c.x + 41.0f, c.y - 15.0f, true);
    shade.addColour (0.5, Colours::white.withAlpha (0.05f));
    g.setGradientFill (shade);
    g.fillEllipse (glass);
    g.setGradientFill (Design::glassEdge (glass));
    g.drawEllipse (glass, 1.3f);

    // Leuchtender Ring
    const auto ring = circle (radius - 4.5f);
    for (const float w : { 7.0f, 4.0f })
    {
        g.setColour (led.withAlpha (0.18f));
        g.drawEllipse (ring, w);
    }
    g.setColour (led);
    g.drawEllipse (ring, 1.8f);

    // Kappe, beim Drücken etwas kleiner
    const auto cap = circle (down ? 17.5f : 18.5f);
    ColourGradient capFill (Colour (0xff4a5059), c.x, cap.getY(), Colour (0xff0c0e10), c.x, cap.getBottom(), false);
    capFill.addColour (0.5, Colour (0xff1c1f24));
    g.setGradientFill (capFill);
    g.fillEllipse (cap);
    g.setColour (down ? ConsoleColours::accent.withAlpha (0.8f) : Colours::white.withAlpha (0.28f));
    g.drawEllipse (cap, down ? 1.5f : 0.9f);

    // Symbol: offener Kreis mit Strich
    Path icon;
    icon.addCentredArc (c.x, c.y + 0.8f, 7.6f, 7.6f, 0.0f, 0.65f, MathConstants<float>::twoPi - 0.65f, true);
    icon.startNewSubPath (c.x, c.y - 9.2f);
    icon.lineTo (c.x, c.y - 0.8f);
    g.setColour (led.withAlpha (0.30f));
    g.strokePath (icon, PathStrokeType (5.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (led.interpolatedWith (Colours::white, highlighted ? 0.55f : 0.25f));
    g.strokePath (icon, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded));
}

//==============================================================================
// KillButton
//==============================================================================
void KillButton::mouseDown (const MouseEvent& e)
{
    if (! isEnabled() || ! e.mods.isLeftButtonDown() || held)
        return;
    held = true;
    byMouse = e.source.isMouse();
    if (onHold) onHold (true);
}

void KillButton::mouseUp (const MouseEvent&)
{
    release();
}

void KillButton::release()
{
    if (! held)
        return;
    held = false;
    if (onHold) onHold (false);
}

//==============================================================================
// BootScreen
//==============================================================================
void BootScreen::setHousiLogo (Drawable* d)
{
    housiLogo = d;
    housiInk = {};
    if (d == nullptr || d->getDrawableBounds().isEmpty())
        return;

    const auto all = d->getDrawableBounds();
    const float scale = 1200.0f / all.getWidth();
    Image img (Image::ARGB, 1200, jmax (1, roundToInt (all.getHeight() * scale)), true, SoftwareImageType());
    {
        Graphics g (img);
        d->draw (g, 1.0f, AffineTransform::translation (-all.getX(), -all.getY()).scaled (scale));
    }
    const Image::BitmapData px (img, Image::BitmapData::readOnly);
    int x0 = img.getWidth(), y0 = img.getHeight(), x1 = -1, y1 = -1;
    for (int y = 0; y < img.getHeight(); ++y)
        for (int x = 0; x < img.getWidth(); ++x)
            if (px.getPixelColour (x, y).getAlpha() > 40)
            {
                x0 = jmin (x0, x);  x1 = jmax (x1, x);
                y0 = jmin (y0, y);  y1 = jmax (y1, y);
            }
    housiInk = x1 < 0 ? all : Rectangle<float> ((float) x0, (float) y0, (float) (x1 - x0 + 1), (float) (y1 - y0 + 1)) / scale + all.getPosition();
}

void BootScreen::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    auto ease = [] (double x) { const double c = jlimit (0.0, 1.0, x); return (float) (c * c * (3.0 - 2.0 * c)); };
    const double t = time;
    const float cover = t < 0.0 ? dark : 1.0f - ease ((t - (length - 0.5)) / 0.5);   // am Schluss erscheint die Anzeige
    if (cover <= 0.0f)
        return;

    g.beginTransparencyLayer (cover);

    // Dunkles Glas
    g.setGradientFill (ColourGradient (Colour (0xff0b0f16), 0.0f, r.getY(), Colour (0xff040508), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 11.0f);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (r.reduced (0.5f), 11.0f, 1.0f);

    ColourGradient rb (Colour (0xffff3d6e), r.getCentreX() - 290.0f, 0.0f, Colour (0xffa85cff), r.getCentreX() + 290.0f, 0.0f, false);
    rb.addColour (0.25, Colour (0xffffb02e));
    rb.addColour (0.50, Colour (0xff3ddc84));
    rb.addColour (0.75, Colour (0xff2fc4ff));

    // 1. Schriftzug: Lamellen öffnen sich wie ein Verschluss, dann läuft ein Lichtstreifen darüber
    if (t >= 0.0 && t < 2.35 && logo != nullptr && ! logo->isEmpty())
    {
        const float alpha = 1.0f - ease ((t - 2.0) / 0.35);
        const auto area = Rectangle<float> (580.0f, 90.0f).withCentre ({ r.getCentreX(), r.getCentreY() - 14.0f });
        auto p = *logo;
        p.applyTransform (p.getTransformToScaleToFit (area, true, Justification::centred));
        const auto b = p.getBounds();

        Graphics::ScopedSaveState state (g);
        {
            // weicher Schein, flach gezogen
            Graphics::ScopedSaveState flat (g);
            g.addTransform (AffineTransform::scale (1.0f, 0.36f, b.getCentreX(), b.getCentreY()));
            const float rad = 460.0f;
            ColourGradient halo (Colour (0xff2fc4ff).withAlpha (0.20f * alpha * ease (t / 0.8)), b.getCentreX(), b.getCentreY(),
                                 Colour (0x002fc4ff), b.getCentreX() + rad, b.getCentreY(), true);
            halo.addColour (0.5, Colour (0xff2fc4ff).withAlpha (0.07f * alpha * ease (t / 0.8)));
            g.setGradientFill (halo);
            g.fillEllipse (Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (b.getCentre()));
        }

        constexpr int slats = 9;
        Path open;
        for (int i = 0; i < slats; ++i)
        {
            const float h = b.getHeight() / (float) slats, part = ease ((t - 0.15 - 0.07 * (double) i) / 0.45);
            if (part > 0.0f)
                open.addRectangle (b.getX() - 2.0f, b.getY() + h * (float) i + h * (1.0f - part) * 0.5f, b.getWidth() + 4.0f, h * part + (part >= 1.0f ? 0.6f : 0.0f));
        }
        {
            Graphics::ScopedSaveState clip (g);
            if (g.reduceClipRegion (open))
            {
                g.setOpacity (1.0f);
                auto fill = FillType (rb);
                fill.setOpacity (alpha);
                g.setFillType (fill);
                g.fillPath (p);
            }
        }
        const float x = b.getX() - 120.0f + (b.getWidth() + 240.0f) * ease ((t - 1.15) / 0.7);
        if (t > 1.15 && t < 1.85)
        {
            ColourGradient beam (Colours::transparentWhite, x - 45.0f, 0.0f, Colours::transparentWhite, x + 45.0f, 20.0f, false);
            beam.addColour (0.5, Colours::white.withAlpha (0.85f));
            g.setGradientFill (beam);
            g.fillPath (p);
        }

        // Schrittkette darunter, im Takt des LED-Tests
        constexpr int steps = 16;
        for (int i = 0; i < steps; ++i)
        {
            const float w = 22.0f, gap = 8.0f, x0 = r.getCentreX() - (w * (float) steps + gap * (float) (steps - 1)) * 0.5f;
            const auto cell = Rectangle<float> (x0 + (float) i * (w + gap), b.getBottom() + 42.0f, w, 7.0f);
            const bool lit = t > 0.15 + 0.075 * (double) i;
            const Colour c = rb.getColourAtPosition ((double) i / (double) (steps - 1));
            if (lit)
                Design::softGlow (g, cell, 2.0f, c, 4.0f, 0.5f * alpha);
            g.setColour (lit ? c.withAlpha (alpha) : Colours::white.withAlpha (0.07f * alpha));
            g.fillRoundedRectangle (cell, 2.0f);
        }
    }

    // 2. made by + Housi-Logo
    // Beide zusammen genau in der Mitte des Bildschirms, gemessen am sichtbaren Umriss
    if (t >= 2.3 && housiLogo != nullptr && ! housiInk.isEmpty())
    {
        GlyphArrangement ga;
        ga.addLineOfText (UIFont::get (24.0f, UIFont::Medium), "made by", 0.0f, 0.0f);
        Path text;
        ga.createPath (text);
        const auto tb = text.getBounds();

        constexpr float gap = 30.0f;
        const float scale = jmin (r.getWidth() * 0.52f / housiInk.getWidth(), (r.getHeight() - tb.getHeight() - gap - 70.0f) / housiInk.getHeight());
        const float logoH = housiInk.getHeight() * scale;
        const float top = r.getCentreY() - (tb.getHeight() + gap + logoH) * 0.5f;

        g.setColour (Colour (0xff9aa3b2).withAlpha (ease ((t - 2.35) / 0.35)));
        g.fillPath (text, AffineTransform::translation (r.getCentreX() - tb.getCentreX(), top - tb.getY()));

        const float in = ease ((t - 2.6) / 0.5);
        housiLogo->draw (g, in, AffineTransform::translation (-housiInk.getCentreX(), -housiInk.getY()).scaled (scale)
                                    .translated (r.getCentreX(), top + tb.getHeight() + gap + 10.0f * (1.0f - in)));
    }

    g.endTransparencyLayer();
}

//==============================================================================
// WrenchButton
//==============================================================================
void WrenchButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    getLookAndFeel().drawButtonBackground (g, *this, Colour(), highlighted, down);

    const auto c = getLocalBounds().toFloat().getCentre();
    const auto col = Colour (0xffeef1f6).withAlpha (highlighted ? 1.0f : 0.85f);
    const auto tf = AffineTransform::rotation (-MathConstants<float>::pi * 0.25f).translated (c.x, c.y);

    // Ring-Maulschlüssel (schräg): links Ring, Mitte Griff, rechts offenes Maul
    Path handle;
    handle.addRoundedRectangle (-6.5f, -1.7f, 13.0f, 3.4f, 1.6f);

    Path ring;
    ring.addEllipse (-12.6f, -3.6f, 7.2f, 7.2f);

    Path jaw;
    jaw.addCentredArc (9.0f, 0.0f, 3.8f, 3.8f, 0.0f,
                       MathConstants<float>::halfPi + 0.75f,
                       MathConstants<float>::halfPi + MathConstants<float>::twoPi - 0.75f, true);

    g.setColour (col);
    g.fillPath (handle, tf);
    g.strokePath (ring, PathStrokeType (2.3f), tf);
    g.strokePath (jaw, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded), tf);
}

//==============================================================================
// SettingsPanel
//==============================================================================
SettingsPanel::SettingsPanel()
{
    addAndMakeVisible (closeButton);
    styleScreenButton (closeButton);
    closeButton.setButtonText (de ("\xc3\x97"));
    closeButton.onClick = [this] { setVisible (false); };

    auto radio = [this] (TextButton& b, int group)
    {
        styleScreenButton (b);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (group, dontSendNotification);
        addChildComponent (b);
    };

    radio (themeAuto, 1); radio (themeLight, 1); radio (themeDark, 1);
    radio (langDE, 2);    radio (langEN, 2);
    radio (winFull, 3);   radio (winWindow, 3);
    radio (curHand, 4);   radio (curHandMiddle, 4);   radio (curCross, 4);  radio (curStd, 4);

    radio (lookCarbon, 5); radio (lookBoard, 5);
    radio (knobLedOn, 6);  radio (knobLedOff, 6);
    radio (faderLedOn, 7); radio (faderLedOff, 7);
    radio (infoOn, 8);     radio (infoOff, 8);
    for (auto* b : { &infoOn, &infoOff })
        b->onClick = [this] { if (onInfo && isInfoOn && isInfoOn() != infoOn.getToggleState()) onInfo (infoOn.getToggleState()); };
    for (auto* b : { &lookCarbon, &lookBoard, &knobLedOn, &knobLedOff, &faderLedOn, &faderLedOff })
        b->onClick = [this]
        {
            Design::State s;
            s.id       = lookBoard.getToggleState() ? Design::Board : Design::Carbon;
            s.knobLed  = knobLedOn.getToggleState();
            s.faderLed = faderLedOn.getToggleState();
            const auto& now = Design::state();
            if (onDesign && (s.id != now.id || s.knobLed != now.knobLed || s.faderLed != now.faderLed))
                onDesign (s);
        };

    themeAuto.onClick  = [this] { if (themeAuto.getToggleState()  && onTheme) onTheme (Theme::Auto); };
    themeLight.onClick = [this] { if (themeLight.getToggleState() && onTheme) onTheme (Theme::Light); };
    themeDark.onClick  = [this] { if (themeDark.getToggleState()  && onTheme) onTheme (Theme::Dark); };
    langDE.onClick     = [this] { if (langDE.getToggleState() && Lang::current() != Lang::DE && onLanguage) onLanguage (Lang::DE); };
    langEN.onClick     = [this] { if (langEN.getToggleState() && Lang::current() != Lang::EN && onLanguage) onLanguage (Lang::EN); };
    winFull.onClick    = [this] { if (winFull.getToggleState()   && onFullscreen) onFullscreen (true);  refresh(); };
    winWindow.onClick  = [this] { if (winWindow.getToggleState() && onFullscreen) onFullscreen (false); refresh(); };
    curHand.onClick    = [this] { if (curHand.getToggleState()  && onCursorMode) onCursorMode (CursorTheme::Hand); };
    curHandMiddle.onClick = [this] { if (curHandMiddle.getToggleState() && onCursorMode) onCursorMode (CursorTheme::HandMiddle); };
    curCross.onClick   = [this] { if (curCross.getToggleState() && onCursorMode) onCursorMode (CursorTheme::Crosshair); };
    curStd.onClick     = [this] { if (curStd.getToggleState()   && onCursorMode) onCursorMode (CursorTheme::Standard); };

    for (auto* b : { &audioOpen, &audioRelease, &resetButton, &updAuto, &updNow })
    {
        styleScreenButton (*b, b == &audioRelease);
        addChildComponent (*b);
    }
    updAuto.setClickingTogglesState (true);
    updAuto.onClick = [this] { if (onAutoUpdate) onAutoUpdate (updAuto.getToggleState()); refresh(); };
    updNow.onClick  = [this] { if (onCheckUpdates) onCheckUpdates(); };
    resetButton.getProperties().set ("danger", true);
    audioOpen.onClick    = [this] { if (onAudioSettings) onAudioSettings(); };
    audioRelease.onClick = [this] { if (onReleaseAudio) onReleaseAudio(); refresh(); };
    resetButton.onClick  = [this] { if (onReset) onReset(); };

    styleScreenButton (supportButton, true);
    supportButton.onClick = [this] { setVisible (false); if (onSupport) onSupport(); };
    addAndMakeVisible (supportButton);

    zoomBox.onChange = [this]
    {
        const int id = zoomBox.getSelectedId();
        if (id == fitZoomId)        { if (onFitZoom) onFitZoom(); }
        else if (id > 0 && onZoom)  onZoom (zoomValues[id - 1]);
    };
    addChildComponent (zoomBox);
}

void SettingsPanel::open()
{
    themeAuto.setButtonText  (Lang::t ("Auto (wie Windows)", "Auto (follow Windows)"));
    themeLight.setButtonText (Lang::t ("Hell", "Light"));
    themeDark.setButtonText  (Lang::t ("Dunkel", "Dark"));
    lookCarbon.setButtonText ("Carbon");
    lookBoard.setButtonText  (Lang::t ("Leiterplatte", "Circuit board"));
    for (auto* b : { &knobLedOn, &faderLedOn, &infoOn })    b->setButtonText (Lang::t ("Ein", "On"));
    for (auto* b : { &knobLedOff, &faderLedOff, &infoOff }) b->setButtonText (Lang::t ("Aus", "Off"));
    langDE.setButtonText     ("Deutsch");
    langEN.setButtonText     ("English");
    winFull.setButtonText    (Lang::t ("Vollbild", "Fullscreen"));
    winWindow.setButtonText  (Lang::t ("Fenstermodus", "Window mode"));
    audioOpen.setButtonText  (Lang::t ("Audio-Einstellungen \xc3\xb6" "ffnen", "Open audio settings"));
    audioRelease.setButtonText (Lang::t ("Ton freigeben", "Enable audio"));
    resetButton.setButtonText  (Lang::t ("Auf Standardwerte zur\xc3\xbc" "cksetzen", "Reset to defaults"));
    updAuto.setButtonText (Lang::t ("Beim Start automatisch suchen", "Check automatically on start"));
    curHand.setButtonText  (Lang::t ("Zeigefinger", "Index finger"));
    curHandMiddle.setButtonText (Lang::t ("Mittelfinger", "Middle finger"));
    curCross.setButtonText (Lang::t ("Fadenkreuz", "Crosshair"));
    curStd.setButtonText   (Lang::t ("Standard", "Default"));
    supportButton.setButtonText (Lang::t ("Support & Social Media", "Support & social media"));
    updNow.setButtonText  (Lang::t ("Jetzt nach Updates suchen", "Check for updates now"));

    const float current = zoomBox.getSelectedId() > 0 && zoomBox.getSelectedId() != fitZoomId
                              ? zoomValues[zoomBox.getSelectedId() - 1] : -1.0f;
    const String currentText = zoomBox.getText();
    zoomBox.clear (dontSendNotification);
    for (int i = 0; i < numZoomValues; ++i)
        zoomBox.addItem ("Zoom " + String (roundToInt (zoomValues[i] * 100.0f)) + " %", i + 1);
    zoomBox.addSeparator();
    zoomBox.addItem (Lang::t ("Ins Fenster einpassen", "Fit to window"), fitZoomId);
    if (current > 0.0f) setZoomDisplay (current);
    else                zoomBox.setText (currentText, dontSendNotification);

    refresh();
    setVisible (true);
    toFront (true);
    resized();
    repaint();
}

void SettingsPanel::setZoomDisplay (float z)
{
    for (int i = 0; i < numZoomValues; ++i)
        if (std::abs (zoomValues[i] - z) < 0.005f)
        {
            zoomBox.setSelectedId (i + 1, dontSendNotification);
            return;
        }
    zoomBox.setText ("Zoom " + String (roundToInt (z * 100.0f)) + " %", dontSendNotification);
}

void SettingsPanel::refresh()
{
    const auto m = Theme::mode();
    themeAuto.setToggleState  (m == Theme::Auto,  dontSendNotification);
    themeLight.setToggleState (m == Theme::Light, dontSendNotification);
    themeDark.setToggleState  (m == Theme::Dark,  dontSendNotification);
    for (auto* b : { &themeAuto, &themeLight, &themeDark })
        b->setEnabled (! Design::isBoard());   // die Leiterplatte ist immer dunkel
    const auto& look = Design::state();
    lookCarbon.setToggleState  (look.id == Design::Carbon, dontSendNotification);
    lookBoard.setToggleState   (look.id == Design::Board,  dontSendNotification);
    knobLedOn.setToggleState   (look.knobLed,    dontSendNotification);
    knobLedOff.setToggleState  (! look.knobLed,  dontSendNotification);
    faderLedOn.setToggleState  (look.faderLed,   dontSendNotification);
    faderLedOff.setToggleState (! look.faderLed, dontSendNotification);
    langDE.setToggleState (Lang::current() == Lang::DE, dontSendNotification);
    langEN.setToggleState (Lang::current() == Lang::EN, dontSendNotification);

    const bool full = isFullscreen ? isFullscreen() : false;
    winFull.setToggleState (full, dontSendNotification);
    winWindow.setToggleState (! full, dontSendNotification);
    winFull.setEnabled (standalone);
    winWindow.setEnabled (standalone);

    audioRelease.setEnabled (isMuted ? isMuted() : false);
    updAuto.setToggleState (isAutoUpdate ? isAutoUpdate() : false, dontSendNotification);
    const auto cm = CursorTheme::mode();
    curHand.setToggleState  (cm == CursorTheme::Hand,      dontSendNotification);
    curHandMiddle.setToggleState (cm == CursorTheme::HandMiddle, dontSendNotification);
    curCross.setToggleState (cm == CursorTheme::Crosshair, dontSendNotification);
    curStd.setToggleState   (cm == CursorTheme::Standard,  dontSendNotification);
    const bool infosShown = isInfoOn ? isInfoOn() : true;
    infoOn.setToggleState  (infosShown,   dontSendNotification);
    infoOff.setToggleState (! infosShown, dontSendNotification);
    repaint();
}

int SettingsPanel::bodyHeight (int section) const
{
    switch (section)
    {
        case Appearance: return Design::isBoard() ? 76 : 52;
        case Look:       return 3 * 43 + 9;
        case Language:   return 76;
        case Window:     return 118;
        case Audio:      return 76;
        case Updates:    return 76;
        case Cursor:     return 76 + 43;
        case Reset:      return 70;
        default:         return 0;
    }
}

Rectangle<int> SettingsPanel::cardBounds() const
{
    int h = 22 + 40 + 10 + 20 + 54;   // + Support-Zeile unten
    for (int i = 0; i < NumSections; ++i)
        if (sectionVisible (i))
            h += 46 + (openSection[i] ? bodyHeight (i) : 0);
    return getLocalBounds().withSizeKeepingCentre (600, jmin (h, getHeight() - 30));
}

void SettingsPanel::ensureFits (int keepOpen)
{
    // Wird es zu hoch, andere Bereiche zuklappen (wie ein Akkordeon)
    auto fits = [this]
    {
        int h = 22 + 40 + 10 + 20 + 54;
        for (int i = 0; i < NumSections; ++i)
            if (sectionVisible (i))
                h += 46 + (openSection[i] ? bodyHeight (i) : 0);
        return h <= getHeight() - 30;
    };

    for (int i = 0; i < NumSections && ! fits(); ++i)
        if (i != keepOpen)
            openSection[i] = false;
}

void SettingsPanel::mouseDown (const MouseEvent& e)
{
    const auto p = e.getPosition();
    if (! cardBounds().contains (p))
    {
        setVisible (false);
        return;
    }

    const int i = headerAt (p);
    if (i < 0)
        return;

    openSection[i] = ! openSection[i];
    if (openSection[i])
        ensureFits (i);
    resized();
    repaint();
}

int SettingsPanel::headerAt (Point<int> p) const
{
    for (int i = 0; i < NumSections; ++i)
        if (sectionVisible (i) && headerRect[i].contains (p))
            return i;
    return -1;
}

CursorTheme::Zone SettingsPanel::zoneAt (Point<int> p) const
{
    return headerAt (p) >= 0 ? CursorTheme::Zone::Button : CursorTheme::Zone::None;
}

void SettingsPanel::resized()
{
    const auto c = cardBounds();
    closeButton.setBounds (c.getRight() - 50, c.getY() + 18, 30, 30);

    auto r = c.reduced (24, 22);
    r.removeFromTop (40 + 10);

    // Support-Taste ganz unten
    supportButton.setBounds (r.removeFromBottom (38).removeFromLeft (220));
    r.removeFromBottom (16);

    for (auto* comp : { (Component*) &themeAuto, (Component*) &themeLight, (Component*) &themeDark,
                        (Component*) &lookCarbon, (Component*) &lookBoard, (Component*) &knobLedOn, (Component*) &knobLedOff,
                        (Component*) &faderLedOn, (Component*) &faderLedOff,
                        (Component*) &langDE, (Component*) &langEN, (Component*) &winFull, (Component*) &winWindow,
                        (Component*) &zoomBox, (Component*) &audioOpen, (Component*) &audioRelease, (Component*) &resetButton,
                        (Component*) &updAuto, (Component*) &updNow,
                        (Component*) &curHand, (Component*) &curHandMiddle, (Component*) &curCross, (Component*) &curStd,
                        (Component*) &infoOn, (Component*) &infoOff })
        comp->setVisible (false);

    auto row3 = [] (Rectangle<int> row, std::initializer_list<Component*> items)
    {
        const int n = (int) items.size();
        const int gap = 8;
        const int w = (row.getWidth() - gap * (n - 1)) / n;
        for (auto* item : items)
        {
            item->setBounds (row.removeFromLeft (w));
            item->setVisible (true);
            row.removeFromLeft (gap);
        }
    };

    for (int i = 0; i < NumSections; ++i)
    {
        headerRect[i] = {};
        bodyRect[i] = {};
        if (! sectionVisible (i))
            continue;

        headerRect[i] = r.removeFromTop (46);
        if (! openSection[i])
            continue;

        bodyRect[i] = r.removeFromTop (bodyHeight (i));
        auto b = bodyRect[i].withTrimmedTop (4);

        switch (i)
        {
            case Appearance: row3 (b.removeFromTop (40), { &themeAuto, &themeLight, &themeDark }); break;
            case Look:
            {
                TextButton* pairs[3][2] = { { &lookCarbon, &lookBoard }, { &knobLedOn, &knobLedOff }, { &faderLedOn, &faderLedOff } };
                for (int k = 0; k < 3; ++k)
                {
                    lookRow[k] = b.removeFromTop (43);
                    row3 (lookRow[k].withTrimmedLeft (lookRow[k].getWidth() - 290).reduced (0, 4), { pairs[k][0], pairs[k][1] });
                }
                break;
            }
            case Language:   row3 (b.removeFromTop (40), { &langDE, &langEN }); break;
            case Window:
                row3 (b.removeFromTop (40), { &winFull, &winWindow });
                b.removeFromTop (8);
                row3 (b.removeFromTop (36).withWidth (220), { &zoomBox });
                break;
            case Audio:      row3 (b.removeFromTop (40), { &audioOpen, &audioRelease }); break;
            case Updates:    row3 (b.removeFromTop (40), { &updAuto, &updNow }); break;
            case Cursor:
                row3 (b.removeFromTop (40), { &curHand, &curHandMiddle, &curCross, &curStd });
                infoRow = b.removeFromBottom (43);
                row3 (infoRow.withTrimmedLeft (infoRow.getWidth() - 290).reduced (0, 4), { &infoOn, &infoOff });
                break;
            case Reset:      row3 (b.removeFromTop (40).withWidth (280), { &resetButton }); break;
            default: break;
        }
    }
}

void SettingsPanel::paint (Graphics& g)
{
    const auto& th = Theme::get();
    g.fillAll (Colour (0x730a0a0f));

    const auto c = cardBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (c.translated (0.0f, 10.0f).expanded (6.0f), 20.0f);
    g.setColour (th.modalBg);
    g.fillRoundedRectangle (c, 16.0f);
    g.setColour (th.modalLine);
    g.drawRoundedRectangle (c.reduced (0.5f), 16.0f, 1.0f);

    auto r = cardBounds().reduced (24, 22);
    g.setColour (th.text);
    g.setFont (UIFont::get (19.0f, UIFont::SemiBold));
    g.drawText (Lang::t ("Einstellungen", "Settings"), r.removeFromTop (28).withTrimmedRight (44), Justification::centredLeft);

    const char* titlesDE[NumSections] = { "Darstellung", "Theme", "Sprache", "Fenster", "Mauszeiger & Infofenster", "Audio", "Updates", "Zur\xc3\xbc" "cksetzen" };
    const char* titlesEN[NumSections] = { "Appearance", "Theme", "Language", "Window", "Mouse cursor & info window", "Audio", "Updates", "Reset" };

    for (int i = 0; i < NumSections; ++i)
    {
        if (! sectionVisible (i))
            continue;

        const auto h = headerRect[i];
        g.setColour (th.modalLine);
        g.drawHorizontalLine (h.getY(), (float) h.getX(), (float) h.getRight());

        g.setColour (th.text);
        g.setFont (UIFont::get (15.0f, UIFont::SemiBold));
        g.drawText (Lang::t (titlesDE[i], titlesEN[i]), h.withTrimmedRight (30), Justification::centredLeft);

        // Pfeil (auf/zu)
        const float ax = (float) h.getRight() - 12.0f, ay = (float) h.getCentreY();
        Path chev;
        if (openSection[i]) { chev.startNewSubPath (ax - 5.0f, ay - 2.5f); chev.lineTo (ax, ay + 2.5f); chev.lineTo (ax + 5.0f, ay - 2.5f); }
        else                { chev.startNewSubPath (ax - 2.5f, ay - 5.0f); chev.lineTo (ax + 2.5f, ay); chev.lineTo (ax - 2.5f, ay + 5.0f); }
        g.setColour (th.muted);
        g.strokePath (chev, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));

        if (! openSection[i])
            continue;

        // Hinweise unter den Tasten
        const auto b = bodyRect[i];
        g.setColour (th.muted);
        g.setFont (UIFont::get (12.5f));
        auto note = b.withTrimmedTop (b.getHeight() - 24);

        if (i == Look)
        {
            const String names[3] = { "Theme", Lang::t ("Potentiometer LED", "Knob LED"), "Tempo Fader LED" };
            g.setColour (th.text);
            g.setFont (UIFont::get (13.5f, UIFont::Medium));
            for (int k = 0; k < 3; ++k)
                g.drawText (names[k], lookRow[k].withTrimmedLeft (14), Justification::centredLeft);
        }
        else if (i == Appearance && Design::isBoard())
            g.drawText (Lang::t ("Das Theme Leiterplatte ist immer dunkel. Hell und Dunkel gelten f\xc3\xbc" "r Carbon.", "The circuit board theme is always dark. Light and dark apply to Carbon."),
                        note, Justification::centredLeft);

        if (i == Language)
            g.drawText (Lang::t ("Weitere Sprachen folgen in zuk\xc3\xbc" "nftigen Updates.", "More languages will follow in future updates."),
                        note, Justification::centredLeft);
        else if (i == Window)
            g.drawText (standalone ? Lang::t ("Zoom = Fenstergr\xc3\xb6" "sse.  F11 = Vollbild an/aus,  Esc = Fenstermodus",
                                              "Zoom = window size.  F11 = toggle fullscreen,  Esc = window mode")
                                   : Lang::t ("Vollbild nur in der Standalone-App \xe2\x80\x93 im Plugin bestimmt die DAW das Fenster.",
                                              "Fullscreen only in the standalone app \xe2\x80\x93 in the plugin the DAW controls the window."),
                        note, Justification::centredLeft);
        else if (i == Audio)
            g.drawText ((isMuted && isMuted()) ? Lang::t ("Der Ton ist zurzeit aus Sicherheitsgr\xc3\xbc" "nden stumm.", "Audio is currently muted for safety.")
                                               : Lang::t ("Der Ton ist freigegeben.", "Audio is enabled."),
                        note, Justification::centredLeft);
        else if (i == Cursor)
        {
            g.drawText (Lang::t ("Fadenkreuz: Beim Klicken erscheint ein Hitmarker \xe2\x80\x93 wie in einem Shooter.",
                                 "Crosshair: a hitmarker appears when you click \xe2\x80\x93 like in a shooter."),
                        b.withTrimmedTop (48).withHeight (24), Justification::centredLeft);
            g.setColour (th.text);
            g.setFont (UIFont::get (13.5f, UIFont::Medium));
            g.drawText (Lang::t ("Infofenster beim Dar\xc3\xbc" "berschweben", "Info window when hovering"), infoRow.withTrimmedLeft (14), Justification::centredLeft);
        }
        else if (i == Updates)
            g.drawText (updateStatus.isNotEmpty() ? updateStatus
                                                  : Lang::t ("Installiert: Version ", "Installed: version ") + String (HOUSI_VERSION) + " " + HOUSI_PHASE,
                        note, Justification::centredLeft);
        else if (i == Reset)
            g.drawText (Lang::t ("Mit Nachfrage. Eigene Presets bleiben erhalten.", "Asks first. Your own presets are kept."),
                        note, Justification::centredLeft);
    }
}

//==============================================================================
// ScreenDialog (Stagemate-Stil)
//==============================================================================
ScreenDialog::ScreenDialog()
{
    addChildComponent (editor);
    addAndMakeVisible (okButton);
    addAndMakeVisible (cancelButton);
    addAndMakeVisible (closeButton);
    styleScreenButton (okButton, true);
    styleScreenButton (cancelButton);
    styleScreenButton (closeButton);
    closeButton.setButtonText (de ("\xc3\x97"));

    editor.setFont (UIFont::get (15.0f));
    editor.setJustification (Justification::centredLeft);
    editor.setIndents (12, 0);
    editor.onReturnKey = [this] { finish (true); };
    editor.onEscapeKey = [this] { finish (false); };

    okButton.onClick     = [this] { finish (true); };
    cancelButton.onClick = [this] { finish (false); };
    closeButton.onClick  = [this] { finish (false); };
}

void ScreenDialog::open()
{
    cancelButton.setButtonText (Lang::t ("Abbrechen", "Cancel"));
    setVisible (true);
    toFront (true);
    resized();
    repaint();
}

void ScreenDialog::showInput (const String& t, const String& initial, Callback cb)
{
    title = t; message = {}; inputMode = true; callback = std::move (cb);
    editor.setVisible (true);
    editor.setText (initial, false);
    cancelButton.setVisible (true);
    open();
    editor.grabKeyboardFocus();
    editor.selectAll();
}

void ScreenDialog::showConfirm (const String& t, const String& m, Callback cb)
{
    title = t; message = m; inputMode = false; callback = std::move (cb);
    editor.setVisible (false);
    cancelButton.setVisible (true);
    open();
}


void ScreenDialog::finish (bool ok)
{
    auto cb = callback;
    const auto text = editor.getText().trim();
    callback = nullptr;
    setVisible (false);
    if (cb)
        cb (ok, text);
}

Rectangle<int> ScreenDialog::panelBounds() const
{
    return getLocalBounds().withSizeKeepingCentre (460, 214);
}

void ScreenDialog::paint (Graphics& g)
{
    const auto& th = Theme::get();
    g.fillAll (Colour (0x730a0a0f));

    const auto p = panelBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (p.translated (0.0f, 10.0f).expanded (6.0f), 20.0f);
    g.setColour (th.modalBg);
    g.fillRoundedRectangle (p, 16.0f);
    g.setColour (th.modalLine);
    g.drawRoundedRectangle (p.reduced (0.5f), 16.0f, 1.0f);

    auto inner = panelBounds().reduced (24, 22);
    g.setColour (th.text);
    g.setFont (UIFont::get (19.0f, UIFont::SemiBold));
    g.drawText (title, inner.removeFromTop (28).withTrimmedRight (40), Justification::centredLeft);

    if (! inputMode)
    {
        g.setColour (th.muted);
        g.setFont (UIFont::get (14.0f));
        g.drawFittedText (message, inner.withTrimmedTop (14).removeFromTop (60), Justification::topLeft, 3);
    }
}

void ScreenDialog::resized()
{
    const auto p = panelBounds();
    closeButton.setBounds (p.getRight() - 50, p.getY() + 18, 30, 30);

    auto inner = p.reduced (24, 22);
    inner.removeFromTop (42);
    if (inputMode)
        editor.setBounds (inner.removeFromTop (42));

    auto row = inner.removeFromBottom (40);
    okButton.setBounds (row.removeFromRight (110));
    row.removeFromRight (10);
    cancelButton.setBounds (row.removeFromRight (120));
}

//==============================================================================
// InfoPanel (Stagemate-Stil)
//==============================================================================
InfoPanel::InfoPanel()
{
    addAndMakeVisible (body);
    addAndMakeVisible (primary);
    addChildComponent (secondary);
    addAndMakeVisible (closeButton);
    styleScreenButton (primary, true);
    styleScreenButton (secondary);
    styleScreenButton (closeButton);
    closeButton.setButtonText (de ("\xc3\x97"));

    body.setMultiLine (true, true);
    body.setReadOnly (true);
    body.setScrollbarsShown (true);
    body.setCaretVisible (false);
    body.setPopupMenuEnabled (false);
    body.setFont (UIFont::get (14.0f));
    body.setIndents (4, 4);

    primary.onClick     = [this] { auto fn = primaryFn; close(); if (fn) fn(); };
    secondary.onClick   = [this] { if (secondaryFn) secondaryFn(); };
    closeButton.onClick = [this] { auto fn = closedFn; close(); if (fn) fn(); };
}

void InfoPanel::show (const String& t, const String& text, const String& primaryText, std::function<void()> onPrimary,
                      const String& secondaryText, std::function<void()> onSecondary, std::function<void()> onClosed)
{
    const auto& th = Theme::get();
    title = t;
    body.setColour (TextEditor::backgroundColourId, Colours::transparentBlack);
    body.setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    body.setColour (TextEditor::focusedOutlineColourId, Colours::transparentBlack);
    body.setColour (TextEditor::textColourId, th.text);
    body.setFont (UIFont::get (14.0f));
    body.setText (text, false);
    body.moveCaretToTop (false);

    primary.setButtonText (primaryText);
    primaryFn = std::move (onPrimary);
    secondary.setButtonText (secondaryText);
    secondary.setVisible (secondaryText.isNotEmpty());
    secondaryFn = std::move (onSecondary);
    closedFn = std::move (onClosed);

    setVisible (true);
    toFront (true);
    resized();
    repaint();
}

void InfoPanel::close()
{
    setVisible (false);
}

Rectangle<int> InfoPanel::cardBounds() const
{
    return getLocalBounds().withSizeKeepingCentre (640, 500);
}

void InfoPanel::resized()
{
    const auto c = cardBounds();
    closeButton.setBounds (c.getRight() - 50, c.getY() + 18, 30, 30);

    auto r = c.reduced (24, 22);
    r.removeFromTop (44);
    auto row = r.removeFromBottom (40);
    r.removeFromBottom (14);
    body.setBounds (r);

    const int pw = jmax (130, (int) GlyphArrangement::getStringWidth (UIFont::get (13.0f, UIFont::SemiBold), primary.getButtonText()) + 30);
    primary.setBounds (row.removeFromRight (pw));
    row.removeFromRight (10);
    if (secondary.isVisible())
    {
        const int sw = jmax (130, (int) GlyphArrangement::getStringWidth (UIFont::get (13.0f, UIFont::SemiBold), secondary.getButtonText()) + 30);
        secondary.setBounds (row.removeFromRight (sw));
    }
}

void InfoPanel::paint (Graphics& g)
{
    const auto& th = Theme::get();
    g.fillAll (Colour (0x8c0a0a0f));

    const auto c = cardBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (c.translated (0.0f, 10.0f).expanded (6.0f), 20.0f);
    g.setColour (th.modalBg);
    g.fillRoundedRectangle (c, 16.0f);
    g.setColour (th.modalLine);
    g.drawRoundedRectangle (c.reduced (0.5f), 16.0f, 1.0f);

    auto r = cardBounds().reduced (24, 22);
    g.setColour (th.text);
    g.setFont (UIFont::get (19.0f, UIFont::SemiBold));
    g.drawText (title, r.removeFromTop (28).withTrimmedRight (44), Justification::centredLeft);
    g.setColour (th.modalLine);
    g.drawHorizontalLine (r.getY() + 8, (float) r.getX(), (float) r.getRight());
}

//==============================================================================
// DownloadPanel (Ladefenster f\xc3\xbcr Updates)
//==============================================================================
DownloadPanel::DownloadPanel()
{
    styleScreenButton (cancelButton);
    cancelButton.onClick = [this] { if (onCancel) onCancel(); };
    addAndMakeVisible (cancelButton);
}

void DownloadPanel::open (const String& v)
{
    version = v;
    bytesDone = bytesTotal = 0;
    cancelButton.setButtonText (Lang::t ("Abbrechen", "Cancel"));
    setVisible (true);
    toFront (true);
    resized();
    repaint();
}

void DownloadPanel::setProgress (int64 done, int64 total)
{
    bytesDone = done;
    bytesTotal = total;
    repaint();
}

Rectangle<int> DownloadPanel::cardBounds() const
{
    return getLocalBounds().withSizeKeepingCentre (jmin (560, getWidth() - 40), 230);
}

void DownloadPanel::resized()
{
    const auto c = cardBounds().reduced (24, 22);
    cancelButton.setBounds (c.getRight() - 130, c.getBottom() - 38, 130, 38);
}

void DownloadPanel::paint (Graphics& g)
{
    const auto& th = Theme::get();
    g.fillAll (Colour (0x8c0a0a0f));

    const auto c = cardBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (c.translated (0.0f, 10.0f).expanded (6.0f), 20.0f);
    g.setColour (th.modalBg);
    g.fillRoundedRectangle (c, 16.0f);
    g.setColour (th.modalLine);
    g.drawRoundedRectangle (c.reduced (0.5f), 16.0f, 1.0f);

    auto r = cardBounds().reduced (24, 22);
    g.setColour (th.text);
    g.setFont (UIFont::get (19.0f, UIFont::SemiBold));
    g.drawText (Lang::t ("Update wird geladen  \xc2\xb7  ", "Downloading update  \xc2\xb7  ") + version, r.removeFromTop (28), Justification::centredLeft);
    r.removeFromTop (18);

    // Fortschrittsbalken
    const float frac = bytesTotal > 0 ? jlimit (0.0f, 1.0f, (float) ((double) bytesDone / (double) bytesTotal)) : 0.0f;
    auto bar = r.removeFromTop (22).toFloat();
    g.setColour (th.modalSurface2);
    g.fillRoundedRectangle (bar, 11.0f);
    if (frac > 0.0f)
    {
        auto fill = bar.withWidth (jmax (22.0f, bar.getWidth() * frac));
        g.setGradientFill (ColourGradient (ConsoleColours::green.darker (0.2f), fill.getX(), 0, ConsoleColours::green.brighter (0.2f), fill.getRight(), 0, false));
        g.fillRoundedRectangle (fill, 11.0f);
    }
    g.setColour (th.modalLine);
    g.drawRoundedRectangle (bar, 11.0f, 1.0f);

    r.removeFromTop (12);
    auto mb = [] (int64 b) { return String ((double) b / (1024.0 * 1024.0), 1) + " MB"; };
    g.setColour (th.muted);
    g.setFont (UIFont::get (13.5f, UIFont::Medium));
    const auto line = bytesTotal > 0 ? String (roundToInt (frac * 100.0f)) + " %   (" + mb (bytesDone) + " / " + mb (bytesTotal) + ")"
                                     : Lang::t ("Verbinde mit GitHub \xe2\x80\xa6", "Connecting to GitHub \xe2\x80\xa6");
    g.drawText (line, r.removeFromTop (20), Justification::centredLeft);
    r.removeFromTop (6);
    g.drawText (Lang::t ("Bitte warten \xe2\x80\x93 danach kannst du die Installation best\xc3\xa4tigen.",
                         "Please wait \xe2\x80\x93 afterwards you can confirm the installation."),
                r.removeFromTop (20), Justification::centredLeft);
}

//==============================================================================
// TipsPanel (Stagemate-Stil)
//==============================================================================
namespace
{
    struct Entry { const char* titleDE; const char* textDE; const char* titleEN; const char* textEN; };
    struct Category { const char* icon; const char* nameDE; const char* nameEN; std::vector<Entry> entries; };

    const std::vector<Category>& manual()
    {
        static const std::vector<Category> m {
            { "1", "Erste Schritte", "Getting started", {
                { "Was ist Shuttered?",
                  "Ein rhythmisches Gate: Das Signal wird abwechselnd durchgelassen (SOUND) und stummgeschaltet (MUTE). L\xc3\xa4nge, Attack und Release beider Phasen sind frei einstellbar.",
                  "What is Shuttered?",
                  "A rhythmic gate: the signal is alternately passed (SOUND) and muted (MUTE). Length, attack and release of both phases can be set freely." },
                { "Plugin in Reaper",
                  "Shuttered als VST3 auf eine Spur legen. Mit DAW SYNC folgt es dem Projekttempo und Play, Pause, Stop und Record sind mit Reaper gekoppelt.",
                  "Plugin in Reaper",
                  "Insert Shuttered as VST3 on a track. With DAW SYNC it follows the project tempo and play, pause, stop and record are coupled with Reaper." },
                { "Standalone-App",
                  "Beim ersten Start ist der Ton zur Sicherheit stumm. Zuerst unter Einstellungen > Audio die Ein- und Ausg\xc3\xa4nge w\xc3\xa4hlen, dann den Ton freigeben. DAW SYNC ist in der App gesperrt \xe2\x80\x93 f\xc3\xbcr Tempo-Sync BPM SYNC verwenden.",
                  "Standalone app",
                  "On first start the audio is muted for safety. First choose inputs and outputs under Settings > Audio, then enable audio. DAW SYNC is locked in the app \xe2\x80\x93 use BPM SYNC for tempo sync." },
                { "Weitergeben & Haftung",
                  "Shuttered ist kostenlos und darf gerne weitergegeben werden. Die Nutzung erfolgt auf eigene Gefahr \xe2\x80\x93 immer mit leiser Lautst\xc3\xa4rke beginnen. F\xc3\xbcr Dateien, die nicht direkt von Housi oder \xc3\xbc" "ber die offiziellen Links kommen (github.com/housi666/Shuttered, @housi_666), wird keine Verantwortung \xc3\xbc" "bernommen.",
                  "Sharing & liability",
                  "Shuttered is free and may be shared. Use at your own risk \xe2\x80\x93 always start at a low volume. No responsibility is accepted for files that do not come directly from Housi or via the official links (github.com/housi666/Shuttered, @housi_666)." },
                { "Hinweise beim Start",
                  "Beim Start erscheinen einmalig der Willkommens-Hinweis zur fertigen Version und der wichtige Hinweis, bei neuen Versionen der Changelog, in der App der Ton-Hinweis und der Hinweis, wo diese Anleitung ist (bis \xc2\xabNie wieder anzeigen\xc2\xbb).",
                  "Notices on start",
                  "On start you see the welcome notice for the finished version and the important notice once, the changelog for new versions, the audio notice in the app and the notice where this manual is (until \"Don't show again\")." } } },

            { "2", "Bedienung", "Controls", {
                { "Drehregler",
                  "Packen und um die Mitte drehen: der Strich zeigt immer zur Maus. Mit Shift oder Ctrl geht es zehnmal feiner. Doppelklick setzt den Standardwert. Den Wert unter dem Regler anklicken, um eine Zahl einzutippen.",
                  "Knobs",
                  "Grab and turn around the centre: the line always points to the mouse. Hold Shift or Ctrl for ten times finer steps. Double-click sets the default value. Click the value below the knob to type a number." },
                { "Feine Schritte",
                  "IN und OUT gehen in Schritten von 0.1 dB, VOLUME 1 %, L\xc3\xa4nge 1 ms, Attack und Release 0.1 ms. L\xc3\x84NGE SYNC springt von Notenwert zu Notenwert. Zum genauen Treffen beim Drehen Shift oder Ctrl halten oder die Zahl eintippen.",
                  "Steps",
                  "IN and OUT move in steps of 0.1 dB, VOLUME 1 %, length 1 ms, attack and release 0.1 ms. LENGTH SYNC jumps from note value to note value. To hit a value exactly hold Shift or Ctrl while turning, or type the number." },
                { "Farben der LEDs",
                  "Rot = Pegel (IN, OUT, VOLUME), Gr\xc3\xbcn = aktive L\xc3\xa4nge, Violett = Attack und Release, Gelb = ge\xc3\xa4ndert seit dem letzten Speichern.",
                  "LED colours",
                  "Red = level (IN, OUT, VOLUME), green = active length, violet = attack and release, yellow = changed since the last save." },
                { "Powerbutton",
                  "Unten rechts im Bereich MODE: gr\xc3\xbcn = ein, rot = aus. Jeder Klick schaltet um. Bei Aus l\xc3\xa4uft der Ton unver\xc3\xa4ndert durch, Anzeigen und LEDs sind dunkel und die Regler gesperrt. Beim Einschalten l\xc3\xa4uft ein LED-Test mit Animation, der Shutter wirkt dabei schon. Der Zustand wird im Projekt gespeichert, nicht im Preset.",
                  "Power button",
                  "Bottom right in the MODE section: green = on, red = off. Every click switches. When off the sound passes unchanged, displays and LEDs are dark and the controls are locked. Switching on runs an LED test with an animation, the shutter already works during it. The state is stored in the project, not in presets." },
                { "KILL",
                  "Links neben dem Powerbutton. Solange du dr\xc3\xbc" "ckst, l\xc3\xa4uft der Ton ohne Shutter durch und der Powerbutton leuchtet violett. Beim Loslassen wirkt der Shutter sofort wieder im Takt. In Reaper automatisierbar \xc3\xbc" "ber den Parameter \xc2\xabKill\xc2\xbb (1 = gedr\xc3\xbc" "ckt, 0 = losgelassen). Zum Aufnehmen der Taste die H\xc3\xbcllkurve scharf schalten und die Spur auf Touch, Latch oder Write stellen. Bei Trim/Read spielt Reaper die H\xc3\xbcllkurve nur ab.",
                  "KILL",
                  "To the left of the power button. While you hold it, the sound passes without the shutter and the power button glows violet. When released the shutter works again at once and in time. Can be automated in Reaper with the parameter \"Kill\" (1 = pressed, 0 = released). To record the button, arm the envelope and set the track to Touch, Latch or Write. In Trim/Read Reaper only plays the envelope." } } },

            { "3", "Sound & Mute", "Sound & Mute", {
                { "L\xc3\xa4nge",
                  "L\xc3\x84NGE bestimmt, wie lange die Phase dauert \xe2\x80\x93 in Millisekunden, oder mit Sync als Notenwert (L\xc3\x84NGE SYNC).",
                  "Length",
                  "LENGTH sets how long the phase lasts \xe2\x80\x93 in milliseconds, or with sync as a note value (LENGTH SYNC)." },
                { "Attack & Release",
                  "In SOUND blendet Attack den Ton am Anfang ein und Release am Ende aus. In MUTE blendet Attack am Anfang aus und Release am Ende wieder ein. In Millisekunden.",
                  "Attack & release",
                  "In SOUND attack fades in at the start and release fades out at the end. In MUTE attack fades out at the start and release fades back in at the end. In milliseconds." },
                { "Kurven",
                  "Unter Attack und Release die Kurvenform w\xc3\xa4hlen: Linear, Exponentiell, Logarithmisch, S-Kurve, Sinus oder Treppe.",
                  "Curves",
                  "Choose the curve shape below attack and release: linear, exponential, logarithmic, S-curve, sine or steps." },
                { "Kurven-Symbole",
                  "Im Kurvenmen\xc3\xbc zeigt jedes Symbol den Verlauf der Kurve. Die aktuelle Kurve ist gelb markiert.",
                  "Curve symbols",
                  "In the curve menu every symbol shows the course of the curve. The current curve is marked yellow." },
                { "INVERT",
                  "Vertauscht SOUND und MUTE. Die beiden Bereiche wechseln animiert den Platz.",
                  "INVERT",
                  "Swaps SOUND and MUTE. The two sections change places with an animation." },
                { "H\xc3\xbcllkurve ziehen",
                  "In der Anzeige die violetten Punkte und die Grenze zwischen Sound und Mute ziehen \xe2\x80\x93 die Regler folgen automatisch.",
                  "Drag the envelope",
                  "Drag the violet points and the boundary between sound and mute in the display \xe2\x80\x93 the knobs follow automatically." } } },

            { "4", "Sync & Tempo", "Sync & tempo", {
                { "DAW SYNC",
                  "Nur im Plugin. \xc3\x9c" "bernimmt das Tempo aus dem Projekt, rastet auf die Taktposition ein und koppelt den Transport mit Reaper. In der Standalone-App nicht verf\xc3\xbcgbar.",
                  "DAW SYNC",
                  "Plugin only. Takes the tempo from the project, locks to the bar position and couples the transport with Reaper. Not available in the standalone app." },
                { "BPM SYNC",
                  "Freies, eigenes Tempo. Im Plugin unabh\xc3\xa4ngig vom Projekttempo \xe2\x80\x93 ideal f\xc3\xbcr Effekte gegen den Takt. In der Standalone-App der Sync-Modus.",
                  "BPM SYNC",
                  "Free, independent tempo. In the plugin independent of the project tempo \xe2\x80\x93 ideal for off-grid effects. The sync mode in the standalone app." },
                { "Tempo eingeben",
                  "Die BPM-Zahl anklicken und eintippen, oder den Fader ziehen: nach oben schneller, nach unten langsamer. Je weiter aus der Mitte, desto rascher \xc3\xa4ndert sich das Tempo. Beim Loslassen springt er in die Mitte zur\xc3\xbc" "ck, das Tempo bleibt. Kurz antippen = ein Schritt, das Mausrad funktioniert auch.",
                  "Enter the tempo",
                  "Click the BPM number and type, or drag the fader: up is faster, down is slower. The further from the centre, the quicker the tempo changes. When released it returns to the centre and the tempo stays. A short nudge = one step, the mouse wheel works too." },
                { "SYNC KNOBS",
                  "Die Taste gibt es oben rechts in SOUND und in MUTE. Ein Klick auf eine der beiden schaltet beide ein: In SOUND gedr\xc3\xbc" "ckt passt sich Mute an Sound an, in MUTE gedr\xc3\xbc" "ckt passt sich Sound an Mute an. Mit Sync werden L\xc3\x84NGE SYNC gekoppelt, ohne Sync L\xc3\x84NGE. Der Zustand ist pro Modus getrennt gespeichert: Beim Wechsel des Modus zeigt SYNC KNOBS den Zustand dieses Modus (anfangs aus). Beim Einschalten blinken die LEDs der beiden gekoppelten Regler 3x gr\xc3\xbcn.",
                  "SYNC KNOBS",
                  "The button is at the top right of SOUND and of MUTE. Clicking either one switches both on: pressed in SOUND, mute follows sound; pressed in MUTE, sound follows mute. With sync LENGTH SYNC is coupled, without sync LENGTH. The state is stored separately per mode: when the mode changes, SYNC KNOBS shows the state of that mode (off at first). When switched on, the LEDs of the two coupled knobs flash green 3 times." },
                { "STUFENLOS",
                  "Mit STUFENLOS \xc3\xa4ndert der Fader das Tempo in feinen Schritten, mit Shift noch feiner. Ohne STUFENLOS in ganzen BPM.",
                  "FINE",
                  "With FINE the fader changes the tempo in small steps, with Shift even finer. Without FINE in whole BPM." },
                { "Ausgegraute Regler",
                  "Notenwerte und Tempo sind nur mit DAW SYNC oder BPM SYNC bedienbar. Ohne Sync gelten die Millisekunden-L\xc3\xa4ngen.",
                  "Greyed-out controls",
                  "Note values and tempo can only be used with DAW SYNC or BPM SYNC. Without sync the millisecond lengths apply." } } },

            { "5", "Transport", "Transport", {
                { "Play, Pause, Stop",
                  "Beim Start steht der Transport immer auf Stop. Play (gr\xc3\xbcn) startet den Shutter, Pause (gelb) h\xc3\xa4lt ihn an, Stop (blau) l\xc3\xa4sst das Signal unver\xc3\xa4ndert durch.",
                  "Play, pause, stop",
                  "On start the transport is always on stop. Play (green) starts the shutter, pause (yellow) holds it, stop (blue) passes the signal unchanged." },
                { "Record",
                  "Nur im Plugin mit DAW SYNC in Reaper: startet und stoppt die Aufnahme in Reaper. Die Tasten folgen Reaper in beide Richtungen.",
                  "Record",
                  "Only in the plugin with DAW SYNC in Reaper: starts and stops recording in Reaper. The buttons follow Reaper in both directions." } } },

            { "6", "Presets", "Presets", {
                { "Laden",
                  "Preset in der Liste oben w\xc3\xa4hlen oder mit < und > bl\xc3\xa4ttern.",
                  "Load",
                  "Choose a preset from the list at the top or step through with < and >." },
                { "Speichern",
                  "SPEICHERN \xc3\xbc" "berschreibt das aktuelle Preset, SPEICHERN ALS legt ein neues an. DUPLIZIEREN, UMBENENNEN und L\xc3\x96SCHEN verwalten die Liste.",
                  "Save",
                  "SAVE overwrites the current preset, SAVE AS creates a new one. DUPLICATE, RENAME and DELETE manage the list." },
                { "\xc3\x9c" "bernehmen",
                  "\xc3\x9c" "bernimmt die aktuellen Werte als neuen Ausgangspunkt \xe2\x80\x93 ins Preset oder ohne Preset. Gelb verschwindet danach.",
                  "Apply",
                  "Takes the current values as the new starting point \xe2\x80\x93 into the preset or without a preset. Yellow disappears afterwards." },
                { "Werks-Presets",
                  "Die mitgelieferten Presets sind gesch\xc3\xbctzt und k\xc3\xb6nnen nicht \xc3\xbc" "berschrieben, umbenannt oder gel\xc3\xb6scht werden. Mit DUPLIZIEREN eine eigene Kopie anlegen.",
                  "Factory presets",
                  "The included presets are protected and cannot be overwritten, renamed or deleted. Use DUPLICATE to create your own copy." },
                { "Speicherort",
                  "Eigene Presets liegen unter %APPDATA%\\Shuttered\\Presets.",
                  "Location",
                  "Your presets are stored in %APPDATA%\\Shuttered\\Presets." } } },

            { "7", "Anzeige", "Display", {
                { "Zoom",
                  "Die Oberfl\xc3\xa4" "che passt sich immer der Fenstergr\xc3\xb6" "sse an und f\xc3\xbcllt die ganze Breite. Oben rechts im Zoom-Men\xc3\xbc neben TIPPS w\xc3\xa4hlen oder das Fenster an der Ecke ziehen, im Plugin auch das Fenster der DAW. Start: 1180 \xc3\x97 680, danach \xc3\xb6" "ffnet jedes neue Fenster in der zuletzt benutzten Gr\xc3\xb6" "sse.",
                  "Zoom",
                  "The interface always fits the window size and fills the whole width. Choose it in the zoom menu next to TIPS at the top right or drag the window corner, in the plugin also the window of your DAW. Start: 1180 x 680, after that every new window opens at the last used size." },
                { "Mauszeiger",
                  "Unter Einstellungen > Mauszeiger w\xc3\xa4hlen: Zeigefinger oder Mittelfinger (Hand offen, beim Dr\xc3\xbc" "cken geschlossen, \xc3\xbc" "ber Tasten zeigend), Fadenkreuz (beim Klicken erscheint ein Hitmarker, der kurz rot aufgeht \xe2\x80\x93 wie in einem Shooter) oder der Standard-Mauszeiger von Windows.",
                  "Mouse cursor",
                  "Choose under Settings > Mouse cursor: index finger or middle finger (hand open, closed while pressing, pointing over buttons), crosshair (a hitmarker briefly opens in red when you click \xe2\x80\x93 like in a shooter) or the default Windows cursor." },
                { "Infofenster",
                  "Ruht die Maus kurz auf einem Element, erkl\xc3\xa4rt ein kleines Fenster, was es tut. Ein- und ausschalten unter Einstellungen > Mauszeiger & Infofenster.",
                  "Info window",
                  "When the mouse rests on an element for a moment, a small window explains what it does. Switch it on and off under Settings > Mouse cursor & info window." },
                { "Anzeigen verschieben",
                  "Am Griff (Punkte) oben rechts einer Anzeige ziehen, um die Seite zu wechseln.",
                  "Move displays",
                  "Drag the dotted grip at the top right of a display to switch sides." },
                { "Vollbild",
                  "Standalone: F11 wechselt zwischen Vollbild und Fenster, Esc verl\xc3\xa4sst das Vollbild. Im Fenstermodus funktioniert das Einrasten von Windows.",
                  "Fullscreen",
                  "Standalone: F11 toggles fullscreen and window, Esc leaves fullscreen. In window mode Windows snapping works." } } },

            { "8", "Einstellungen", "Settings", {
                { "Gabelschl\xc3\xbcssel",
                  "Oben rechts \xc3\xb6" "ffnet der Gabelschl\xc3\xbcssel die Einstellungen: Darstellung (Hell, Dunkel, Auto), Theme, Sprache, Fenster, Mauszeiger, Infofenster, Audio, Updates und Zur\xc3\xbc" "cksetzen.",
                  "Wrench",
                  "The wrench at the top right opens the settings: appearance (light, dark, auto), theme, language, window, mouse cursor, info window, audio, updates and reset." },
                { "Theme",
                  "Unter Einstellungen > Theme zwischen Carbon und Leiterplatte w\xc3\xa4hlen (die Leiterplatte ist immer dunkel). Potentiometer LED schaltet den leuchtenden Ring in den Potis ein und aus, die LED-Punkte rundherum bleiben. Tempo Fader LED: Ein = leuchtender Griff, Aus = Kappe.",
                  "Theme",
                  "Choose Carbon or Circuit board under Settings > Theme (the circuit board is always dark). Knob LED switches the glowing ring in the knobs on and off, the LED dots around them stay. Tempo Fader LED: on = glowing handle, off = cap." },
                { "Updates",
                  "Unter Einstellungen > Updates nach neuen Versionen suchen. Wer will, schaltet dort die automatische Suche beim Start ein (Standard: aus, h\xc3\xb6" "chstens alle 12 Stunden). Gibt es eine neue Version, erscheint ein Hinweis mit dem Changelog. Mit \xc2\xabJetzt installieren\xc2\xbb wird das Update mit Ladebalken heruntergeladen und mit der Pr\xc3\xbc" "fsumme (SHA-256) von GitHub gepr\xc3\xbc" "ft; danach best\xc3\xa4tigst du die Installation. Eine Version kann man \xc3\xbc" "berspringen.",
                  "Updates",
                  "Check for new versions under Settings > Updates. If you like, switch on the automatic check on start there (default: off, at most every 12 hours). If there is a new version, a notice with the changelog appears. \"Install now\" downloads the update with a progress bar and checks it against the checksum (SHA-256) from GitHub; then you confirm the installation. A version can be skipped." },
                { "Standardwerte",
                  "Auf Standardwerte zur\xc3\xbc" "cksetzen stellt Darstellung, Theme, Sprache, Zoom, Fenster und das Init-Preset wieder her, schaltet Powerbutton und Infofenster ein und SYNC KNOBS aus \xe2\x80\x93 mit Nachfrage.",
                  "Defaults",
                  "Reset to defaults restores appearance, theme, language, zoom, window and the Init preset, switches the power button and info window on and SYNC KNOBS off \xe2\x80\x93 after a confirmation." } } },

            { "9", "Support & Social Media", "Support & social media", {
                { "Support",
                  "Fragen, Fehler oder Ideen? Schreib Housi auf Instagram oder TikTok: @housi_666. Ein Spendenlink folgt \xe2\x80\x93 wer schon jetzt spenden m\xc3\xb6" "chte, meldet sich ebenfalls dort. Musik von Housi gibt es auf Bandcamp. Die Tasten unten \xc3\xb6" "ffnen die Profile.",
                  "Support",
                  "Questions, bugs or ideas? Message Housi on Instagram or TikTok: @housi_666. A donation link will follow \xe2\x80\x93 if you want to donate already, get in touch there too. Housi's music is on Bandcamp. The buttons below open the profiles." },
                { "Fehler melden",
                  "Bitte die Versionsnummer (unten im Fenster) und eine kurze Beschreibung mitschicken, was passiert ist.",
                  "Report a bug",
                  "Please include the version number (at the bottom of the window) and a short description of what happened." } } }
        };
        return m;
    }
}

//==============================================================================
// Inhalt der Anleitung: Kategorien zum Aufklappen, filterbar
class TipsPanel::Content : public Component, public CursorTheme::Zones
{
public:
    Content() { expanded.assign (manual().size(), false); expanded[0] = true; }

    void showOnly (size_t cat)
    {
        filter = {};
        for (size_t i = 0; i < expanded.size(); ++i)
            expanded[i] = (i == cat);
    }

    String filter;
    std::function<void()> onChanged;

    void layout (int width)
    {
        items.clear();
        const bool searching = filter.trim().isNotEmpty();
        const auto& th = Theme::get();
        int y = 4;

        for (size_t c = 0; c < manual().size(); ++c)
        {
            const auto& cat = manual()[c];
            const String catName = Lang::t (cat.nameDE, cat.nameEN);
            const bool catHit = searching && catName.containsIgnoreCase (filter.trim());

            std::vector<int> hits;
            for (int e = 0; e < (int) cat.entries.size(); ++e)
            {
                const auto& en = cat.entries[(size_t) e];
                const String t = de (Lang::isGerman() ? en.titleDE : en.titleEN);
                const String x = de (Lang::isGerman() ? en.textDE  : en.textEN);
                if (! searching || catHit || t.containsIgnoreCase (filter.trim()) || x.containsIgnoreCase (filter.trim()))
                    hits.push_back (e);
            }
            if (searching && hits.empty())
                continue;

            Item h; h.kind = 0; h.cat = (int) c; h.bounds = { 0, y, width, 40 };
            items.push_back (h);
            y += 44;

            const bool open = searching || expanded[c];
            if (! open)
                continue;

            for (int e : hits)
            {
                const auto& en = cat.entries[(size_t) e];
                AttributedString as;
                as.setWordWrap (AttributedString::byWord);
                as.append (de (Lang::isGerman() ? en.titleDE : en.titleEN) + "\n", UIFont::get (13.5f, UIFont::SemiBold), th.text);
                as.append (de (Lang::isGerman() ? en.textDE : en.textEN), UIFont::get (12.5f), th.muted);

                Item it; it.kind = 1; it.cat = (int) c;
                it.text.createLayout (as, (float) (width - 44));
                const int hgt = (int) std::ceil (it.text.getHeight()) + 14;
                it.bounds = { 0, y, width, hgt };
                items.push_back (std::move (it));
                y += hgt;
            }
            y += 6;
        }

        if (items.empty())
        {
            Item n; n.kind = 2; n.bounds = { 0, y + 10, width, 40 };
            items.push_back (n);
            y += 60;
        }

        setSize (width, y + 4);
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& th = Theme::get();
        const bool searching = filter.trim().isNotEmpty();

        for (auto& it : items)
        {
            const auto b = it.bounds.toFloat();
            if (it.kind == 0)
            {
                const auto& cat = manual()[(size_t) it.cat];
                const bool open = searching || expanded[(size_t) it.cat];
                g.setColour (th.modalSurface2);
                g.fillRoundedRectangle (b.reduced (0.0f, 2.0f), 10.0f);

                auto ic = Rectangle<float> (b.getX() + 8.0f, b.getCentreY() - 12.0f, 24.0f, 24.0f);
                g.setColour (amber.withAlpha (0.18f));
                g.fillRoundedRectangle (ic, 7.0f);
                g.setColour (amber);
                g.setFont (UIFont::get (12.5f, UIFont::SemiBold));
                g.drawText (cat.icon, ic, Justification::centred);

                g.setColour (th.text);
                g.setFont (UIFont::get (14.5f, UIFont::SemiBold));
                g.drawText (de (Lang::isGerman() ? cat.nameDE : cat.nameEN), b.withTrimmedLeft (44.0f).withTrimmedRight (40.0f),
                            Justification::centredLeft);

                g.setColour (th.muted);
                g.setFont (UIFont::get (11.0f, UIFont::Medium));
                g.drawText (String ((int) cat.entries.size()), b.withTrimmedRight (36.0f), Justification::centredRight);

                // Pfeil zum Aufklappen
                Path p;
                const float cx = b.getRight() - 18.0f, cy = b.getCentreY();
                if (open) p.addTriangle (cx - 5.0f, cy - 2.5f, cx + 5.0f, cy - 2.5f, cx, cy + 3.5f);
                else      p.addTriangle (cx - 2.5f, cy - 5.0f, cx - 2.5f, cy + 5.0f, cx + 3.5f, cy);
                g.setColour (searching ? th.muted.withAlpha (0.5f) : th.text.withAlpha (0.8f));
                g.fillPath (p);
            }
            else if (it.kind == 1)
            {
                g.setColour (amber.withAlpha (0.7f));
                g.fillRoundedRectangle (b.getX() + 22.0f, b.getY() + 9.0f, 3.0f, b.getHeight() - 16.0f, 1.5f);
                it.text.draw (g, b.withTrimmedLeft (36.0f).withTrimmedRight (8.0f).withTrimmedTop (6.0f));
            }
            else
            {
                g.setColour (th.muted);
                g.setFont (UIFont::get (13.5f, UIFont::Medium));
                g.drawText (Lang::t ("Keine Treffer f\xc3\xbcr \xc2\xab", "No results for \"") + filter.trim()
                              + Lang::t ("\xc2\xbb", "\""), b, Justification::centred);
            }
        }
    }

    void mouseUp (const MouseEvent& e) override
    {
        const int cat = categoryAt (e.getPosition());
        if (cat < 0)
            return;

        expanded[(size_t) cat] = ! expanded[(size_t) cat];
        if (onChanged) onChanged();
    }

    CursorTheme::Zone zoneAt (Point<int> p) const override
    {
        return categoryAt (p) >= 0 ? CursorTheme::Zone::Button : CursorTheme::Zone::None;
    }

private:
    // Kategorie-Titel unter der Maus, sonst -1 (beim Suchen sind die Titel nicht anklickbar)
    int categoryAt (Point<int> p) const
    {
        if (filter.trim().isEmpty())
            for (auto& it : items)
                if (it.kind == 0 && it.bounds.contains (p))
                    return it.cat;
        return -1;
    }

    struct Item
    {
        int kind = 0; // 0 = Kategorie, 1 = Eintrag, 2 = keine Treffer
        int cat = 0;
        Rectangle<int> bounds;
        TextLayout text;
    };
    std::vector<Item> items;
    std::vector<bool> expanded;
};

//==============================================================================
// SocialButton
//==============================================================================
void SocialButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    getLookAndFeel().drawButtonBackground (g, *this, Colour(), highlighted, down);

    // Aufleuchten (aus den Einstellungen: Support & Social Media)
    if ((bool) getProperties()["flash"])
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (ConsoleColours::yellow.withAlpha (0.35f));
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (ConsoleColours::yellow);
        g.drawRoundedRectangle (b, 8.0f, 2.2f);
    }

    auto r = getLocalBounds().toFloat().reduced (10.0f, 0.0f);
    const auto ic = r.removeFromLeft (18.0f).withSizeKeepingCentre (18.0f, 18.0f);
    r.removeFromLeft (8.0f);

    if (kind == Instagram)
    {
        // Kamera: abgerundetes Quadrat, Linse, Punkt
        ColourGradient grad (Colour (0xfffeda75), ic.getX(), ic.getBottom(), Colour (0xff962fbf), ic.getRight(), ic.getY(), false);
        grad.addColour (0.45, Colour (0xffd62976));
        g.setGradientFill (grad);
        Path frame;
        frame.addRoundedRectangle (ic.reduced (1.5f), 4.5f);
        g.strokePath (frame, PathStrokeType (1.8f));
        g.drawEllipse (ic.getCentreX() - 3.6f, ic.getCentreY() - 3.6f, 7.2f, 7.2f, 1.8f);
        g.fillEllipse (ic.getRight() - 6.2f, ic.getY() + 3.6f, 2.0f, 2.0f);
    }
    else if (kind == TikTok)
    {
        // Musiknote, leicht versetzt in Cyan und Rot
        auto note = [&] (float dx, float dy)
        {
            const float x = ic.getX() + dx, y = ic.getY() + dy;
            Path stem;
            stem.startNewSubPath (x + 9.5f, y + 2.0f);
            stem.lineTo (x + 9.5f, y + 12.5f);
            Path flag;
            flag.startNewSubPath (x + 9.5f, y + 2.0f);
            flag.quadraticTo (x + 10.5f, y + 5.5f, x + 14.5f, y + 6.0f);
            Path head;
            head.addEllipse (x + 3.2f, y + 9.6f, 6.2f, 6.2f);
            return std::make_tuple (stem, flag, head);
        };
        const Colour cols[] = { Colour (0xff25f4ee), Colour (0xfffe2c55), Colour (0xffeef1f6) };
        const float offs[][2] = { { -0.8f, -0.8f }, { 0.8f, 0.8f }, { 0.0f, 0.0f } };
        for (int i = 0; i < 3; ++i)
        {
            auto [stem, flag, head] = note (offs[i][0], offs[i][1]);
            g.setColour (cols[i]);
            g.strokePath (stem, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.strokePath (flag, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.strokePath (head, PathStrokeType (2.0f));
        }
    }
    else
    {
        // Bandcamp: schräges Parallelogramm
        Path p;
        const float y0 = ic.getY() + 4.0f, y1 = ic.getBottom() - 4.0f;
        p.startNewSubPath (ic.getX() + 5.0f, y0);
        p.lineTo (ic.getRight(), y0);
        p.lineTo (ic.getRight() - 5.0f, y1);
        p.lineTo (ic.getX(), y1);
        p.closeSubPath();
        g.setColour (Colour (0xff1da0c3));
        g.fillPath (p);
    }

    g.setColour (Colour (0xffeef1f6).withAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (UIFont::get (13.0f, UIFont::SemiBold));
    g.drawText (getButtonText(), r, Justification::centredLeft);
}

TipsPanel::TipsPanel()
{
    content = std::make_unique<Content>();
    content->onChanged = [this] { relayout(); };

    addAndMakeVisible (search);
    search.setFont (UIFont::get (14.0f));
    search.setIndents (34, 0);
    search.setJustification (Justification::centredLeft);
    search.onTextChange = [this]
    {
        content->filter = search.getText();
        relayout();
        view.setViewPosition (0, 0);
    };
    search.onEscapeKey = [this] { search.clear(); content->filter = {}; relayout(); };

    addAndMakeVisible (view);
    view.setViewedComponent (content.get(), false);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (8);

    for (TextButton* b : { (TextButton*) &closeButton, (TextButton*) &okButton, (TextButton*) &changelogButton, (TextButton*) &preAlphaButton, (TextButton*) &legalButton,
                           (TextButton*) &instaButton, (TextButton*) &tiktokButton, (TextButton*) &bandcampButton })
    {
        styleScreenButton (*b, b == &okButton);
        addAndMakeVisible (*b);
    }
    closeButton.setButtonText (de ("\xc3\x97"));
    closeButton.onClick = [this] { setVisible (false); };
    okButton.onClick    = [this] { setVisible (false); };
    changelogButton.onClick = [this] { setVisible (false); if (onChangelog) onChangelog(); };
    preAlphaButton.onClick  = [this] { setVisible (false); if (onPreAlpha) onPreAlpha(); };
    legalButton.onClick     = [this] { setVisible (false); if (onLegal) onLegal(); };
    instaButton.onClick  = [] { URL ("https://www.instagram.com/housi_666/").launchInDefaultBrowser(); };
    tiktokButton.onClick = [] { URL ("https://www.tiktok.com/@housi_666").launchInDefaultBrowser(); };
    bandcampButton.onClick = [] { URL ("https://housi.bandcamp.com").launchInDefaultBrowser(); };
}

void TipsPanel::openSupport()
{
    search.setText ({}, false);
    open();
    content->showOnly (8);   // Kategorie "Support & Social Media"
    relayout();
    view.setViewPosition (0, 0);
    flashFrames = 48;        // 3x gelb aufleuchten
    startTimerHz (60);
}

void TipsPanel::timerCallback()
{
    if (flashFrames > 0)
        --flashFrames;
    const bool on = flashFrames > 0 && ((48 - flashFrames) / 8) % 2 == 0;
    for (auto* b : { (TextButton*) &instaButton, (TextButton*) &tiktokButton, (TextButton*) &bandcampButton })
    {
        if ((bool) b->getProperties()["flash"] != on)
        {
            b->getProperties().set ("flash", on);
            b->repaint();
        }
    }
    if (flashFrames == 0)
        stopTimer();
}

TipsPanel::~TipsPanel()
{
    view.setViewedComponent (nullptr, false);
}

void TipsPanel::relayout()
{
    content->layout (jmax (100, view.getMaximumVisibleWidth()));
}

void TipsPanel::open()
{
    const auto& th = Theme::get();
    search.setColour (TextEditor::backgroundColourId, th.modalSurface2);
    search.setColour (TextEditor::textColourId, th.text);
    search.setColour (TextEditor::outlineColourId, th.modalLine);
    search.setColour (TextEditor::focusedOutlineColourId, amber.withAlpha (0.8f));
    search.setColour (CaretComponent::caretColourId, amber);
    search.setTextToShowWhenEmpty (Lang::t ("Anleitung durchsuchen \xe2\x80\xa6", "Search the manual \xe2\x80\xa6"), th.muted);
    search.applyColourToAllText (th.text);

    okButton.setButtonText (Lang::t ("Verstanden", "Got it"));
    changelogButton.setButtonText ("Changelog");
    preAlphaButton.setButtonText (Lang::t ("Wichtiger Hinweis", "Important notice"));
    legalButton.setButtonText (Lang::t ("Rechtstexte", "Legal"));
    instaButton.setButtonText ("Instagram");
    tiktokButton.setButtonText ("TikTok");
    bandcampButton.setButtonText ("Bandcamp");

    setVisible (true);
    toFront (true);
    resized();
    search.grabKeyboardFocus();
    repaint();
}

Rectangle<int> TipsPanel::cardBounds() const
{
    return getLocalBounds().withSizeKeepingCentre (jmin (720, getWidth() - 40), jmin (620, getHeight() - 30));
}

void TipsPanel::mouseDown (const MouseEvent& e)
{
    if (! cardBounds().contains (e.getPosition()))
        setVisible (false);
}

void TipsPanel::resized()
{
    const auto c = cardBounds();
    closeButton.setBounds (c.getRight() - 50, c.getY() + 18, 30, 30);

    auto r = c.reduced (24, 22);
    r.removeFromTop (34);                       // Titel
    search.setBounds (r.removeFromTop (36));
    r.removeFromTop (12);

    auto footer = r.removeFromBottom (38);
    r.removeFromBottom (12);
    auto support = r.removeFromBottom (34);     // Support-Zeile mit Social-Links
    r.removeFromBottom (12);

    support.removeFromLeft (84);                // Platz für "Support:"
    instaButton.setBounds (support.removeFromLeft (128));
    support.removeFromLeft (8);
    tiktokButton.setBounds (support.removeFromLeft (110));
    support.removeFromLeft (8);
    bandcampButton.setBounds (support.removeFromLeft (130));

    okButton.setBounds (footer.removeFromRight (130));
    changelogButton.setBounds (footer.removeFromLeft (110));
    footer.removeFromLeft (8);
    preAlphaButton.setBounds (footer.removeFromLeft (150));
    footer.removeFromLeft (8);
    legalButton.setBounds (footer.removeFromLeft (116));

    view.setBounds (r);
    relayout();
}

void TipsPanel::paint (Graphics& g)
{
    const auto& th = Theme::get();
    g.fillAll (Colour (0x730a0a0f));

    const auto c = cardBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (c.translated (0.0f, 10.0f).expanded (6.0f), 20.0f);
    g.setColour (th.modalBg);
    g.fillRoundedRectangle (c, 16.0f);
    g.setColour (th.modalLine);
    g.drawRoundedRectangle (c.reduced (0.5f), 16.0f, 1.0f);

    auto r = cardBounds().reduced (24, 22);
    g.setColour (th.text);
    g.setFont (UIFont::get (19.0f, UIFont::SemiBold));
    auto titleRow = r.removeFromTop (28);
    g.drawText (Lang::t ("Tipps & Anleitung", "Tips & manual"), titleRow, Justification::centredLeft);

    // Offenlegung (Regelwerk P12)
    g.setColour (th.muted);
    g.setFont (UIFont::get (12.0f));
    g.drawText (Lang::t ("Dieses Tool wurde mit Claude (KI) erstellt", "This tool was created with Claude (AI)"),
                titleRow.withTrimmedRight (44), Justification::centredRight);

    // Lupe im Suchfeld
    {
        const auto s = search.getBounds().toFloat();
        const float cx = s.getX() + 17.0f, cy = s.getCentreY() - 1.0f;
        g.setColour (th.muted);
        g.drawEllipse (cx - 5.5f, cy - 5.5f, 11.0f, 11.0f, 1.6f);
        g.drawLine (cx + 4.0f, cy + 4.0f, cx + 8.0f, cy + 8.0f, 1.8f);
    }

    // Support-Zeile mit Social-Links
    const auto sup = Rectangle<int> (search.getX(), instaButton.getY(), 80, instaButton.getHeight());
    g.setColour (th.modalLine);
    g.drawHorizontalLine (sup.getY() - 7, (float) search.getX(), (float) search.getRight());
    g.setColour (th.muted);
    g.setFont (UIFont::get (12.5f, UIFont::SemiBold));
    g.drawText (Lang::t ("Support:", "Support:"), sup, Justification::centredLeft);
}

//==============================================================================
// Toast
//==============================================================================
void Toast::show (const String& t, bool error)
{
    text = t;
    isError = error;
    life = 75; // ~2.5 s bei 30 Hz
    alpha = 0.0f;
    startTimerHz (30);
    toFront (false);
    repaint();
}

void Toast::timerCallback()
{
    if (life > 0)
    {
        --life;
        alpha = jmin (1.0f, alpha + 0.2f);
    }
    else
    {
        alpha -= 0.1f;
        if (alpha <= 0.0f)
        {
            alpha = 0.0f;
            stopTimer();
        }
    }
    repaint();
}

void Toast::paint (Graphics& g)
{
    if (alpha <= 0.0f || text.isEmpty())
        return;

    const auto font = UIFont::get (14.0f, UIFont::Medium);
    const float w = GlyphArrangement::getStringWidth (font, text) + 36.0f;
    const auto box = Rectangle<float> (w, 40.0f).withCentre ({ (float) getWidth() * 0.5f, (float) getHeight() - 44.0f + (1.0f - alpha) * 8.0f });

    g.setColour (Colours::black.withAlpha (0.3f * alpha));
    g.fillRoundedRectangle (box.translated (0.0f, 6.0f).expanded (3.0f), 12.0f);
    g.setColour ((isError ? Colour (0xffc0392b) : Colour (0xff15161c)).withAlpha (alpha));
    g.fillRoundedRectangle (box, 10.0f);
    g.setColour (Colours::white.withAlpha (alpha));
    g.setFont (font);
    g.drawText (text, box, Justification::centred);
}

//==============================================================================
// GlassOverlay
//==============================================================================
void GlassOverlay::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    Path clip;
    clip.addRoundedRectangle (r, 11.0f);
    g.reduceClipRegion (clip);

    const float k = Theme::isDark() ? 1.0f : 2.2f;

    // feste Spiegelung oben links
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.045f * k), r.getX(), r.getY(),
                                       Colours::transparentWhite, r.getX() + r.getWidth() * 0.45f, r.getY() + r.getHeight() * 0.8f, false));
    g.fillRect (r);

    // langsam wandernder Lichtstreifen
    const float bandW = 160.0f;
    const float slant = r.getHeight() * 0.7f;
    const float x = r.getX() - bandW - slant + phase * (r.getWidth() + 2.0f * bandW + slant);

    Path band;
    band.startNewSubPath (x + slant, r.getY());
    band.lineTo (x + slant + bandW, r.getY());
    band.lineTo (x + bandW, r.getBottom());
    band.lineTo (x, r.getBottom());
    band.closeSubPath();

    ColourGradient grad (Colours::transparentWhite, x + slant * 0.5f, 0.0f,
                         Colours::transparentWhite, x + slant * 0.5f + bandW, 0.0f, false);
    grad.addColour (0.5, Colours::white.withAlpha (jmin (1.0f, 0.035f * k * 1.6f)));
    g.setGradientFill (grad);
    g.fillPath (band);
}

//==============================================================================
// MainPanel
//==============================================================================
MainPanel::MainPanel (HousiShutterAudioProcessor& p)
    : proc (p), envelope (p), tempoCard (p),
      curveSA (p, "soundAttackCurve"), curveSR (p, "soundReleaseCurve"),
      curveMA (p, "muteAttackCurve"),  curveMR (p, "muteReleaseCurve")
{
    carbon = makeCarbonTile();
    // Schriftzug als Vektor: alle <path d="..."> der SVG zu einem Pfad zusammenfassen (bleibt bei jedem Zoom scharf)
    if (auto xml = XmlDocument::parse (String::fromUTF8 (BinaryData::ShutteredSchriftzug_svg, BinaryData::ShutteredSchriftzug_svgSize)))
        for (auto* e : xml->getChildWithTagNameIterator ("path"))
            logoPath.addPath (Drawable::parseSVGPath (e->getStringAttribute ("d")));
    // Housi-Logo als Vektor (Resources\HousiLogo.svg, Vorlage von Housi, 19.12.2026), dunkle Flächen weiss für dunklen Hintergrund
    housiLogoLight = Drawable::createFromImageData (BinaryData::HousiLogo_svg, (size_t) BinaryData::HousiLogo_svgSize);
    housiLogo = Drawable::createFromImageData (BinaryData::HousiLogo_svg, (size_t) BinaryData::HousiLogo_svgSize);
    if (housiLogo != nullptr)
    {
        housiLogo->replaceColour (Colours::black, Colours::white);
        housiLogo->replaceColour (Colour (0xff1a1a1a), Colours::white);
    }

    addAndMakeVisible (envelope);
    addAndMakeVisible (tempoCard);

    // Anzeigen verschiebbar
    envelope.grip.onDown  = [this] (const MouseEvent& e) { gripDown (envelope, e); };
    envelope.grip.onDrag  = [this] (const MouseEvent& e) { gripDrag (envelope, e); };
    envelope.grip.onUp    = [this] (const MouseEvent& e) { gripUp (envelope, e); };
    tempoCard.grip.onDown = [this] (const MouseEvent& e) { gripDown (tempoCard, e); };
    tempoCard.grip.onDrag = [this] (const MouseEvent& e) { gripDrag (tempoCard, e); };
    tempoCard.grip.onUp   = [this] (const MouseEvent& e) { gripUp (tempoCard, e); };

    // Preset-Leiste
    addAndMakeVisible (presetBox);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0 && id <= shownNames.size())
        {
            const auto name = shownNames[id - 1];
            if (proc.presets.load (name))
                toast.show (Lang::t ("Preset \"", "Preset \"") + name + Lang::t ("\" geladen", "\" loaded"));
            refreshPresetBox();
        }
    };

    for (auto* b : { &prevButton, &nextButton, &saveButton, &saveAsButton, &duplicateButton, &renameButton, &deleteButton,
                     &applyButton, &tipsButton })
    {
        styleScreenButton (*b, b == &applyButton);
        b->getProperties().set ("petrol", b == &saveButton || b == &saveAsButton || b == &duplicateButton || b == &renameButton || b == &deleteButton);
        addAndMakeVisible (*b);
    }
    addAndMakeVisible (settingsButton);
    settingsButton.onClick = [this] { settings.open(); };

    prevButton.onClick    = [this] { proc.presets.loadNext (-1); refreshPresetBox(); toast.show ("Preset \"" + proc.presets.getCurrent() + "\""); };
    nextButton.onClick    = [this] { proc.presets.loadNext (1);  refreshPresetBox(); toast.show ("Preset \"" + proc.presets.getCurrent() + "\""); };
    saveButton.onClick    = [this] { savePreset(); };
    saveAsButton.onClick  = [this] { savePresetAs(); };
    renameButton.onClick  = [this] { renamePreset(); };
    deleteButton.onClick  = [this] { deletePreset(); };
    duplicateButton.onClick = [this] { duplicatePreset(); };
    applyButton.onClick   = [this] { applySettings(); };
    tipsButton.onClick    = [this] { tips.open(); };

    // Zoom-Auswahl neben TIPPS
    addAndMakeVisible (zoomBarBox);
    for (int i = 0; i < numZoomValues; ++i)
        zoomBarBox.addItem (String (roundToInt (zoomValues[i] * 100.0f)) + " %", i + 1);
    zoomBarBox.addSeparator();
    zoomBarBox.addItem (Lang::t ("Einpassen", "Fit"), fitZoomId);
    zoomBarBox.onChange = [this]
    {
        const int id = zoomBarBox.getSelectedId();
        if (id == fitZoomId)                        { if (onFitZoom) onFitZoom(); }
        else if (id > 0 && id <= numZoomValues)     { if (onZoomChange) onZoomChange (zoomValues[id - 1]); }
    };

    // L\xc3\x84NGE SYNC von Sound und Mute angleichen
    for (auto* b : { &linkButton, &linkButtonMute })
    {
        b->getProperties().set ("style", "hw");
        b->getProperties().set ("led", ConsoleColours::toVar (ConsoleColours::green));
        b->setToggleState (proc.linkFlag(), dontSendNotification);
        addAndMakeVisible (*b);
    }
    // Taste in SOUND: Mute passt sich an Sound an. Taste in MUTE: Sound passt sich an Mute an.
    linkButton.onClick     = [this] { setLink (! proc.linkFlag(), false); };
    linkButtonMute.onClick = [this] { setLink (! proc.linkFlag(), true); };
    {
        linkSound = proc.noteIndex ("soundNote");
        linkMute  = proc.noteIndex ("muteNote");
        linkSoundMs = proc.param ("soundMs");
        linkMuteMs  = proc.param ("muteMs");
        linkSyncOn  = proc.param ("sync") > 0.5f;
    }

    dirtyLabel.setFont (UIFont::get (11.5f, UIFont::SemiBold));
    dirtyLabel.setColour (Label::textColourId, ConsoleColours::yellow);
    dirtyLabel.setJustificationType (Justification::centredLeft);
    addChildComponent (dirtyLabel);


    // Drehknöpfe
    struct Def { const char* id; const char* name; Role role; const char* suffix; };
    const Def defs[kNumKnobs] = {
        { "in", "IN", Role::IO, " dB" }, { "volume", "VOLUME", Role::IO, " %" }, { "out", "OUT", Role::IO, " dB" },
        { "soundMs", "LENGTH", Role::LengthMs, " ms" }, { "soundNote", "LENGTH SYNC", Role::LengthNote, "" },
        { "soundAttack", "ATTACK", Role::Time, " ms" }, { "soundRelease", "RELEASE", Role::Time, " ms" },
        { "muteMs", "LENGTH", Role::LengthMs, " ms" }, { "muteNote", "LENGTH SYNC", Role::LengthNote, "" },
        { "muteAttack", "ATTACK", Role::Time, " ms" }, { "muteRelease", "RELEASE", Role::Time, " ms" }
    };

    for (int i = 0; i < kNumKnobs; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.paramID = defs[i].id;
        k.role = defs[i].role;

        auto& props = k.slider.getProperties();
        switch (k.role)
        {
            case Role::IO:         props.set ("led", ConsoleColours::toVar (ConsoleColours::red));    props.set ("ledCount", 11); break;
            case Role::LengthMs:   props.set ("led", ConsoleColours::toVar (ConsoleColours::green));  props.set ("ledCount", 21); break;
            case Role::LengthNote: props.set ("rainbow", true); props.set ("ledCount", NoteValues::count); break;
            case Role::Time:       props.set ("led", ConsoleColours::toVar (ConsoleColours::violet)); props.set ("ledCount", 21); break;
        }
        props.set ("active", true);
        props.set ("bipolar", k.paramID == "in" || k.paramID == "out");

        k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        if (k.role == Role::LengthNote)
            k.slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        else
            k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 26);
        addAndMakeVisible (k.slider);

        k.label.setFont (UIFont::get (11.5f, UIFont::SemiBold));
        k.label.setJustificationType (Justification::centred);
        addAndMakeVisible (k.label);

        k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, k.paramID, k.slider);
        k.slider.setTextValueSuffix (defs[i].suffix);

        if (auto* param = proc.apvts.getParameter (k.paramID))
            k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }

    knobs[kSoundAttack].curve  = &curveSA;
    knobs[kSoundRelease].curve = &curveSR;
    knobs[kMuteAttack].curve   = &curveMA;
    knobs[kMuteRelease].curve  = &curveMR;
    for (auto* c : { &curveSA, &curveSR, &curveMA, &curveMR })
        addAndMakeVisible (*c);

    // Auswahlmenü für die Sync-Längen
    for (auto* box : { &soundNoteBox, &muteNoteBox })
    {
        box->addItemList (NoteValues::names(), 1);
        box->setJustificationType (Justification::centred);
        // liegt auf dem dunklen Pult -> immer dunkel
        box->getProperties().set ("onPanel", true);
        box->setColour (ComboBox::backgroundColourId, Colour (0xff161e2b));
        box->setColour (ComboBox::textColourId, ConsoleColours::text);
        box->setColour (ComboBox::arrowColourId, ConsoleColours::textDim);
        addAndMakeVisible (*box);
    }
    soundNoteAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "soundNote", soundNoteBox);
    muteNoteAttachment  = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "muteNote",  muteNoteBox);

    // Beleuchtete Hardware-Tasten
    for (auto* b : { &syncButton, &bpmSyncButton, &invertButton })
    {
        b->getProperties().set ("style", "hw");
        addAndMakeVisible (*b);
    }
    invertButton.setClickingTogglesState (true);
    // Powerbutton: jeder Klick schaltet um. Beim Einschalten LED-Test und Animation
    addAndMakeVisible (powerButton);
    shownPower = proc.powerOn.load();
    powerButton.setToggleState (shownPower, dontSendNotification);
    powerButton.onClick = [this]
    {
        const bool on = powerButton.getToggleState();
        proc.setPower (on);
        bootStart = Time::getMillisecondCounterHiRes();
        bootScreen.time = on ? 0.0 : -1.0;
        powerTick();
    };

    // KILL: Bypass, solange gedrückt. Geht als Parameter an die DAW
    killButton.getProperties().set ("style", "hw");
    killButton.getProperties().set ("led", ConsoleColours::toVar (ConsoleColours::violet));
    addAndMakeVisible (killButton);
    killButton.onHold = [this] (bool on)
    {
        if (auto* p = proc.apvts.getParameter ("kill"))
        {
            if (on) p->beginChangeGesture();
            p->setValueNotifyingHost (on ? 1.0f : 0.0f);
            if (! on) p->endChangeGesture();
        }
        powerTick();
    };

    // DAW SYNC / BPM SYNC schliessen sich gegenseitig aus. Nochmals drücken = aus.
    syncButton.onClick = [this]
    {
        if (proc.wrapperType == AudioProcessor::wrapperType_Standalone)
            return;
        const bool on = proc.param ("sync") > 0.5f && proc.param ("bpmSync") < 0.5f;
        setSyncMode (on ? 0 : 1);
    };
    bpmSyncButton.onClick = [this]
    {
        const bool on = proc.param ("sync") > 0.5f && proc.isBpmSync();
        setSyncMode (on ? 0 : 2);
    };

    // Play / Pause / Stop
    int which = 0;
    for (auto* b : { &playButton, &pauseButton, &stopButton, &recordButton })
    {
        addAndMakeVisible (*b);
        b->onClick = [this, which] { transportPressed (which); };
        ++which;
    }
    playButton.getProperties().set   ("led", ConsoleColours::toVar (ConsoleColours::green));
    pauseButton.getProperties().set  ("led", ConsoleColours::toVar (ConsoleColours::yellow));
    stopButton.getProperties().set   ("led", ConsoleColours::toVar (Colour (0xff3d9bff)));
    recordButton.getProperties().set ("led", ConsoleColours::toVar (ConsoleColours::red));

    // Hinweis: Ton stumm (Standalone, erster Start)
    styleScreenButton (muteChip);
    muteChip.getProperties().set ("danger", true);
    muteChip.onClick = [this]
    {
        proc.releaseSafetyMute();
        toast.show (Lang::t ("Ton freigegeben", "Audio enabled"));
    };
    envelope.addChildComponent (muteChip);
    invertAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "invert", invertButton);

    // Ebenen oben
    addAndMakeVisible (glass);
    bootScreen.logo = &logoPath;
    bootScreen.setHousiLogo (housiLogo.get());
    bootScreen.dark = shownPower ? 0.0f : 1.0f;
    addChildComponent (bootScreen);
    addAndMakeVisible (toast);
    addChildComponent (tips);
    addChildComponent (settings);
    addChildComponent (info);

    // Einstellungen
    settings.onTheme = [this] (Theme::Mode m)
    {
        Theme::setMode (m);
        applyTheme();
        toast.show (Lang::t ("Darstellung: ", "Appearance: ") + Theme::modeName (m));
    };
    settings.onDesign = [this] (Design::State s)
    {
        Design::set (s);
        applyTheme();
        settings.refresh();
        settings.resized();
    };
    settings.onLanguage = [this] (Lang::Id id)
    {
        Lang::set (id);
        applyLanguage();
        settings.open();
        toast.show (Lang::t ("Sprache: Deutsch", "Language: English"));
    };
    settings.onFullscreen = [this] (bool full) { if (onWindowMode) onWindowMode (full); };
    settings.isFullscreen = [this] { return isFullscreen ? isFullscreen() : false; };
    settings.onZoom       = [this] (float z) { if (onZoomChange) onZoomChange (z); };
    settings.onFitZoom    = [this] { if (onFitZoom) onFitZoom(); };
    settings.onAudioSettings = [this] { if (onAudioSettings) onAudioSettings(); };
    settings.onReleaseAudio  = [this]
    {
        proc.releaseSafetyMute();
        toast.show (Lang::t ("Ton freigegeben", "Audio enabled"));
        settings.refresh();
    };
    settings.isMuted = [this] { return proc.safetyMute.load(); };
    settings.isAutoUpdate = [] { PropertiesFile f (settingsOptions()); return f.getBoolValue ("autoUpdate", false); };
    settings.onAutoUpdate = [] (bool on) { setSetting ("autoUpdate", on); };
    settings.onCheckUpdates = [this] { checkForUpdates (true); };
    settings.onSupport = [this] { tips.openSupport(); };
    settings.isInfoOn = [this] { return infoHover.isOn(); };
    settings.onInfo   = [this] (bool on) { infoHover.setOn (on); };
    fillInfos();
    infoHover.textFor = [this] (Component& c) { return infoFor (c); };
    settings.onCursorMode = [this] (int m)
    {
        CursorTheme::setMode ((CursorTheme::Mode) m);
        applyCursor();
    };

    // Klicks beobachten: geschlossene Hand beim Drücken, Hitmarker im Fadenkreuz-Modus
    addChildComponent (hitOverlay);
    hitOverlay.setVisible (true);
    clickWatcher.down = [this] (const MouseEvent& e)
    {
        if (cursorMode == CursorTheme::Crosshair)
        {
            const auto pos = e.getEventRelativeTo (this).position;
            hitOverlay.hit (pos, 34.0f / jmax (0.25f, proc.uiZoom));
        }
        mousePressed = true;
        Desktop::getInstance().getMainMouseSource().forceMouseCursorUpdate();
    };
    clickWatcher.up = [this] (const MouseEvent&)
    {
        mousePressed = false;
        Desktop::getInstance().getMainMouseSource().forceMouseCursorUpdate();
    };
    addMouseListener (&clickWatcher, true);

    // Ladefenster für Updates
    addChildComponent (downloadPanel);
    downloadPanel.onCancel = [this]
    {
        downloader.cancel();
        downloadPanel.setVisible (false);
        toast.show (Lang::t ("Download abgebrochen", "Download cancelled"));
    };
    settings.onReset = [this]
    {
        dialog.showConfirm (Lang::t ("Auf Standardwerte zur\xc3\xbc" "cksetzen?", "Reset to defaults?"),
                            Lang::t ("Darstellung, Theme, Sprache, Fenster, Zoom und alle Regler werden zur\xc3\xbc" "ckgesetzt. Eigene Presets bleiben erhalten.",
                                     "Appearance, theme, language, window, zoom and all controls will be reset. Your own presets are kept."),
                            [this] (bool ok, String) { if (ok) resetToDefaults(); });
    };
    addChildComponent (dialog);

    // Aus den Tipps ge\xc3\xb6" "ffnet: Schliessen f\xc3\xbchrt zur\xc3\xbc" "ck zu den Tipps
    tips.onChangelog = [this] { showChangelog ([this] { tips.open(); }); };
    tips.onPreAlpha  = [this] { showPreAlpha  ([this] { tips.open(); }); };
    tips.onLegal     = [this] { showLegal     ([this] { tips.open(); }); };

    swapPos = proc.param ("invert") > 0.5f ? 1.0f : 0.0f;

    // Tipps-Taste blinkt beim ersten Start 3x
    if (! getSetting ("tipsSeen"))
    {
        blinkFrames = 126; // 3 x 0.7 s bei 60 Hz
        setSetting ("tipsSeen", true);
    }

    Desktop::getInstance().addDarkModeSettingListener (this);
    applyLanguage();
    setSize (baseW, baseH);
    refreshPresetBox();
    updateIndicators();
    applyCursor();
    startTimerHz (60);
}

MainPanel::~MainPanel()
{
    killButton.release();   // Fenster zu, während KILL gedrückt ist
    removeMouseListener (&clickWatcher);
    Desktop::getInstance().removeDarkModeSettingListener (this);
    stopTimer();
}

bool MainPanel::isCoupledToReaper() const
{
    return proc.wrapperType != AudioProcessor::wrapperType_Standalone
        && proc.param ("sync") > 0.5f
        && ! proc.isBpmSync()
        && proc.reaper.available();
}

void MainPanel::setSyncMode (int mode)
{
    auto set = [this] (const char* id, bool v)
    {
        if (auto* p = proc.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (v ? 1.0f : 0.0f);
            p->endChangeGesture();
        }
    };

    if (mode == 0)
    {
        set ("sync", false);
    }
    else
    {
        set ("bpmSync", mode == 2);
        set ("sync", true);
    }
    updateIndicators();
    repaint();
}

void MainPanel::transportPressed (int which)
{
    using T = HousiShutterAudioProcessor;

    if (isCoupledToReaper())
    {
        // an Reaper weitergeben – der Zustand kommt über updateTransport() zurück
        if (which == 0)      proc.reaper.onPlay();
        else if (which == 1) proc.reaper.onPause();
        else if (which == 2) proc.reaper.onStop();
        else                 proc.reaper.record();
        return;
    }

    if (which == 3)
    {
        toast.show (Lang::t ("Aufnahme nur im Plugin mit DAW SYNC in Reaper", "Record only works in the plugin with DAW SYNC in Reaper"), true);
        return;
    }

    if (which == 0)
        proc.transport.store (T::Play);
    else if (which == 1)
        proc.transport.store (proc.transport.load() == T::Pause ? (int) T::Play : (int) T::Pause);
    else
        proc.transport.store (T::Stop);

    updateTransport();
}

void MainPanel::updateTransport()
{
    using T = HousiShutterAudioProcessor;
    const bool coupled = isCoupledToReaper();

    if (coupled)
    {
        // Zustand von Reaper übernehmen
        const int st = proc.reaper.getPlayState();
        proc.transport.store ((st & 2) != 0 ? (int) T::Pause : ((st & 1) != 0 ? (int) T::Play : (int) T::Stop));
    }
    else if (wasCoupled)
    {
        // Kopplung beendet -> Shutter läuft wieder selbständig
        proc.transport.store (T::Play);
    }

    if (coupled != wasCoupled)
    {
        wasCoupled = coupled;
        repaint (sectionMode);
    }

    int state = proc.transport.load();
    if (proc.param ("sync") > 0.5f && ! proc.isBpmSync() && proc.hostPlaying.load())
        state = T::Play;

    playButton.setToggleState  (state == T::Play,  dontSendNotification);
    pauseButton.setToggleState (state == T::Pause, dontSendNotification);
    stopButton.setToggleState  (state == T::Stop,  dontSendNotification);

    // Record nur mit Reaper-Kopplung
    const bool recording = coupled && (proc.reaper.getPlayState() & 4) != 0;
    recordButton.setToggleState (recording, dontSendNotification);
    recordButton.setEnabled (shownPower && coupled && proc.reaper.mainOnCommand != nullptr);
    recordButton.setAlpha (recordButton.isEnabled() || ! lampsOn() ? 1.0f : 0.45f);
}

//==============================================================================
// Erster Start: fertige Version, Hinweis, Changelog, Audio-Hinweis
void MainPanel::runStartupSequence()
{
    startupSteps.clear();
    startupFinished = false;

    // Automatische Update-Suche (h\xc3\xb6" "chstens alle 12 Stunden)
    {
        PropertiesFile f (settingsOptions());
        const auto last = f.getValue ("lastUpdateCheck", "0").getLargeIntValue();
        const auto now  = Time::currentTimeMillis();
        if (f.getBoolValue ("autoUpdate", false) && now - last > (int64) 12 * 60 * 60 * 1000)
            checkForUpdates (false);
    }

    // Einmalig nach dem Update auf die fertige Version (nur in der Phase Release, seit 1.4.3 ist Shuttered wieder Beta)
    if (String (HOUSI_PHASE) == "Release" && ! getSetting ("releaseSeen"))
        startupSteps.push_back ([this] { showRelease ([this] { setSetting ("releaseSeen", true); showNextStartupStep(); }); });

    if (! getSetting ("disclaimerAccepted"))
        startupSteps.push_back ([this] { showPreAlpha ([this] { setSetting ("disclaimerAccepted", true); showNextStartupStep(); }); });

    PropertiesFile f (settingsOptions());
    if (f.getValue ("lastSeenVersion") != HOUSI_VERSION)
        startupSteps.push_back ([this]
        {
            showChangelog ([this]
            {
                setSettingString ("lastSeenVersion", HOUSI_VERSION);
                showNextStartupStep();
            }, true);
        });

    if (standalone && proc.safetyMute.load())
        startupSteps.push_back ([this] { showAudioNotice ([this] { showNextStartupStep(); }); });

    if (! getSetting ("manualHintNever"))
        startupSteps.push_back ([this] { showManualHint ([this] { showNextStartupStep(); }); });

    // Zum Schluss: ein wartender Update-Hinweis
    startupSteps.push_back ([this]
    {
        startupFinished = true;
        if (pendingUpdate != nullptr)
        {
            const auto upd = *pendingUpdate;
            pendingUpdate.reset();
            showUpdate (upd);
        }
        showNextStartupStep();
    });

    showNextStartupStep();
}

//==============================================================================
// Updates \xc3\xbc" "ber GitHub Releases
void MainPanel::checkForUpdates (bool manual)
{
    if (updater.isChecking())
        return;

    manualUpdateCheck = manual;
    settings.updateStatus = Lang::t ("Suche nach Updates \xe2\x80\xa6", "Checking for updates \xe2\x80\xa6");
    settings.repaint();
    if (manual)
        toast.show (Lang::t ("Suche nach Updates \xe2\x80\xa6", "Checking for updates \xe2\x80\xa6"));

    Component::SafePointer<MainPanel> safe (this);
    updater.check (HOUSI_GITHUB_REPO, HOUSI_VERSION, [safe] (UpdateChecker::Result r)
    {
        auto* self = safe.getComponent();
        if (self == nullptr)
            return;

        using R = UpdateChecker::Result;
        const bool manualCheck = self->manualUpdateCheck;

        if (r.status == R::UpToDate || r.status == R::NewVersion || r.status == R::NoReleases)
            setSettingString ("lastUpdateCheck", String (Time::currentTimeMillis()));

        switch (r.status)
        {
            case R::NewVersion:
                self->settings.updateStatus = Lang::t ("Neue Version verf\xc3\xbcgbar: ", "New version available: ") + r.latest;
                // Automatisch: \xc3\xbc" "bersprungene Version nicht erneut melden
                if (! manualCheck && getSettingString ("skipVersion") == r.latest)
                    break;
                if (self->startupFinished || manualCheck)
                    self->showUpdate (r);
                else
                    self->pendingUpdate = std::make_unique<R> (r);
                break;

            case R::UpToDate:
                self->settings.updateStatus = Lang::t ("Du hast die neueste Version (", "You have the latest version (") + String (HOUSI_VERSION) + ").";
                if (manualCheck)
                    self->toast.show (Lang::t ("Shuttered ist auf dem neuesten Stand", "Shuttered is up to date"));
                break;

            case R::NoReleases:
                self->settings.updateStatus = Lang::t ("Noch keine Version ver\xc3\xb6" "ffentlicht.", "No version published yet.");
                if (manualCheck)
                    self->toast.show (Lang::t ("Noch keine Version ver\xc3\xb6" "ffentlicht", "No version published yet"));
                break;

            case R::NotConfigured:
                self->settings.updateStatus = Lang::t ("Update-Quelle noch nicht eingerichtet.", "Update source not set up yet.");
                if (manualCheck)
                    self->toast.show (Lang::t ("Update-Quelle noch nicht eingerichtet", "Update source not set up yet"), true);
                break;

            case R::Failed:
            default:
                self->settings.updateStatus = Lang::t ("Keine Verbindung zum Update-Server.", "Could not reach the update server.");
                if (manualCheck)
                    self->toast.show (Lang::t ("Keine Verbindung \xe2\x80\x93 bitte sp\xc3\xa4ter nochmals versuchen", "No connection \xe2\x80\x93 please try again later"), true);
                break;
        }
        self->settings.repaint();
    });
}

void MainPanel::showUpdate (const UpdateChecker::Result& r)
{
    // Nur den Changelog-Teil des Release-Textes zeigen (ab "## Changelog", falls vorhanden)
    String notes = r.notes.replace ("\r\n", "\n");
    for (auto marker : { "## Changelog", "# Changelog", "Changelog:" })
        if (notes.containsIgnoreCase (marker))
        {
            notes = notes.fromFirstOccurrenceOf (marker, false, true);
            break;
        }
    {
        StringArray lines;
        lines.addLines (notes);
        for (auto& l : lines)
        {
            l = l.trimEnd();
            if (l.startsWith ("#"))           l = l.trimCharactersAtStart ("# ");
            else if (l.startsWith ("- ") || l.startsWith ("* "))
                l = String::fromUTF8 ("  \xe2\x80\xa2  ") + l.substring (2);
            l = l.replace ("**", "");
        }
        notes = lines.joinIntoString ("\n").trim();
    }
    if (notes.length() > 900)
        notes = notes.substring (0, 900).trimEnd() + String::fromUTF8 (" \xe2\x80\xa6");

    const auto text = Lang::t ("Eine neue Version von Shuttered ist da.\n\n", "A new version of Shuttered is available.\n\n")
                    + Lang::t ("Installiert:  ", "Installed:  ") + String (HOUSI_VERSION) + "\n"
                    + Lang::t ("Neu:  ", "New:  ") + r.latest + "\n\n"
                    + (notes.isNotEmpty() ? Lang::t ("Changelog ", "Changelog ") + r.latest + ":\n" + notes + "\n\n" : String())
                    + (r.assetUrl.isNotEmpty() && r.sha256.isNotEmpty()
                           ? Lang::t ("Mit \xc2\xabJetzt installieren\xc2\xbb wird das Update direkt hier geladen und installiert.",
                                      "\"Install now\" downloads and installs the update right here.")
                           : Lang::t ("Lade den Installer auf der Download-Seite herunter. Im Plugin vorher Reaper schliessen.",
                                      "Download the installer on the download page. For the plugin, close Reaper first."));

    const auto url = r.pageUrl;
    const auto latest = r.latest;
    // Regelwerk P29: direkt installieren nur mit bekannter SHA-256-Summe, sonst Download-Seite
    const auto canInstall = r.assetUrl.isNotEmpty() && r.sha256.isNotEmpty();

    info.show (Lang::t ("Update verf\xc3\xbcgbar", "Update available") + String::fromUTF8 ("  \xc2\xb7  ") + latest, text,
               canInstall ? Lang::t ("Jetzt installieren", "Install now") : Lang::t ("Zur Download-Seite", "Go to download page"),
               [this, url, r, canInstall]
               {
                   if (canInstall) downloadUpdate (r);
                   else            URL (url).launchInDefaultBrowser();
               },
               Lang::t ("Diese Version \xc3\xbc" "berspringen", "Skip this version"),
               [this, latest]
               {
                   setSettingString ("skipVersion", latest);
                   info.close();
                   toast.show (Lang::t ("Version ", "Version ") + latest + Lang::t (" wird nicht mehr gemeldet", " will not be reported again"));
               },
               nullptr);
}

void MainPanel::downloadUpdate (const UpdateChecker::Result& r)
{
    downloadPanel.open (r.latest);
    const auto latest = r.latest;
    const auto page = r.pageUrl;

    downloader.onProgress = [this] (int64 done, int64 total) { downloadPanel.setProgress (done, total); };
    downloader.onFinished = [this, latest, page] (bool ok, File file, bool hashWrong)
    {
        downloadPanel.setVisible (false);
        if (ok)
        {
            installUpdate (file, latest);
            return;
        }

        if (hashWrong)
        {
            info.show (Lang::t ("Pr\xc3\xbc" "fung fehlgeschlagen", "Check failed"),
                       Lang::t ("Die geladene Datei stimmt nicht mit der Pr\xc3\xbc" "fsumme (SHA-256) auf GitHub \xc3\xbc" "berein. Sie wurde aus Sicherheitsgr\xc3\xbc" "nden verworfen und nicht installiert. Versuche es sp\xc3\xa4ter nochmals oder lade den Installer auf der Download-Seite selbst herunter.",
                                "The downloaded file does not match the checksum (SHA-256) on GitHub. For safety it was discarded and not installed. Try again later or download the installer yourself from the download page."),
                       Lang::t ("Zur Download-Seite", "Go to download page"), [page] { URL (page).launchInDefaultBrowser(); },
                       Lang::t ("Schliessen", "Close"), [this] { info.close(); }, nullptr);
            return;
        }

        info.show (Lang::t ("Download fehlgeschlagen", "Download failed"),
                   Lang::t ("Das Update konnte nicht geladen werden. Pr\xc3\xbc" "fe die Internetverbindung und versuche es sp\xc3\xa4ter nochmals \xe2\x80\x93 oder lade den Installer auf der Download-Seite selbst herunter.",
                            "The update could not be downloaded. Check your internet connection and try again later \xe2\x80\x93 or download the installer yourself from the download page."),
                   Lang::t ("Zur Download-Seite", "Go to download page"), [page] { URL (page).launchInDefaultBrowser(); },
                   Lang::t ("Schliessen", "Close"), [this] { info.close(); }, nullptr);
    };
    downloader.start (r.assetUrl, r.assetName, r.assetSize, r.sha256);
}

void MainPanel::installUpdate (const File& installer, const String& version)
{
    const bool isStandalone = proc.wrapperType == AudioProcessor::wrapperType_Standalone;

    const auto text = Lang::t ("Version ", "Version ") + version
        + Lang::t (" ist heruntergeladen und bereit.\n\n"
                   "So geht es weiter:\n"
                   "  \xe2\x80\xa2  Der Installer startet, Windows fragt nach deiner Best\xc3\xa4tigung (Administrator).\n"
                   "  \xe2\x80\xa2  Alte Versionen werden automatisch entfernt, Presets und Einstellungen bleiben.\n",
                   " is downloaded and ready.\n\n"
                   "What happens next:\n"
                   "  \xe2\x80\xa2  The installer starts, Windows asks for your confirmation (administrator).\n"
                   "  \xe2\x80\xa2  Old versions are removed automatically, presets and settings are kept.\n")
        + (isStandalone
               ? Lang::t ("  \xe2\x80\xa2  Shuttered wird daf\xc3\xbcr geschlossen.\n\nJetzt installieren?",
                          "  \xe2\x80\xa2  Shuttered will be closed for this.\n\nInstall now?")
               : Lang::t ("  \xe2\x80\xa2  Reaper muss daf\xc3\xbcr geschlossen werden \xe2\x80\x93 speichere vorher dein Projekt! Der Installer wartet, bis Reaper zu ist.\n\nJetzt installieren?",
                          "  \xe2\x80\xa2  Reaper has to be closed for this \xe2\x80\x93 save your project first! The installer waits until Reaper is closed.\n\nInstall now?"));

    info.show (Lang::t ("Update bereit", "Update ready") + String::fromUTF8 ("  \xc2\xb7  ") + version, text,
               Lang::t ("Installieren", "Install"),
               [this, installer, isStandalone]
               {
                   if (! installer.startAsProcess())
                   {
                       toast.show (Lang::t ("Installer konnte nicht gestartet werden", "Could not start the installer"), true);
                       return;
                   }
                   if (isStandalone)
                   {
                       // App schliessen, damit der Installer die Dateien ersetzen kann
                       Timer::callAfterDelay (800, []
                       {
                           if (auto* app = JUCEApplicationBase::getInstance())
                               app->systemRequestedQuit();
                       });
                   }
                   else
                   {
                       toast.show (Lang::t ("Installer gestartet \xe2\x80\x93 bitte Projekt speichern und Reaper schliessen",
                                            "Installer started \xe2\x80\x93 please save your project and close Reaper"));
                   }
               },
               Lang::t ("Sp\xc3\xa4ter", "Later"),
               [this] { info.close(); },
               nullptr);
}

void MainPanel::showNextStartupStep()
{
    if (startupSteps.empty())
        return;

    auto step = startupSteps.front();
    startupSteps.erase (startupSteps.begin());
    step();
}

void MainPanel::showPreAlpha (std::function<void()> then)
{
    // Wichtiger Hinweis (Haftung) - frueher Beta-Hinweis
    const auto text = Lang::t (
        "Shuttered wird kostenlos und mit viel Sorgfalt entwickelt. Die Nutzung erfolgt trotzdem auf eigene Gefahr. Es wird keine Gew\xc3\xa4hr \xc3\xbc" "bernommen f\xc3\xbcr:\n"
        "\n"
        "  \xe2\x80\xa2  Probleme und Fehlfunktionen\n"
        "  \xe2\x80\xa2  Abst\xc3\xbcrze und Einfrieren (Freezes)\n"
        "  \xe2\x80\xa2  Fehler im Klang oder in der Bedienung\n"
        "  \xe2\x80\xa2  R\xc3\xbc" "ckkopplungen (Loopbacks)\n"
        "  \xe2\x80\xa2  verlorene oder besch\xc3\xa4" "digte Dateien und Projekte\n"
        "\n"
        "Bitte sichere deine Projekte regelm\xc3\xa4ssig und beginne immer mit leiser Lautst\xc3\xa4rke.\n"
        "\n"
        "F\xc3\xbcr Dateien, die nicht direkt von mir oder \xc3\xbc" "ber meine offiziellen Links kommen (github.com/housi666/Shuttered, Instagram / TikTok @housi_666), \xc3\xbc" "bernehme ich keinerlei Verantwortung.",
        "Shuttered is developed free of charge and with a lot of care. Still, use it at your own risk. No liability is accepted for:\n"
        "\n"
        "  \xe2\x80\xa2  problems and malfunctions\n"
        "  \xe2\x80\xa2  crashes and freezes\n"
        "  \xe2\x80\xa2  errors in sound or operation\n"
        "  \xe2\x80\xa2  feedback (loopbacks)\n"
        "  \xe2\x80\xa2  lost or damaged files and projects\n"
        "\n"
        "Please back up your projects regularly and always start at a low volume.\n"
        "\n"
        "I accept no responsibility whatsoever for files that do not come directly from me or via my official links (github.com/housi666/Shuttered, Instagram / TikTok @housi_666).");

    info.show (Lang::t ("Wichtiger Hinweis", "Important notice"), text,
               Lang::t ("Verstanden", "I understand"), then, {}, nullptr, then);
}

void MainPanel::showLegal (std::function<void()> then)
{
    // Text aus Rechtstexte.txt bzw. Rechtstexte_EN.txt (eingebettet). Erste Zeile (Kopfzeile) und Zeilen mit // auslassen
    const auto raw = Lang::isGerman() ? String::fromUTF8 (BinaryData::Rechtstexte_txt, BinaryData::Rechtstexte_txtSize)
                                      : String::fromUTF8 (BinaryData::Rechtstexte_EN_txt, BinaryData::Rechtstexte_EN_txtSize);
    auto lines = StringArray::fromLines (raw);
    lines.remove (0);
    for (int i = lines.size(); --i >= 0;)
    {
        auto& l = lines.getReference (i);
        if (l.startsWith ("//"))       lines.remove (i);
        else if (l.startsWith ("## ")) l = l.substring (3);
        else if (l.startsWith ("# "))  l = l.substring (2).toUpperCase();
    }

    info.show (Lang::t ("Rechtstexte", "Legal"), lines.joinIntoString ("\n").trim(),
               Lang::t ("Weiter", "Continue"), then, {}, nullptr, then);
}

void MainPanel::showRelease (std::function<void()> then)
{
    // Einmalig: die fertige Version ist da (+ Weitergabe, Support, Spenden)
    const auto text = Lang::t (
        "Die fertige Version von Shuttered ist ver\xc3\xb6" "ffentlicht! Danke an alle, die getestet und R\xc3\xbc" "ckmeldungen gegeben haben.\n"
        "\n"
        "Weitergeben erlaubt\n"
        "  \xe2\x80\xa2  Du darfst Shuttered gerne weitergeben und teilen.\n"
        "  \xe2\x80\xa2  Das Programm bleibt zur Nutzung komplett frei.\n"
        "\n"
        "Probleme oder Fragen?\n"
        "  \xe2\x80\xa2  Melde dich auf Instagram oder TikTok: @housi_666\n"
        "\n"
        "Spenden\n"
        "  \xe2\x80\xa2  In Zukunft wird ein Spendenlink freigeschaltet.\n"
        "  \xe2\x80\xa2  F\xc3\xbcr den zuk\xc3\xbcnftigen Support und Vertrieb werden Spenden gerne angenommen.\n"
        "  \xe2\x80\xa2  Wer schon jetzt spenden m\xc3\xb6" "chte, meldet sich ebenfalls auf den Socials.\n"
        "  \xe2\x80\xa2  Hier wird im Vertrauen unter Musikern gearbeitet.\n"
        "\n"
        "Wichtig\n"
        "  \xe2\x80\xa2  F\xc3\xbcr Dateien, die nicht direkt von mir oder \xc3\xbc" "ber meine offiziellen Links kommen (github.com/housi666/Shuttered, @housi_666), \xc3\xbc" "bernehme ich keinerlei Verantwortung.",
        "The finished version of Shuttered is released! Thanks to everyone who tested and gave feedback.\n"
        "\n"
        "Sharing allowed\n"
        "  \xe2\x80\xa2  You are welcome to pass on and share Shuttered.\n"
        "  \xe2\x80\xa2  The program stays completely free to use.\n"
        "\n"
        "Problems or questions?\n"
        "  \xe2\x80\xa2  Get in touch on Instagram or TikTok: @housi_666\n"
        "\n"
        "Donations\n"
        "  \xe2\x80\xa2  A donation link will be activated in the future.\n"
        "  \xe2\x80\xa2  Donations for future support and distribution are gladly accepted.\n"
        "  \xe2\x80\xa2  If you would like to donate already, also get in touch on the socials.\n"
        "  \xe2\x80\xa2  This is built on trust among musicians.\n"
        "\n"
        "Important\n"
        "  \xe2\x80\xa2  I accept no responsibility whatsoever for files that do not come directly from me or via my official links (github.com/housi666/Shuttered, @housi_666).");

    info.show (Lang::t ("Shuttered ", "Shuttered ") + HOUSI_VERSION + Lang::t (" \xe2\x80\x93 die fertige Version ist da!", " \xe2\x80\x93 the finished version is here!"),
               text,
               Lang::t ("Los geht's", "Let's go"), then,
               Lang::t ("Zu Instagram", "Open Instagram"),
               [] { URL ("https://www.instagram.com/housi_666/").launchInDefaultBrowser(); },
               then);
}

void MainPanel::showChangelog (std::function<void()> then, bool latestOnly)
{
    const auto text = Lang::t (
        "1.7.3 (Beta)\n"
        "  \xe2\x80\xa2  Behoben: Automatisiertes KILL bleibt nach dem Laden eines Projekts wirksam\n"
        "  \xe2\x80\xa2  Behoben: Steht der Regler genau in der Mitte, leuchten KILL und Powerbutton ebenfalls\n"
        "  \xe2\x80\xa2  Behoben: Powerbutton verpasst bei schnellem Klicken keinen Klick mehr\n\n"
        "1.7.2 (Beta)\n"
        "  \xe2\x80\xa2  Besser: Infofenster zeigen jeden Tipp auf einer eigenen Zeile\n\n"
        "1.7.1 (Beta)\n"
        "  \xe2\x80\xa2  Besser: Housi-Logo beim Einschalten gr\xc3\xb6sser, zusammen mit \xc2\xabmade by\xc2\xbb genau in der Mitte\n\n"
        "1.7.0 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Powerbutton schaltet bei jedem Klick um. Aus: Anzeigen und LEDs dunkel, der Ton l\xc3\xa4uft unver\xc3\xa4ndert durch\n"
        "  \xe2\x80\xa2  Neu: Beim Einschalten LED-Test mit Animation\n"
        "  \xe2\x80\xa2  Neu: Taste KILL: Solange gedr\xc3\xbc" "ckt, l\xc3\xa4uft der Ton ohne Shutter durch, der Powerbutton leuchtet violett\n"
        "  \xe2\x80\xa2  Besser: Automation in der DAW l\xc3\xa4uft \xc3\xbc" "ber \xc2\xabKill\xc2\xbb statt \xc2\xabPower\xc2\xbb\n"
        "  \xe2\x80\xa2  Besser: Housi-Logo unter dem Schriftzug statt auf dem Pult\n\n"
        "1.6.0 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Runder Powerbutton statt MUTE: gr\xc3\xbcn = ein, rot = aus. Bei Aus l\xc3\xa4uft der Ton unver\xc3\xa4ndert durch\n"
        "  \xe2\x80\xa2  Neu: Ein und Aus l\xc3\xa4sst sich in der DAW automatisieren (Parameter \xc2\xabPower\xc2\xbb)\n"
        "  \xe2\x80\xa2  Neu: Infofenster beim Dar\xc3\xbc" "berschweben erkl\xc3\xa4rt die Bedienelemente (Einstellungen > Mauszeiger & Infofenster)\n"
        "  \xe2\x80\xa2  Fix: Tipps zu Schrittweiten, Attack und Release berichtigt\n\n"
        "1.5.2 (Beta)\n"
        "  \xe2\x80\xa2  Besser: Das Mausrad zoomt nicht mehr. Zoom \xc3\xbc" "ber das Men\xc3\xbc neben TIPPS oder durch Ziehen am Fenster\n\n"
        "1.5.1 (Beta)\n"
        "  \xe2\x80\xa2  Fix: Windows zeigt in den Datei-Eigenschaften die richtige Version (vorher immer 1.4.5)\n\n"
        "1.5.0 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Theme \xc2\xabLeiterplatte\xc2\xbb zus\xc3\xa4tzlich zu Carbon (Einstellungen > Theme)\n"
        "  \xe2\x80\xa2  Neu: Potis aus Glas mit leuchtendem Ring, in beiden Themes (Potentiometer LED ein oder aus)\n"
        "  \xe2\x80\xa2  Neu: Tempo-Fader statt Drehrad, steht immer in der Mitte: je weiter gezogen, desto schneller (Tempo Fader LED ein oder aus)\n"
        "  \xe2\x80\xa2  Besser: Preset-Tasten einheitlich in Petrol, Kurven-Tasten mittig\n\n"
        "1.4.14 (Beta)\n"
        "  \xe2\x80\xa2  Besser: Mauszeiger zeigt auch \xc3\xbc" "ber Potis und Tempo-Drehrad den Finger, beim Packen die Faust\n\n"
        "1.4.13 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Potis drehen um die Mitte, der Strich zeigt beim Ziehen immer zur Maus (Shift oder Ctrl = feiner)\n"
        "  \xe2\x80\xa2  Besser: Der Mauszeiger zeigt auf allen anklickbaren Fl\xc3\xa4" "chen den Finger\n"
        "  \xe2\x80\xa2  Besser: Mauszeiger Standard ist \xc3\xbc" "berall der normale Windows-Pfeil\n\n"
        "1.4.12 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Mauszeiger mit Zeigefinger oder Mittelfinger w\xc3\xa4hlbar (Einstellungen > Mauszeiger)\n"
        "  \xe2\x80\xa2  Besser: alle Mauszeiger neu gezeichnet, in einheitlichem Stil\n"
        "  \xe2\x80\xa2  Fix: Die Standalone-App beh\xc3\xa4lt ge\xc3\xa4nderte Einstellungen nach dem Neustart\n\n"
        "1.4.11 (Beta)\n"
        "  \xe2\x80\xa2  Besser: Rechtstexte nennen die Logo-Schrift Hypik in einem eigenen Abschnitt\n\n"
        "1.4.10 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Installer fragt am Schluss: Schliessen, DAW \xc3\xb6" "ffnen oder Standalone \xc3\xb6" "ffnen\n"
        "  \xe2\x80\xa2  Besser: Installer entfernt alte Versionen ohne Nachfrage\n\n"
        "1.4.9 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Rechtstexte (Nutzungsbedingungen, Datenschutz, Lizenzen) unter TIPPS > Rechtstexte\n"
        "  \xe2\x80\xa2  Neu: Abzeichen unter dem Schriftzug zeigt die Phase (Beta)\n"
        "  \xe2\x80\xa2  Besser: Changelog zeigt die Art der \xc3\x84nderung (Neu, Besser, Fix, Intern)\n"
        "  \xe2\x80\xa2  Besser: Tipps mit Hinweis auf Claude (KI), Support heisst jetzt Support & Social Media\n\n"
        "1.4.8 (Beta)\n"
        "  \xe2\x80\xa2  Besser: Updates werden vor der Installation mit der Pr\xc3\xbc" "fsumme (SHA-256) von GitHub gepr\xc3\xbc" "ft\n\n"
        "1.4.7 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Housi-Logo auf dem Pult, bei jedem Zoom scharf\n\n"
        "1.4.6 (Beta)\n"
        "  \xe2\x80\xa2  Besser: Automatische Update-Suche beim Start ist jetzt standardm\xc3\xa4" "ssig aus (einschalten unter Einstellungen > Updates)\n\n"
        "1.4.5 (Beta)\n"
        "  \xe2\x80\xa2  Neu: Schriftzug SHUTTERED und neues Icon \xc2\xabSH\xc2\xbb, bunt und bei jedem Zoom scharf\n\n"
        "1.4.4 (Beta)\n"
        "  \xe2\x80\xa2  Besser: Updates kommen jetzt von github.com/housi666/Shuttered\n\n"
        "1.4.3 (Beta)\n"
        "  \xe2\x80\xa2  Intern: Shuttered ist wieder Beta: Neuerungen werden zuerst getestet, Updates funktionieren weiter\n\n"
        "1.4.2\n"
        "  \xe2\x80\xa2  Besser: Bei 1180 \xc3\x97 680 f\xc3\xbcllt das Pult die ganze H\xc3\xb6" "he, die Preset-Leiste passt sich schmalen Fenstern an\n\n"
        "1.4.1\n"
        "  \xe2\x80\xa2  Besser: Zoom wie in RoutedMidi: Mausrad zoomt (\xc3\xbc" "ber Reglern Ctrl + Mausrad), die Oberfl\xc3\xa4" "che f\xc3\xbcllt die ganze Fensterbreite\n"
        "  \xe2\x80\xa2  Besser: Jedes neue Fenster \xc3\xb6" "ffnet in der zuletzt benutzten Gr\xc3\xb6" "sse (beim ersten Start 1180 \xc3\x97 680)\n\n"
        "1.4.0\n"
        "  \xe2\x80\xa2  Neu: Zoom: Die Oberfl\xc3\xa4" "che passt sich der Fenstergr\xc3\xb6" "sse an, Ctrl + Mausrad in 10-%-Schritten\n"
        "  \xe2\x80\xa2  Besser: Alle Tasten im Glas-Stil von RoutedMidi, farbig, mit Glanzband und Klick-Animation in Cyan\n"
        "  \xe2\x80\xa2  Fix: Mauszeiger im Einstellungsmen\xc3\xbc" " korrigiert\n"
        "  \xe2\x80\xa2  Neu: Fusszeile: Shuttered, Version, Made by Housi, Coded with Claude\n\n"
        "1.3.0\n"
        "  \xe2\x80\xa2  Neu: Name Shuttered (Aussehen und Presets unver\xc3\xa4ndert)\n"
        "  \xe2\x80\xa2  Besser: Dateien heissen jetzt Shuttered.exe und Shuttered.vst3, in Reaper \xc2\xabVST3: Shuttered\xc2\xbb\n"
        "  \xe2\x80\xa2  Besser: Presets und Einstellungen werden beim ersten Start automatisch \xc3\xbc" "bernommen\n"
        "  \xe2\x80\xa2  Besser: Installer entfernt das alte \xc2\xabHousi-Shuttered\xc2\xbb vollst\xc3\xa4ndig\n"
        "  \xe2\x80\xa2  Intern: fortlaufende Build-Nummer statt Zeitstempel\n\n"
        "1.2.1\n"
        "  \xe2\x80\xa2  Test-Update: pr\xc3\xbc" "ft Update-Hinweis, Ladefenster und Installation\n\n"
        "1.2.0\n"
        "  \xe2\x80\xa2  Beim Start zeigt der Changelog nur noch die neueste Version (alles unter TIPPS > Changelog)\n"
        "  \xe2\x80\xa2  Einstellungen: neue Taste \xc2\xab" "Support & Socials\xc2\xbb \xe2\x80\x93 \xc3\xb6" "ffnet die Tipps, die Social-Links leuchten 3x gelb\n"
        "  \xe2\x80\xa2  Installer und Programm nennen Housi Guntern (@housi_666) als Herausgeber\n"
        "  \xe2\x80\xa2  Deinstallieren entfernt das Plugin jetzt vollst\xc3\xa4ndig (Reaper muss geschlossen sein)\n\n"
        "1.1.1\n"
        "  \xe2\x80\xa2  Test-Update: pr\xc3\xbc" "ft die Installation direkt aus der App\n\n"
        "1.1.0\n"
        "  \xe2\x80\xa2  Updates direkt aus der App bzw. dem Plugin installieren\n"
        "  \xe2\x80\xa2  Ladefenster mit Fortschrittsbalken, Abbrechen m\xc3\xb6glich\n"
        "  \xe2\x80\xa2  Best\xc3\xa4tigung vor der Installation, Installer startet automatisch\n\n"
        "1.0.1\n"
        "  \xe2\x80\xa2  Fadenkreuz: Hitmarker erscheint jetzt genau in der Mitte (kein Versatz mehr)\n"
        "  \xe2\x80\xa2  Hand-Zeiger: Klickpunkt korrigiert\n\n"
        "1.0.0\n"
        "  \xe2\x80\xa2  Die fertige Version von Housi-Shuttered ist da!\n"
        "  \xe2\x80\xa2  Willkommens-Fenster mit Infos zu Weitergabe, Support und Spenden\n"
        "  \xe2\x80\xa2  Beta-Hinweis ersetzt durch \xc2\xab" "Wichtiger Hinweis\xc2\xbb\n"
        "  \xe2\x80\xa2  Update-Hinweis zeigt den Changelog der neuen Version\n\n"
        "0.15.0\n"
        "  \xe2\x80\xa2  Neue Mauszeiger: Hand, Fadenkreuz oder Standard (Einstellungen > Mauszeiger)\n"
        "  \xe2\x80\xa2  Hand: offen, beim Dr\xc3\xbc" "cken geschlossen, \xc3\xbc" "ber Tasten zeigend\n"
        "  \xe2\x80\xa2  Fadenkreuz: Hitmarker beim Klicken, geht kurz rot auf \xe2\x80\x93 wie im Shooter\n\n"
        "0.14.1\n"
        "  \xe2\x80\xa2  Test-Update: pr\xc3\xbc" "ft, ob die Update-Funktion funktioniert\n\n"
        "0.14.0\n"
        "  \xe2\x80\xa2  Neuer Name: Housi-Shuttered (Aussehen unver\xc3\xa4ndert)\n"
        "  \xe2\x80\xa2  Presets und Einstellungen werden automatisch \xc3\xbc" "bernommen\n"
        "  \xe2\x80\xa2  Updates kommen jetzt von github.com/housi666/Housi-Shuttered\n"
        "  \xe2\x80\xa2  Installer entfernt das alte \xc2\xabHousi Shutter\xc2\xbb vollst\xc3\xa4ndig\n\n"
        "0.13.1\n"
        "  \xe2\x80\xa2  Installer entfernt alte Versionen: alte JSFX-Version, doppelte Plugins, alte Plugin-Reste\n"
        "  \xe2\x80\xa2  Installer setzt die Reaper-Plugin-Liste zur\xc3\xbc" "ck und verlangt, dass Reaper geschlossen ist\n\n"
        "0.13.0\n"
        "  \xe2\x80\xa2  Update-Funktion: sucht auf GitHub nach neuen Versionen\n"
        "  \xe2\x80\xa2  Einstellungen > Updates: automatisch beim Start (abschaltbar) und \xc2\xab" "Jetzt suchen\xc2\xbb\n"
        "  \xe2\x80\xa2  Hinweis mit Neuerungen, Taste zur Download-Seite, Version \xc3\xbc" "berspringen\n\n"
        "0.12.5\n"
        "  \xe2\x80\xa2  Tipps: Bandcamp-Link dazu, alle Social-Links mit Symbol\n\n"
        "0.12.4\n"
        "  \xe2\x80\xa2  Anleitung (Tipps und ANLEITUNG.txt) auf den aktuellen Stand gebracht\n\n"
        "0.12.3\n"
        "  \xe2\x80\xa2  Beim Start steht der Transport auf Stopp statt auf Play\n\n"
        "0.12.2\n"
        "  \xe2\x80\xa2  Phase (Beta) wird zusammen mit der Versionsnummer angezeigt\n"
        "  \xe2\x80\xa2  build.bat zeigt Version und Phase an\n\n"
        "0.12.1\n"
        "  \xe2\x80\xa2  Blinkende LEDs bei SYNC KNOBS jetzt komplett gr\xc3\xbcn\n"
        "  \xe2\x80\xa2  SYNC KNOBS pro Modus getrennt gespeichert (mit und ohne Sync)\n\n"
        "0.12.0\n"
        "  \xe2\x80\xa2  Housi Shutter ist jetzt Beta (statt Pre-Alpha)\n"
        "  \xe2\x80\xa2  SYNC KNOBS koppelt auch L\xc3\x84" "NGE (ohne Sync) \xe2\x80\x93 jeweils das aktive Reglerpaar\n"
        "  \xe2\x80\xa2  Beim Einschalten blinken auch die L\xc3\x84" "NGE-LEDs 3x gr\xc3\xbcn\n\n"
        "0.11.2\n"
        "  \xe2\x80\xa2  SYNC KNOBS auch im Bereich MUTE \xe2\x80\x93 beide Tasten schalten gemeinsam\n"
        "  \xe2\x80\xa2  Die gedr\xc3\xbc" "ckte Seite gibt den Wert vor (Sound oder Mute)\n"
        "  \xe2\x80\xa2  Beim Start zum Schluss eine Meldung: Zoom mit Ctrl + Mausrad\n\n"
        "0.11.1\n"
        "  \xe2\x80\xa2  Status unter dem BPM-Wert (z. B. Tempo aus dem Projekt) als kleines Display\n\n"
        "0.11.0\n"
        "  \xe2\x80\xa2  Neues Gabelschl\xc3\xbc" "ssel-Symbol f\xc3\xbc" "r die Einstellungen\n"
        "  \xe2\x80\xa2  BPM-Anzeige: Wert mittig, Anzeige so hoch wie der Wert\n"
        "  \xe2\x80\xa2  SYNC GLEICH heisst jetzt SYNC KNOBS: bleibt an, bis es von Hand ausgeschaltet wird\n"
        "  \xe2\x80\xa2  SYNC KNOBS: beide Regler laufen gemeinsam, auch wenn nur einer gedreht wird\n"
        "  \xe2\x80\xa2  Beim Einschalten blinken die LEDs der beiden Regler 3x gr\xc3\xbcn\n\n"
        "0.10.0\n"
        "  \xe2\x80\xa2  Zoom-Men\xc3\xbc oben rechts neben TIPPS\n"
        "  \xe2\x80\xa2  Taste SYNC GLEICH (heute SYNC KNOBS): gleicht L\xc3\x84" "NGE SYNC von Sound und Mute an\n"
        "  \xe2\x80\xa2  Hinweis beim Start, wo die Anleitung ist (\xc2\xabNie wieder anzeigen\xc2\xbb m\xc3\xb6glich)\n"
        "  \xe2\x80\xa2  Kurvenmen\xc3\xbc mit Beispielsymbolen\n"
        "  \xe2\x80\xa2  Changelog und Pre-Alpha aus den Tipps f\xc3\xbc" "hren zur\xc3\xbc" "ck zu den Tipps\n\n"
        "0.9.0\n"
        "  \xe2\x80\xa2  MUTE-Taste unten rechts (wird nicht im Preset gespeichert)\n"
        "  \xe2\x80\xa2  SYNC heisst jetzt DAW SYNC (in der Standalone-App gesperrt)\n"
        "  \xe2\x80\xa2  Neue Taste BPM SYNC: freies Tempo, auch im Plugin\n"
        "  \xe2\x80\xa2  Zoom mit Ctrl + Mausrad, Plugin startet mit 75 %\n"
        "  \xe2\x80\xa2  Pfeil-Markierungen am Tempo-Drehrad\n"
        "  \xe2\x80\xa2  Tipps: komplette Anleitung mit Kategorien, Suche und Support (@housi_666)\n\n"
        "0.8.0\n"
        "  \xe2\x80\xa2  Einstellungen hinter dem Gabelschl\xc3\xbc" "ssel (oben rechts) mit aufklappbaren Bereichen\n"
        "  \xe2\x80\xa2  Darstellung, Sprache, Fenster, Zoom und Audio jetzt in den Einstellungen\n"
        "  \xe2\x80\xa2  Vollbild und Fenstermodus (Standard: Vollbild, Zoom 125 %), F11 und Esc\n"
        "  \xe2\x80\xa2  Auf Standardwerte zur\xc3\xbc" "cksetzen (mit Nachfrage)\n"
        "  \xe2\x80\xa2  TIPPS-Taste oben rechts\n\n"
        "0.7.0\n"
        "  \xe2\x80\xa2  Record-Taste, mit SYNC in Reaper in beide Richtungen gekoppelt\n"
        "  \xe2\x80\xa2  Transport-Tasten leuchten farbig: Play gr\xc3\xbc" "n, Pause gelb, Stop blau, Record rot\n"
        "  \xe2\x80\xa2  Sync-Regler und -Werte nur bei aktivem SYNC bedienbar\n"
        "  \xe2\x80\xa2  Beim ersten Start: Pre-Alpha-Hinweis, Changelog und Ton-Sicherheitssperre\n\n"
        "0.6.0\n"
        "  \xe2\x80\xa2  Play, Pause und Stop \xe2\x80\x93 mit SYNC in Reaper gekoppelt\n\n"
        "0.5.0\n"
        "  \xe2\x80\xa2  Themes: Hell, Dunkel, Auto (wie Windows)\n"
        "  \xe2\x80\xa2  SHUTTER-Schriftzug im Housi-Stil, neues Icon, Housi-Logo auf dem Pult\n\n"
        "0.4.0\n"
        "  \xe2\x80\xa2  Deutsch und Englisch\n"
        "  \xe2\x80\xa2  Werks-Presets gesch\xc3\xbc" "tzt, Presets duplizieren\n\n"
        "0.3.0\n"
        "  \xe2\x80\xa2  Carbon-Pult, Tempo-Drehrad, Kurven f\xc3\xbc" "r Attack und Release\n"
        "  \xe2\x80\xa2  Zoom unabh\xc3\xa4" "ngig von der Fenstergr\xc3\xb6" "sse, Anzeigen verschiebbar\n"
        "  \xe2\x80\xa2  Tipps, Meldungen, \xc3\x9c" "bernehmen, Bildschirm-Spiegelung\n\n"
        "0.2.0\n"
        "  \xe2\x80\xa2  Fenster frei in der Gr\xc3\xb6" "sse, moderner Bildschirm, Schrift Inter\n"
        "  \xe2\x80\xa2  BPM-Eingabe, Sync-Auswahlmen\xc3\xbc" ", Invert-Animation\n\n"
        "0.1.1\n"
        "  \xe2\x80\xa2  Mischpult-Optik mit LED-Drehkn\xc3\xb6" "pfen, Presets, ziehbare Anzeige\n"
        "  \xe2\x80\xa2  Sync in Notenwerten, BPM-Anzeige, Invert, automatische Versionsnummer",
        "1.7.3 (Beta)\n"
        "  \xe2\x80\xa2  Fixed: automated KILL stays on after a project is loaded\n"
        "  \xe2\x80\xa2  Fixed: at exactly half the value KILL and the power button light up as well\n"
        "  \xe2\x80\xa2  Fixed: the power button no longer misses a click when clicking fast\n\n"
        "1.7.2 (Beta)\n"
        "  \xe2\x80\xa2  Better: info windows show each hint on its own line\n\n"
        "1.7.1 (Beta)\n"
        "  \xe2\x80\xa2  Better: larger Housi logo when switching on, exactly centred together with \"made by\"\n\n"
        "1.7.0 (Beta)\n"
        "  \xe2\x80\xa2  New: the power button switches with every click. Off: displays and LEDs dark, the sound passes unchanged\n"
        "  \xe2\x80\xa2  New: LED test with an animation when switching on\n"
        "  \xe2\x80\xa2  New: KILL button: while held, the sound passes without the shutter, the power button glows violet\n"
        "  \xe2\x80\xa2  Improved: automation in the DAW uses \"Kill\" instead of \"Power\"\n"
        "  \xe2\x80\xa2  Improved: Housi logo below the wordmark instead of on the console\n\n"
        "1.6.0 (Beta)\n"
        "  \xe2\x80\xa2  New: round power button instead of MUTE: green = on, red = off. When off the sound passes unchanged\n"
        "  \xe2\x80\xa2  New: on and off can be automated in the DAW (parameter \"Power\")\n"
        "  \xe2\x80\xa2  New: info window when hovering explains the controls (Settings > Mouse cursor & info window)\n"
        "  \xe2\x80\xa2  Fix: corrected the tips about steps, attack and release\n\n"
        "1.5.2 (Beta)\n"
        "  \xe2\x80\xa2  Improved: the mouse wheel no longer zooms. Zoom via the menu next to TIPS or by dragging the window\n\n"
        "1.5.1 (Beta)\n"
        "  \xe2\x80\xa2  Fix: Windows shows the correct version in the file properties (was always 1.4.5)\n\n"
        "1.5.0 (Beta)\n"
        "  \xe2\x80\xa2  New: theme \"Circuit board\" in addition to Carbon (Settings > Theme)\n"
        "  \xe2\x80\xa2  New: glass knobs with a glowing ring in both themes (Knob LED on or off)\n"
        "  \xe2\x80\xa2  New: tempo fader instead of the wheel, always rests in the centre: the further you drag, the faster it changes (Tempo Fader LED on or off)\n"
        "  \xe2\x80\xa2  Improved: preset buttons all in petrol, curve buttons centred\n\n"
        "1.4.14 (Beta)\n"
        "  \xe2\x80\xa2  Improved: the mouse cursor also shows the finger over knobs and the tempo wheel, and the fist while dragging\n\n"
        "1.4.13 (Beta)\n"
        "  \xe2\x80\xa2  New: knobs turn around their centre, the line always points to the mouse while dragging (Shift or Ctrl = finer)\n"
        "  \xe2\x80\xa2  Improved: the mouse cursor shows the finger on everything you can click\n"
        "  \xe2\x80\xa2  Improved: the default mouse cursor is the normal Windows arrow everywhere\n\n"
        "1.4.12 (Beta)\n"
        "  \xe2\x80\xa2  New: choose a mouse cursor with index finger or middle finger (Settings > Mouse cursor)\n"
        "  \xe2\x80\xa2  Improved: all mouse cursors redrawn in one consistent style\n"
        "  \xe2\x80\xa2  Fix: The standalone app now keeps changed settings after a restart\n\n"
        "1.4.11 (Beta)\n"
        "  \xe2\x80\xa2  Improved: legal texts name the logo font Hypik in its own section\n\n"
        "1.4.10 (Beta)\n"
        "  \xe2\x80\xa2  New: installer asks at the end: close, open DAW or open standalone\n"
        "  \xe2\x80\xa2  Improved: installer removes old versions without asking\n\n"
        "1.4.9 (Beta)\n"
        "  \xe2\x80\xa2  New: legal texts (terms of use, privacy, licences) under TIPS > Legal\n"
        "  \xe2\x80\xa2  New: badge below the lettering shows the phase (beta)\n"
        "  \xe2\x80\xa2  Improved: changelog shows the type of change (New, Improved, Fix, Internal)\n"
        "  \xe2\x80\xa2  Improved: tips mention Claude (AI), support is now called Support & social media\n\n"
        "1.4.8 (Beta)\n"
        "  \xe2\x80\xa2  Improved: Updates are checked against the checksum (SHA-256) from GitHub before installing\n\n"
        "1.4.7 (Beta)\n"
        "  \xe2\x80\xa2  New: Housi logo on the console, sharp at every zoom\n\n"
        "1.4.6 (Beta)\n"
        "  \xe2\x80\xa2  Improved: Automatic update check on start is now off by default (switch on under Settings > Updates)\n\n"
        "1.4.5 (Beta)\n"
        "  \xe2\x80\xa2  New: SHUTTERED lettering and new \"SH\" icon, colourful and sharp at every zoom\n\n"
        "1.4.4 (Beta)\n"
        "  \xe2\x80\xa2  Improved: Updates now come from github.com/housi666/Shuttered\n\n"
        "1.4.3 (Beta)\n"
        "  \xe2\x80\xa2  Internal: Shuttered is beta again: new features are tested first, updates keep working\n\n"
        "1.4.2\n"
        "  \xe2\x80\xa2  Improved: At 1180 x 680 the console fills the whole height, the preset bar adapts to narrow windows\n\n"
        "1.4.1\n"
        "  \xe2\x80\xa2  Improved: Zoom like RoutedMidi: the mouse wheel zooms (over knobs Ctrl + mouse wheel), the interface fills the whole window width\n"
        "  \xe2\x80\xa2  Improved: Every new window opens at the last used size (1180 x 680 on first start)\n\n"
        "1.4.0\n"
        "  \xe2\x80\xa2  New: Zoom: the interface fits the window size, Ctrl + mouse wheel in 10 % steps\n"
        "  \xe2\x80\xa2  Improved: All buttons in the RoutedMidi glass style, coloured, with shine band and click animation in cyan\n"
        "  \xe2\x80\xa2  Fix: Mouse cursor in the settings menu fixed\n"
        "  \xe2\x80\xa2  New: Footer: Shuttered, version, Made by Housi, Coded with Claude\n\n"
        "1.3.0\n"
        "  \xe2\x80\xa2  New: name Shuttered (look and presets unchanged)\n"
        "  \xe2\x80\xa2  Improved: Files are now called Shuttered.exe and Shuttered.vst3, in Reaper \"VST3: Shuttered\"\n"
        "  \xe2\x80\xa2  Improved: Presets and settings are taken over automatically on first start\n"
        "  \xe2\x80\xa2  Improved: Installer completely removes the old \"Housi-Shuttered\"\n"
        "  \xe2\x80\xa2  Internal: sequential build number instead of timestamp\n\n"
        "1.2.1\n"
        "  \xe2\x80\xa2  Test update: checks update notice, download window and installation\n\n"
        "1.2.0\n"
        "  \xe2\x80\xa2  On start the changelog only shows the newest version (everything under TIPS > Changelog)\n"
        "  \xe2\x80\xa2  Settings: new \"Support & socials\" button \xe2\x80\x93 opens the tips, the social links flash yellow 3 times\n"
        "  \xe2\x80\xa2  Installer and program name Housi Guntern (@housi_666) as publisher\n"
        "  \xe2\x80\xa2  Uninstalling now removes the plugin completely (Reaper must be closed)\n\n"
        "1.1.1\n"
        "  \xe2\x80\xa2  Test update: checks installing directly from the app\n\n"
        "1.1.0\n"
        "  \xe2\x80\xa2  Install updates directly from the app or plugin\n"
        "  \xe2\x80\xa2  Download window with progress bar, can be cancelled\n"
        "  \xe2\x80\xa2  Confirmation before installing, installer starts automatically\n\n"
        "1.0.1\n"
        "  \xe2\x80\xa2  Crosshair: hitmarker now appears exactly in the centre (no offset)\n"
        "  \xe2\x80\xa2  Hand cursor: click point corrected\n\n"
        "1.0.0\n"
        "  \xe2\x80\xa2  The finished version of Housi-Shuttered is here!\n"
        "  \xe2\x80\xa2  Welcome window with info on sharing, support and donations\n"
        "  \xe2\x80\xa2  Beta notice replaced by \"Important notice\"\n"
        "  \xe2\x80\xa2  Update notice shows the changelog of the new version\n\n"
        "0.15.0\n"
        "  \xe2\x80\xa2  New mouse cursors: hand, crosshair or default (Settings > Mouse cursor)\n"
        "  \xe2\x80\xa2  Hand: open, closed while pressing, pointing over buttons\n"
        "  \xe2\x80\xa2  Crosshair: hitmarker on click, briefly opens in red \xe2\x80\x93 like in a shooter\n\n"
        "0.14.1\n"
        "  \xe2\x80\xa2  Test update: checks that the update function works\n\n"
        "0.14.0\n"
        "  \xe2\x80\xa2  New name: Housi-Shuttered (look unchanged)\n"
        "  \xe2\x80\xa2  Presets and settings are taken over automatically\n"
        "  \xe2\x80\xa2  Updates now come from github.com/housi666/Housi-Shuttered\n"
        "  \xe2\x80\xa2  Installer completely removes the old \"Housi Shutter\"\n\n"
        "0.13.1\n"
        "  \xe2\x80\xa2  Installer removes old versions: old JSFX version, duplicate plugins, old plugin leftovers\n"
        "  \xe2\x80\xa2  Installer resets the Reaper plugin list and requires Reaper to be closed\n\n"
        "0.13.0\n"
        "  \xe2\x80\xa2  Update function: checks GitHub for new versions\n"
        "  \xe2\x80\xa2  Settings > Updates: automatically on start (can be switched off) and \"Check now\"\n"
        "  \xe2\x80\xa2  Notice with changes, button to the download page, skip a version\n\n"
        "0.12.5\n"
        "  \xe2\x80\xa2  Tips: Bandcamp link added, all social links with icons\n\n"
        "0.12.4\n"
        "  \xe2\x80\xa2  Manual (tips and ANLEITUNG.txt) brought up to date\n\n"
        "0.12.3\n"
        "  \xe2\x80\xa2  On start the transport is set to stop instead of play\n\n"
        "0.12.2\n"
        "  \xe2\x80\xa2  Phase (beta) is shown together with the version number\n"
        "  \xe2\x80\xa2  build.bat shows version and phase\n\n"
        "0.12.1\n"
        "  \xe2\x80\xa2  Flashing LEDs for SYNC KNOBS now completely green\n"
        "  \xe2\x80\xa2  SYNC KNOBS stored separately per mode (with and without sync)\n\n"
        "0.12.0\n"
        "  \xe2\x80\xa2  Housi Shutter is now beta (instead of pre-alpha)\n"
        "  \xe2\x80\xa2  SYNC KNOBS also couples LENGTH (without sync) \xe2\x80\x93 always the active pair\n"
        "  \xe2\x80\xa2  When switched on, the LENGTH LEDs flash green 3 times too\n\n"
        "0.11.2\n"
        "  \xe2\x80\xa2  SYNC KNOBS also in the MUTE section \xe2\x80\x93 both buttons switch together\n"
        "  \xe2\x80\xa2  The pressed side sets the value (sound or mute)\n"
        "  \xe2\x80\xa2  On start a final message: zoom with Ctrl + mouse wheel\n\n"
        "0.11.1\n"
        "  \xe2\x80\xa2  Status below the BPM value (e.g. tempo from project) as a small display\n\n"
        "0.11.0\n"
        "  \xe2\x80\xa2  New wrench symbol for the settings\n"
        "  \xe2\x80\xa2  BPM display: value centred, display as high as the value\n"
        "  \xe2\x80\xa2  SYNC LINK is now SYNC KNOBS: stays on until switched off manually\n"
        "  \xe2\x80\xa2  SYNC KNOBS: both knobs move together, even if only one is turned\n"
        "  \xe2\x80\xa2  When switched on, the LEDs of both knobs flash green 3 times\n\n"
        "0.10.0\n"
        "  \xe2\x80\xa2  Zoom menu at the top right next to TIPS\n"
        "  \xe2\x80\xa2  SYNC LINK button: matches LENGTH SYNC of sound and mute\n"
        "  \xe2\x80\xa2  Notice on start showing where the manual is (\"Don't show again\" possible)\n"
        "  \xe2\x80\xa2  Curve menu with example symbols\n"
        "  \xe2\x80\xa2  Changelog and pre-alpha opened from tips return to the tips\n\n"
        "0.9.0\n"
        "  \xe2\x80\xa2  MUTE button at the bottom right (not stored in presets)\n"
        "  \xe2\x80\xa2  SYNC is now DAW SYNC (locked in the standalone app)\n"
        "  \xe2\x80\xa2  New BPM SYNC button: free tempo, also in the plugin\n"
        "  \xe2\x80\xa2  Zoom with Ctrl + mouse wheel, plugin starts at 75 %\n"
        "  \xe2\x80\xa2  Arrow markings on the tempo wheel\n"
        "  \xe2\x80\xa2  Tips: complete manual with categories, search and support (@housi_666)\n\n"
        "0.8.0\n"
        "  \xe2\x80\xa2  Settings behind the wrench (top right) with collapsible sections\n"
        "  \xe2\x80\xa2  Appearance, language, window, zoom and audio now in the settings\n"
        "  \xe2\x80\xa2  Fullscreen and window mode (default: fullscreen, zoom 125 %), F11 and Esc\n"
        "  \xe2\x80\xa2  Reset to defaults (asks first)\n"
        "  \xe2\x80\xa2  TIPS button at the top right\n\n"
        "0.7.0\n"
        "  \xe2\x80\xa2  Record button, coupled with Reaper in both directions when SYNC is on\n"
        "  \xe2\x80\xa2  Coloured transport buttons: play green, pause yellow, stop blue, record red\n"
        "  \xe2\x80\xa2  Sync knobs and values can only be changed when SYNC is on\n"
        "  \xe2\x80\xa2  First start: pre-alpha notice, changelog and audio safety mute\n\n"
        "0.6.0\n"
        "  \xe2\x80\xa2  Play, pause and stop \xe2\x80\x93 coupled with Reaper when SYNC is on\n\n"
        "0.5.0\n"
        "  \xe2\x80\xa2  Themes: light, dark, auto (follow Windows)\n"
        "  \xe2\x80\xa2  SHUTTER lettering in Housi style, new icon, Housi logo on the console\n\n"
        "0.4.0\n"
        "  \xe2\x80\xa2  German and English\n"
        "  \xe2\x80\xa2  Factory presets protected, duplicate presets\n\n"
        "0.3.0\n"
        "  \xe2\x80\xa2  Carbon console, tempo wheel, curves for attack and release\n"
        "  \xe2\x80\xa2  Zoom independent of window size, movable displays\n"
        "  \xe2\x80\xa2  Tips, messages, apply, screen reflection\n\n"
        "0.2.0\n"
        "  \xe2\x80\xa2  Freely resizable window, modern screen, Inter font\n"
        "  \xe2\x80\xa2  BPM entry, sync selection menu, invert animation\n\n"
        "0.1.1\n"
        "  \xe2\x80\xa2  Console look with LED knobs, presets, draggable display\n"
        "  \xe2\x80\xa2  Sync in note values, BPM display, invert, automatic version number");

    if (latestOnly)
    {
        // Beim Start nur die neueste Version zeigen
        const auto latest = text.upToFirstOccurrenceOf ("\n\n", false, false).trim();
        const auto shortText = latest + "\n\n"
            + Lang::t ("Den kompletten Changelog aller Versionen findest du oben rechts unter TIPPS > Changelog.",
                       "You can find the complete changelog of all versions at the top right under TIPS > Changelog.");
        info.show (Lang::t ("Neu in Shuttered ", "New in Shuttered ") + HOUSI_VERSION, shortText,
                   Lang::t ("Weiter", "Continue"), then, {}, nullptr, then);
        return;
    }

    info.show (de ("Changelog  \xc2\xb7  Shuttered ") + HOUSI_VERSION + " " + HOUSI_PHASE, text,
               Lang::t ("Weiter", "Continue"), then, {}, nullptr, then);
}

void MainPanel::showManualHint (std::function<void()> then)
{
    const auto text = Lang::t (
        "Die komplette Anleitung findest du oben rechts unter TIPPS \xe2\x80\x93 direkt links neben dem Gabelschl\xc3\xbcssel.\n\n"
        "  \xe2\x80\xa2  Alle Funktionen nach Kategorien, zum Aufklappen\n"
        "  \xe2\x80\xa2  Suchfeld, um schnell etwas zu finden\n"
        "  \xe2\x80\xa2  Changelog und wichtiger Hinweis\n"
        "  \xe2\x80\xa2  Support: Housi auf Instagram und TikTok (@housi_666)\n\n"
        "Dieser Hinweis erscheint bei jedem Start, bis du \xc2\xabNie wieder anzeigen\xc2\xbb w\xc3\xa4hlst.",
        "You can find the complete manual at the top right under TIPS \xe2\x80\x93 right next to the wrench.\n\n"
        "  \xe2\x80\xa2  All functions by category, collapsible\n"
        "  \xe2\x80\xa2  Search field to find things quickly\n"
        "  \xe2\x80\xa2  Changelog and important notice\n"
        "  \xe2\x80\xa2  Support: Housi on Instagram and TikTok (@housi_666)\n\n"
        "This notice appears on every start until you choose \"Don't show again\".");

    auto done = [this, then]
    {
        blinkFrames = 126; // Tipps-Taste blinkt 3x
        if (then) then();
    };

    info.show (Lang::t ("Wo finde ich die Anleitung?", "Where is the manual?"), text,
               Lang::t ("OK", "OK"), done,
               Lang::t ("Nie wieder anzeigen", "Don't show again"),
               [this, done]
               {
                   setSetting ("manualHintNever", true);
                   info.close();
                   done();
               },
               done);
}

void MainPanel::showAudioNotice (std::function<void()> then)
{
    const auto text = Lang::t (
        "Aus Sicherheitsgr\xc3\xbc" "nden ist der Ton beim ersten Start stummgeschaltet. So entstehen keine lauten R\xc3\xbc" "ckkopplungen.\n\n"
        "Stelle zuerst unter AUDIO dein Audio-Interface ein (Eingang und Ausgang) und gib den Ton danach frei.\n\n"
        "Tipp: Verwende Kopfh\xc3\xb6" "rer, wenn Mikrofon und Lautsprecher im selben Raum sind.\n\n"
        "Solange der Ton stumm ist, zeigt die Anzeige oben einen roten Hinweis \xe2\x80\x93 ein Klick darauf gibt den Ton ebenfalls frei.",
        "For safety reasons the audio is muted on the first start. This prevents loud feedback.\n\n"
        "First set up your audio interface under AUDIO (input and output), then enable the audio.\n\n"
        "Tip: use headphones if microphone and speakers are in the same room.\n\n"
        "While the audio is muted, a red notice is shown at the top of the display \xe2\x80\x93 clicking it also enables the audio.");

    info.show (Lang::t ("Ton ist stummgeschaltet", "Audio is muted"), text,
               Lang::t ("Ton freigeben", "Enable audio"),
               [this, then]
               {
                   proc.releaseSafetyMute();
                   toast.show (Lang::t ("Ton freigegeben", "Audio enabled"));
                   if (then) then();
               },
               Lang::t ("Audio-Einstellungen", "Audio settings"),
               [this] { if (onAudioSettings) onAudioSettings(); },
               then);
}

void MainPanel::darkModeSettingChanged()
{
    if (Theme::mode() == Theme::Auto)
        applyTheme();
}

void MainPanel::applyTheme()
{
    if (auto* lf = dynamic_cast<ConsoleLookAndFeel*> (&getLookAndFeel()))
        lf->applyTheme();

    if (auto* top = getTopLevelComponent())
    {
        top->sendLookAndFeelChange();
        top->repaint();
    }

    applyCursor();
    layoutBar();
    repaint();
}

// Der Mauszeiger für jede Fläche der Oberfläche, auch in den Auswahlmenüs (JUCE fragt bei jeder Mausbewegung).
// Neue Tasten und Auswahlfelder sind automatisch dabei, eigene Klickflächen melden sich über CursorTheme::Zones.
std::optional<MouseCursor> MainPanel::cursorFor (Component& c)
{
    if (cursorMode == CursorTheme::Standard)
        return cursors.normal;

    if (&c != this && ! isParentOf (&c))
    {
        if (c.getTopLevelComponent() == getTopLevelComponent())
            return {};   // Fensterrand des Plugins

        // Auswahlmenü (eigenes Fenster): anklickbare Zeilen
        auto* handler = c.getAccessibilityHandler();
        return handler != nullptr && handler->getActions().contains (AccessibilityActionType::press) ? cursors.pointer : cursors.normal;
    }

    for (auto* p = &c; p != this; p = p->getParentComponent())
    {
        if (dynamic_cast<ScrollBar*> (p) != nullptr)
            break;
        if (dynamic_cast<TextEditor*> (p) != nullptr)
            return MouseCursor (MouseCursor::IBeamCursor);
    }

    if (mousePressed && Desktop::getInstance().getMainMouseSource().isDragging())
        return cursors.pressed;

    for (auto* p = &c; p != this; p = p->getParentComponent())
    {
        if (auto* zones = dynamic_cast<CursorTheme::Zones*> (p))
        {
            const auto zone = zones->zoneAt (p->getMouseXYRelative());
            if (zone == CursorTheme::Zone::LeftRight)
                return MouseCursor (MouseCursor::LeftRightResizeCursor);
            return zone == CursorTheme::Zone::Button ? cursors.pointer : cursors.normal;
        }

        auto* label = dynamic_cast<Label*> (p);   // Wert unter dem Regler: anklicken und eintippen
        if (dynamic_cast<Button*> (p) != nullptr || dynamic_cast<ComboBox*> (p) != nullptr || (label != nullptr && label->isEditable()))
            return p->isEnabled() ? cursors.pointer : cursors.normal;
    }
    return cursors.normal;
}

//==============================================================================
// Infofenster beim Darüberschweben (Rules P69)
void MainPanel::fillInfos()
{
    auto& i = infos;
    // Presets
    i.set (presetBox, "Preset w\xc3\xa4hlen\nMit < und > bl\xc3\xa4ttern",
           "Choose a preset\nStep through with < and >");
    i.set (prevButton, "Vorheriges Preset",
           "Previous preset");
    i.set (nextButton, "N\xc3\xa4" "chstes Preset",
           "Next preset");
    i.set (saveButton, "Speichert die Werte im aktuellen Preset\nBei Werks-Presets wird ein eigenes angelegt",
           "Saves the values to the current preset\nFor factory presets a new one is created");
    i.set (saveAsButton, "Speichert die Werte als neues Preset",
           "Saves the values as a new preset");
    i.set (duplicateButton, "Legt eine Kopie des Presets an",
           "Creates a copy of the preset");
    i.set (renameButton, "Benennt das eigene Preset um",
           "Renames your own preset");
    i.set (deleteButton, "L\xc3\xb6scht das eigene Preset",
           "Deletes your own preset");
    i.set (applyButton, "Nimmt die aktuellen Werte als neuen Ausgangspunkt\nDie gelben Markierungen verschwinden",
           "Takes the current values as the new starting point\nThe yellow marks disappear");
    i.set (zoomBarBox, "Gr\xc3\xb6sse der Oberfl\xc3\xa4" "che\nEinpassen = Standardgr\xc3\xb6sse",
           "Size of the interface\nFit = default size");
    i.set (tipsButton, "Anleitung mit Suche, Changelog, Rechtstexte und Support",
           "Manual with search, changelog, legal and support");
    i.set (settingsButton, "Einstellungen: Theme, Sprache, Fenster, Mauszeiger, Infofenster und Updates",
           "Settings: theme, language, window, mouse cursor, info window and updates");

    // Anzeige
    i.set (envelope, "Zeigt einen Durchgang\nViolette Punkte ziehen = Attack und Release\nLinie ziehen = L\xc3\xa4ngen\nDoppelklick = Standardwert",
           "Shows one cycle\nDrag the violet points = attack and release\nDrag the line = lengths\nDouble-click = default value");
    i.set (envelope.grip, "Ziehen, um die beiden Anzeigen zu tauschen",
           "Drag to swap the two displays");
    i.set (muteChip, "Schaltet den Ton ein\nVorher die Lautst\xc3\xa4rke leise stellen",
           "Enables the audio\nTurn the volume down first");
    tempoCard.addInfos (i);

    // Potis
    i.set (knobs[kIn].slider, "Pegel am Eingang\nDoppelklick = 0 dB\nZahl anklicken = eintippen",
           "Input level\nDouble-click = 0 dB\nClick the number = type");
    i.set (knobs[kVolume].slider, "Lautst\xc3\xa4rke in Prozent\nDoppelklick = 100 %\nZahl anklicken = eintippen",
           "Volume in percent\nDouble-click = 100 %\nClick the number = type");
    i.set (knobs[kOut].slider, "Pegel am Ausgang\nDoppelklick = 0 dB\nZahl anklicken = eintippen",
           "Output level\nDouble-click = 0 dB\nClick the number = type");
    i.set (knobs[kSoundMs].slider, "Wie lange der Ton durchgeht, in Millisekunden\nGilt ohne Sync",
           "How long the sound passes, in milliseconds\nApplies without sync");
    i.set (knobs[kSoundNote].slider, "Wie lange der Ton durchgeht, als Notenwert\nGilt mit DAW SYNC oder BPM SYNC",
           "How long the sound passes, as a note value\nApplies with DAW SYNC or BPM SYNC");
    i.set (knobs[kSoundAttack].slider, "Blendet den Ton am Anfang von SOUND ein",
           "Fades the sound in at the start of SOUND");
    i.set (knobs[kSoundRelease].slider, "Blendet den Ton am Ende von SOUND aus",
           "Fades the sound out at the end of SOUND");
    i.set (knobs[kMuteMs].slider, "Wie lange der Ton stumm ist, in Millisekunden\nGilt ohne Sync",
           "How long the sound is muted, in milliseconds\nApplies without sync");
    i.set (knobs[kMuteNote].slider, "Wie lange der Ton stumm ist, als Notenwert\nGilt mit DAW SYNC oder BPM SYNC",
           "How long the sound is muted, as a note value\nApplies with DAW SYNC or BPM SYNC");
    i.set (knobs[kMuteAttack].slider, "Blendet den Ton am Anfang von MUTE aus",
           "Fades the sound out at the start of MUTE");
    i.set (knobs[kMuteRelease].slider, "Blendet den Ton am Ende von MUTE wieder ein",
           "Fades the sound back in at the end of MUTE");
    i.set (soundNoteBox, "Notenwert f\xc3\xbcr die L\xc3\xa4nge von SOUND",
           "Note value for the length of SOUND");
    i.set (muteNoteBox, "Notenwert f\xc3\xbcr die L\xc3\xa4nge von MUTE",
           "Note value for the length of MUTE");
    for (auto* c : { &curveSA, &curveSR, &curveMA, &curveMR })
        i.set (*c, "Form der Kurve w\xc3\xa4hlen, zum Beispiel Linear oder S-Kurve",
           "Choose the curve shape, for example linear or S-curve");
    i.set (linkButton, "Koppelt die L\xc3\xa4ngen von SOUND und MUTE\nBeim Einschalten \xc3\xbc" "bernimmt MUTE den Wert von SOUND",
           "Couples the lengths of SOUND and MUTE\nWhen switched on, MUTE takes the value of SOUND");
    i.set (linkButtonMute, "Koppelt die L\xc3\xa4ngen von SOUND und MUTE\nBeim Einschalten \xc3\xbc" "bernimmt SOUND den Wert von MUTE",
           "Couples the lengths of SOUND and MUTE\nWhen switched on, SOUND takes the value of MUTE");

    // Mode
    i.set (syncButton, "Tempo und Takt vom Projekt \xc3\xbc" "bernehmen\nTransport mit Reaper koppeln\nNur im Plugin",
           "Follow tempo and position of the project\nCouple the transport with Reaper\nPlugin only");
    i.set (bpmSyncButton, "Eigenes, freies Tempo, unabh\xc3\xa4ngig vom Projekt",
           "Own free tempo, independent of the project");
    i.set (invertButton, "Vertauscht SOUND und MUTE",
           "Swaps SOUND and MUTE");
    i.set (killButton, "Gedr\xc3\xbc" "ckt halten: Der Ton l\xc3\xa4uft ohne Shutter durch\nLoslassen: Der Shutter wirkt wieder\nAutomatisierbar als \xc2\xabKill\xc2\xbb",
           "Hold down: the sound passes without the shutter\nRelease: the shutter works again\nCan be automated as \"Kill\"");
    i.set (playButton, "Startet den Shutter\nMit DAW SYNC steuert die Taste Reaper",
           "Starts the shutter\nWith DAW SYNC the button controls Reaper");
    i.set (pauseButton, "H\xc3\xa4lt den Shutter an\nMit DAW SYNC steuert die Taste Reaper",
           "Holds the shutter\nWith DAW SYNC the button controls Reaper");
    i.set (stopButton, "Stoppt den Shutter\nDer Ton l\xc3\xa4uft ohne Gate durch\nMit DAW SYNC steuert die Taste Reaper",
           "Stops the shutter\nThe sound passes without the gate\nWith DAW SYNC the button controls Reaper");
    i.set (recordButton, "Startet und stoppt die Aufnahme in Reaper\nNur mit DAW SYNC",
           "Starts and stops recording in Reaper\nOnly with DAW SYNC");

    settings.addInfos (i);
    tips.addInfos (i);
}

String MainPanel::infoFor (Component& c) const
{
    if (&c == &powerButton)
        return powerButton.getToggleState()
                   ? Lang::t ("Shuttered ist eingeschaltet\nKlick = aus: Der Ton l\xc3\xa4uft unver\xc3\xa4ndert durch\nAnzeigen und LEDs werden dunkel",
                              "Shuttered is on\nClick = off: the sound passes unchanged\nDisplays and LEDs go dark")
                   : Lang::t ("Shuttered ist ausgeschaltet\nDer Ton l\xc3\xa4uft unver\xc3\xa4ndert durch\nKlick = ein",
                              "Shuttered is off\nThe sound passes unchanged\nClick = on");

    // Punkte und Linie der Hüllkurve zeigen schon selbst ihren Wert an
    if (&c == &envelope && envelope.zoneAt (c.getMouseXYRelative()) != CursorTheme::Zone::None)
        return {};

    return infos.find (&c, this);
}

void TempoCard::addInfos (InfoTexts& i)
{
    i.set (bpm, "Tempo in BPM\nAnklicken und eintippen\nMit DAW SYNC kommt es vom Projekt",
           "Tempo in BPM\nClick and type\nWith DAW SYNC it comes from the project");
    i.set (fader, "Nach oben ziehen = schneller\nNach unten ziehen = langsamer\nKurz antippen = ein Schritt\nShift = feiner",
           "Drag up = faster\nDrag down = slower\nShort nudge = one step\nShift = finer");
    i.set (fineButton, "Ein: Der Fader \xc3\xa4ndert das Tempo in Schritten von 0.1 BPM\nAus: in ganzen BPM",
           "On: the fader changes the tempo in steps of 0.1 BPM\nOff: in whole BPM");
    i.set (grip, "Ziehen, um die beiden Anzeigen zu tauschen",
           "Drag to swap the two displays");
}

void SettingsPanel::addInfos (InfoTexts& i)
{
    i.set (themeAuto, "Hell oder dunkel, wie in Windows eingestellt",
           "Light or dark, as set in Windows");
    i.set (themeLight, "Helle Oberfl\xc3\xa4" "che",
           "Light interface");
    i.set (themeDark, "Dunkle Oberfl\xc3\xa4" "che",
           "Dark interface");
    i.set (lookCarbon, "Pult aus Carbon",
           "Console made of carbon");
    i.set (lookBoard, "Glasplatten \xc3\xbc" "ber einer Leiterplatte, immer dunkel",
           "Glass plates above a circuit board, always dark");
    for (auto* b : { &knobLedOn, &knobLedOff })
        i.set (*b, "Leuchtender Ring in den Potis\nDie LED-Punkte rundherum bleiben",
           "Glowing ring in the knobs\nThe LED dots around them stay");
    for (auto* b : { &faderLedOn, &faderLedOff })
        i.set (*b, "Ein: leuchtender Griff am Tempo-Fader\nAus: Kappe",
           "On: glowing handle on the tempo fader\nOff: cap");
    for (auto* b : { &infoOn, &infoOff })
        i.set (*b, "Zeigt kurze Erkl\xc3\xa4rungen wie diese\nErscheint, wenn die Maus auf einem Element ruht",
           "Shows short explanations like this one\nAppears when the mouse rests on an element");
    i.set (winFull, "Nur in der App\nAuch mit F11",
           "App only\nAlso with F11");
    i.set (winWindow, "Nur in der App\nAuch mit Esc",
           "App only\nAlso with Esc");
    i.set (zoomBox, "Gr\xc3\xb6sse der Oberfl\xc3\xa4" "che",
           "Size of the interface");
    i.set (curHand, "Hand, die mit dem Zeigefinger zeigt",
           "Hand pointing with the index finger");
    i.set (curHandMiddle, "Hand, die mit dem Mittelfinger zeigt",
           "Hand pointing with the middle finger");
    i.set (curCross, "Fadenkreuz mit Hitmarker beim Klicken",
           "Crosshair with a hitmarker when you click");
    i.set (curStd, "Normaler Mauszeiger von Windows",
           "Normal Windows cursor");
    i.set (audioOpen, "Eingang, Ausgang und Puffergr\xc3\xb6sse w\xc3\xa4hlen",
           "Choose input, output and buffer size");
    i.set (audioRelease, "Schaltet den Ton ein\nVorher die Lautst\xc3\xa4rke leise stellen",
           "Enables the audio\nTurn the volume down first");
    i.set (updAuto, "Sucht beim Start h\xc3\xb6" "chstens alle 12 Stunden nach einer neuen Version",
           "Checks for a new version on start, at most every 12 hours");
    i.set (updNow, "Fragt bei GitHub nach einer neuen Version",
           "Asks GitHub for a new version");
    i.set (resetButton, "Setzt alles auf die Standardwerte zur\xc3\xbc" "ck\nMit Nachfrage\nEigene Presets bleiben",
           "Resets everything to defaults\nAsks first\nYour own presets are kept");
    i.set (supportButton, "Kontakt zu Housi und Links",
           "Contact to Housi and links");
}

void TipsPanel::addInfos (InfoTexts& i)
{
    i.set (changelogButton, "Alle Neuerungen der Versionen",
           "What is new in each version");
    i.set (preAlphaButton, "Hinweis zu Haftung und Risiko",
           "Notice about liability and risk");
    i.set (legalButton, "Nutzungsbedingungen, Datenschutz und Lizenzen",
           "Terms of use, privacy and licences");
    i.set (instaButton, "\xc3\x96" "ffnet Instagram im Browser",
           "Opens Instagram in the browser");
    i.set (tiktokButton, "\xc3\x96" "ffnet TikTok im Browser",
           "Opens TikTok in the browser");
    i.set (bandcampButton, "\xc3\x96" "ffnet Bandcamp im Browser",
           "Opens Bandcamp in the browser");
}

void MainPanel::applyCursor()
{
    cursorMode = CursorTheme::mode();
    cursors = CursorTheme::cursorsFor (cursorMode);
    Desktop::getInstance().getMainMouseSource().forceMouseCursorUpdate();
}

void MainPanel::setStandalone (bool isStandalone)
{
    if (standalone == isStandalone)
        return;
    standalone = isStandalone;
    settings.standalone = standalone;
    layoutScreen (false);
}

void MainPanel::setZoomDisplay (float z)
{
    settings.setZoomDisplay (z);

    for (int i = 0; i < numZoomValues; ++i)
        if (std::abs (zoomValues[i] - z) < 0.005f)
        {
            zoomBarBox.setSelectedId (i + 1, dontSendNotification);
            return;
        }
    zoomBarBox.setText (String (roundToInt (z * 100.0f)) + " %", dontSendNotification);
}

void MainPanel::setLink (bool on, bool fromMute)
{
    proc.linkFlag() = on; // gilt nur für den aktuellen Modus
    linkButton.setToggleState (on, dontSendNotification);
    linkButtonMute.setToggleState (on, dontSendNotification);

    if (! on)
    {
        toast.show (Lang::t ("SYNC KNOBS aus", "SYNC KNOBS off"));
        return;
    }

    // Die gedr\xc3\xbc" "ckte Seite gibt den Wert vor (aktives Reglerpaar: L\xc3\x84NGE SYNC oder L\xc3\x84NGE)
    alignPair (fromMute);

    flashFrames = 48; // 3x kurz gr\xc3\xbcn aufleuchten
    toast.show (Lang::t ("SYNC KNOBS an \xe2\x80\x93 beide Seiten laufen gemeinsam", "SYNC KNOBS on \xe2\x80\x93 both sides move together"));
}

void MainPanel::alignPair (bool fromMute)
{
    const bool syncOn = proc.param ("sync") > 0.5f;
    const char* src = syncOn ? (fromMute ? "muteNote" : "soundNote") : (fromMute ? "muteMs" : "soundMs");
    const char* dst = syncOn ? (fromMute ? "soundNote" : "muteNote") : (fromMute ? "soundMs" : "muteMs");

    if (auto* p = proc.apvts.getParameter (dst))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (proc.param (src)));
        p->endChangeGesture();
    }

    linkSound = proc.noteIndex ("soundNote");
    linkMute  = proc.noteIndex ("muteNote");
    linkSoundMs = proc.param ("soundMs");
    linkMuteMs  = proc.param ("muteMs");
    linkSyncOn  = syncOn;
}

void MainPanel::syncKnobsTick()
{
    // Gekoppelt: wird einer der beiden Regler ver\xc3\xa4ndert, folgt der andere.
    // Mit Sync: L\xc3\x84NGE SYNC, ohne Sync: L\xc3\x84NGE (ms) \xe2\x80\x93 jeweils das aktive Paar.
    const bool syncOn = proc.param ("sync") > 0.5f;
    if (syncOn != linkSyncOn)
    {
        // Modus gewechselt: SYNC KNOBS zeigt den eigenen Zustand dieses Modus (Standard: aus)
        linkSound = proc.noteIndex ("soundNote");
        linkMute  = proc.noteIndex ("muteNote");
        linkSoundMs = proc.param ("soundMs");
        linkMuteMs  = proc.param ("muteMs");
        linkSyncOn  = syncOn;
        flashFrames = 0;
        for (int k : { (int) kSoundMs, (int) kSoundNote, (int) kMuteMs, (int) kMuteNote })
            knobs[(size_t) k].slider.getProperties().set ("flash", 0);
    }

    if (proc.linkFlag())
    {
        auto setValue = [this] (const char* id, float v)
        {
            if (auto* p = proc.apvts.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (v));
        };

        if (syncOn)
        {
            const int s = proc.noteIndex ("soundNote"), m = proc.noteIndex ("muteNote");
            if (s != linkSound && s != m)      { setValue ("muteNote", (float) s);  linkSound = linkMute = s; }
            else if (m != linkMute && m != s)  { setValue ("soundNote", (float) m); linkSound = linkMute = m; }
            else                               { linkSound = s; linkMute = m; }
        }
        else
        {
            const float s = proc.param ("soundMs"), m = proc.param ("muteMs");
            auto differs = [] (float a, float b) { return std::abs (a - b) > 0.001f; };
            if (differs (s, linkSoundMs) && differs (s, m))      { setValue ("muteMs", s);  linkSoundMs = linkMuteMs = s; }
            else if (differs (m, linkMuteMs) && differs (m, s))  { setValue ("soundMs", m); linkSoundMs = linkMuteMs = m; }
            else                                                 { linkSoundMs = s; linkMuteMs = m; }
        }
    }

    // LED-Blitz beim Einschalten: L\xc3\x84NGE und L\xc3\x84NGE SYNC von Sound und Mute
    if (flashFrames > 0)
    {
        --flashFrames;
        // 1 = alle LEDs grün, 2 = alle LEDs dunkel, 0 = normale Anzeige
        const int mode = flashFrames == 0 ? 0 : (((48 - flashFrames) / 8) % 2 == 0 ? 1 : 2);
        const int a = syncOn ? (int) kSoundNote : (int) kSoundMs;
        const int b = syncOn ? (int) kMuteNote  : (int) kMuteMs;
        for (int k : { a, b })
        {
            auto& sl = knobs[(size_t) k].slider;
            if ((int) sl.getProperties()["flash"] != mode)
            {
                sl.getProperties().set ("flash", mode);
                sl.repaint();
            }
        }
    }
}

void MainPanel::resetToDefaults()
{
    CursorTheme::setMode (CursorTheme::Hand);
    applyCursor();
    Theme::setMode (Theme::Auto);
    Design::set ({});
    Lang::resetToSystem();
    proc.screenSwapped = false;
    proc.tempoFine = true;
    proc.presets.load ("Init");

    proc.setPower (true);
    infoHover.setOn (true);
    proc.syncKnobs = false;
    proc.syncKnobsMs = false;
    linkButton.setToggleState (false, dontSendNotification);
    linkButtonMute.setToggleState (false, dontSendNotification);

    if (onZoomChange) onZoomChange (proc.wrapperType == AudioProcessor::wrapperType_Standalone ? 1.25f : 0.75f);
    if (onWindowMode) onWindowMode (true);

    applyTheme();
    applyLanguage();
    layoutScreen (true);
    refreshPresetBox();
    settings.open();
    toast.show (Lang::t ("Auf Standardwerte zur\xc3\xbc" "ckgesetzt", "Reset to defaults"));
}

//==============================================================================
void MainPanel::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    shownNames.clear();

    StringArray factory, user;
    for (const auto& n : proc.presets.getNames())
        (PresetManager::isFactory (n) ? factory : user).add (n);

    if (! factory.isEmpty())
    {
        presetBox.addSectionHeading (Lang::t ("Werks-Presets", "Factory presets"));
        for (const auto& n : factory) { shownNames.add (n); presetBox.addItem (n, shownNames.size()); }
    }
    if (! user.isEmpty())
    {
        presetBox.addSectionHeading (Lang::t ("Eigene Presets", "User presets"));
        for (const auto& n : user) { shownNames.add (n); presetBox.addItem (n, shownNames.size()); }
    }

    const auto current = proc.presets.getCurrent();
    const int idx = shownNames.indexOf (current);
    if (idx >= 0)
        presetBox.setSelectedId (idx + 1, dontSendNotification);
    else
        presetBox.setText (current.isEmpty() ? Lang::t ("(kein Preset)", "(no preset)") : current, dontSendNotification);

    shownPreset = current;
}

void MainPanel::savePreset()
{
    const auto current = proc.presets.getCurrent();

    if (PresetManager::isFactory (current))
    {
        toast.show (Lang::t ("Werks-Presets k\xc3\xb6" "nnen nicht \xc3\xbc" "berschrieben werden",
                             "Factory presets cannot be overwritten"), true);
        savePresetAs();
        return;
    }

    if (current.isNotEmpty() && proc.presets.exists (current))
    {
        if (proc.presets.save (current))
            toast.show ("Preset \"" + current + Lang::t ("\" gespeichert", "\" saved"));
        else
            toast.show (Lang::t ("Speichern fehlgeschlagen", "Saving failed"), true);
        refreshPresetBox();
    }
    else
    {
        savePresetAs();
    }
}

void MainPanel::savePresetAs()
{
    const auto current = proc.presets.getCurrent();
    String suggestion = current.isEmpty() ? Lang::t ("Mein Preset", "My preset") : current;
    if (PresetManager::isFactory (suggestion))
        suggestion = proc.presets.uniqueName (suggestion + " " + Lang::t ("Kopie", "Copy"));

    dialog.showInput (Lang::t ("Preset speichern als", "Save preset as"), suggestion,
        [this] (bool ok, String name)
        {
            name = PresetManager::sanitise (name);
            if (! ok || name.isEmpty())
                return;

            if (PresetManager::isFactory (name))
            {
                toast.show (Lang::t ("Dieser Name geh\xc3\xb6" "rt zu einem Werks-Preset", "This name belongs to a factory preset"), true);
                return;
            }

            if (proc.presets.exists (name))
            {
                dialog.showConfirm (Lang::t ("Preset \xc3\xbc" "berschreiben?", "Overwrite preset?"),
                                    "\"" + name + Lang::t ("\" existiert bereits. \xc3\x9c" "berschreiben?", "\" already exists. Overwrite it?"),
                                    [this, name] (bool ok2, String)
                                    {
                                        if (! ok2) return;
                                        proc.presets.save (name);
                                        refreshPresetBox();
                                        toast.show ("Preset \"" + name + Lang::t ("\" \xc3\xbc" "berschrieben", "\" overwritten"));
                                    });
            }
            else
            {
                if (proc.presets.save (name))
                    toast.show ("Preset \"" + name + Lang::t ("\" gespeichert", "\" saved"));
                else
                    toast.show (Lang::t ("Preset konnte nicht gespeichert werden", "Preset could not be saved"), true);
                refreshPresetBox();
            }
        });
}

void MainPanel::duplicatePreset()
{
    auto current = proc.presets.getCurrent();
    if (current.isEmpty())
        current = Lang::t ("Mein Preset", "My preset");

    const auto name = proc.presets.uniqueName (current + " " + Lang::t ("Kopie", "Copy"));
    if (proc.presets.save (name))
        toast.show (Lang::t ("Duplikat \"", "Duplicate \"") + name + Lang::t ("\" erstellt", "\" created"));
    else
        toast.show (Lang::t ("Duplizieren fehlgeschlagen", "Duplicating failed"), true);
    refreshPresetBox();
}

void MainPanel::renamePreset()
{
    const auto current = proc.presets.getCurrent();
    if (PresetManager::isFactory (current))
    {
        toast.show (Lang::t ("Werks-Presets k\xc3\xb6" "nnen nicht umbenannt werden", "Factory presets cannot be renamed"), true);
        return;
    }
    if (! proc.presets.exists (current))
    {
        toast.show (Lang::t ("Bitte zuerst ein Preset speichern", "Please save a preset first"), true);
        return;
    }

    dialog.showInput (Lang::t ("Preset umbenennen", "Rename preset"), current, [this, current] (bool ok, String name)
    {
        if (! ok || name.isEmpty() || name == current)
            return;

        if (proc.presets.rename (current, name))
            toast.show (Lang::t ("Umbenannt in \"", "Renamed to \"") + proc.presets.getCurrent() + "\"");
        else
            toast.show (Lang::t ("Name existiert bereits oder ist ung\xc3\xbc" "ltig", "Name already exists or is invalid"), true);
        refreshPresetBox();
    });
}

void MainPanel::deletePreset()
{
    const auto current = proc.presets.getCurrent();
    if (PresetManager::isFactory (current))
    {
        toast.show (Lang::t ("Werks-Presets k\xc3\xb6" "nnen nicht gel\xc3\xb6" "scht werden", "Factory presets cannot be deleted"), true);
        return;
    }
    if (! proc.presets.exists (current))
    {
        toast.show (Lang::t ("Kein gespeichertes Preset ausgew\xc3\xa4" "hlt", "No saved preset selected"), true);
        return;
    }

    dialog.showConfirm (Lang::t ("Preset l\xc3\xb6" "schen?", "Delete preset?"),
                        "\"" + current + Lang::t ("\" wird endg\xc3\xbc" "ltig gel\xc3\xb6" "scht.", "\" will be deleted permanently."),
        [this, current] (bool ok, String)
        {
            if (! ok) return;
            proc.presets.remove (current);
            refreshPresetBox();
            toast.show ("Preset \"" + current + Lang::t ("\" gel\xc3\xb6" "scht", "\" deleted"));
        });
}

void MainPanel::applySettings()
{
    const auto current = proc.presets.getCurrent();
    if (current.isNotEmpty() && proc.presets.exists (current) && ! PresetManager::isFactory (current))
    {
        proc.presets.save (current);
        toast.show (Lang::t ("In \"", "Applied to \"") + current + Lang::t ("\" \xc3\xbc" "bernommen", "\""));
    }
    else
    {
        proc.presets.acceptCurrent();
        toast.show (PresetManager::isFactory (current)
                        ? Lang::t ("\xc3\x9c" "bernommen \xe2\x80\x93 das Werks-Preset bleibt unver\xc3\xa4" "ndert", "Applied \xe2\x80\x93 the factory preset stays unchanged")
                        : Lang::t ("Einstellungen \xc3\xbc" "bernommen", "Settings applied"));
    }
    refreshPresetBox();
}

//==============================================================================
void MainPanel::applyLanguage()
{
    saveButton.setButtonText      (Lang::t ("SPEICHERN", "SAVE"));
    saveAsButton.setButtonText    (Lang::t ("SPEICHERN ALS", "SAVE AS"));
    duplicateButton.setButtonText (Lang::t ("DUPLIZIEREN", "DUPLICATE"));
    renameButton.setButtonText    (Lang::t ("UMBENENNEN", "RENAME"));
    deleteButton.setButtonText    (Lang::t ("L\xc3\x96" "SCHEN", "DELETE"));
    applyButton.setButtonText     (Lang::t ("\xc3\x9c" "BERNEHMEN", "APPLY"));
    tipsButton.setButtonText      (Lang::t ("TIPPS", "TIPS"));
    linkButton.setButtonText      ("SYNC KNOBS");
    linkButtonMute.setButtonText  ("SYNC KNOBS");
    zoomBarBox.changeItemText     (fitZoomId, Lang::t ("Einpassen", "Fit"));
    muteChip.setButtonText        (Lang::t ("TON STUMM \xe2\x80\x93 HIER FREIGEBEN", "AUDIO MUTED \xe2\x80\x93 CLICK TO ENABLE"));
    dirtyLabel.setText (Lang::t ("GE\xc3\x84" "NDERT", "MODIFIED"), dontSendNotification);
    presetBox.setTextWhenNothingSelected (Lang::t ("(kein Preset)", "(no preset)"));

    const char* namesDE[kNumKnobs] = { "IN", "VOLUME", "OUT", "L\xc3\x84" "NGE", "L\xc3\x84" "NGE SYNC", "ATTACK", "RELEASE",
                                       "L\xc3\x84" "NGE", "L\xc3\x84" "NGE SYNC", "ATTACK", "RELEASE" };
    const char* namesEN[kNumKnobs] = { "IN", "VOLUME", "OUT", "LENGTH", "LENGTH SYNC", "ATTACK", "RELEASE",
                                       "LENGTH", "LENGTH SYNC", "ATTACK", "RELEASE" };
    for (int i = 0; i < kNumKnobs; ++i)
        knobs[(size_t) i].label.setText (Lang::t (namesDE[i], namesEN[i]), dontSendNotification);

    setZoomDisplay (proc.uiZoom);

    refreshPresetBox();
    layoutBar();
    repaint();
}

//==============================================================================
// Anzeigen verschieben
void MainPanel::gripDown (Component& card, const MouseEvent& e)
{
    dragDown = e.getEventRelativeTo (this).position;
    dragStartPos = card.getPosition();
    card.toBehind (&glass);
}

void MainPanel::gripDrag (Component& card, const MouseEvent& e)
{
    const auto delta = e.getEventRelativeTo (this).position - dragDown;
    card.setTopLeftPosition (dragStartPos + delta.roundToInt());
}

void MainPanel::gripUp (Component& card, const MouseEvent&)
{
    Component& other = (&card == &envelope) ? static_cast<Component&> (tempoCard) : static_cast<Component&> (envelope);
    const bool cardWasLeft = dragStartPos.x < other.getX();
    const bool cardIsLeftNow = card.getBounds().getCentreX() < other.getBounds().getCentreX();

    if (cardWasLeft != cardIsLeftNow)
    {
        proc.screenSwapped = ! proc.screenSwapped;
        toast.show (Lang::t ("Anzeigen getauscht", "Displays swapped"));
    }
    layoutScreen (true);
}

//==============================================================================
void MainPanel::updateIndicators()
{
    const bool sync = proc.param ("sync") > 0.5f;
    const bool on = shownPower, lamps = lampsOn();   // Gerät ein, Lichter und Anzeigen an (nach dem LED-Test)

    auto setOff = [lamps] (Component& c)
    {
        if ((bool) c.getProperties()["off"] == lamps)
        {
            c.getProperties().set ("off", ! lamps);
            c.repaint();
        }
    };

    for (auto& k : knobs)
    {
        setOff (k.slider);
        const bool active = k.role == Role::LengthMs   ? ! sync
                          : k.role == Role::LengthNote ? sync
                          : true;
        const bool dirty = proc.presets.isDirty (k.paramID);

        Colour colour = ConsoleColours::green;
        switch (k.role)
        {
            case Role::IO:         colour = ConsoleColours::red; break;
            case Role::LengthMs:   colour = ConsoleColours::green; break;
            case Role::LengthNote: colour = ConsoleColours::green; break;
            case Role::Time:       colour = ConsoleColours::violet; break;
        }
        if (dirty && k.role != Role::LengthNote)
            colour = ConsoleColours::yellow;

        auto& props = k.slider.getProperties();
        const auto colourVar = ConsoleColours::toVar (colour);
        if ((bool) props["active"] != active || props["led"] != colourVar)
        {
            props.set ("active", active);
            props.set ("led", colourVar);
            k.slider.repaint();
        }

        const bool usable = on && (sync || k.role != Role::LengthNote);
        if (k.slider.isEnabled() != usable)
            k.slider.setEnabled (usable);

        k.label.setColour (Label::textColourId, dirty && lamps ? ConsoleColours::yellow
                                                               : (active && lamps ? ConsoleColours::silk : ConsoleColours::silk.withAlpha (0.4f)));
        k.slider.setColour (Slider::textBoxTextColourId, ! lamps ? Colours::transparentBlack : active ? ConsoleColours::text : ConsoleColours::text.withAlpha (0.35f));

        if (k.curve != nullptr)
        {
            const bool cd = proc.presets.isDirty (k.curve->paramID);
            if (cd != k.curve->dirty) k.curve->dirty = cd;
            k.curve->setEnabled (lamps);
            k.curve->repaint();
        }
    }

    struct NB { ComboBox* box; const char* id; };
    for (auto x : { NB { &soundNoteBox, "soundNote" }, NB { &muteNoteBox, "muteNote" } })
    {
        const bool dirty = proc.presets.isDirty (x.id);
        if ((bool) x.box->getProperties()["dirty"] != dirty)
        {
            x.box->getProperties().set ("dirty", dirty);
            x.box->repaint();
        }
        setOff (*x.box);
        x.box->setEnabled (sync && lamps);
        x.box->setColour (ComboBox::textColourId, lamps ? ConsoleColours::text : Colours::transparentBlack);
        x.box->setAlpha (sync || ! lamps ? 1.0f : 0.4f);
    }

    {
        const bool syncOn = proc.param ("sync") > 0.5f;
        const bool bpmOn  = syncOn && proc.isBpmSync();
        const bool dawOn  = syncOn && ! proc.isBpmSync();
        if (syncButton.getToggleState() != dawOn)    syncButton.setToggleState (dawOn, dontSendNotification);
        if (bpmSyncButton.getToggleState() != bpmOn) bpmSyncButton.setToggleState (bpmOn, dontSendNotification);
        const bool isStandalone = proc.wrapperType == AudioProcessor::wrapperType_Standalone;
        syncButton.setEnabled (on && ! isStandalone);
        syncButton.setAlpha (isStandalone && lamps ? 0.35f : 1.0f);
    }

    for (auto* b : { (Button*) &bpmSyncButton, (Button*) &invertButton, (Button*) &linkButton, (Button*) &linkButtonMute, (Button*) &killButton,
                     (Button*) &playButton, (Button*) &pauseButton, (Button*) &stopButton })
        b->setEnabled (on);
    for (auto* c : { (Component*) &syncButton, (Component*) &bpmSyncButton, (Component*) &invertButton, (Component*) &linkButton,
                     (Component*) &linkButtonMute, (Component*) &killButton, (Component*) &playButton, (Component*) &pauseButton,
                     (Component*) &stopButton, (Component*) &recordButton })
        setOff (*c);

    {
        // SYNC KNOBS bleibt an, bis es von Hand ausgeschaltet wird
        const bool syncOn = proc.param ("sync") > 0.5f;
        juce::ignoreUnused (syncOn);
        for (auto* b : { &linkButton, &linkButtonMute })
        {
            if (b->getToggleState() != proc.linkFlag())
                b->setToggleState (proc.linkFlag(), dontSendNotification);
        }
    }

    struct B { TextButton* b; const char* id; };
    for (auto x : { B { &syncButton, "sync" }, B { &bpmSyncButton, "bpmSync" }, B { &invertButton, "invert" } })
    {
        const bool dirty = proc.presets.isDirty (x.id);
        if ((bool) x.b->getProperties()["dirty"] != dirty)
        {
            x.b->getProperties().set ("dirty", dirty);
            x.b->repaint();
        }
    }

    const bool dirty = proc.presets.isAnyDirty();
    if (dirty != shownDirty)
    {
        shownDirty = dirty;
        dirtyLabel.setVisible (dirty);
    }

    if (proc.presets.getCurrent() != shownPreset)
        refreshPresetBox();

    tempoCard.refresh();

    const bool muted = proc.safetyMute.load();
    if (muteChip.isVisible() != muted)
        muteChip.setVisible (muted);
}

//==============================================================================
// Powerbutton und KILL: Anzeige nachführen, auch wenn Projekt oder Automation umschalten
void MainPanel::powerTick()
{
    // Sicherheit: Loslassen verpasst (z. B. Fenster verlor die Maus)
    if (killButton.isLost())
        killButton.release();

    const bool on = proc.powerOn.load();
    const bool kill = proc.isKilled();
    if (powerButton.getToggleState() != on)
        powerButton.setToggleState (on, dontSendNotification);
    if (powerButton.killed != kill)
    {
        powerButton.killed = kill;
        powerButton.repaint();
    }
    if (killButton.getToggleState() != (kill && on))
        killButton.setToggleState (kill && on, dontSendNotification);

    const bool lamps = lampsOn();
    shownPower = on;
    if (! on)
        bootScreen.time = -1.0;

    if (bootScreen.time >= 0.0)
    {
        bootScreen.time = (Time::getMillisecondCounterHiRes() - bootStart) * 0.001;
        bootScreen.dark = 0.0f;
        if (bootScreen.time >= BootScreen::length)
            bootScreen.time = -1.0;
        bootScreen.repaint();
    }
    else
    {
        const float target = on ? 0.0f : 1.0f;
        if (! approximatelyEqual (bootScreen.dark, target))
        {
            bootScreen.dark = target > bootScreen.dark ? jmin (target, bootScreen.dark + 0.12f) : jmax (target, bootScreen.dark - 0.12f);
            bootScreen.repaint();
        }
    }
    bootScreen.setVisible (bootScreen.time >= 0.0 || bootScreen.dark > 0.0f);

    ledTest (bootScreen.time >= 0.0 && bootScreen.time < BootScreen::ledTestEnd ? bootScreen.time : -1.0);

    if (lamps != lampsOn() || (bool) powerButton.getProperties()["shown"] != on)
    {
        powerButton.getProperties().set ("shown", on);
        updateIndicators();
        updateTransport();
        repaint();
    }
}

// LED-Test beim Einschalten: Kränze laufen der Reihe nach hoch, Tasten als Lauflicht, dann alle zusammen
void MainPanel::ledTest (double t)
{
    auto set = [] (Component& c, const var& v)
    {
        auto& p = c.getProperties();
        if (v.isVoid() ? p.remove ("test") : p.set ("test", v))
            c.repaint();
    };

    for (int i = 0; i < kNumKnobs; ++i)
    {
        const double up = (t - 0.10 - 0.06 * (double) i) / 0.45, down = (t - 1.40) / 0.35;
        set (knobs[(size_t) i].slider, t < 0.0 ? var() : var (roundToInt (40.0 * jlimit (0.0, 1.0, jmin (up, 1.0 - down))) / 40.0));
    }

    Component* lights[] = { &linkButton, &linkButtonMute, &syncButton, &bpmSyncButton, &invertButton,
                            &playButton, &pauseButton, &stopButton, &recordButton, &killButton };
    int i = 0;
    for (auto* c : lights)
    {
        const double at = 0.15 + 0.09 * (double) i++;
        set (*c, t < 0.0 ? var() : var ((t >= at && t < at + 0.22) || (t >= 1.25 && t < 1.65)));
    }
}

void MainPanel::timerCallback()
{
    ++frame;
    powerTick();

    if (! startupDone && frame > 12 && isShowing())
    {
        startupDone = true;
        runStartupSequence();
    }

    // Invert: Sound- und Mute-Sektion tauschen sanft die Plätze
    const float target = proc.param ("invert") > 0.5f ? 1.0f : 0.0f;
    if (std::abs (swapPos - target) > 0.001f)
    {
        swapPos += (target - swapPos) * 0.16f;
        if (std::abs (swapPos - target) < 0.002f)
            swapPos = target;
        layoutSections();
        repaint (sectionsArea.expanded (0, 10));
    }

    // Theme Leiterplatte: Platine erst neu zeichnen, wenn die Fenstergrösse ruhig ist (vorher wird das alte Bild gestreckt)
    if (Design::isBoard())
    {
        if (std::abs (boardWanted - boardScale) > 0.005f && ++boardStill > 12)
        {
            boardStill = 0;
            boardScale = boardWanted;
            boardTile = BoardArt::makeTile (boardScale);
            repaint();
        }
    }
    else if (boardTile.isValid())
    {
        boardTile = {};   // Speicher freigeben
        boardScale = 0.0f;
    }

    // Tipps-Taste blinkt
    if (blinkFrames > 0)
    {
        --blinkFrames;
        const float t = (float) (126 - blinkFrames) / 42.0f; // 0..3
        const float glow = blinkFrames > 0 ? 0.5f - 0.5f * std::cos (t * MathConstants<float>::twoPi) : 0.0f;
        tipsButton.getProperties().set ("glow", glow);
        tipsButton.repaint();
    }

    syncKnobsTick();

    // Spiegelung langsam bewegen
    if (frame % 3 == 0)
    {
        glass.phase += 1.0f / (20.0f * 9.0f); // ein Durchgang ~9 s
        if (glass.phase > 1.0f) glass.phase -= 1.0f;
        glass.repaint();
    }

    if ((frame & 1) == 0)
    {
        updateIndicators();
        updateTransport();
        envelope.repaint();
    }
}

//==============================================================================
void MainPanel::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    const auto& th = Theme::get();
    const bool board = Design::isBoard();
    if (board)
    {
        // Platine mit Glasplatte für den Bildschirm
        const float wanted = jlimit (0.3f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (std::abs (wanted - boardWanted) > 0.005f)
        {
            boardWanted = wanted;
            boardStill = 0;
        }
        if (! boardTile.isValid())
        {
            boardScale = boardWanted;
            boardTile = BoardArt::makeTile (boardScale);
        }
        g.setFillType (FillType (boardTile, AffineTransform::scale ((float) BoardArt::tileW / (float) boardTile.getWidth(),
                                                                    (float) BoardArt::tileH / (float) boardTile.getHeight())));
        g.fillAll();
        BoardArt::drawPlate (g, screenBezel.toFloat(), 14.0f);
    }
    else
    {
        // Pult-Gehäuse
        g.setGradientFill (ColourGradient (th.bodyTop, 0.0f, 0.0f, th.bodyBottom, 0.0f, bounds.getBottom(), false));
        g.fillAll();
        g.setColour (th.bodyLines);
        for (int y = 0; y < getHeight(); y += 3)
            g.drawHorizontalLine (y, 0.0f, bounds.getRight());

        for (auto pt : { Point<float> (9.0f, 9.0f), Point<float> (bounds.getRight() - 9.0f, 9.0f),
                         Point<float> (9.0f, bounds.getBottom() - 9.0f), Point<float> (bounds.getRight() - 9.0f, bounds.getBottom() - 9.0f) })
        {
            g.setColour (th.dark ? Colour (0xff111214) : Colour (0xff8d9198));
            g.fillEllipse (pt.x - 4.5f, pt.y - 4.5f, 9.0f, 9.0f);
            g.setColour (th.dark ? Colour (0xff5a5e64) : Colour (0xffe9ebee));
            g.drawLine (pt.x - 3.0f, pt.y, pt.x + 3.0f, pt.y, 1.2f);
        }

        // Touchscreen
        const auto bezel = screenBezel.toFloat();
        g.setColour (th.bezel);
        g.fillRoundedRectangle (bezel, 16.0f);
        g.setColour (th.bezelEdge);
        g.drawRoundedRectangle (bezel.reduced (0.5f), 16.0f, 1.0f);
        const auto screen = screenInner.toFloat().expanded (6.0f);
        g.setGradientFill (ColourGradient (th.screen1, screen.getX(), screen.getY(),
                                           th.screen2, screen.getRight(), screen.getBottom(), false));
        g.fillRoundedRectangle (screen, 11.0f);

    }

    // Fusszeile unten rechts auf dem Rahmen: Produktname, Version, Urheber (Regelwerk)
    g.setColour (th.version);
    g.setFont (UIFont::get (10.0f));
    g.drawText (de ("Shuttered  \xc2\xb7  ") + HOUSI_VERSION_FULL + de ("  \xc2\xb7  Made by Housi  \xc2\xb7  Coded with Claude"),
                screenBezel.withTrimmedTop (screenBezel.getHeight() - 15).withTrimmedRight (18), Justification::centredRight);

    // Logo
    if (! logoPath.isEmpty())
    {
        // Schriftzug SHUTTERED (Hypik) links in die Logo-Fläche einpassen, mit bunter Regenbogen-Farbe füllen (wie das Icon)
        const auto la = logoArea.toFloat();
        auto p = logoPath;
        p.applyTransform (p.getTransformToScaleToFit (la, true, Justification::centredLeft));
        const auto lr = p.getBounds();
        ColourGradient rb (Colour (0xffff3d6e), lr.getX(), 0.0f, Colour (0xffa85cff), lr.getRight(), 0.0f, false);
        rb.addColour (0.25, Colour (0xffffb02e));
        rb.addColour (0.50, Colour (0xff3ddc84));
        rb.addColour (0.75, Colour (0xff2fc4ff));
        g.setGradientFill (rb);
        g.fillPath (p);

        // Phasen-Abzeichen unter dem Schriftzug (Regelwerk), entfällt in der Phase Release
        const auto phase = String (HOUSI_PHASE).toUpperCase();
        float logoX = la.getX();
        if (phase != "RELEASE")
        {
            const auto f = UIFont::get (9.5f, UIFont::SemiBold);
            const auto badge = Rectangle<float> (la.getX(), la.getCentreY() + 16.0f,
                                                 GlyphArrangement::getStringWidth (f, phase) + 16.0f, 15.0f);
            g.setColour (ConsoleColours::yellow.withAlpha (0.16f));
            g.fillRoundedRectangle (badge, 7.5f);
            g.setColour (ConsoleColours::yellow.withAlpha (0.8f));
            g.drawRoundedRectangle (badge.reduced (0.5f), 7.0f, 1.0f);
            g.setColour (ConsoleColours::yellow);
            g.setFont (f);
            g.drawText (phase, badge, Justification::centred);
            logoX = badge.getRight() + 9.0f;
        }

        // Housi-Logo rechts neben dem Abzeichen (Housi, 31.12.2026)
        if (auto* logo = th.dark ? housiLogo.get() : housiLogoLight.get())
            logo->drawWithin (g, Rectangle<float> (logoX, la.getCentreY() + 12.5f, 90.0f, 22.0f), RectanglePlacement::xLeft | RectanglePlacement::yMid, 0.95f);
    }

    // Pult-Sektionen mit Carbon
    const bool lamps = lampsOn();
    auto drawSection = [this, &g, lamps] (Rectangle<int> r, const String& name, Colour tag)
    {
        if (! lamps)
            tag = Colour (0xff2b2f35);   // Gerät aus
        const auto rf = r.toFloat();
        if (Design::isBoard())
        {
            BoardArt::drawPlate (g, rf, 12.0f);
            if (lamps) Design::softGlow (g, Rectangle<float> (rf.getX() + 12.0f, rf.getY() + 11.0f, 5.0f, 18.0f), 2.0f, tag, 4.0f, 0.5f);
        }
        else
        {
            g.setColour (Colours::black.withAlpha (0.4f));
            g.fillRoundedRectangle (rf.translated (0.0f, 2.5f), 9.0f);

            g.setFillType (FillType (carbon, AffineTransform::scale (0.5f)));
            g.fillRoundedRectangle (rf, 9.0f);

            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.06f), rf.getX(), rf.getY(),
                                               Colours::black.withAlpha (0.25f), rf.getX(), rf.getBottom(), false));
            g.fillRoundedRectangle (rf, 9.0f);
            g.setColour (ConsoleColours::panelEdge);
            g.drawRoundedRectangle (rf.reduced (0.5f), 9.0f, 1.0f);
        }

        g.setColour (tag);
        g.fillRoundedRectangle (rf.getX() + 12.0f, rf.getY() + 11.0f, 5.0f, 18.0f, 2.0f);
        g.setColour (ConsoleColours::text);
        g.setFont (UIFont::get (17.0f, UIFont::SemiBold));
        g.drawText (name, r.withHeight (40).withTrimmedLeft (26), Justification::centredLeft);
    };

    drawSection (sectionIO,    "INPUT / OUTPUT", ConsoleColours::red);
    drawSection (sectionSound, "SOUND",          ConsoleColours::green);
    drawSection (sectionMute,  "MUTE",           ConsoleColours::green.withAlpha (0.5f));
    drawSection (sectionMode,  "MODE",           ConsoleColours::accent);

    if (board)   // Schrauben an den Ecken der Platten
    {
        const float left = (float) screenBezel.getX() + 1.0f, right = (float) screenBezel.getRight() - 1.0f;
        const float rows[3] = { (float) screenBezel.getY() + 1.0f, (float) (screenBezel.getBottom() + sectionsArea.getY()) * 0.5f, (float) sectionsArea.getBottom() - 1.0f };
        for (int k = 0; k < 3; ++k)
        {
            BoardArt::drawScrew (g, { left, rows[k] }, 0.2f + 0.37f * (float) k);
            BoardArt::drawScrew (g, { right, rows[k] }, 0.75f - 0.29f * (float) k);
        }
    }

    // Anzeige: Transport mit Reaper gekoppelt
    if (wasCoupled && lamps)
    {
        const auto chipR = Rectangle<float> ((float) sectionMode.getRight() - 78.0f, (float) sectionMode.getY() + 11.0f, 66.0f, 18.0f);
        g.setColour (ConsoleColours::green.withAlpha (0.18f));
        g.fillRoundedRectangle (chipR, 9.0f);
        g.setColour (ConsoleColours::green);
        g.setFont (UIFont::get (10.5f, UIFont::SemiBold));
        g.drawText ("REAPER", chipR, Justification::centred);
    }

}

void MainPanel::layoutKnobs (Rectangle<int> section, int first, int count, ComboBox* noteBox)
{
    auto r = section.reduced (8);
    r.removeFromTop (38);
    const int w = r.getWidth() / count;

    for (int i = 0; i < count; ++i)
    {
        auto c = (i == count - 1) ? r : r.removeFromLeft (w);
        auto& k = knobs[(size_t) (first + i)];
        k.label.setBounds (c.removeFromTop (18));

        auto curveRow = c.removeFromBottom (26);
        if (k.curve != nullptr)
            k.curve->setBounds (curveRow.reduced (3, 0).withTrimmedTop (2).withHeight (25));   // mittig zwischen Wertefeld und Kartenrand
        c.removeFromBottom (4);

        if (k.role == Role::LengthNote && noteBox != nullptr)
        {
            noteBox->setBounds (c.removeFromBottom (26).reduced (4, 0));
            k.slider.setBounds (c.reduced (2, 0));
        }
        else
        {
            k.slider.setBounds (c.reduced (2, 0));
        }
    }
}

void MainPanel::layoutSections()
{
    auto b = sectionsArea;
    const int gap = 10, modeW = 170;
    const int col = (b.getWidth() - modeW - 3 * gap) / 11;

    sectionIO = b.removeFromLeft (col * 3);              b.removeFromLeft (gap);
    const auto soundBase = b.removeFromLeft (col * 4);   b.removeFromLeft (gap);
    const auto muteBase  = b.removeFromLeft (col * 4);   b.removeFromLeft (gap);
    sectionMode = b;

    const float t = smooth (jlimit (0.0f, 1.0f, swapPos));
    const int dx = muteBase.getX() - soundBase.getX();
    const int lift = roundToInt (std::sin (t * MathConstants<float>::pi) * 6.0f);
    sectionSound = soundBase.translated (roundToInt ((float) dx * t), -lift);
    sectionMute  = muteBase.translated (-roundToInt ((float) dx * t), lift);

    {
        const int lw = (int) std::ceil (GlyphArrangement::getStringWidth (UIFont::get (12.0f, UIFont::SemiBold), linkButton.getButtonText())) + 30;
        linkButton.setBounds (sectionSound.getRight() - 10 - lw, sectionSound.getY() + 8, lw, 24);
        linkButtonMute.setBounds (sectionMute.getRight() - 10 - lw, sectionMute.getY() + 8, lw, 24);
    }
    layoutKnobs (sectionIO,    kIn,      3, nullptr);
    layoutKnobs (sectionSound, kSoundMs, 4, &soundNoteBox);
    layoutKnobs (sectionMute,  kMuteMs,  4, &muteNoteBox);

    auto m = sectionMode.reduced (14);
    m.removeFromTop (40);
    syncButton.setBounds (m.removeFromTop (34));
    m.removeFromTop (6);
    bpmSyncButton.setBounds (m.removeFromTop (34));
    m.removeFromTop (6);
    invertButton.setBounds (m.removeFromTop (34));
    m.removeFromTop (10);
    auto row = m.removeFromTop (34);
    powerButton.setBounds (Rectangle<int> (74, 74).withCentre ({ m.getRight() - 32, m.getCentreY() + 4 }));
    killButton.setBounds (Rectangle<int> (m.getX(), powerButton.getBounds().getCentreY() - 20, 70, 40));
    const int bw = (row.getWidth() - 15) / 4;
    playButton.setBounds (row.removeFromLeft (bw));
    row.removeFromLeft (5);
    pauseButton.setBounds (row.removeFromLeft (bw));
    row.removeFromLeft (5);
    stopButton.setBounds (row.removeFromLeft (bw));
    row.removeFromLeft (5);
    recordButton.setBounds (row);
}

void MainPanel::layoutScreen (bool animate)
{
    auto area = contentArea;
    const int sideW = 222, gap = 14;
    const bool swapped = proc.screenSwapped;

    Rectangle<int> side, main;
    if (! swapped) { side = area.removeFromRight (sideW); area.removeFromRight (gap); main = area; }
    else           { side = area.removeFromLeft (sideW);  area.removeFromLeft (gap);  main = area; }

    auto tempoR = side;

    auto place = [animate] (Component& c, Rectangle<int> r)
    {
        if (animate)
            Desktop::getInstance().getAnimator().animateComponent (&c, r, 1.0f, 260, false, 0.4, 0.0);
        else
            c.setBounds (r);
    };

    place (envelope, main);
    muteChip.setBounds ((main.getWidth() - 280) / 2, 6, 280, 24);
    place (tempoCard, tempoR);
}

void MainPanel::layoutBar()
{
    if (barArea.isEmpty())
        return;

    auto bar = barArea;
    logoArea = bar.removeFromLeft (156).withSizeKeepingCentre (156, 54);
    bar.removeFromLeft (10);

    TextButton* buttons[] = { &saveButton, &saveAsButton, &duplicateButton, &renameButton, &deleteButton, &applyButton };

    // Die Leiste wird bei schmalem Fenster enger (damit das Pult schon bei 1180 x 680 die ganze Höhe füllt):
    // Stufe für Stufe kleinere Schrift, weniger Innenabstand, schmalere Preset-Auswahl, bis alles Platz hat.
    struct Step { float font; int pad, gap, presetMin, zoomW; };
    const Step steps[] = { { 13.0f, 14, 6, 150, 86 }, { 12.5f, 12, 6, 140, 80 }, { 12.0f, 12, 5, 130, 76 },
                           { 11.5f, 10, 5, 120, 72 }, { 11.0f, 10, 4, 110, 72 }, { 10.5f, 10, 4, 100, 72 } };

    auto textWFor = [] (TextButton& b, float font, int pad)
    {
        return (int) std::ceil (GlyphArrangement::getStringWidth (UIFont::get (font, UIFont::SemiBold), b.getButtonText())) + pad;
    };

    Step s = steps[0];
    for (const auto& st : steps)
    {
        s = st;
        int needed = 40 + 6 + textWFor (tipsButton, st.font, st.pad) + 6 + st.zoomW + 12;   // rechts
        needed += st.presetMin + 6 + 34 + 4 + 34 + 14;                                       // Preset, Pfeile
        for (auto* b : buttons) needed += textWFor (*b, st.font, st.pad) + st.gap;
        needed += 6;
        if (needed <= bar.getWidth()) break;
    }

    for (auto* b : buttons) b->getProperties().set ("fontSize", s.font);
    tipsButton.getProperties().set ("fontSize", s.font);
    auto textW = [&] (TextButton& b) { return textWFor (b, s.font, s.pad); };

    // Einstellungen (Gabelschlüssel) ganz rechts, Tipps links daneben
    settingsButton.setBounds (bar.removeFromRight (40).withSizeKeepingCentre (40, 32));
    bar.removeFromRight (6);
    const int tipsW = textW (tipsButton);
    tipsButton.setBounds (bar.removeFromRight (tipsW).withSizeKeepingCentre (tipsW, 32));
    bar.removeFromRight (6);
    zoomBarBox.setBounds (bar.removeFromRight (s.zoomW).withSizeKeepingCentre (s.zoomW, 32));
    bar.removeFromRight (12);

    int buttonsW = 0;
    for (auto* b : buttons) buttonsW += textW (*b) + s.gap;
    buttonsW += 6;

    const int fixedW = 34 + 4 + 34 + 14 + buttonsW;
    const int presetW = jlimit (s.presetMin, 240, bar.getWidth() - fixedW - 6);

    auto place = [&bar] (Component& c, int w, int gapAfter)
    {
        c.setBounds (bar.removeFromLeft (w).withSizeKeepingCentre (w, 32));
        bar.removeFromLeft (gapAfter);
    };

    const auto presetR = bar.removeFromLeft (presetW);
    presetBox.setBounds (presetR.withSizeKeepingCentre (presetW, 32));
    dirtyLabel.setBounds (presetR.getX() + 4, presetBox.getBottom() + 1, presetW, 14);
    bar.removeFromLeft (6);

    place (prevButton, 34, 4);
    place (nextButton, 34, 14);
    for (auto* b : buttons)
        place (*b, textW (*b), b == &deleteButton ? s.gap * 2 : s.gap);
}

void MainPanel::resized()
{
    auto b = getLocalBounds().reduced (16);

    // Touchscreen
    screenBezel = b.removeFromTop (350);
    screenInner = screenBezel.reduced (20, 16).withTrimmedBottom (4);
    auto screen = screenInner;

    barArea = screen.removeFromTop (64);
    layoutBar();

    screen.removeFromTop (12);
    contentArea = screen;
    layoutScreen (false);

    // Pult
    b.removeFromTop (14);
    sectionsArea = b;
    layoutSections();

    glass.setBounds (screenInner.expanded (6));
    bootScreen.setBounds (screenInner.expanded (6));
    toast.setBounds (screenInner);
    tips.setBounds (getLocalBounds());
    settings.setBounds (getLocalBounds());
    info.setBounds (getLocalBounds());
    hitOverlay.setBounds (getLocalBounds());
    downloadPanel.setBounds (getLocalBounds());
    dialog.setBounds (getLocalBounds());
}

//==============================================================================
// Editor
//==============================================================================
HousiShutterEditor::HousiShutterEditor (HousiShutterAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    lnf.cursorFor = [safe = Component::SafePointer<MainPanel> (&panel)] (Component& c) -> std::optional<MouseCursor>
    {
        return safe != nullptr ? safe->cursorFor (c) : std::nullopt;
    };
    setLookAndFeel (&lnf);

    holder.addAndMakeVisible (panel);
    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);

    zoom = jlimit (0.5f, 2.0f, proc.uiZoom);

    panel.onZoomChange = [this] (float z) { setZoom (z); };
    panel.onFitZoom = [this]
    {
        // "Einpassen" = Standardgroesse 1180 x 680 wiederherstellen (die Oberflaeche passt sich immer ein)
        if (! isFullscreen()) setSize (1180, 680);
    };
    panel.onAudioSettings = []
    {
       #if JucePlugin_Build_Standalone
        if (auto* holderInstance = StandalonePluginHolder::getInstance())
            holderInstance->showAudioSettingsDialog();
       #endif
    };

    panel.onWindowMode = [this] (bool full) { setFullscreen (full); };
    panel.isFullscreen = [this] { return isFullscreen(); };

    const bool isStandalone = proc.wrapperType == AudioProcessor::wrapperType_Standalone;
    setWantsKeyboardFocus (isStandalone);
    setResizable (true, ! isStandalone);
    viewport.setScrollBarsShown (false, false);
    setResizeLimits (420, 320, 4096, 1600);

    // Startgrösse wie in RoutedMidi: zuletzt benutzte Fenstergrösse (gilt für jedes neue Fenster,
    // unabhängig vom Projekt), beim allerersten Start 1180 x 680
    {
        PropertiesFile f (settingsOptions());
        lastWindowW = jlimit (420, 4096, f.getIntValue ("windowW", 1180));
        lastWindowH = jlimit (320, 1600, f.getIntValue ("windowH", 680));
    }
    setSize (lastWindowW, lastWindowH);
    panel.setZoomDisplay (zoom);
}

HousiShutterEditor::~HousiShutterEditor()
{
    // Fenstergrösse merken (ohne Vollbild), wie in RoutedMidi beim Schliessen
    Lang::writeSettings ([this] (PropertiesFile& f)
    {
        f.setValue ("windowW", lastWindowW);
        f.setValue ("windowH", lastWindowH);
    });
    setLookAndFeel (nullptr);
}

bool HousiShutterEditor::isFullscreen() const
{
    return proc.wrapperType == AudioProcessor::wrapperType_Standalone
        && Desktop::getInstance().getKioskModeComponent() != nullptr;
}

void HousiShutterEditor::setFullscreen (bool full)
{
    if (proc.wrapperType != AudioProcessor::wrapperType_Standalone)
        return;

    if (auto* window = dynamic_cast<DocumentWindow*> (getTopLevelComponent()))
    {
        Desktop::getInstance().setKioskModeComponent (full ? window : nullptr, false);
        setSetting ("windowFullscreen", full);
    }
}

bool HousiShutterEditor::keyPressed (const KeyPress& key)
{
    if (proc.wrapperType != AudioProcessor::wrapperType_Standalone)
        return false;

    if (key == KeyPress::F11Key)
    {
        setFullscreen (! isFullscreen());
        return true;
    }
    if (key == KeyPress::escapeKey && isFullscreen())
    {
        setFullscreen (false);
        return true;
    }
    return false;
}

void HousiShutterEditor::paint (Graphics& g)
{
    g.fillAll (Theme::get().editorBg);
}

void HousiShutterEditor::setZoom (float z)
{
    // Aus dem Auswahlmenue: Fenstergroesse passend zum Zoom setzen (bei Vollbild passt sich die Oberflaeche selbst ein)
    if (isFullscreen()) return;
    z = jlimit (0.25f, 4.0f, z);
    setSize (jlimit (420, 4096, roundToInt ((float) MainPanel::baseW * z)),
             jlimit (320, 1600, roundToInt ((float) MainPanel::baseH * z)));
}

void HousiShutterEditor::layoutHolder()
{
    // Wie RoutedMidi: Entwurfshöhe fest (baseH), Breite frei. Die Oberfläche skaliert auf die Fensterhöhe
    // und füllt die ganze Breite. Nur wenn das Fenster schmaler ist als die Mindestbreite des Entwurfs
    // (baseW), bestimmt die Breite den Massstab und oben/unten bleibt Rand.
    zoom = jlimit (0.1f, 4.0f, jmin ((float) getHeight() / (float) MainPanel::baseH,
                                     (float) getWidth()  / (float) MainPanel::baseW));
    proc.uiZoom = zoom;
    const int designW = jmax (MainPanel::baseW, roundToInt ((float) getWidth() / zoom));
    const int sw = roundToInt ((float) designW * zoom);
    const int sh = roundToInt ((float) MainPanel::baseH * zoom);
    const int hw = jmax (getWidth(), sw);
    const int hh = jmax (getHeight(), sh);

    holder.setSize (hw, hh);
    panel.setBounds (0, 0, designW, MainPanel::baseH);
    panel.setTransform (AffineTransform::scale (zoom).translated ((float) ((hw - sw) / 2), (float) ((hh - sh) / 2)));
    panel.setZoomDisplay (zoom);
}

void HousiShutterEditor::resized()
{
    viewport.setBounds (getLocalBounds());
    proc.uiWidth = getWidth();
    proc.uiHeight = getHeight();
    if (! isFullscreen())
    {
        lastWindowW = jlimit (420, 4096, getWidth());
        lastWindowH = jlimit (320, 1600, getHeight());
    }
    layoutHolder();
}

void HousiShutterEditor::parentHierarchyChanged()
{
    if (proc.wrapperType != AudioProcessor::wrapperType_Standalone)
        return;

    panel.setStandalone (true);

    auto* window = dynamic_cast<DocumentWindow*> (getTopLevelComponent());
    if (window == nullptr || windowSetupDone)
        return;

    windowSetupDone = true;
    window->setName (String ("Shuttered ") + HOUSI_VERSION_FULL);

    Component::SafePointer<DocumentWindow> win (window);
    Component::SafePointer<Component> ed (this);

    MessageManager::callAsync ([win, ed]
    {
       #if JucePlugin_Build_Standalone
        // Eingang freigeben -> der Hinweis "Audio input is muted ... Settings" oben verschwindet
        if (auto* holderInstance = StandalonePluginHolder::getInstance())
            holderInstance->getMuteInputValue().setValue (false);
       #endif

        if (win == nullptr)
            return;

        // Grösse vorher merken: der Wechsel der Titelleiste macht den Inhalt 2 Pixel breiter
        const int w = ed != nullptr ? ed->getWidth() : 0, h = ed != nullptr ? ed->getHeight() : 0;

        // Windows-Titelleiste mit Maximieren -> Einrasten am Bildschirmrand (Snap) funktioniert
        win->setTitleBarButtonsRequired (DocumentWindow::allButtons, false);
        win->setUsingNativeTitleBar (true);
        win->setResizable (true, false);

        if (ed != nullptr)
        {
            ed->setSize (w, h + 1);
            ed->setSize (w, h);

            // Standard: Vollbild (bis der Benutzer den Fenstermodus wählt)
            PropertiesFile f (settingsOptions());
            if (f.getBoolValue ("windowFullscreen", true))
                Desktop::getInstance().setKioskModeComponent (win.getComponent(), false);

            ed->grabKeyboardFocus();
        }
    });
}
