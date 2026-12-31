// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "CardGrip.h"

// Touchscreen-Anzeige der Hüllkurve. Die Punkte und die Sound/Mute-Grenze
// lassen sich mit der Maus ziehen – die Drehknöpfe folgen automatisch.
class EnvelopeView : public juce::Component, public CursorTheme::Zones
{
public:
    explicit EnvelopeView (HousiShutterAudioProcessor& p) : proc (p) { addAndMakeVisible (grip); }

    CardGrip grip;

    void paint (juce::Graphics&) override;
    void resized() override { grip.setBounds (getWidth() - 32, 6, 24, 24); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    CursorTheme::Zone zoneAt (juce::Point<int>) const override;

private:
    enum Handle { None = -1, SoundAttack = 0, SoundRelease, Boundary, MuteAttack, MuteRelease, NumHandles };

    ShutterShape shapeNow() const;
    juce::Rectangle<float> plotArea() const;
    juce::Point<float> handlePoint (int handle, const ShutterShape&) const;
    int findHandle (juce::Point<float>) const;
    juce::StringArray idsFor (int handle) const;
    juce::String handleText (int handle, const ShutterShape&) const;
    void applyDrag (float x);
    void setParam (const juce::String& id, double value);

    HousiShutterAudioProcessor& proc;
    int hover = None, dragging = None;
    ShutterShape dragShape;
    double dragBpm = 120.0;
    juce::StringArray dragIds;
};
