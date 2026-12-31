// Shuttered v1.7.3 · Build 58 · 2026-12-31
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Lang.h"

using namespace juce;

HousiShutterAudioProcessor::HousiShutterAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()),
      presets (apvts)
{
    vst3Extensions = createReaperExtensions (reaper);

    // Start-Zoom: Plugin 75 %, Standalone 125 % (gespeicherter Zustand hat Vorrang)
    uiZoom = (wrapperType == wrapperType_Standalone) ? 1.25f : 0.75f;

    if (wrapperType == wrapperType_Standalone)
    {
        PropertiesFile f (Lang::settingsOptions());
        safetyMute.store (! f.getBoolValue ("audioReleased", false));
    }
}

void HousiShutterAudioProcessor::releaseSafetyMute()
{
    safetyMute.store (false);
    Lang::writeSettings ([] (PropertiesFile& f) { f.setValue ("audioReleased", true); });
}

void HousiShutterAudioProcessor::setPower (bool on)
{
    if (powerOn.exchange (on) != on)
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));   // Projekt gilt als geändert
}

AudioProcessorValueTreeState::ParameterLayout HousiShutterAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto dB = [] (const char* id, const char* name)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                      NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withLabel ("dB"));
    };

    auto timeMs = [] (const char* id, const char* name, float def)
    {
        NormalisableRange<float> r (0.0f, 1000.0f, 0.1f);
        r.setSkewForCentre (50.0f);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withLabel ("ms"));
    };

    auto lengthMs = [] (const char* id, const char* name)
    {
        NormalisableRange<float> r (5.0f, 4000.0f, 1.0f);
        r.setSkewForCentre (250.0f);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, 125.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ms"));
    };

    p.push_back (dB ("in",  "In"));
    p.push_back (dB ("out", "Out"));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume",
                                                        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                                                        AudioParameterFloatAttributes().withLabel ("%")));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Tempo-Sync", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "invert", 1 }, "Invert", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "bpmSync", 1 }, "BPM Sync (freies Tempo)", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "kill", 1 }, "Kill", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tempo", 1 }, "Tempo (ohne Host)",
                                                        NormalisableRange<float> (40.0f, 240.0f, 0.1f), 120.0f,
                                                        AudioParameterFloatAttributes().withLabel ("BPM")));

    p.push_back (lengthMs ("soundMs", "Sound Length"));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "soundNote", 1 }, "Sound Length (Sync)",
                                                         NoteValues::names(), NoteValues::defaultIndex));
    p.push_back (timeMs ("soundAttack",  "Sound Attack",  2.0f));
    p.push_back (timeMs ("soundRelease", "Sound Release", 5.0f));

    p.push_back (lengthMs ("muteMs", "Mute Length"));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "muteNote", 1 }, "Mute Length (Sync)",
                                                         NoteValues::names(), NoteValues::defaultIndex));
    p.push_back (timeMs ("muteAttack",  "Mute Attack",  2.0f));
    p.push_back (timeMs ("muteRelease", "Mute Release", 2.0f));

    for (auto* id : { "soundAttackCurve", "soundReleaseCurve", "muteAttackCurve", "muteReleaseCurve" })
    {
        String name (id);
        name = name.replace ("sound", "Sound ").replace ("mute", "Mute ").replace ("Curve", " Kurve");
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, Curves::names(), 0));
    }

    return { p.begin(), p.end() };
}

ShutterShape HousiShutterAudioProcessor::computeShape (double u, double bpm) const
{
    const bool sync = param ("sync") > 0.5f;
    const double quarter = 60.0 / jmax (1.0, bpm) * u;
    const double minLen = 0.001 * u;

    ShutterShape s;
    s.S = jmax (minLen, sync ? NoteValues::quarters (noteIndex ("soundNote")) * quarter
                             : (double) param ("soundMs") * 0.001 * u);
    s.M = jmax (minLen, sync ? NoteValues::quarters (noteIndex ("muteNote")) * quarter
                             : (double) param ("muteMs") * 0.001 * u);
    s.C  = s.S + s.M;
    s.SA = (double) param ("soundAttack") * 0.001 * u;
    s.SR = jmin ((double) param ("soundRelease") * 0.001 * u, s.S);
    s.MA = (double) param ("muteAttack") * 0.001 * u;
    s.MR = jmin ((double) param ("muteRelease") * 0.001 * u, s.M);
    s.cSA = noteIndex ("soundAttackCurve");
    s.cSR = noteIndex ("soundReleaseCurve");
    s.cMA = noteIndex ("muteAttackCurve");
    s.cMR = noteIndex ("muteReleaseCurve");
    return s;
}

void HousiShutterAudioProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    for (auto* s : { &inGain, &outGain, &volume, &activeMix })
        s->reset (sr, 0.02);
    activeMix.setCurrentAndTargetValue (isActive() ? 1.0f : 0.0f);

    inGain.setCurrentAndTargetValue  (Decibels::decibelsToGain (param ("in")));
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (param ("out")));
    volume.setCurrentAndTargetValue  (param ("volume") / 100.0f);

    pos = 0.0;
    gate = 0.0;
}

