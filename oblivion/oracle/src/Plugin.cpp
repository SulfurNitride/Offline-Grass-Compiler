// GrassOracleOB for Oblivion 1.2.0.416: plays Data/OBSE/Plugins/GrassOracleOB.txt.
// See core/include/ogc/gamebryo/OraclePlugin.h.
#include "../../plugin/src/Obse.h"
#include "OracleEngine.h"

#include "ogc/gamebryo/OraclePlugin.h"
#include "ogc/gamebryo/Sampler.h"
#include "Census.h"

namespace
{
    ObseConsole* console;
    using Frame = void(__thiscall*)(void* game);
    Frame gameFrame;

    void __fastcall AroundFrame(void* game)
    {
        // First, so that the cache plugin, which sets up in its first frame, sees
        // these hooks and calls them.
        static const bool ready = HookGrass();
        gameFrame(game);
        census::OnFrame();
        if (ready) {
            static std::string last = label;
            OnFrame();
            sampler::frame = std::uint32_t(frame);
            if (label != last) {
                last = label;
                if (sampler::labels++ == 0) {
                    sampler::Start(outFolder, 0x00A28000, false);
                }
            }
        }
    }
}

extern "C" __declspec(dllexport) bool OBSEPlugin_Query(const ObseInterface* obse, PluginInfo* info)
{
    info->infoVersion = 1;
    info->name = "GrassOracleOB";
    info->version = 1;
    return !obse->isEditor && obse->runtimeVersion == kRuntime_1_2_416;
}

extern "C" __declspec(dllexport) bool OBSEPlugin_Load(const ObseInterface* obse)
{
    if (!ReadScript()) {
        return false;
    }
    console = static_cast<ObseConsole*>(obse->QueryInterface(kConsoleInterface));
    gameStep = [](const Step& step) {
        if (step.verb == "census") {
            census::Start(unsigned(std::atoi(step.text.c_str())), outFolder + "\\census.csv");
        }
        return step.verb == "census";
    };
    runCommand = [](const char* line) { return console->RunScriptLine(line); };
    const auto* call = reinterpret_cast<const std::uint8_t*>(kFrameCall);
    Log("loaded, %zu steps, console %d, frame call %02X", steps.size(), console != nullptr, call[0]);
    if (!console || call[0] != 0xE8) {
        return false;
    }
    // The game sleeps while another window is active: not in a test.
    constexpr std::uintptr_t activeTest = 0x0040F16E;  // je past the Sleep(50)
    constexpr std::uint8_t always = 0xEB;
    if (*reinterpret_cast<const std::uint8_t*>(activeTest) == 0x74) {
        Write(activeTest, &always, 1);
    }
    std::int32_t offset;
    std::memcpy(&offset, call + 1, 4);
    gameFrame = reinterpret_cast<Frame>(kFrameCall + 5 + std::uintptr_t(offset));
    offset = std::int32_t(reinterpret_cast<std::uintptr_t>(&AroundFrame) - kFrameCall - 5);
    Write(kFrameCall + 1, &offset, 4);
    return true;
}
