// Shuttered v1.7.3 · Build 58 · 2026-12-31
#include "PresetManager.h"
#include "Lang.h"
#include <cmath>

using namespace juce;

PresetManager::PresetManager (AudioProcessorValueTreeState& s) : apvts (s)
{
    folder = Lang::dataFolder().getChildFile ("Presets");
    folder.createDirectory();

    createFactoryPresets();

    current = "Init";
    snapshotFromTree (apvts.copyState());
}

const StringArray& PresetManager::factoryNames()
{
    static const StringArray names { "Init", "Trance Gate 1-16", "Pulse 1-8", "Quarter Chop", "Stutter 1-32", "Swell", "Slow Fade" };
    return names;
}

bool PresetManager::isFactory (const String& name)
{
    return factoryNames().contains (sanitise (name), true);
}

String PresetManager::uniqueName (const String& base) const
{
    const auto b = sanitise (base);
    if (! exists (b) && ! isFactory (b))
        return b;

    for (int i = 2; i < 1000; ++i)
    {
        const auto candidate = b + " " + String (i);
        if (! exists (candidate) && ! isFactory (candidate))
            return candidate;
    }
    return b + " " + String (Time::currentTimeMillis());
}

String PresetManager::sanitise (const String& name)
{
    return File::createLegalFileName (name.trim()).trim();
}

File PresetManager::fileFor (const String& name) const
{
    return folder.getChildFile (sanitise (name) + ".xml");
}

bool PresetManager::exists (const String& name) const
{
    return sanitise (name).isNotEmpty() && fileFor (name).existsAsFile();
}

