// Fallout 4's grass placement: the function at RVA 0x33C900 of Fallout4.exe
// 1.11.240. docs/research/fo4-grass-placement.md explains it.
#pragma once

#include "ogc/grass/GrassPlacement.h"
#include "ogc/records/LandscapeRecords.h"

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace ogc::fallout4
{
    inline constexpr std::size_t kRandomTableSize = 512;
    using RandomTable = std::array<float, kRandomTableSize>;

    // The table at 0x339EC10, which the game fills from the fixed seed 1.
    [[nodiscard]] RandomTable BuildRandomTable();

    // One grass type on one 256-unit patch.
    struct PatchInput
    {
        std::array<std::int32_t, 2> cell{};
        std::array<float, 2> corner{};
        std::uint32_t counter{};  // where in the table to start: cell x * y
        float positionRange{};
        float heightRange{};
        float colorRange{};
        bool fitsToSlope{};
        GrassDensityGrid density{};
        float waterDistance{};
        std::uint32_t waterState{};
        float waterLevel{};
        std::uint32_t minimumSlope{};
        std::uint32_t maximumSlope{};
        std::int32_t minimumGrassSize = 20;
    };

    // Returns 0..0x7FFE. The game takes this from a generator seeded by the clock.
    using DrawPlant = std::function<std::int32_t()>;

    // Whether a plant may stand there. One that may not has taken its random numbers:
    // the others stay as they are.
    using KeepPlant = std::function<bool(const std::array<float, 3>& position,
        const std::array<float, 3>& normal)>;

    // Appends 16 half words for each plant.
    void PlacePatch(const PatchInput& input, const LandscapeRecord& land,
        const std::array<float, kLandscapeVertexCount>& heights, const RandomTable& table,
        const GrassSlopeTable& slopes, const DrawPlant& draw, std::vector<std::uint16_t>& output,
        const KeepPlant& keep = {});
}
