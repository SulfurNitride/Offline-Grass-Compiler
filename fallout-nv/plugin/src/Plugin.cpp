// GrassCacheFNV: grass for Fallout: New Vegas 1.4.0.525 from Data/Grass/*.fnvgrass.
// What it does is in core/include/ogc/gamebryo/GrassPlugin.h.
#include "Engine.h"
#include "Nvse.h"

#include "ogc/gamebryo/GrassPlugin.h"
#include "ogc/gamebryo/Instancing.h"

#include "DistantArchives.h"
#include "DistantLoading.h"
#include "ObjectChange.h"
#include "TextureList.h"

namespace
{
    void OnMessage(NvseMessage* message)
    {
        if (message->type == kDeferredInit) OpenDistantArchives();
        if (message->type == kMainGameLoop) {
            // Between two frames: after the last one and before the next.
            {
                const longframes::Scope time(longframes::distantObjects);
                objectChange.Work();
            }
            OnFrame();
            AfterInstancedFrame();
            BeforeInstancedFrame();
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
    objectChange.on = GetPrivateProfileIntA("DistantObjects", "ChangeAtOnce", 1, kSettingsFile) != 0;
    ReadInstancingSettings(true, false, 2);
    if (!ShowInsideOfCities()) Log("the inside of cities will not be seen from afar: another plugin changed the game there");
    if (!HoldDroppedTasks()) Log("the loading of distant land is left as it is: another plugin changed it");
    if (!RepairTextureList()) Log("the game's texture list is left as it is: another plugin changed it");
    auto* messaging = static_cast<NvseMessaging*>(nvse->QueryInterface(kMessagingInterface));
    return messaging && messaging->RegisterListener(nvse->GetPluginHandle(), "NVSE", OnMessage);
}
