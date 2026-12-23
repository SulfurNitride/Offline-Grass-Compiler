// The distant land of Oblivion: one simplified mesh for each 32 x 32 cells. See
// docs/experiments/E-oblivion-land-lod.md.
#pragma once

#include "ogc/gamebryo/Placement.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ogc::gamebryo
{
    constexpr int kLodCells = 32;
    constexpr int kLodSide = kLodCells * 32 + 1;  // land points along a quad
    constexpr float kLodSpacing = 128.0f;         // units between them

    // The land of one quad, row by row from the south-west.
    struct LodLand
    {
        std::vector<float> heights;       // kLodSide * kLodSide
        std::vector<std::uint8_t> grass;  // the same; 1: grass grows here
    };

    struct LodMesh
    {
        std::vector<std::array<float, 3>> vertices;            // from the quad's corner
        std::vector<std::array<std::uint16_t, 3>> triangles;   // counter-clockwise from above
        std::vector<std::uint16_t> strip;                      // the same, as one strip
    };

    // As close to the land as one strip allows, and rather under grass than over
    // it. Quads that share an edge get the same points on it.
    LodMesh SimplifyLand(const LodLand& land);

    // The land of the quad whose south-west cell is x, y, with the grass on it.
    // Where there is no land it is far down, as in the Unofficial Oblivion Patch.
    LodLand LandOfQuad(const World& world, const std::vector<CellCoordinates>& cells,
        const std::vector<PlacedCell>& placed, int x, int y);

    // The file as the base game's are: points from the corner, and a translation.
    std::string LodNif(const LodMesh& mesh, float cornerX, float cornerY);

    // Writes the meshes of a worldspace below a Data folder: only those the game
    // has already, because only they have textures. Returns how many.
    std::size_t WriteLandLod(const std::filesystem::path& data, const World& world,
        const std::vector<CellCoordinates>& cells, const std::vector<PlacedCell>& placed,
        const std::vector<ogc::AssetSourcePtr>& assets, unsigned threads);
}
