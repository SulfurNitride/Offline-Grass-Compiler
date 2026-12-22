#pragma once

#include "ogc/grass/GrassRandom.h"
#include "ogc/grass/PackedInstance.h"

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

    // Register-level model of the engine's candidate loop for one grass
    // parameter (ID 15381, 0x140203A30-0x140203D7C in 1.6.1170). Three
    // registers carry loop state between candidates:
    //   xmm7  - the density weight 1 - tx, reset at each column (0x140203A86)
    //   xmm8  - the block cell x, scaled by 4096 for each candidate
    //   xmm11 - the half cell width, also used for the y centre and for the
    //           next column's x centre (0x140203A46)
    // A candidate that passes the density test overwrites them. The engine
    // reloads them on every path back to the loop (0x140203D02, and the
    // accept tail at 0x140204303), but NGIO-NG's ray-cast reject jumps to
    // 0x140203D1E and skips the reload. The next candidates then use the
    // rejected candidate's height, world x and local y instead. Without such
    // a reject this model equals EvaluateGrassCandidate2D bit for bit.
    struct GrassEngineLoopState
    {
        // Values the engine reloads ([rbp+0x160], [rbp+0x170], [rsp+0x60]).
        float halfCellWidth{};
        float blockCellX{};
        float blockOriginY{};
        float step{};
        std::uint32_t dimension{};
        // Column state.
        std::uint32_t densityColumn{};
        float tx{};
        float inverseTx{};
        float columnCentreTerm{};
        // Live registers at the top of the next candidate.
        float xmm7{};
        float xmm8{};
        float xmm11{};
        // True while xmm7, xmm8 and xmm11 hold a rejected candidate's values.
        bool stale{};
        // True when this column's x centre was computed from a stale xmm11.
        bool columnCorrupted{};
        // The row counter starts each column from edx (0x140203A30). Every
        // engine path to the row advance clears edx (0x140203D1C, and the
        // accept tail at 0x1402042ED); NGIO-NG's reject leaves 0xFF7FFFFF
        // there. A column after a reject on the previous column's last row
        // therefore runs only its first row.
        bool ngioRowCounterCarry{};
        // Rows the current column runs.
        std::uint32_t columnRows{};
    };

    void BeginGrassEngineParameter(
        GrassEngineLoopState& state,
        const GrassCandidateGrid& grid,
        const std::array<float, 2>& blockOrigin) noexcept;

    void BeginGrassEngineColumn(
        GrassEngineLoopState& state,
        std::uint32_t column) noexcept;

    // One candidate (row) of the current column. Draws exactly what the
    // engine draws. A returned candidate leaves xmm7, xmm8 and xmm11
    // modified; the caller must then call RestoreGrassEngineRegisters or
    // LeaveGrassEngineRegistersAfterNgioReject.
    [[nodiscard]] std::optional<GrassCandidate2D> EvaluateGrassEngineCandidate(
        GrassEngineLoopState& state,
        const GrassDensityGrid& density,
        const std::array<float, 2>& patchBase,
        std::uint32_t row,
        GrassRandom& random) noexcept;

    // The engine's reload on every path but NGIO's reject.
    void RestoreGrassEngineRegisters(GrassEngineLoopState& state) noexcept;

    // NGIO's reject: xmm7 keeps the height it passed to the check, xmm8 the
    // candidate's world x and xmm11 its decoded local y.
    void LeaveGrassEngineRegistersAfterNgioReject(
        GrassEngineLoopState& state,
        const GrassCandidate2D& candidate,
        float height) noexcept;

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
