// Ponds from afar. The game's files of distant land have the water of cells, but not the squares of water
// that stand in ponds and creeks at heights of their own: from afar those are dry.
#pragma once

#include "ogc/gamebryo/LandLod.h"

#include <array>
#include <span>
#include <string>
#include <vector>

namespace ogc::fallout4
{
    // Its corners in the world, counter-clockwise from above. It is flat, but may be tilted.
    using PlacedWater = std::vector<std::array<float, 3>>;

    // Of squares and circles; not of water that is level with that of its cell.
    [[nodiscard]] std::vector<PlacedWater> WaterOf(const gamebryo::World& world);

    // Land just under it goes down, so that it does not show through. x, y: the south-west cell.
    void SinkUnder(const std::vector<PlacedWater>& water, gamebryo::LodLand& land, int x, int y);

    // The file of a tile with this water added; the same file when there is none in the tile.
    // Throws std::runtime_error if it is not a file of distant land.
    [[nodiscard]] std::string AddWater(std::string btr, const std::vector<PlacedWater>& water, int x, int y, int cells);
}