bool HousiShutterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void HousiShutterAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (safetyMute.load())
    {
        buffer.clear();
        return;
    }

    inGain.setTargetValue  (Decibels::decibelsToGain (param ("in")));
    outGain.setTargetValue (Decibels::decibelsToGain (param ("out")));
    volume.setTargetValue  (param ("volume") / 100.0f);
    activeMix.setTargetValue (isActive() ? 1.0f : 0.0f);

    // Transport / Tempo vom Host. Ohne Host (Standalone) gilt der interne Tempo-Parameter.
    double bpm = param ("tempo"), ppq = 0.0;
    bool host = false, playing = false, hasPpq = false;

    if (auto* ph = getPlayHead())
    {
        if (auto info = ph->getPosition())
        {
            if (auto b = info->getBpm())         { bpm = *b; host = true; }
            if (auto q = info->getPpqPosition()) { ppq = *q; hasPpq = true; }
            playing = info->getIsPlaying();
        }
    }

    lastBpm.store (bpm);
    hostTempo.store (host);
    hostPlaying.store (playing);

    const bool sync    = param ("sync") > 0.5f;
    const bool bpmSync = isBpmSync();
    if (bpmSync)
        bpm = param ("tempo"); // freies Tempo, unabhängig vom Host
    const bool dawSync = sync && ! bpmSync;
    const bool invert = param ("invert") > 0.5f;
    const auto s = computeShape (sampleRate, bpm);

    // Ausblenden = Sound Release + Mute Attack, Einblenden = Mute Release + Sound Attack
    const double incFall   = 1.0 / jmax (1.0, s.SR + s.MA);
    const double incRise   = 1.0 / jmax (1.0, s.MR + s.SA);
    const double fallStart = s.S - s.SR;
    const double riseStart = s.C - s.MR;

    if (dawSync && playing && hasPpq)
    {
        const double cycleQ = NoteValues::quarters (noteIndex ("soundNote"))
                            + NoteValues::quarters (noteIndex ("muteNote"));
        const double phase  = ppq - std::floor (ppq / cycleQ) * cycleQ;
        pos = phase / cycleQ * s.C;
    }
    else if (playing && ! lastPlaying)
    {
        pos = 0.0;
        gate = 0.0;
    }
    lastPlaying = playing;

    // Transport: im Sync-Modus läuft der Shutter immer, wenn der Host spielt
    int state = transport.load();
    if (dawSync && hasPpq && playing)
        state = Play;

    for (int i = 0; i < numSamples; ++i)
    {
        double g = 1.0;

        if (state == Stop)
        {
            // Signal unverändert durch, beim nächsten Start von vorne
            pos = 0.0;
            gate = 0.0;
            heldShaped = 1.0;
        }
        else if (state == Pause)
        {
            g = invert ? 1.0 - heldShaped : heldShaped;
        }
        else
        {
            if (pos >= s.C)
                pos = std::fmod (pos, s.C);

            bool rising;
            if (pos >= fallStart && pos < riseStart) { gate = jmax (0.0, gate - incFall); rising = false; }
            else                                     { gate = jmin (1.0, gate + incRise); rising = true; }

            heldShaped = shapedGate (gate, rising, s);
            g = invert ? 1.0 - heldShaped : heldShaped;
            pos += 1.0;
        }

        // Powerbutton aus oder KILL gedrückt: Ton unverändert durch, ohne Gate und ohne Pegel (weich überblendet).
        // Das Gate läuft im Hintergrund weiter und ist danach sofort wieder im Takt.
        const float wet = inGain.getNextValue() * outGain.getNextValue() * volume.getNextValue() * (float) g;
        const float k = 1.0f + activeMix.getNextValue() * (wet - 1.0f);

        for (int ch = 0; ch < numIn; ++ch)
            buffer.getWritePointer (ch)[i] *= k;
    }

    dispPhase.store ((float) (std::fmod (pos, s.C) / s.C));
}

void HousiShutterAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.getCurrent(), nullptr);
    state.setProperty ("uiZoom", uiZoom, nullptr);
    state.setProperty ("uiWidth", uiWidth, nullptr);
    state.setProperty ("uiHeight", uiHeight, nullptr);
    state.setProperty ("screenSwapped", screenSwapped, nullptr);
    state.setProperty ("tempoFine", tempoFine, nullptr);
    state.setProperty ("powerOn", powerOn.load(), nullptr);
    state.setProperty ("syncKnobs", syncKnobs, nullptr);
    state.setProperty ("syncKnobsMs", syncKnobsMs, nullptr);
    std::unique_ptr<XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void HousiShutterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = ValueTree::fromXml (*xml);
        const String name = tree.getProperty ("presetName").toString();
        uiZoom        = jlimit (0.5f, 2.0f, (float) tree.getProperty ("uiZoom", tree.getProperty ("uiScale", uiZoom)));
        uiWidth       = (int) tree.getProperty ("uiWidth", 0);
        uiHeight      = (int) tree.getProperty ("uiHeight", 0);
        screenSwapped = (bool) tree.getProperty ("screenSwapped", false);
        tempoFine     = (bool) tree.getProperty ("tempoFine", true);
        powerOn       = (bool) tree.getProperty ("powerOn", true);
        syncKnobs     = (bool) tree.getProperty ("syncKnobs", false);
        syncKnobsMs   = (bool) tree.getProperty ("syncKnobsMs", false);

        for (auto* prop : { "presetName", "uiScale", "uiZoom", "uiWidth", "uiHeight", "screenSwapped", "tempoFine", "powerOn", "syncKnobs", "syncKnobsMs" })
            tree.removeProperty (prop, nullptr);
        // MUTE gab es bis 1.5.2, "power" nur in 1.6.0. KILL bleibt wie gespeichert: Die DAW schickt
        // einen gleich gebliebenen Wert der Hüllkurve sonst eventuell nicht nochmals
        for (auto* id : { "mute", "power" })
            tree.removeChild (tree.getChildWithProperty ("id", id), nullptr);
        apvts.replaceState (tree);
        presets.restoreAfterStateLoad (name);
    }
}

AudioProcessorEditor* HousiShutterAudioProcessor::createEditor()
{
    return new HousiShutterEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HousiShutterAudioProcessor();
}
