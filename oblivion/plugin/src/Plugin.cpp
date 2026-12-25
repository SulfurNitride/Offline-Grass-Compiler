// GrassCacheOB: grass for Oblivion 1.2.0.416 from Data/Grass/*.obgrass.
// What it does is in core/include/ogc/gamebryo/GrassPlugin.h. It can also show
// distant trees as far as the other distant objects, and finds the lists of distant
// cells without a search.
#include "Engine.h"
#include "Obse.h"

#include "ogc/gamebryo/GrassPlugin.h"
#include "ogc/gamebryo/Instancing.h"

#include <cctype>
#include <string>
#include <unordered_set>

namespace
{
    using Frame = void(__thiscall*)(void* game);
    Frame gameFrame;

    void __fastcall AroundFrame(void* game)
    {
        BeforeInstancedFrame();
        gameFrame(game);
        OnFrame();
        AfterInstancedFrame();
    }

    // The game's trees end at 15 cells, which leaves the hills behind them bare. The
    // code is changed, not the setting: the game may save its settings.
    void ExtendTrees()
    {
        if (GetPrivateProfileIntA("DistantTrees", "AsFarAsObjects", 0, kSettingsFile) == 0) {
            return;
        }
        if (std::memcmp(reinterpret_cast<const void*>(kReadTreeRange), kReadsTreeRange, sizeof kReadsTreeRange) != 0) {
            Log("the game's distant trees are not as expected: left as they are");
            return;
        }
        Write(kReadTreeRange, kReadsObjectRange, sizeof kReadsObjectRange);
        Log("distant trees reach as far as distant objects");
    }

    // The game marks a loading task as removed from its list, then releases it. Another
    // thread that walks the list in between takes the task out and releases it as well.
    // The task is freed while it still waits to be finished, and the game crashes. Whoever
    // takes a task out releases it, so the first release can go, as in the game's own
    // LockFreeMap::Remove. docs/experiments/E-oblivion-travel-crash.md
    void FixLoadingCrash()
    {
        if (GetPrivateProfileIntA("Fixes", "LoadingCrash", 1, kSettingsFile) == 0) {
            return;
        }
        for (const auto at : kReleaseRemoved) {
            if (std::memcmp(reinterpret_cast<const void*>(at), kReleasesRemoved, sizeof kReleasesRemoved) != 0) {
                Log("the game's list of loading tasks is not as expected: left as it is");
                return;
            }
        }
        for (const auto at : kReleaseRemoved) {
            Write(at, &kLeavesRemoved, sizeof kLeavesRemoved);
        }
        Log("fixed: loading tasks that were freed twice");
    }

    std::unordered_set<std::string> distantLists;

    std::string Lower(std::string text)
    {
        for (char& c : text) {
            c = char(std::tolower(static_cast<unsigned char>(c)));
        }
        return text;
    }

    int __fastcall DistantListExists(void* finder, void*, const char* name, char* path,
        std::uint32_t flags, std::uint32_t archives)
    {
        if (distantLists.count(Lower(name)) != 0) {
            return 1;
        }
        using Exist = int(__thiscall*)(void*, const char*, char*, std::uint32_t, std::uint32_t);
        return reinterpret_cast<Exist>(kExist)(finder, name, path, flags | kOnlyArchives, archives);
    }

    // At a cell border some 55 distant cells come into view, and the game stops for each
    // until the disk has said whether its list exists. In a folder of 24,000 lists that
    // took 120 to 150 ms under Wine. Here the folder is read once.
    void ListDistantCells()
    {
        if (std::memcmp(reinterpret_cast<const void*>(kFindDistantList), kFindsDistantList, sizeof kFindsDistantList) != 0) {
            Log("the game's search for distant cells is not as expected: left as it is");
            return;
        }
        WIN32_FIND_DATAA found;
        const HANDLE search = FindFirstFileA("Data\\DistantLOD\\*.lod", &found);
        if (search == INVALID_HANDLE_VALUE) {
            return;
        }
        do {
            distantLists.insert(Lower(std::string("DistantLOD\\") + found.cFileName));
        } while (FindNextFileA(search, &found));
        FindClose(search);
        std::uint8_t code[5] = { 0xBA };  // mov edx, the function
        const auto function = reinterpret_cast<std::uintptr_t>(&DistantListExists);
        std::memcpy(code + 1, &function, 4);
        Write(kFindDistantList, code, sizeof code);
        Log("%zu lists of distant cells", distantLists.size());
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
    FixLoadingCrash();
    ExtendTrees();
    ListDistantCells();
    ReadInstancingSettings(true, true, 99);
    gameFrame = reinterpret_cast<Frame>(frame);
    Redirect(kFrameCall, reinterpret_cast<std::uintptr_t>(&AroundFrame));
    return true;
}
