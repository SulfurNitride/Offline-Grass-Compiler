// GrassOracleFNV for Fallout: New Vegas 1.4.0.525: plays Data/NVSE/Plugins/
// GrassOracleFNV.txt. See core/include/ogc/gamebryo/OraclePlugin.h. Addresses are
// from fnv_decomp 091be58.
#include "Nvse.h"
#include "OracleEngine.h"

#include "ogc/gamebryo/OraclePlugin.h"

namespace
{
    NvseConsole* console;

    void OnMessage(NvseMessage* message)
    {
        static bool ready;
        if (message->type == kDeferredInit) {
            ready = HookGrass();
        } else if (message->type == kMainGameLoop && ready) {
            OnFrame();
        }
    }
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Query(const NvseInterface* nvse, PluginInfo* info)
{
    info->infoVersion = 1;
    info->name = "GrassOracleFNV";
    info->version = 1;
    return !nvse->isEditor && nvse->runtimeVersion == kRuntime_1_4_0_525;
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Load(const NvseInterface* nvse)
{
    if (!ReadScript()) {
        return false;
    }
    console = static_cast<NvseConsole*>(nvse->QueryInterface(kConsoleInterface));
    runCommand = [](const char* line) { return console->RunScriptLine(line, nullptr); };
    auto* messaging = static_cast<NvseMessaging*>(nvse->QueryInterface(kMessagingInterface));
    Log("loaded, %zu steps", steps.size());
    return console && messaging &&
        messaging->RegisterListener(nvse->GetPluginHandle(), "NVSE", OnMessage);
}
