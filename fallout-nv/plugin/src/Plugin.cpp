// GrassCacheFNV: grass for Fallout: New Vegas 1.4.0.525 from Data/Grass/*.fnvgrass.
// What it does is in core/include/ogc/gamebryo/GrassPlugin.h.
#include "Engine.h"
#include "Nvse.h"

#include "ogc/gamebryo/GrassPlugin.h"

namespace
{
    void OnMessage(NvseMessage* message)
    {
        if (message->type == kMainGameLoop) {
            OnFrame();
        }
    }
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Query(const NvseInterface* nvse, PluginInfo* info)
{
    info->infoVersion = 1;
    info->name = "GrassCacheFNV";
    info->version = 1;
    return !nvse->isEditor && nvse->runtimeVersion == kRuntime_1_4_0_525;
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Load(const NvseInterface* nvse)
{
    logFile = std::fopen("Data\\NVSE\\Plugins\\GrassCacheFNV.log", "w");
    auto* messaging = static_cast<NvseMessaging*>(nvse->QueryInterface(kMessagingInterface));
    return messaging && messaging->RegisterListener(nvse->GetPluginHandle(), "NVSE", OnMessage);
}
