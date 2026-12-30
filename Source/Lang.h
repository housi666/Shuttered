// Shuttered v1.4.12 · Build 48 · 2026-12-30
#pragma once

#include <juce_data_structures/juce_data_structures.h>

// Sprache der Oberfläche (DE / EN). Weitere Sprachen folgen in späteren Updates.
namespace Lang
{
    enum Id { DE = 0, EN = 1 };

    // Name der Anwendung (Datenordner, Einstellungsdatei)
    inline const char* appName() { return "Shuttered"; }

    // Datenordner %APPDATA%\Shuttered. Beim ersten Start nach der Umbenennung werden
    // Presets und Einstellungen aus dem neuesten alten Ordner übernommen
    // ("Housi-Shuttered", sonst "Housi Shutter").
    inline juce::File dataFolder()
    {
        static const juce::File folder = []
        {
            const auto base   = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
            const auto newDir = base.getChildFile (appName());
            const juce::String newSettings = juce::String (appName()) + ".settings";

            for (const char* oldName : { "Housi-Shuttered", "Housi Shutter" })
            {
                const auto oldDir = base.getChildFile (oldName);
                if (! newDir.exists() && oldDir.isDirectory())
                {
                    oldDir.copyDirectoryTo (newDir);
                    const auto oldSettings = newDir.getChildFile (juce::String (oldName) + ".settings");
                    if (oldSettings.existsAsFile())
                        oldSettings.moveFileTo (newDir.getChildFile (newSettings));
                }

                // Audio-Einstellungen der Standalone-App (von JUCE direkt in %APPDATA% gespeichert)
                const auto oldAudio = base.getChildFile (juce::String (oldName) + ".settings");
                const auto newAudio = base.getChildFile (newSettings);
                if (oldAudio.existsAsFile() && ! newAudio.exists())
                    oldAudio.copyFileTo (newAudio);
            }
            newDir.createDirectory();
            return newDir;
        }();
        return folder;
    }

    inline juce::PropertiesFile::Options settingsOptions()
    {
        dataFolder(); // alte Daten ggf. übernehmen
        juce::PropertiesFile::Options o;
        o.applicationName = appName();
        o.filenameSuffix = ".settings";
        o.folderName = appName();
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }

    // In der Standalone-App hält JUCE eine eigene Kopie derselben Einstellungsdatei im Speicher und
    // schreibt sie beim Beenden zurück. Darum muss dort über diese Kopie gespeichert werden,
    // sonst gehen Änderungen verloren (bis 1.4.11). PluginEditor.cpp trägt die Funktion ein.
    using SharedSettings = juce::PropertiesFile* (*)();
    inline SharedSettings& sharedSettings()
    {
        static SharedSettings f = nullptr;
        return f;
    }

    // Einstellungen ändern und sofort speichern (immer hierüber, nie direkt in eine eigene PropertiesFile)
    template <typename Change>
    void writeSettings (Change&& change)
    {
        if (auto get = sharedSettings())
        {
            if (auto* shared = get())
            {
                change (*shared);
                shared->saveIfNeeded();
                return;
            }
        }

        juce::PropertiesFile f (settingsOptions());
        change (f);
        f.saveIfNeeded();
    }

    inline Id& current()
    {
        static Id lang = []
        {
            juce::PropertiesFile f (settingsOptions());
            const auto saved = f.getValue ("language");
            if (saved == "de") return DE;
            if (saved == "en") return EN;
            return juce::SystemStats::getUserLanguage().startsWithIgnoreCase ("de") ? DE : EN;
        }();
        return lang;
    }

    inline void set (Id id)
    {
        current() = id;
        writeSettings ([id] (juce::PropertiesFile& f) { f.setValue ("language", id == DE ? "de" : "en"); });
    }

    inline bool isGerman() { return current() == DE; }

    // Sprache wieder wie Windows (gespeicherte Wahl löschen)
    inline void resetToSystem()
    {
        writeSettings ([] (juce::PropertiesFile& f) { f.removeValue ("language"); });
        current() = juce::SystemStats::getUserLanguage().startsWithIgnoreCase ("de") ? DE : EN;
    }

    // Text in der aktuellen Sprache (beide Texte als UTF-8)
    inline juce::String t (const char* de, const char* en)
    {
        return juce::String::fromUTF8 (current() == DE ? de : en);
    }

    inline juce::String curveName (int i)
    {
        static const char* de[] = { "Linear", "Exponentiell", "Logarithmisch", "S-Kurve", "Sinus", "Treppe" };
        static const char* en[] = { "Linear", "Exponential", "Logarithmic", "S-Curve", "Sine", "Steps" };
        i = juce::jlimit (0, 5, i);
        return juce::String::fromUTF8 (current() == DE ? de[i] : en[i]);
    }
}
