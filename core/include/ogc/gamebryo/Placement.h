// Where grass grows. The rules are the games' (fnv_decomp 091be58,
// tesland_od_variant.cpp:4236 and testerrainlodmanager.cpp:720; for Oblivion see
// docs/research/oblivion-grass.md); the random numbers are ours, because the
// games' differ on every visit.
#pragma once

#include "ogc/gamebryo/World.h"

#include "ogc/gamebryo/CacheFormat.h"

#include <functional>
#include <optional>

namespace ogc::gamebryo
{
    struct Settings
    {
        // The [Grass] section of the game's ini
        float textureThreshold{ 0 };    // fTexturePctThreshold
        int grassesPerTexture{ 2 };     // iMaxGrassTypesPerTexure (sic)
        int minGrassSize{ 80 };         // iMinGrassSize
        // Plants per area, 1 = the game's.
        double density{ 1 };
    };

    // One grass type in one chunk; the density at 3 x 3 vertices, 256 apart.
    struct ChunkGrass
    {
        std::uint32_t grass{};
        std::array<float, 9> density{};
    };

    // In the game's order. The same grass can appear twice.
    std::vector<ChunkGrass> GrassOfChunk(const World& world, const Land& land,
        int chunkX, int chunkY, const Settings& settings);

    struct Surface
    {
        float height{};
        std::array<float, 3> normal{};  // of the vertex the game takes
        float light{};
    };
    // `grassFlags` matter only for games with Rules::fitToSlope.
    std::optional<Surface> SurfaceAt(const World& world, float x, float y,
        std::uint8_t grassFlags = 0);

    // Whether grass may stand here: grass, position on the ground, normal.
    using Allowed = std::function<bool(std::uint32_t grass,
        const std::array<float, 3>& position, const std::array<float, 3>& normal)>;

    struct Counts
    {
        std::size_t tried{}, water{}, slope{}, noLand{}, blocked{}, placed{};
    };

    struct PlacedChunk
    {
        std::uint16_t chunk{};
        std::uint32_t grass{};
        std::vector<Plant> plants;
    };

    struct PlacedCell
    {
        float baseHeight{};
        std::vector<PlacedChunk> chunks;
    };

    PlacedCell PlaceCell(const World& world, CellCoordinates cell, const Settings& settings,
        const Allowed& allowed, Counts& counts);
}
