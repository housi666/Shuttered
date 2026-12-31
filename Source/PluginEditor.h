// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <tuple>
#include <functional>
#include "PluginProcessor.h"
#include "ConsoleLookAndFeel.h"
#include "BoardArt.h"
#include "UpdateChecker.h"
#include "CursorTheme.h"
#include "EnvelopeView.h"
#include "CardGrip.h"
#include "KnobSlider.h"
#include "InfoHover.h"
#include "Lang.h"

//==============================================================================
// Tempo-Anzeige. Anklicken = Zahl eintippen. Leuchtet, wenn Sync aktiv ist.
class BpmDisplay : public juce::Component, public CursorTheme::Zones
{
public:
    explicit BpmDisplay (HousiShutterAudioProcessor& p);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    bool editable() const;
    CursorTheme::Zone zoneAt (juce::Point<int>) const override { return editable() ? CursorTheme::Zone::Button : CursorTheme::Zone::None; }
    juce::Rectangle<float> boxBounds() const;

private:
    void openEditor();
    void closeEditor (bool apply);

    HousiShutterAudioProcessor& proc;
    juce::TextEditor editor;
};

//==============================================================================
// Fader für das Tempo: steht immer in der Mitte. Je weiter gezogen, desto schneller ändert sich das Tempo,
// beim Loslassen springt er zurück und das Tempo bleibt.
class TempoFader : public juce::Component, public CursorTheme::Zones, private juce::Timer
{
public:
    explicit TempoFader (HousiShutterAudioProcessor& p) : proc (p) {}
    ~TempoFader() override { release(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    std::function<bool()> isEnabledFn;
    CursorTheme::Zone zoneAt (juce::Point<int>) const override { return ! isEnabledFn || isEnabledFn() ? CursorTheme::Zone::Button : CursorTheme::Zone::None; }

private:
    void setTempo (double bpm);
    void timerCallback() override;
    void release();
    float travel() const { return juce::jmax (20.0f, (float) getHeight() * 0.5f - 24.0f); }   // Weg von der Mitte zum Anschlag

    HousiShutterAudioProcessor& proc;
    double exact = 120.0;      // genaues Tempo während des Ziehens (gesetzt wird der gerundete Wert)
    float pull = 0.0f;         // Stellung: -1 = ganz unten, 0 = Mitte, 1 = ganz oben
    bool dragging = false, moving = false, fine = false;
};

//==============================================================================
// Karte im Bildschirm: Tempo-Anzeige + Fader + Stufenlos-Taste
class TempoCard : public juce::Component
{
public:
    explicit TempoCard (HousiShutterAudioProcessor& p);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void addInfos (InfoTexts&);

    CardGrip grip;

private:
    HousiShutterAudioProcessor& proc;
    BpmDisplay bpm;
    TempoFader fader;
    juce::TextButton fineButton { "STUFENLOS" };
};

//==============================================================================
// Taste mit Auswahlmenü für die Kurvenform
class CurveButton : public juce::Component, public CursorTheme::Zones
{
public:
    CurveButton (HousiShutterAudioProcessor& p, const juce::String& id) : paramID (id), proc (p) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    CursorTheme::Zone zoneAt (juce::Point<int>) const override { return CursorTheme::Zone::Button; }

    juce::String paramID;
    bool dirty = false;

private:
    HousiShutterAudioProcessor& proc;
};

//==============================================================================
// Beleuchtete Pult-Taste mit Symbol (Play / Pause / Stop)
class TransportButton : public juce::Button
{
public:
    enum Kind { PlayKind, PauseKind, StopKind, RecordKind };
    explicit TransportButton (Kind k) : juce::Button ({}), kind (k) { getProperties().set ("style", "hw"); }

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Kind kind;
};

//==============================================================================
// Runder Powerbutton aus Glas wie die Potis: ein = grün, aus = rot, violett solange KILL gedrückt ist.
// Schaltet nur das Plugin, nicht die Spur.
class PowerButton : public juce::Button
{
public:
    PowerButton() : juce::Button ("Power")
    {
        setClickingTogglesState (true);
        setTriggeredOnMouseDown (true);   // schaltet beim Drücken, so geht auch bei schnellem Klicken keiner verloren
    }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    bool hitTest (int x, int y) override { return juce::Point<int> (x, y).toFloat().getDistanceFrom (getLocalBounds().toFloat().getCentre()) <= radius + 3.0f; }

    static constexpr float radius = 28.0f;   // Glasscheibe, wie bei den Potis in Grundgrösse
    bool killed = false;
};

//==============================================================================
// KILL: wirkt nur, solange die Taste gedrückt ist
class KillButton : public juce::TextButton
{
public:
    KillButton() : juce::TextButton ("KILL")
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }
    ~KillButton() override { release(); }

    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void release();
    bool isLost() const { return held && byMouse && ! juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown(); }   // Loslassen verpasst
    std::function<void (bool)> onHold;

private:
    bool held = false, byMouse = false;
};

//==============================================================================
// Deckt den Bildschirm ab: dunkel bei Power aus, beim Einschalten Logo-Animation, dann Übergang zur Anzeige
class BootScreen : public juce::Component
{
public:
    static constexpr double ledTestEnd = 1.85, length = 4.3;   // Sekunden

