// Shuttered v1.4.10 · Build 46 · 2026-12-30
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <tuple>
#include <functional>
#include "PluginProcessor.h"
#include "ConsoleLookAndFeel.h"
#include "UpdateChecker.h"
#include "CursorTheme.h"
#include "EnvelopeView.h"
#include "CardGrip.h"
#include "Lang.h"

//==============================================================================
// Drehregler: Ctrl + Mausrad wird an die Oberfläche weitergereicht (Zoom)
class KnobSlider : public juce::Slider
{
public:
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.mods.isCtrlDown() || e.mods.isCommandDown())
            juce::Component::mouseWheelMove (e, w);
        else
            juce::Slider::mouseWheelMove (e, w);
    }
};

//==============================================================================
// Tempo-Anzeige. Anklicken = Zahl eintippen. Leuchtet, wenn Sync aktiv ist.
class BpmDisplay : public juce::Component
{
public:
    explicit BpmDisplay (HousiShutterAudioProcessor& p);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    bool editable() const;
    juce::Rectangle<float> boxBounds() const;

private:
    void openEditor();
    void closeEditor (bool apply);

    HousiShutterAudioProcessor& proc;
    juce::TextEditor editor;
};

//==============================================================================
// Vertikales Drehrad (Metall, gummiert) für das Tempo
class TempoWheel : public juce::Component
{
public:
    explicit TempoWheel (HousiShutterAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    std::function<bool()> isEnabledFn;

private:
    void setTempo (double bpm);
    HousiShutterAudioProcessor& proc;
    double startValue = 120.0;
    bool dragging = false;
};

//==============================================================================
// Karte im Bildschirm: Tempo-Anzeige + Drehrad + Stufenlos-Taste
class TempoCard : public juce::Component
{
public:
    explicit TempoCard (HousiShutterAudioProcessor& p);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

    CardGrip grip;

private:
    HousiShutterAudioProcessor& proc;
    BpmDisplay bpm;
    TempoWheel wheel;
    juce::TextButton fineButton { "STUFENLOS" };
};

//==============================================================================
// Taste mit Auswahlmenü für die Kurvenform
class CurveButton : public juce::Component
{
public:
    CurveButton (HousiShutterAudioProcessor& p, const juce::String& id) : paramID (id), proc (p) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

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
// Taste mit Gabelschlüssel-Symbol (Einstellungen)
class WrenchButton : public juce::Button
{
public:
    WrenchButton() : juce::Button ("settings") { getProperties().set ("style", "screen"); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
// Einstellungen mit aufklappbaren Bereichen (wie Stagemate)
class SettingsPanel : public juce::Component
{
public:
    SettingsPanel();

    void open();
    void refresh();
    void setZoomDisplay (float zoom);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    bool standalone = false;

    std::function<void (Theme::Mode)> onTheme;
    std::function<void (Lang::Id)> onLanguage;
    std::function<void (bool)> onFullscreen;
    std::function<bool()> isFullscreen;
    std::function<void (float)> onZoom;
    std::function<void()> onFitZoom, onAudioSettings, onReleaseAudio, onReset, onCheckUpdates;
    std::function<bool()> isMuted, isAutoUpdate;
    std::function<void (bool)> onAutoUpdate;
    std::function<void (int)> onCursorMode;
    std::function<void()> onSupport;
    juce::String updateStatus;

private:
    enum { Appearance, Language, Window, Cursor, Audio, Updates, Reset, NumSections };

    juce::Rectangle<int> cardBounds() const;
    int bodyHeight (int section) const;
    bool sectionVisible (int section) const { return section != Audio || standalone; }
    void ensureFits (int keepOpen);

    bool openSection[NumSections] = { true, false, false, false, false, false, false };
    juce::Rectangle<int> headerRect[NumSections], bodyRect[NumSections];

    juce::TextButton closeButton;
    juce::TextButton themeAuto, themeLight, themeDark, langDE, langEN, winFull, winWindow,
                     audioOpen, audioRelease, resetButton, updAuto, updNow, curHand, curCross, curStd,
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
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void setZoomDisplay (float zoom);
    void setStandalone (bool isStandalone);
    void applyCursor();

    std::function<void (float)> onZoomChange;
    std::function<void (int)> onWheelZoom;
    void showToast (const juce::String& t) { toast.show (t); }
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
    juce::MouseCursor fingerCursor;
    CursorTheme::Set cursors;
    HitmarkerOverlay hitOverlay;

    // Beobachtet alle Klicks in der Oberfläche (geschlossene Hand, Hitmarker)
    struct ClickWatcher : public juce::MouseListener
    {
        std::function<void (const juce::MouseEvent&)> down, up, enter;
        void mouseEnter (const juce::MouseEvent& e) override { if (enter) enter (e); }
        void mouseDown (const juce::MouseEvent& e) override { if (down) down (e); }
        void mouseUp (const juce::MouseEvent& e) override   { if (up) up (e); }
    } clickWatcher;
    juce::Component::SafePointer<juce::Component> pressedComp;
    static bool isClickable (juce::Component* c);
    juce::Image carbon;
    std::unique_ptr<juce::Drawable> housiLogo;   // Housi-Logo (Resources\HousiLogo.svg), auf dem Pult links neben MUTE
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

    juce::TextButton syncButton { "DAW SYNC" }, bpmSyncButton { "BPM SYNC" }, invertButton { "INVERT" },
                     muteButton { "MUTE" };
    void setSyncMode (int mode); // 0 = aus, 1 = DAW SYNC, 2 = BPM SYNC
    TransportButton playButton { TransportButton::PlayKind }, pauseButton { TransportButton::PauseKind },
                    stopButton { TransportButton::StopKind }, recordButton { TransportButton::RecordKind };
    juce::TextButton muteChip;
    bool wasCoupled = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> invertAttachment, muteAttachment;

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
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void setZoom (float z);
    void wheelZoom (int dir);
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
