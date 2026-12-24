// GrassCacheOB: grass for Oblivion 1.2.0.416 from Data/Grass/*.obgrass.
// What it does is in core/include/ogc/gamebryo/GrassPlugin.h. It can also show
// distant trees as far as the other distant objects, and finds the lists of distant
// cells without a search.
#include "Engine.h"
#include "Obse.h"

#include "ogc/gamebryo/GrassPlugin.h"

#include "Faces.h"
#include "Instancing.h"

#include <cctype>
#include <string>
#include <unordered_set>

namespace
{
    using Frame = void(__thiscall*)(void* game);
    Frame gameFrame;

    Faces faces;
    bool keepFaces;
    Instancing instancing;
    constexpr OwnGrass kInstanced{
        [](int x, int y, const GrassParameters& parameters, const Point* points, const float* lights, std::size_t count) {
            return instancing.Add(x, y, parameters, points, lights, count);
        },
        [](int x, int y) { instancing.Remove(x, y); },
        [] { instancing.Forget(); },
        [](const Point& eye) { instancing.Frame(eye); },
        [](OwnGrass::Use use, void* to) { instancing.EachPart(use, to); },
    };

    void __fastcall AroundFrame(void* game)
    {
        static unsigned frames;
        if (ownGrass) {
            const char* scene = *kSceneGraph;
            const char* camera = scene ? *reinterpret_cast<char* const*>(scene + kCamera) : nullptr;
            if (camera) {
                ownGrass->frame(*reinterpret_cast<const Point*>(camera + kWorldPosition));
            }
        }
        gameFrame(game);
        OnFrame();
        if (keepFaces) {
            faces.OnFrame();
        }
        if (ownGrass && instancing.failed) {
            Log("instancing does not work with these shaders: the game draws the grass");
            farGrass.Restart();
            instancing.Forget();
            ownGrass = nullptr;
        }
        if (ownGrass) {
            instancing.Restore();
        }
        if (ownGrass && ++frames % 1200 == 0) {
            Log("instanced: %llu draws and %llu plants a frame", instancing.draws / 1200, instancing.plants / 1200);
            Log("a frame: %llu grass groups prepared, %llu draws by the game, %llu samples; %zu samples made, %llu dropped by the game",
                instancing.prepared / 1200, instancing.gameDraws / 1200, instancing.matched / 1200, instancing.Samples(),
                instancing.dropped);
            instancing.draws = instancing.plants = 0;
            instancing.prepared = instancing.gameDraws = instancing.matched = 0;
        }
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
    ExtendTrees();
    ListDistantCells();
    if (GetPrivateProfileIntA("Experimental", "Instancing", 0, kSettingsFile) != 0) {
        ownGrass = &kInstanced;
        instancing.fitCards = GetPrivateProfileIntA("Experimental", "FitCards", 1, kSettingsFile) != 0;
        instancing.simpleFar = GetPrivateProfileIntA("Experimental", "SimpleFarPlants", 1, kSettingsFile) != 0;
    }
    keepFaces = GetPrivateProfileIntA("Experimental", "KeepFaces", 0, kSettingsFile) != 0 && faces.Install();
    Log("faces are sent %s", keepFaces ? "when they change" : "at every draw, as the game does");
    gameFrame = reinterpret_cast<Frame>(frame);
    Redirect(kFrameCall, reinterpret_cast<std::uintptr_t>(&AroundFrame));
    return true;
}
