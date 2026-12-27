// The distant objects and trees of Fallout 4: files for tiles of 4, 8, 16 and 32 cells, and
// the atlases they share. See docs/experiments/E-fo4-object-lod.md.
#pragma once

#include "ogc/gamebryo/LodDetail.h"
#include "ogc/gamebryo/ObjectLod.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace ogc::fallout4
{
    // Of a tile: what the game draws at once.
    struct TileShape
    {
        std::vector<gamebryo::ShapeVertex> vertices;  // from the tile's corner, in units
        std::vector<std::array<std::uint16_t, 3>> triangles;
        // Of level 4: where the triangles of each cell begin, and at last where they end. The game
        // hides the cells it has loaded. West to east, and in each from the south.
        std::array<std::uint32_t, 17> cells{};
        std::array<std::string, 3> textures;  // colours, normals, shine; from the Data folder
        std::array<float, 3> light{};  // of its own, times its colours
        bool holes{}, bothSides{};
        bool colored{};                       // the points have colours
        std::uint32_t toggle{};               // there only while this reference is enabled
    };

    // A file as the game has them in Meshes\Terrain\WORLD\Objects. `corner`: in units.
    [[nodiscard]] std::string TileNif(const std::vector<TileShape>& shapes, int level, const std::array<float, 2>& corner);

    struct LodCount
    {
        std::array<std::size_t, 4> files{}, triangles{}, objects{};
        std::size_t models{}, made{};
        double pixels{};  // of the atlases with colours
    };

    // Writes everything below `data`. Only tiles that touch the cells of `area` (west, south, east,
    // north), if it is not empty; for tests.
    LodCount WriteObjectLod(const std::filesystem::path& data, const gamebryo::World& world,
        const std::vector<AssetSourcePtr>& assets, gamebryo::LodDetail detail, const std::vector<int>& area,
        unsigned threads, std::map<std::string, std::size_t>& notes);
}
