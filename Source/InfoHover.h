// Shuttered v1.7.3 · Build 58 · 2026-12-31
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <map>
#include "Lang.h"

//==============================================================================
// Texte für das Infofenster, je Bedienelement in beiden Sprachen
class InfoTexts
{
public:
    void set (const juce::Component& c, const char* de, const char* en) { texts[&c] = { de, en }; }

    // Text des Elements unter der Maus oder des nächsten Elements darüber (z. B. Zahlenfeld -> Poti)
    juce::String find (const juce::Component* c, const juce::Component* root) const
    {
        for (; c != nullptr && c != root; c = c->getParentComponent())
        {
            if (dynamic_cast<const juce::TextEditor*> (c) != nullptr)
                return {};   // beim Tippen nicht stören
            const auto it = texts.find (c);
            if (it != texts.end())
                return Lang::t (it->second.first, it->second.second);
        }
        return {};
    }

private:
    std::map<const juce::Component*, std::pair<const char*, const char*>> texts;
};

//==============================================================================
// Kleines Infofenster beim Darüberschweben (Rules P69). Erscheint nach kurzer Ruhe der Maus,
// ein- und ausschaltbar in den Einstellungen. Aussehen: ConsoleLookAndFeel::drawTooltip.
class InfoHover : public juce::TooltipWindow
{
public:
    explicit InfoHover (juce::Component& parent) : juce::TooltipWindow (&parent, 700)
    {
        setOpaque (false);
        setInterceptsMouseClicks (false, false);
        juce::PropertiesFile f (Lang::settingsOptions());
        enabled = f.getBoolValue ("infoHover", true);
    }

    std::function<juce::String (juce::Component&)> textFor;

    bool isOn() const { return enabled; }
    void setOn (bool on)
    {
        enabled = on;
        Lang::writeSettings ([on] (juce::PropertiesFile& f) { f.setValue ("infoHover", on); });
        if (! on)
            hideTip();
    }

    juce::String getTipFor (juce::Component& c) override
    {
        if (! enabled || textFor == nullptr || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
            return {};
        return textFor (c);
    }

private:
    bool enabled = true;
};
