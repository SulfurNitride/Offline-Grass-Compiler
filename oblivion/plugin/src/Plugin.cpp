// GrassCacheOB: grass for Oblivion 1.2.0.416 from Data/Grass/*.obgrass.
// What it does is in core/include/ogc/gamebryo/GrassPlugin.h.
#include "Engine.h"
#include "Obse.h"

#include "ogc/gamebryo/GrassPlugin.h"

namespace
{
    using Frame = void(__thiscall*)(void* game);
    Frame gameFrame;

    void __fastcall AfterFrame(void* game)
    {
        gameFrame(game);
        OnFrame();
    }
}

extern "C" __declspec(dllexport) bool OBSEPlugin_Query(const ObseInterface* obse, PluginInfo* info)
{
    info->infoVersion = 1;
    info->name = "GrassCacheOB";
    info->version = 1;
    return !obse->isEditor && obse->runtimeVersion == kRuntime_1_2_416;
}

extern "C" __declspec(dllexport) bool OBSEPlugin_Load(const ObseInterface*)
{
    logFile = std::fopen("Data\\OBSE\\Plugins\\GrassCacheOB.log", "w");
    const auto frame = Target(kFrameCall);
    if (frame == 0) {
        Log("the game's main loop is not as expected: nothing changed");
        return false;
    }
    gameFrame = reinterpret_cast<Frame>(frame);
    Redirect(kFrameCall, reinterpret_cast<std::uintptr_t>(&AfterFrame));
    return true;
}
