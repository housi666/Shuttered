// Shuttered v1.4.6 · Build 42 · 2026-12-25
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

// Speichert Presets als XML-Dateien in
//   Windows: %APPDATA%\Shuttered\Presets
//   macOS:   ~/Library/Shuttered/Presets
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    juce::StringArray getNames() const;
    juce::String getCurrent() const { return current; }
    bool exists (const juce::String& name) const;

    bool save (const juce::String& name);
    bool load (const juce::String& name);
    bool remove (const juce::String& name);
    bool rename (const juce::String& oldName, const juce::String& newName);
    void loadNext (int delta);

    // Aktuelle Einstellungen als neuen Ausgangspunkt übernehmen (ohne Datei)
    void acceptCurrent() { snapshotFromTree (apvts.copyState()); }

    // Wurde ein Parameter seit dem letzten Laden/Speichern verändert?
    bool isDirty (const juce::String& paramID) const;
    bool isAnyDirty() const;

    void restoreAfterStateLoad (const juce::String& name);

    juce::File getFolder() const { return folder; }
    static juce::String sanitise (const juce::String& name);

    // Werks-Presets sind geschützt (nicht überschreiben, umbenennen, löschen)
    static const juce::StringArray& factoryNames();
    static bool isFactory (const juce::String& name);
    juce::String uniqueName (const juce::String& base) const;

private:
    juce::File fileFor (const juce::String& name) const;
    void snapshotFromTree (const juce::ValueTree& tree);
    void createFactoryPresets();
    void writeFactory (const juce::String& name, const std::map<juce::String, float>& values);

    juce::AudioProcessorValueTreeState& apvts;
    juce::File folder;
    juce::String current;
    std::map<juce::String, float> snapshot; // normalisierte Werte 0..1
};
