// Shuttered v1.4.11 · Build 47 · 2026-12-30
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

// Zugriff auf Reaper-Funktionen (nur VST3 in Reaper).
// Die Funktionszeiger werden beim Laden des Plugins von Reaper geholt.
struct ReaperApi
{
    void (*onPlay)()       = nullptr;
    void (*onPause)()      = nullptr;
    void (*onStop)()       = nullptr;
    int  (*getPlayState)() = nullptr; // &1 = spielt, &2 = Pause, &4 = Aufnahme
    void (*mainOnCommand)(int, int) = nullptr; // Reaper-Aktion ausführen (1013 = Transport: Record)

    void record() const { if (mainOnCommand != nullptr) mainOnCommand (1013, 0); }

    bool available() const { return onPlay != nullptr && onPause != nullptr && onStop != nullptr && getPlayState != nullptr; }
};

std::unique_ptr<juce::VST3ClientExtensions> createReaperExtensions (ReaperApi& api);
