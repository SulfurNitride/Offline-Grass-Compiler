// Oblivion 1.2.0.416. Addresses: tes4decomp-public 56de3ba, column PC1.2.1, each
// checked in the program (docs/research/oblivion-grass.md).
#pragma once

#include "ogc/gamebryo/CacheFormat.h"
#include "ogc/gamebryo/GamePatch.h"

namespace
{
    constexpr std::uint32_t kMagic = ogc::gamebryo::kOblivionMagic;
    constexpr const char* kSettingsFile = ".\\Data\\OBSE\\Plugins\\GrassCacheOB.ini";
    constexpr const char* kCacheFiles = "Data\\Grass\\*.obgrass";

    constexpr std::uintptr_t kCreateGrassCall = 0x004EB986;  // in UpdateGrassForCell
    constexpr std::uintptr_t kCreateGrass = 0x004EA8A0;
    constexpr std::uintptr_t kAddGrass = 0x007C4F50;
    constexpr std::uintptr_t kUpdateGrassCalls[] = { 0x00444DB7, 0x00445CDD, 0x0046021E,
        0x0050ED2E, 0x0066C162 };
    constexpr std::uintptr_t kRemoveFromCell = 0x007C3AB0;
    constexpr std::uintptr_t kGrassMap = 0x00B2CBC4;
    constexpr std::uintptr_t kGridCell = 0x0043FA40;
    constexpr std::uintptr_t kCachedGeometry = 0x007C3C50;
    constexpr std::uintptr_t kStartFade = 0x00B09B10;   // fGrassStartFadeDistance
    constexpr std::uintptr_t kSecondFade = 0x00B09B18;  // fGrassEndDistance
    constexpr bool kSecondFadeIsEnd = true;
    // A player saw plants flicker while they were sorted by distance, and not without
    // (docs/experiments/E-oblivion-grass-flicker.md).
    constexpr bool kMaySort = false;
    constexpr unsigned kThinByDefault = 0;  // ThinWithDistance
    constexpr std::uintptr_t kSkipCells = 0x00B360A4;  // not 0: UpdateGrass skips the cells
    // The one call of the game's work for a frame.
    constexpr std::uintptr_t kFrameCall = 0x0040F270;
    constexpr std::uintptr_t kFrame = 0x0040D800;
    // Where the game reads uGridDistantTreeRange (15) for a worldspace, just before it
    // reads uGridDistantCount (25), the reach of the other distant objects.
    constexpr std::uintptr_t kReadTreeRange = 0x00483DA9;
    constexpr std::uint8_t kReadsTreeRange[] = { 0x8B, 0x15, 0x98, 0x6A, 0xB0, 0x00 };
    constexpr std::uint8_t kReadsObjectRange[] = { 0x8B, 0x15, 0x90, 0x6A, 0xB0, 0x00 };
    // Where the game gets FileFinder::Exist from its table of functions, to ask on the main
    // thread for the list of each distant cell that comes into view (DistantLODLoader.cpp:983).
    constexpr std::uintptr_t kFindDistantList = 0x004BD59B;
    constexpr std::uint8_t kFindsDistantList[] = { 0x8B, 0x11, 0x8B, 0x52, 0x04 };
    constexpr std::uintptr_t kExist = 0x00431020;
    constexpr std::uint32_t kOnlyArchives = 2 | 4;  // not the game's folder, not Data
    // In LockFreeMap::RemoveAt, for the loading tasks and for the tasks by reference: the
    // jump past the release of a task that was just marked as removed.
    constexpr std::uintptr_t kReleaseRemoved[] = { 0x00433400, 0x004BD7FB };
    constexpr std::uint8_t kReleasesRemoved[] = { 0x74, 0x22 };  // je
    constexpr std::uint8_t kLeavesRemoved = 0xEB;                // jmp
    // The scene graph, its camera, and a scene object's place in the world.
    char** const kSceneGraph = reinterpret_cast<char**>(0x00B333CC);
    constexpr std::size_t kCamera = 0xDC, kWorldPosition = 0x88, kFlags = 0x18;
    constexpr std::uint32_t kHidden = 1;  // in the flags
    void** const kTes = reinterpret_cast<void**>(0x00B333A0);
    void** const kGrassNode = reinterpret_cast<void**>(0x00B36094);
    constexpr std::size_t kInterior = 0x34;       // in TES: the interior cell, or null
    constexpr std::size_t kCellWorldspace = 0x50;
    constexpr int kGameRing = 1;                  // the game's square is 3 x 3
    constexpr std::size_t kGroups = 0x24;  // in the game's entry for a grass: its groups

    // Plants of one type and cell that are drawn at once.
    struct Group
    {
        char* object;  // in the scene
        void* data;
        void* property;
        std::uint16_t capacity, count;
        float (*plants)[4];
        std::uint32_t* chunks;
    };

    // For instancing (Instancing.h). The renderer and its Direct3D device, an object's
    // parent, and the function that copies a group's plants to the shader, with its calls.
    constexpr std::uintptr_t kRenderer = 0x00B3F928;
    constexpr std::size_t kDevice = 0x280, kParent = 0x1C;
    constexpr std::uintptr_t kPrepareCalls[] = { 0x007E91F8, 0x007F7D31 };
    constexpr std::uintptr_t kPrepare = 0x007E6A90;
    constexpr std::size_t kGroupOfProperty = 0x9C;

    inline char* DrawnObject(const Group& group) { return group.object; }
    inline float* WorldBound(char* object) { return reinterpret_cast<float*>(object + 0x20); }
    inline void WidenBox(char*, const Point&) {}  // only the bound above
    inline void DeleteObject(char* object)
    {
        using Delete = void(__thiscall*)(void* object, int free);
        (**reinterpret_cast<Delete**>(object))(object, 1);
    }

    // The game's map from a grass to its groups: ?, buckets, their array, entries.
    [[maybe_unused]] const std::uint32_t* GameGrasses()
    {
        return reinterpret_cast<const std::uint32_t*>(kGrassMap);
    }

    // The land may belong to a parent worldspace; the cell does not.
    [[maybe_unused]] const char* WorldspaceOf(int cellX, int cellY, void*)
    {
        using GridCell = const char*(__thiscall*)(void* tes, int cellX, int cellY);
        const char* cell = reinterpret_cast<GridCell>(kGridCell)(*kTes, cellX, cellY);
        return cell ? *reinterpret_cast<const char* const*>(cell + kCellWorldspace) : nullptr;
    }

    constexpr bool kMayDrawUnsettled = false;
    // Gives new grass its place and properties, as UpdateGrass does when it ends.
    // Drawing grass that has no properties yet crashes.
    [[maybe_unused]] void RefreshGrass(void* node)
    {
        reinterpret_cast<void(__thiscall*)(void*, float, bool)>(0x00707370)(node, 0.0f, false);
        reinterpret_cast<void(__thiscall*)(void*)>(0x00707610)(node);
    }

    // The game skips cells only by fGrassEndDistance, which the plugin raises.
    [[maybe_unused]] bool CoverEveryCell() { return true; }
}
