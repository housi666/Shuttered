// Shuttered v1.4.11 · Build 47 · 2026-12-30
#include "ReaperBridge.h"

#if JucePlugin_Build_VST3

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wshadow-field-in-constructor", "-Wnon-virtual-dtor")
JUCE_BEGIN_IGNORE_WARNINGS_MSVC (4100 4265)
#include <pluginterfaces/base/funknown.h>
JUCE_END_IGNORE_WARNINGS_MSVC
JUCE_END_IGNORE_WARNINGS_GCC_LIKE

namespace
{
    using namespace Steinberg;

    // Schnittstelle aus dem REAPER-SDK (reaper_vst3_interfaces.h, verfügbar ab REAPER 5.02).
    // Nur die Deklaration – keine Abhängigkeit von VST3-Quelldateien.
    JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wnon-virtual-dtor")
    class IReaperHostApplication : public FUnknown
    {
    public:
        virtual void* PLUGIN_API getReaperApi (CStringA funcname) = 0;
        virtual void* PLUGIN_API getReaperParent (uint32 w) = 0;
        virtual void* PLUGIN_API reaperExtended (uint32 call, void* parm1, void* parm2, void* parm3) = 0;
    };
    JUCE_END_IGNORE_WARNINGS_GCC_LIKE

    const TUID reaperHostIID = INLINE_UID (0x79655E36, 0x77EE4267, 0xA573FEF7, 0x4912C27C);

    class ReaperExtensions : public juce::VST3ClientExtensions
    {
    public:
        explicit ReaperExtensions (ReaperApi& a) : api (a) {}

        void setIHostApplication (Steinberg::FUnknown* host) override
        {
            if (host == nullptr)
                return;

            void* obj = nullptr;
            if (host->queryInterface (reaperHostIID, &obj) == kResultOk && obj != nullptr)
            {
                auto* reaper = static_cast<IReaperHostApplication*> (obj);
                api.onPlay       = reinterpret_cast<void (*)()> (reaper->getReaperApi ("OnPlayButton"));
                api.onPause      = reinterpret_cast<void (*)()> (reaper->getReaperApi ("OnPauseButton"));
                api.onStop       = reinterpret_cast<void (*)()> (reaper->getReaperApi ("OnStopButton"));
                api.getPlayState = reinterpret_cast<int  (*)()> (reaper->getReaperApi ("GetPlayState"));
                api.mainOnCommand = reinterpret_cast<void (*)(int, int)> (reaper->getReaperApi ("Main_OnCommand"));
                reaper->release();
            }
        }

    private:
        ReaperApi& api;
    };
}

std::unique_ptr<juce::VST3ClientExtensions> createReaperExtensions (ReaperApi& api)
{
    return std::make_unique<ReaperExtensions> (api);
}

#else

std::unique_ptr<juce::VST3ClientExtensions> createReaperExtensions (ReaperApi&)
{
    return {};
}

#endif
