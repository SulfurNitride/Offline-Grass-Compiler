#pragma once

#include "ogc/GrassRandom.h"
#include "ogc/PackedInstance.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace ogc
{
    inline constexpr std::size_t kGrassDensitySide = 3;
    inline constexpr std::size_t kGrassDensityCount =
        kGrassDensitySide * kGrassDensitySide;
    inline constexpr std::size_t kGrassSlopeTableSize = 512;

    using GrassDensityGrid = std::array<float, kGrassDensityCount>;
    using NormalizedTextureGrid = std::array<float, kGrassDensityCount>;
    using ByteTextureGrid = std::array<std::uint8_t, kGrassDensityCount>;
    using AlphaLayerBytes = std::array<std::uint8_t, 5>;

    inline constexpr float kGrassDensityScale = 0.01F;
    inline constexpr float kGrassDensityMeanScale = 0.1111111111111111F;
    inline constexpr std::string_view kGrassTextureThresholdKey =
        "fTexturePctThreshold";
    inline constexpr std::string_view kGrassTextureThresholdSection = "Grass";
    inline constexpr float kGrassTextureThresholdCompiledDefault = 0.0F;
    inline constexpr float kMaximumGrassTextureThreshold = 0.9F;
    inline constexpr std::uint8_t kMinimumAlphaLayerCoverage = 25;
    inline constexpr float kTextureByteScale = 0.00392156862745098F;
    inline constexpr float kGrassDensityDrawScale = 32768.0F;
    inline constexpr float kGrassSlopeIndexScale = 1.422222137451171875F;
    inline constexpr float kGrassUnsignedDrawScale =
        1.0F / 4294967296.0F;
    inline constexpr std::int32_t kGrassBlockCellSide = 12;
    inline constexpr float kWorldUnitsPerCell = 4096.0F;

    struct GrassCandidateGrid
    {
        std::uint32_t dimension{};
        float halfCellWidth{};
        float cellWidth{};
    };

    struct GrassPatchAnchor
    {
        std::uint8_t quadrant{};
        std::uint16_t landscapePosition{};
        std::array<float, 2> worldBase{};
    };

    struct GrassCandidate2D
    {
        std::uint32_t column{};
        std::uint32_t row{};
        float density{};
        std::int32_t densityThreshold{};
        std::uint32_t densityDraw{};
        std::array<std::uint32_t, 2> positionDraws{};
        std::array<float, 2> packedPosition{};
        std::array<float, 2> worldPosition{};
    };

    struct GrassAcceptedInstanceTail
    {
        std::uint32_t lightingDraw{};
        std::uint32_t rotationDraw{};
        std::uint32_t heightDraw{};
        float lighting{};
        std::array<float, 9> orientation{};
        float heightVariation{};
    };

    enum class GrassRuntimeHeightMode : std::uint8_t
    {
        aboveOnlyAtLeast = 0,
        aboveOnlyAtMost = 1,
        belowOnlyAtLeast = 2,
        belowOnlyAtMost = 3,
        bothAtLeast = 4,
        bothAtMost = 5,
        bothAtMostAbove = 6,
        bothAtMostBelow = 7,
    };

    using GrassSlopeTable = std::array<float, kGrassSlopeTableSize>;

    [[nodiscard]] GrassCandidateGrid BuildGrassCandidateGrid(
        std::uint32_t halfExtent,
        float positionRange,
        std::int32_t minGrassSize) noexcept;

    [[nodiscard]] std::int32_t ComputeGrassBlockCell(
        std::int32_t coordinate) noexcept;

    [[nodiscard]] std::array<float, 2> ComputeGrassBlockOrigin(
        const std::array<std::int32_t, 2>& cellCoordinates) noexcept;

    [[nodiscard]] std::array<float, 2> RebaseGrassCandidate(
        const std::array<float, 2>& worldPosition,
        const std::array<float, 2>& blockOrigin) noexcept;

    [[nodiscard]] std::optional<std::vector<GrassPatchAnchor>>
        BuildGrassPatchAnchors(
            const std::array<std::int32_t, 2>& cellCoordinates,
            std::uint32_t vertexInset,
            std::uint32_t halfExtent);

    [[nodiscard]] float ComputeDefaultTextureCoverage(
        const AlphaLayerBytes& alphaLayers) noexcept;

    [[nodiscard]] std::optional<ByteTextureGrid>
        SampleLandscapeAlphaGrid(
            std::span<const std::uint8_t> alphaPlane,
            std::uint8_t quadrant,
            std::uint16_t centerPosition,
            std::uint16_t layerNumber) noexcept;

    [[nodiscard]] std::optional<NormalizedTextureGrid>
        SampleLandscapeBaseGrid(
            std::span<const std::uint8_t> alphaPlane,
            std::uint8_t quadrant,
            std::uint16_t centerPosition) noexcept;

    [[nodiscard]] float NormalizeGrassTextureThreshold(
        float threshold) noexcept;

    [[nodiscard]] GrassDensityGrid BuildGrassDensityGrid(
        const NormalizedTextureGrid& textureCoverage,
        std::uint8_t grassDensity,
        float textureThreshold) noexcept;

    [[nodiscard]] GrassDensityGrid BuildGrassDensityGrid(
        const ByteTextureGrid& textureCoverage,
        std::uint8_t grassDensity,
        float textureThreshold) noexcept;

    [[nodiscard]] float SampleGrassDensity(
        const GrassDensityGrid& density,
        float gridX,
        float gridY) noexcept;

    [[nodiscard]] std::optional<GrassCandidate2D>
        EvaluateGrassCandidate2D(
            const GrassDensityGrid& density,
            const GrassCandidateGrid& grid,
            const std::array<float, 2>& patchBase,
            const std::array<float, 2>& blockOrigin,
            std::uint32_t column,
            std::uint32_t row,
            GrassRandom& random) noexcept;

    [[nodiscard]] GrassSlopeTable BuildGrassSlopeTable() noexcept;

    [[nodiscard]] float LookupGrassSlopeCosine(
        const GrassSlopeTable& table,
        std::int32_t slopeDegrees) noexcept;

    [[nodiscard]] bool EvaluateGrassSlopeConstraint(
        float normalZ,
        float minimumSlopeCosine,
        float maximumSlopeCosine) noexcept;

    [[nodiscard]] bool EvaluateGrassRuntimeHeightConstraint(
        GrassRuntimeHeightMode mode,
        float surfaceZ,
        float waterLevel,
        float distance) noexcept;

    [[nodiscard]] float ComputeGrassInstanceLighting(
        const std::array<float, 3>& color,
        float colorRange,
        std::uint32_t draw) noexcept;

    [[nodiscard]] std::array<float, 9> ComputeGrassInstanceOrientation(
        const std::array<float, 3>& normal,
        bool fitToSlope,
        std::uint32_t draw) noexcept;

    [[nodiscard]] float ComputeGrassInstanceHeightVariation(
        float heightRange,
        std::uint32_t draw) noexcept;

    [[nodiscard]] GrassAcceptedInstanceTail BuildGrassAcceptedInstanceTail(
        const std::array<float, 3>& color,
        const std::array<float, 3>& normal,
        float colorRange,
        float heightRange,
        bool fitToSlope,
        GrassRandom& random) noexcept;

    [[nodiscard]] PackedInstance BuildGrassPackedInstance(
        const GrassCandidate2D& candidate,
        float surfaceZ,
        const std::array<float, 3>& color,
        const std::array<float, 3>& normal,
        float colorRange,
        float heightRange,
        bool fitToSlope,
        GrassRandom& random) noexcept;
}