StringArray PresetManager::getNames() const
{
    StringArray names;
    for (const auto& f : folder.findChildFiles (File::findFiles, false, "*.xml"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool PresetManager::save (const String& name)
{
    const auto n = sanitise (name);
    if (n.isEmpty() || isFactory (n))
        return false;

    auto state = apvts.copyState();
    state.removeProperty ("presetName", nullptr);
    state.removeChild (state.getChildWithProperty ("id", "kill"), nullptr);

    std::unique_ptr<XmlElement> xml (state.createXml());
    if (xml == nullptr || ! xml->writeTo (fileFor (n)))
        return false;

    current = n;
    snapshotFromTree (state);
    return true;
}

bool PresetManager::load (const String& name)
{
    auto xml = parseXML (fileFor (name));
    if (xml == nullptr)
        return false;

    auto tree = ValueTree::fromXml (*xml);
    if (! tree.isValid() || ! tree.hasType (apvts.state.getType()))
        return false;

    // KILL gehört nicht zum Preset: aktuellen Zustand vor dem Laden eintragen (kein Umschalten im Ton)
    tree.removeChild (tree.getChildWithProperty ("id", "mute"), nullptr);    // aus Presets bis 1.5.2
    tree.removeChild (tree.getChildWithProperty ("id", "kill"), nullptr);
    ValueTree kill ("PARAM");
    kill.setProperty ("id", "kill", nullptr);
    kill.setProperty ("value", apvts.getRawParameterValue ("kill")->load(), nullptr);
    tree.appendChild (kill, nullptr);
    apvts.replaceState (tree);
    current = sanitise (name);
    snapshotFromTree (tree);
    return true;
}

bool PresetManager::remove (const String& name)
{
    if (isFactory (name) || ! fileFor (name).deleteFile())
        return false;

    if (current == sanitise (name))
        current = {};
    return true;
}

bool PresetManager::rename (const String& oldName, const String& newName)
{
    const auto n = sanitise (newName);
    if (n.isEmpty() || ! exists (oldName) || isFactory (oldName) || isFactory (n))
        return false;
    if (exists (n) && ! n.equalsIgnoreCase (sanitise (oldName)))
        return false;

    if (! fileFor (oldName).moveFileTo (fileFor (n)))
        return false;

    if (current == sanitise (oldName))
        current = n;
    return true;
}

void PresetManager::loadNext (int delta)
{
    const auto names = getNames();
    if (names.isEmpty())
        return;

    int idx = names.indexOf (current);
    idx = idx < 0 ? 0 : (idx + delta + names.size()) % names.size();
    load (names[idx]);
}

bool PresetManager::isDirty (const String& paramID) const
{
    const auto it = snapshot.find (paramID);
    if (it == snapshot.end())
        return false;

    if (auto* p = apvts.getParameter (paramID))
        return std::abs (p->getValue() - it->second) > 1.0e-4f;
    return false;
}

bool PresetManager::isAnyDirty() const
{
    for (const auto& kv : snapshot)
        if (isDirty (kv.first))
            return true;
    return false;
}

void PresetManager::restoreAfterStateLoad (const String& name)
{
    current = name;

    if (name.isNotEmpty())
        if (auto xml = parseXML (fileFor (name)))
        {
            snapshotFromTree (ValueTree::fromXml (*xml));
            return;
        }

    snapshotFromTree (apvts.copyState());
}

void PresetManager::snapshotFromTree (const ValueTree& tree)
{
    snapshot.clear();

    for (auto* ap : apvts.processor.getParameters())
    {
        auto* p = dynamic_cast<RangedAudioParameter*> (ap);
        if (p == nullptr || p->paramID == "kill")
            continue;

        const auto child = tree.getChildWithProperty ("id", p->paramID);
        snapshot[p->paramID] = child.isValid()
                                   ? p->convertTo0to1 ((float) (double) child.getProperty ("value"))
                                   : p->getDefaultValue();
    }
}

void PresetManager::writeFactory (const String& name, const std::map<String, float>& values)
{
    // Werks-Presets werden bei jedem Start im Originalzustand geschrieben
    const auto file = fileFor (name);

    ValueTree tree (apvts.state.getType());

    for (auto* ap : apvts.processor.getParameters())
    {
        auto* p = dynamic_cast<RangedAudioParameter*> (ap);
        if (p == nullptr || p->paramID == "kill")
            continue;

        const auto it = values.find (p->paramID);
        const float v = it != values.end() ? it->second : p->convertFrom0to1 (p->getDefaultValue());

        ValueTree child ("PARAM");
        child.setProperty ("id", p->paramID, nullptr);
        child.setProperty ("value", v, nullptr);
        tree.appendChild (child, nullptr);
    }

    if (auto xml = tree.createXml())
        xml->writeTo (file);
}

void PresetManager::createFactoryPresets()
{
    // Notenwerte (Index): 1=1/32, 3=1/16, 6=1/8, 9=1/4, 11=1/2
    writeFactory ("Init", {});
    writeFactory ("Trance Gate 1-16", { { "sync", 1.0f }, { "soundNote", 3.0f }, { "muteNote", 3.0f },
                                        { "soundAttack", 1.0f }, { "soundRelease", 8.0f },
                                        { "muteAttack", 2.0f }, { "muteRelease", 1.0f } });
    writeFactory ("Pulse 1-8",        { { "sync", 1.0f }, { "soundNote", 6.0f }, { "muteNote", 6.0f },
                                        { "soundAttack", 3.0f }, { "soundRelease", 20.0f } });
    writeFactory ("Quarter Chop",     { { "sync", 1.0f }, { "soundNote", 9.0f }, { "muteNote", 9.0f },
                                        { "soundAttack", 5.0f }, { "soundRelease", 30.0f } });
    writeFactory ("Stutter 1-32",     { { "sync", 1.0f }, { "soundNote", 1.0f }, { "muteNote", 1.0f },
                                        { "soundAttack", 0.5f }, { "soundRelease", 2.0f },
                                        { "muteAttack", 0.5f }, { "muteRelease", 0.5f } });
    writeFactory ("Swell",            { { "sync", 1.0f }, { "soundNote", 9.0f }, { "muteNote", 6.0f },
                                        { "soundAttack", 150.0f }, { "soundRelease", 50.0f } });
    writeFactory ("Slow Fade",        { { "soundMs", 500.0f }, { "muteMs", 500.0f },
                                        { "soundAttack", 200.0f }, { "soundRelease", 200.0f } });
}
