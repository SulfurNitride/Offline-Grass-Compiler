// The distant land of Fallout 4: a mesh, colours and normals for each tile. See
// docs/research/fo4-lod.md.
#pragma once

#include "ogc/gamebryo/LandLod.h"

#include <cstddef>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace ogc::fallout4
{
    // The file with other land in it, for a tile of `cells` cells. The distant water in it stays.
    // Throws std::runtime_error if it is not a file of distant land.
    [[nodiscard]] std::string ReplaceLand(std::span<const std::byte> btr, const gamebryo::LodMesh& mesh, int cells);

    // Writes the tiles the game has files for, below `data`, and returns how many. Only those that
    // touch the cells of `area` (west, south, east, north), if it is not empty; for tests.
    std::size_t WriteLandLod(const std::filesystem::path& data, const gamebryo::Game& game, gamebryo::World& world,
        const std::vector<AssetSourcePtr>& assets, gamebryo::LodDetail detail, const std::vector<int>& area,
        unsigned threads, std::map<std::string, std::size_t>& notes);
}