    void paint (juce::Graphics&) override;

    const juce::Path* logo = nullptr;        // Schriftzug SHUTTERED
    void setHousiLogo (juce::Drawable*);     // misst auch den sichtbaren Umriss (die SVG hat unsichtbaren Rand)
    double time = -1.0;                      // Sekunden seit dem Einschalten, -1 = keine Animation
    float dark = 0.0f;                       // ohne Animation: 1 = ganz dunkel

private:
    juce::Drawable* housiLogo = nullptr;
    juce::Rectangle<float> housiInk;         // sichtbarer Umriss in den Einheiten der Zeichnung
};

//==============================================================================
// Taste mit Gabelschlüssel-Symbol (Einstellungen)
class WrenchButton : public juce::Button
{
public:
    WrenchButton() : juce::Button ("settings") { getProperties().set ("style", "screen"); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
// Einstellungen mit aufklappbaren Bereichen (wie Stagemate)
class SettingsPanel : public juce::Component, public CursorTheme::Zones
{
public:
    SettingsPanel();

    void open();
    void refresh();
    void setZoomDisplay (float zoom);
    void addInfos (InfoTexts&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    CursorTheme::Zone zoneAt (juce::Point<int>) const override;

    bool standalone = false;

    std::function<void (Theme::Mode)> onTheme;
    std::function<void (Design::State)> onDesign;
    std::function<void (Lang::Id)> onLanguage;
    std::function<void (bool)> onFullscreen;
    std::function<bool()> isFullscreen;
    std::function<void (float)> onZoom;
    std::function<void()> onFitZoom, onAudioSettings, onReleaseAudio, onReset, onCheckUpdates;
    std::function<bool()> isMuted, isAutoUpdate, isInfoOn;
    std::function<void (bool)> onAutoUpdate, onInfo;
    std::function<void (int)> onCursorMode;
    std::function<void()> onSupport;
    juce::String updateStatus;

private:
    enum { Appearance, Look, Language, Window, Cursor, Audio, Updates, Reset, NumSections };

    juce::Rectangle<int> cardBounds() const;
    int bodyHeight (int section) const;
    int headerAt (juce::Point<int>) const;   // aufklappbarer Titel unter der Maus, sonst -1
    bool sectionVisible (int section) const { return section != Audio || standalone; }
    void ensureFits (int keepOpen);

    bool openSection[NumSections] = { true, false, false, false, false, false, false, false };
    juce::Rectangle<int> headerRect[NumSections], bodyRect[NumSections];

    juce::TextButton closeButton;
    juce::Rectangle<int> lookRow[3];   // Theme, Potentiometer LED, Tempo Fader LED
    juce::Rectangle<int> infoRow;      // Infofenster, unter dem Mauszeiger
    juce::TextButton infoOn, infoOff;
    juce::TextButton lookCarbon, lookBoard, knobLedOn, knobLedOff, faderLedOn, faderLedOff;
    juce::TextButton themeAuto, themeLight, themeDark, langDE, langEN, winFull, winWindow,
                     audioOpen, audioRelease, resetButton, updAuto, updNow, curHand, curHandMiddle, curCross, curStd,
                     supportButton;
    juce::ComboBox zoomBox;
};

//==============================================================================
// Dialog im Stil von Stagemate (Eingabe, Bestätigung, Meldung)
class ScreenDialog : public juce::Component
{
public:
    using Callback = std::function<void (bool ok, juce::String text)>;

    ScreenDialog();
    void showInput (const juce::String& title, const juce::String& initial, Callback cb);
    void showConfirm (const juce::String& title, const juce::String& message, Callback cb);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void open();
    void finish (bool ok);
    juce::Rectangle<int> panelBounds() const;

    juce::TextEditor editor;
    juce::TextButton okButton { "OK" }, cancelButton, closeButton;
    juce::String title, message;
    bool inputMode = false;
    Callback callback;
};

//==============================================================================
// Info-Fenster (Hinweise, Changelog, Audio-Hinweis) im Stil von Stagemate
class InfoPanel : public juce::Component
{
public:
    InfoPanel();
    void show (const juce::String& title, const juce::String& text,
               const juce::String& primaryText, std::function<void()> onPrimary,
               const juce::String& secondaryText = {}, std::function<void()> onSecondary = nullptr,
               std::function<void()> onClosed = nullptr);
    void close();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Rectangle<int> cardBounds() const;
    juce::TextEditor body;
    juce::TextButton primary, secondary, closeButton;
    juce::String title;
    std::function<void()> primaryFn, secondaryFn, closedFn;
};

//==============================================================================
// Ladefenster für Updates (Fortschrittsbalken, Abbrechen)
class DownloadPanel : public juce::Component
{
public:
    DownloadPanel();
    void open (const juce::String& version);
    void setProgress (juce::int64 done, juce::int64 total);
    std::function<void()> onCancel;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Rectangle<int> cardBounds() const;
    juce::TextButton cancelButton;
    juce::String version;
    juce::int64 bytesDone = 0, bytesTotal = 0;
};

//==============================================================================
// Taste mit Symbol für Social-Links (Instagram, TikTok, Bandcamp)
class SocialButton : public juce::TextButton
{
public:
    enum Kind { Instagram, TikTok, Bandcamp };
    explicit SocialButton (Kind k) : kind (k) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Kind kind;
};

//==============================================================================
// Tipps-Fenster im Stil von Stagemate
class TipsPanel : public juce::Component, private juce::Timer
{
public:
    TipsPanel();
    ~TipsPanel() override;
    void openSupport();   // Tipps öffnen, Support aufklappen, Social-Links 3x gelb blinken
    std::function<void()> onChangelog, onPreAlpha, onLegal;
    void addInfos (InfoTexts&);
    void open();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    class Content;

private:
    juce::Rectangle<int> cardBounds() const;
    void relayout();
    void timerCallback() override;
    int flashFrames = 0;
    std::unique_ptr<Content> content;
    juce::TextEditor search;
    juce::Viewport view;
    juce::TextButton closeButton, okButton, changelogButton, preAlphaButton, legalButton;
    SocialButton instaButton { SocialButton::Instagram }, tiktokButton { SocialButton::TikTok },
                 bandcampButton { SocialButton::Bandcamp };
};

//==============================================================================
// Kurze Meldung unten im Bildschirm (wie Stagemate)
class Toast : public juce::Component, private juce::Timer
{
public:
    Toast() { setInterceptsMouseClicks (false, false); }
    void show (const juce::String& text, bool error = false);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    juce::String text;
    bool isError = false;
    float alpha = 0.0f;
    int life = 0;
};

//==============================================================================
// Leichte, animierte Spiegelung auf dem Bildschirm
class GlassOverlay : public juce::Component
{
public:
    GlassOverlay() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    float phase = 0.0f;
};

//==============================================================================
// Die ganze Oberfläche in Grundgrösse. Der Editor zoomt sie.
class MainPanel : public juce::Component,
                  private juce::Timer,
                  private juce::DarkModeSettingListener
{
public:
    static constexpr int baseW = 1180;   // Mindestbreite des Entwurfs (Breite sonst frei), bei 1180 x 680 füllt das Pult die ganze Höhe
    static constexpr int baseH = 690;

    explicit MainPanel (HousiShutterAudioProcessor&);
    ~MainPanel() override;

    // Updates (GitHub Releases)
    void checkForUpdates (bool manual);

    void paint (juce::Graphics&) override;
    void resized() override;

    void setZoomDisplay (float zoom);
    void setStandalone (bool isStandalone);
    void applyCursor();
    std::optional<juce::MouseCursor> cursorFor (juce::Component&);   // Mauszeiger für die Fläche unter der Maus

    std::function<void (float)> onZoomChange;
    std::function<void()> onAudioSettings;
    std::function<void()> onFitZoom;
    std::function<void (bool)> onWindowMode;
    std::function<bool()> isFullscreen;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void updateIndicators();
    void layoutSections();
    void layoutScreen (bool animate);
    void layoutBar();

    void savePreset();
    void savePresetAs();
    void renamePreset();
    void deletePreset();
    void duplicatePreset();
    void applySettings();
    void applyLanguage();
    void applyTheme();
    void resetToDefaults();
    void darkModeSettingChanged() override;
    void updateTransport();
    void transportPressed (int which);
    bool isCoupledToReaper() const;

    void runStartupSequence();
    void showNextStartupStep();
    void showUpdate (const UpdateChecker::Result& r);
    void downloadUpdate (const UpdateChecker::Result& r);
    void installUpdate (const juce::File& installer, const juce::String& version);
    UpdateDownloader downloader;
    DownloadPanel downloadPanel;
    UpdateChecker updater;
    std::unique_ptr<UpdateChecker::Result> pendingUpdate;
    bool startupFinished = false, manualUpdateCheck = false; // Start-Hinweise fertig
    void showPreAlpha (std::function<void()> then);
    void showLegal (std::function<void()> then);
    void showRelease (std::function<void()> then);
    void showChangelog (std::function<void()> then, bool latestOnly = false);
    void showAudioNotice (std::function<void()> then);
    void showManualHint (std::function<void()> then);
    std::vector<std::function<void()>> startupSteps;
    bool startupDone = false;

    void gripDown (juce::Component& card, const juce::MouseEvent&);
    void gripDrag (juce::Component& card, const juce::MouseEvent&);
    void gripUp (juce::Component& card, const juce::MouseEvent&);

    enum class Role { IO, LengthMs, LengthNote, Time };

    struct Knob
    {
        KnobSlider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String paramID;
        Role role = Role::IO;
        CurveButton* curve = nullptr;
    };

    enum { kIn, kVolume, kOut,
           kSoundMs, kSoundNote, kSoundAttack, kSoundRelease,
           kMuteMs, kMuteNote, kMuteAttack, kMuteRelease,
           kNumKnobs };

    void layoutKnobs (juce::Rectangle<int> section, int first, int count, juce::ComboBox* noteBox);

    HousiShutterAudioProcessor& proc;
    CursorTheme::Set cursors;
    HitmarkerOverlay hitOverlay;

    // Beobachtet alle Klicks in der Oberfläche (geschlossene Hand, Hitmarker)
    struct ClickWatcher : public juce::MouseListener
    {
        std::function<void (const juce::MouseEvent&)> down, up;
        void mouseDown (const juce::MouseEvent& e) override { if (down) down (e); }
        void mouseUp (const juce::MouseEvent& e) override   { if (up) up (e); }
    } clickWatcher;
    CursorTheme::Mode cursorMode = CursorTheme::Hand;
    bool mousePressed = false;
    juce::Image carbon;
    juce::Image boardTile;                          // Platine (Theme Leiterplatte), in der Auflösung boardScale
    float boardScale = 0.0f, boardWanted = 0.0f;
    int boardStill = 0;                             // Bilder seit der letzten Grössenänderung
    // Housi-Logo (Resources\HousiLogo.svg), unter dem Schriftzug neben dem Phasen-Abzeichen: weiss auf dunkel, Original auf hell
    std::unique_ptr<juce::Drawable> housiLogo, housiLogoLight;
    juce::Path logoPath;   // Schriftzug SHUTTERED (Hypik) als Vektor, aus Resources/ShutteredSchriftzug.svg

    EnvelopeView envelope;
    TempoCard tempoCard;

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    juce::TextButton saveButton, saveAsButton, duplicateButton, renameButton, deleteButton, applyButton,
                     tipsButton;
    WrenchButton settingsButton;
    juce::ComboBox zoomBarBox;
    juce::TextButton linkButton, linkButtonMute; // SYNC KNOBS in Sound und Mute: LÄNGE SYNC gekoppelt
    int linkSound = -1, linkMute = -1;
    float linkSoundMs = -1.0f, linkMuteMs = -1.0f;
    bool linkSyncOn = false;
    void alignPair (bool fromMute);
    int flashFrames = 0;
    void setLink (bool on, bool fromMute = false);
    void syncKnobsTick();
    juce::Label dirtyLabel;
    juce::StringArray shownNames;

    std::array<Knob, kNumKnobs> knobs;
    CurveButton curveSA, curveSR, curveMA, curveMR;

    juce::ComboBox soundNoteBox, muteNoteBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> soundNoteAttachment, muteNoteAttachment;

    juce::TextButton syncButton { "DAW SYNC" }, bpmSyncButton { "BPM SYNC" }, invertButton { "INVERT" };
    PowerButton powerButton;
    KillButton killButton;
    BootScreen bootScreen;
    bool shownPower = true;                  // zuletzt angezeigter Zustand
    double bootStart = 0.0;
    bool lampsOn() const { return shownPower && (bootScreen.time < 0.0 || bootScreen.time >= BootScreen::ledTestEnd); }
    void powerTick();
    void ledTest (double seconds);           // seconds < 0 = Test beenden
    void setSyncMode (int mode); // 0 = aus, 1 = DAW SYNC, 2 = BPM SYNC
    TransportButton playButton { TransportButton::PlayKind }, pauseButton { TransportButton::PauseKind },
                    stopButton { TransportButton::StopKind }, recordButton { TransportButton::RecordKind };
    juce::TextButton muteChip;
    bool wasCoupled = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> invertAttachment;

    GlassOverlay glass;
    Toast toast;
    TipsPanel tips;
    SettingsPanel settings;
    InfoPanel info;
    ScreenDialog dialog;

    juce::Rectangle<int> screenBezel, screenInner, logoArea, contentArea, sectionsArea, barArea;
    juce::Rectangle<int> sectionIO, sectionSound, sectionMute, sectionMode;
    juce::String shownPreset;
    bool shownDirty = false;
    bool standalone = false;
    float swapPos = 0.0f;
    int frame = 0;

    // Verschieben der Anzeigen
    juce::Point<float> dragDown;
    juce::Point<int> dragStartPos;

    // Tipps-Taste blinkt beim ersten Start
    int blinkFrames = 0;

    // Infofenster beim Darüberschweben
    void fillInfos();
    juce::String infoFor (juce::Component&) const;
    InfoTexts infos;
    InfoHover infoHover { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

//==============================================================================
// Editor: Fenster frei in der Grösse, Zoom unabhängig davon (mit Bildlauf)
class HousiShutterEditor : public juce::AudioProcessorEditor
{
public:
    explicit HousiShutterEditor (HousiShutterAudioProcessor&);
    ~HousiShutterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void setZoom (float z);
    void setFullscreen (bool full);
    bool isFullscreen() const;
    void layoutHolder();

    HousiShutterAudioProcessor& proc;
    ConsoleLookAndFeel lnf;
    juce::Component holder;
    MainPanel panel;
    juce::Viewport viewport;
    float zoom = 1.0f;
    int lastWindowW = 1180, lastWindowH = 680;   // zuletzt benutzte Fenstergrösse ohne Vollbild (global gespeichert)
    bool windowSetupDone = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HousiShutterEditor)
};
