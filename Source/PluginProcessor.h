// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cmath>
#include "PresetManager.h"
#include "ReaperBridge.h"

//==============================================================================
// Notenwerte für den Sync-Modus (Grundlänge = 1/4)
namespace NoteValues
{
    constexpr int count = 15;
    constexpr int defaultIndex = 9; // 1/4

    inline const juce::StringArray& names()
    {
        static const juce::StringArray n { "1/64", "1/32", "1/16T", "1/16", "1/16.", "1/8T", "1/8", "1/8.",
                                           "1/4T", "1/4", "1/4.", "1/2", "1/2.", "1/1", "2/1" };
        return n;
    }

    // Länge in Viertelnoten
    inline double quarters (int index)
    {
        static const double q[count] = { 1.0 / 16.0, 1.0 / 8.0, 1.0 / 6.0, 1.0 / 4.0, 3.0 / 8.0, 1.0 / 3.0, 1.0 / 2.0, 3.0 / 4.0,
                                         2.0 / 3.0, 1.0, 1.5, 2.0, 3.0, 4.0, 8.0 };
        return q[juce::jlimit (0, count - 1, index)];
    }

    inline int nearest (double q)
    {
        q = juce::jmax (1.0e-6, q);
        int best = 0;
        double bestDist = 1.0e9;
        for (int i = 0; i < count; ++i)
        {
            const double d = std::abs (std::log (quarters (i) / q));
            if (d < bestDist) { bestDist = d; best = i; }
        }
        return best;
    }
}

//==============================================================================
// Kurvenformen für Attack / Release
namespace Curves
{
    constexpr int count = 6;

    inline const juce::StringArray& names()
    {
        static const juce::StringArray n { "Linear", "Exponentiell", "Logarithmisch", "S-Kurve", "Sinus", "Treppe" };
        return n;
    }

    // x = Fortschritt 0..1  ->  Pegel 0..1
    inline double shape (int type, double x)
    {
        x = juce::jlimit (0.0, 1.0, x);
        const double e4 = std::exp (4.0) - 1.0;
        switch (type)
        {
            case 1:  return (std::exp (4.0 * x) - 1.0) / e4;
            case 2:  return 1.0 - (std::exp (4.0 * (1.0 - x)) - 1.0) / e4;
            case 3:  return x * x * (3.0 - 2.0 * x);
            case 4:  return std::sin (x * juce::MathConstants<double>::halfPi);
            case 5:  return std::floor (x * 4.0 + 1.0e-9) / 4.0;
            default: return x;
        }
    }
}

// Form eines Zyklus (Einheit frei wählbar: Samples oder Millisekunden)
struct ShutterShape
{
    double S = 1, M = 1, C = 2;       // Sound-, Mute-, Zykluslänge
    double SA = 0, SR = 0, MA = 0, MR = 0;
    int cSA = 0, cSR = 0, cMA = 0, cMR = 0; // Kurven
};

// Wandelt den linearen Gate-Verlauf (0..1) in den geformten Pegel um.
// Einblenden = Mute Release + Sound Attack, Ausblenden = Sound Release + Mute Attack;
// jeder Teil hat seine eigene Kurve.
inline double shapedGate (double g, bool rising, const ShutterShape& s)
{
    auto seg = [] (double v, double split, int cLow, int cHigh) -> double
    {
        if (split <= 1.0e-9)       return Curves::shape (cHigh, v);
        if (split >= 1.0 - 1.0e-9) return Curves::shape (cLow, v);
        if (v < split)             return split * Curves::shape (cLow, v / split);
        return split + (1.0 - split) * Curves::shape (cHigh, (v - split) / (1.0 - split));
    };

    if (rising)
    {
        const double len = s.MR + s.SA;
        return seg (g, len > 0.0 ? s.MR / len : 0.0, s.cMR, s.cSA);
    }

    const double len = s.SR + s.MA;
    return seg (g, len > 0.0 ? s.MA / len : 0.0, s.cMA, s.cSR);
}

//==============================================================================
class HousiShutterAudioProcessor : public juce::AudioProcessor
{
public:
    HousiShutterAudioProcessor();
    ~HousiShutterAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    int noteIndex (const char* id) const { return (int) std::lround (param (id)); }

    // unitsPerSecond = sampleRate für Audio, 1000 für Millisekunden
    ShutterShape computeShape (double unitsPerSecond, double bpm) const;

    // BPM SYNC = freies, eigenes Tempo (auch im Plugin); DAW SYNC = Tempo vom Host
    bool isBpmSync() const { return param ("bpmSync") > 0.5f || wrapperType == wrapperType_Standalone; }
    bool usesHostTempo() const { return hostTempo.load() && ! isBpmSync(); }
    double getDisplayBpm() const { return usesHostTempo() ? lastBpm.load() : (double) param ("tempo"); }
    bool hasHostTempo() const { return usesHostTempo(); }

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    // Transport des Shutters: Stop = Signal unverändert durch, Pause = Zustand halten, Play = läuft
    enum Transport { Stop = 0, Play = 1, Pause = 2 };
    std::atomic<int> transport { Stop }; // startet immer auf Stopp

    // Standalone: Ton beim ersten Start aus Sicherheitsgründen stumm (bis freigegeben)
    std::atomic<bool> safetyMute { false };
    void releaseSafetyMute();
    std::atomic<bool> hostPlaying { false };

    // Powerbutton: nur im Plugin, kein Parameter für die DAW. Wird im Projekt gespeichert, nicht im Preset.
    std::atomic<bool> powerOn { true };
    void setPower (bool on);
    // Shutter wirkt nur eingeschaltet und solange KILL nicht gedrückt ist (Parameter "kill", automatisierbar)
    bool isKilled() const { return param ("kill") >= 0.5f; }   // gleiche Schwelle wie der Text On/Off in der DAW
    bool isActive() const { return powerOn.load() && ! isKilled(); }

    // Reaper-Anbindung (Play/Pause/Stop von Reaper steuern und abfragen)
    ReaperApi reaper;
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return vst3Extensions.get(); }

    // Ansicht (wird im Projekt gespeichert, nicht in Presets)
    float uiZoom = 1.25f;
    int uiWidth = 0, uiHeight = 0;
    bool screenSwapped = false;
    bool tempoFine = true;
    // SYNC KNOBS: getrennt pro Modus gespeichert (mit Sync: LÄNGE SYNC, ohne Sync: LÄNGE)
    bool syncKnobs = false, syncKnobsMs = false;
    bool& linkFlag() { return param ("sync") > 0.5f ? syncKnobs : syncKnobsMs; }

    std::atomic<float>  dispPhase { 0.0f };
    std::atomic<double> lastBpm   { 120.0 };
    std::atomic<bool>   hostTempo { false };

private:
    std::unique_ptr<juce::VST3ClientExtensions> vst3Extensions;
    double heldShaped = 1.0;
    double sampleRate = 44100.0;
    double pos = 0.0;
    double gate = 0.0;
    bool lastPlaying = false;

    juce::SmoothedValue<float> inGain, outGain, volume, activeMix;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HousiShutterAudioProcessor)
};
