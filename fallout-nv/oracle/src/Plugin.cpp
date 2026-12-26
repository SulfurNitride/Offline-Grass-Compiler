// GrassOracleFNV for Fallout: New Vegas 1.4.0.525: plays Data/NVSE/Plugins/
// GrassOracleFNV.txt. See core/include/ogc/gamebryo/OraclePlugin.h. Addresses are
// from fnv_decomp 091be58.
#include "Nvse.h"
#include "OracleEngine.h"

#include "ogc/gamebryo/OraclePlugin.h"
#include "ogc/gamebryo/Sampler.h"

namespace
{
    NvseConsole* console;

    // `fly X Y Z` moves the free camera (after `cmd tfc`), in units per second. A hidden
    // game gets no key presses. docs/experiments/E-fnv-block-crash.md
    float flying[3];

    bool Fly(const Step& step)
    {
        if (step.verb != "fly") return false;
        std::sscanf(step.text.c_str(), "%f %f %f", &flying[0], &flying[1], &flying[2]);
        const auto* at = reinterpret_cast<const float*>(*kPlayer + kFreeCamera);
        Log("%llu fly %s from %.0f %.0f %.0f", frame, step.text.c_str(), at[0], at[1], at[2]);
        return true;
    }

    void MoveCamera()
    {
        static long long before;
        const auto now = Now();
        auto* at = reinterpret_cast<float*>(*kPlayer + kFreeCamera);
        for (int i = 0; i < 3 && before != 0; ++i) {
            at[i] += flying[i] * float(now - before) / 1e6f;
        }
        before = now;
    }

    void OnMessage(NvseMessage* message)
    {
        static bool ready;
        if (message->type == kDeferredInit) {
            ready = HookGrass();
        } else if (message->type == kMainGameLoop && ready) {
            OnFrame();
            sampler::frame = std::uint32_t(frame);
            static std::string last = label;
            if (label != last) {
                last = label;
                if (sampler::labels++ == 0) {
                    sampler::Start(outFolder, 0x00FDF000, true);
                }
            }
            MoveCamera();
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
    gameStep = Fly;
    runCommand = [](const char* line) { return console->RunScriptLine(line, nullptr); };
    auto* messaging = static_cast<NvseMessaging*>(nvse->QueryInterface(kMessagingInterface));
    Log("loaded, %zu steps", steps.size());
    return console && messaging &&
        messaging->RegisterListener(nvse->GetPluginHandle(), "NVSE", OnMessage);
}
