// Fallout: New Vegas 1.4.0.525. Addresses and argument lists: fnv_decomp 091be58,
// checked in the running game (docs/experiments/E-fnv-grass-injection.md).
#pragma once

#include "ogc/gamebryo/CacheFormat.h"
#include "ogc/gamebryo/GamePatch.h"

namespace
{
    constexpr std::uint32_t kMagic = ogc::gamebryo::kNewVegasMagic;
    constexpr const char* kSettingsFile = ".\\Data\\NVSE\\Plugins\\GrassCacheFNV.ini";
    constexpr const char* kCacheFiles = "Data\\Grass\\*.fnvgrass";

    constexpr std::uintptr_t kCreateGrassCall = 0x0057DC1D;  // in UpdateGrassForCell
    constexpr std::uintptr_t kCreateGrass = 0x0057DE00;
    constexpr std::uintptr_t kAddGrass = 0x00B62DE0;
    constexpr std::uintptr_t kLandWorldspace = 0x005340B0;
    constexpr std::uintptr_t kUpdateGrassCalls[] = { 0x00451436, 0x00454822, 0x005B7170,
        0x00858F18, 0x0094C130 };
    // In UpdateGrass: the test that skips the outer ring of its 5 x 5 cells.
    constexpr std::uintptr_t kRingTest = 0x0057D3B9;
    constexpr std::uintptr_t kRemoveFromCell = 0x00B61570;
    constexpr std::uintptr_t kGrassMap = 0x00B61170;
    constexpr std::uintptr_t kGridCell = 0x00451900;
    constexpr std::uintptr_t kCachedGeometry = 0x00B61980;
    constexpr std::uintptr_t kStartFade = 0x011CA450 + 4;  // fGrassStartFadeDistance
    constexpr std::uintptr_t kSecondFade = 0x011CA498 + 4;  // fGrassFadeRange
    constexpr bool kSecondFadeIsEnd = false;
    constexpr bool kMaySort = true;  // plants by distance (NearestFirst)
    constexpr unsigned kThinByDefault = 1;  // ThinWithDistance
    constexpr std::uintptr_t kSkipCells = 0x011CA534;  // not 0: UpdateGrass skips the cells
    // The scene graph, its camera, and a scene object's place in the world.
    char** const kSceneGraph = reinterpret_cast<char**>(0x011DEB7C);
    constexpr std::size_t kCamera = 0xAC, kWorldPosition = 0x8C, kFlags = 0x30;
    constexpr std::uint32_t kHidden = 1;  // in the flags
    void** const kTes = reinterpret_cast<void**>(0x011DEA10);
    void** const kGrassNode = reinterpret_cast<void**>(0x011CA438);
    constexpr std::size_t kInterior = 0x34;       // in TES: the interior cell, or null
    constexpr std::size_t kCellWorldspace = 0xC0;
    constexpr int kGameRing = 2;                  // the game's square is 5 x 5
    constexpr std::size_t kGroups = 0x20;  // in the game's entry for a grass: its groups

    // Plants of one type and cell that are drawn at once.
    struct Group
    {
        void* shape;
        char* object;  // in the scene
        void* data;
        void* property;
        std::uint16_t capacity, count;
        float (*plants)[4];
        std::uint32_t* chunks;
    };

    // The game's map from a grass to its groups: ?, buckets, their array, entries.
    [[maybe_unused]] const std::uint32_t* GameGrasses()
    {
        return reinterpret_cast<const std::uint32_t*(__cdecl*)()>(kGrassMap)();
    }

    [[maybe_unused]] const char* WorldspaceOf(int, int, void* land)
    {
        using LandWorldspace = const char*(__thiscall*)(void* land);
        return reinterpret_cast<LandWorldspace>(kLandWorldspace)(land);
    }

    // Nothing to do: the game draws new grass as it is.
    [[maybe_unused]] void RefreshGrass(void*) {}

    // The game skips the outer ring of its 5 x 5 cells when grass ends early.
    // False if the code is not as expected.
    [[maybe_unused]] bool CoverEveryCell()
    {
        // cmp [row], 0 as shipped; a jump over the tests when a mod widened it.
        constexpr std::uint8_t shipped[] = { 0x83, 0x7D, 0xC8, 0x00 };
        constexpr std::uint8_t widened[] = { 0xEB, 0x1A };
        const auto* ring = reinterpret_cast<const void*>(kRingTest);
        if (std::memcmp(ring, shipped, sizeof shipped) == 0) {
            Write(kRingTest, widened, sizeof widened);
            return true;
        }
        return std::memcmp(ring, widened, sizeof widened) == 0;
    }
}
