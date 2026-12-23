// The grass types of a cell, patch by patch: the function at RVA 0x33A690 of
// Fallout4.exe 1.11.240, which calls the placement for each of them.
#pragma once

#include "ogc/fallout4/Placement.h"
#include "ogc/gamebryo/World.h"

#include <vector>

namespace ogc::fallout4
{
    struct Settings
    {
        float textureThreshold = 0.005F;       // fTexturePctThreshold
        std::int32_t grassesPerTexture = 2;    // iMaxGrassTypesPerTexure (sic)
        std::int32_t minimumGrassSize = 20;    // iMinGrassSize
    };

    struct CellPatch
    {
        std::uint32_t grass{};  // FormID of the running game
        std::uint8_t quadrant{};
        PatchInput input;
    };

    // In the game's order. Throws std::runtime_error when the land is damaged.
    [[nodiscard]] std::vector<CellPatch> PatchesOfCell(const gamebryo::World& world,
        gamebryo::CellCoordinates cell, const Settings& settings);
}
