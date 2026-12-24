// When a cell is loaded, the game fades its objects in, too dark, and for 1.2 s goes on
// drawing their distant versions at the same place: among many buildings that flickers.
// This ends the fade at once, with the game's own function: one change from distant to
// real, in one frame. docs/experiments/E-fnv-object-lod.md
#pragma once

#include "Engine.h"

namespace
{
    class ObjectChange
    {
    public:
        bool on = true;

        void Work() const
        {
            auto* const tes = static_cast<char*>(*kTes);
            const char* const scene = *kSceneGraph;
            const char* const camera = scene ? *reinterpret_cast<char* const*>(scene + kCamera) : nullptr;
            char* const world = tes && !*reinterpret_cast<void**>(tes + kInterior) ? *reinterpret_cast<char**>(tes + kTesWorldspace) : nullptr;
            if (!on || !camera || !world) return;
            // Without distant versions the fade is better.
            const char* const distant = reinterpret_cast<const char*(__thiscall*)(void*)>(kTerrainManager)(world);
            if (!distant || !*reinterpret_cast<void* const*>(distant + kRootNode)) return;

            const auto& eye = *reinterpret_cast<const Point*>(camera + kWorldPosition);
            const int x = int(std::floor(eye.x / 4096.0f)), y = int(std::floor(eye.y / 4096.0f));
            // The loaded square follows the player only half a cell late: one ring more.
            const int reach = std::clamp(*reinterpret_cast<const int*>(kGridsToLoad) / 2, kGameRing, 10) + 1;
            for (int row = y - reach; row <= y + reach; ++row) {
                for (int column = x - reach; column <= x + reach; ++column) {
                    char* const cell = reinterpret_cast<char*(__thiscall*)(void*, int, int)>(kGridCell)(tes, column, row);
                    if (cell && !cell[kCanHide] && cell[kState] == kAttached) reinterpret_cast<void(__thiscall*)(void*)>(kFinishFade)(cell);
                }
            }
        }

    private:
        static constexpr std::uintptr_t kTerrainManager = 0x00586170;  // of a worldspace
        static constexpr std::uintptr_t kFinishFade = 0x00557AE0;      // of a cell
        static constexpr std::uintptr_t kGridsToLoad = 0x011C63CC + 4;  // uGridsToLoad
        static constexpr std::size_t kTesWorldspace = 0x88, kRootNode = 4;
        // In a cell: its state, and whether its distant version may go.
        static constexpr std::size_t kState = 0x26, kCanHide = 0xD0;
        static constexpr char kAttached = 6;
    };

    // A file of distant objects has a part for each of its 16 cells, all hidden when it is
    // loaded; the game then shows those of cells not loaded. Our files have a 17th part, for
    // the inside of cities, which the game never touches: this has it loaded as shown.
    bool ShowInsideOfCities()
    {
        constexpr std::uintptr_t kHidden = 0x00A874BF;  // in BSSegmentedTriShape's loading
        constexpr unsigned char kCode[] = { 0xC6, 0x44, 0x28, 0x08, 0x00 };  // mov byte [eax+ebp+8], 0
        if (std::memcmp(reinterpret_cast<const void*>(kHidden), kCode, sizeof kCode) != 0) return false;
        const unsigned char shown = 1;
        Write(kHidden + 4, &shown, 1);
        return true;
    }

    ObjectChange objectChange;
}
