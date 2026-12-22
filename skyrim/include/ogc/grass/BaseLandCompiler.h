#pragma once

#include "ogc/grass/GrassPlacement.h"
#include "ogc/collision/GrassSceneQuery.h"
#include "ogc/grass/LandscapeGrass.h"
#include "ogc/grass/LandscapeSurface.h"
#include "ogc/records/WorldspaceRecords.h"

#include <array>
#include <functional>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr std::uint32_t kCapturedGrassVertexInset = 1;
    inline constexpr std::uint32_t kCapturedGrassHalfExtent = 128;
    inline constexpr std::int32_t kCompiledDefaultMinGrassSize = 20;
    inline constexpr std::uint32_t kGrassInstanceHalfwordStride = 16;
    inline constexpr std::size_t kGrassQuadrantStagingBytes = 0x40000;

    struct BaseLandGrassDefinition
    {
        FormKey key;
        const GrassRecord* record{};
        std::uint32_t runtimeFormId{};
        // The model is in no asset source. The engine's per-parameter loop
        // (ID 15372) skips a parameter whose shape lookup returns null before
        // drawing any random numbers or appending a type entry.
        bool modelMissing{};
    };

    struct BaseLandCompileSettings
    {
        std::uint32_t vertexInset{ kCapturedGrassVertexInset };
        std::uint32_t halfExtent{ kCapturedGrassHalfExtent };
        std::int32_t minGrassSize{ kCompiledDefaultMinGrassSize };
        std::int32_t maxGrassTypesPerTexture{
            kDefaultMaxGrassTypesPerTexture
        };
        float textureThreshold{ kGrassTextureThresholdCompiledDefault };
        std::uint64_t maximumCandidatesPerParameter{ 1'000'000u };
        GrassSceneQueryPolicy sceneQueryPolicy{
            GrassSceneQueryPolicy::primaryTerrainOnly
        };
        // NGIO-NG 1.6.4's reject returns to the engine loop without the
        // engine's register reload (see GrassEngineLoopState). Off models a
        // reject that behaves like the engine's own rejects.
        bool ngioRejectSkipsRegisterReload{ true };
    };

    enum class BaseLandCompileStatus
    {
        ready,
        invalidInput,
        unsupportedWater,
        missingGrassDefinition,
        invalidGrassDefinition,
        missingHeightData,
        missingNormalData,
        invalidSurface,
        unsupportedSurfaceFallback,
        unsupportedScene,
        sceneQueryFailed,
        workLimitExceeded,
    };

    struct BaseLandCompileCounters
    {
        std::size_t anchors{};
        std::size_t parameterRuns{};
        std::size_t missingModelParameterRuns{};
        std::size_t activeTextureSlots{};
        std::size_t inactiveAlphaTextureSlots{};
        std::size_t inactiveAlphaLinks{};
        std::size_t perTextureCappedLinks{};
        std::size_t totalCappedLinks{};
        std::uint64_t candidatesTested{};
        std::uint64_t candidatesPassingDensity{};
        std::uint64_t waterRejected{};
        std::uint64_t slopeRejected{};
        std::uint64_t sceneQueries{};
        std::uint64_t sceneAcceptedUnchanged{};
        std::uint64_t sceneRejected{};
        // Candidates built from NGIO-corrupted registers that left the LAND:
        // dropped because far from any loaded cell, or near one (not
        // modelled, also dropped).
        std::uint64_t ngioCorruptedDiscarded{};
        std::uint64_t ngioCorruptedNearCandidates{};
        // Of those near ones, how many took another cell's LAND surface
        // (the engine's TES fallback), and how many of those were placed.
        // A placed one's colour is the selected VCLR; the engine's colour
        // path (0x1402AAE30) is not verified.
        std::uint64_t ngioCorruptedNeighborSurfaces{};
        std::uint64_t ngioCorruptedNeighborPlaced{};
        std::uint64_t sceneRelocated{};
        std::uint64_t sceneUnsupported{};
        std::uint64_t sceneErrors{};
        std::uint64_t acceptedInstances{};
    };

    struct BaseLandEncounteredGrass
    {
        FormKey key;
        GrassRecord definition;
        std::uint32_t runtimeFormId{};
    };

    struct BaseLandParameterBatch
    {
        std::size_t anchorIndex{};
        std::uint8_t quadrant{};
        std::uint16_t landscapePosition{};
        FormKey grass;
        std::optional<std::uint8_t> alphaSlot;
        std::size_t sourceLinkOrdinal{};
        std::vector<std::uint16_t> packedWords;
    };

    struct BaseLandCompileLocation
    {
        std::size_t anchorIndex{};
        std::uint8_t quadrant{};
        std::uint16_t landscapePosition{};
        FormKey grass;
    };

    struct BaseLandCompileResult
    {
        BaseLandCompileStatus status{ BaseLandCompileStatus::invalidInput };
        std::string error;
        BaseLandCompileLocation location;
        BaseLandCompileCounters counters;
        std::vector<BaseLandEncounteredGrass> encounteredGrasses;
        std::vector<BaseLandParameterBatch> parameterBatches;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == BaseLandCompileStatus::ready;
        }
    };

    [[nodiscard]] bool CanAppendGrassQuadrantInstances(
        std::size_t currentInstanceCount,
        std::size_t newInstanceCount,
        std::uint32_t halfwordStride = kGrassInstanceHalfwordStride) noexcept;

    // The LAND of another cell of the same worldspace pass, or null when that
    // cell is not loaded or has none. Used only for candidates that NGIO's
    // reject bug moves out of the owning LAND: the engine then takes the
    // height from TES (0x140203C78). Must be thread-safe.
    using NeighborLandscapeProvider = std::function<const LandscapeRecord*(
        const std::array<std::int32_t, 2>&)>;

    [[nodiscard]] BaseLandCompileResult CompileBaseLandCell(
        const LandscapeSurfaceCellView& owningCell,
        const EffectiveLandscapeGrassLinks& grassLinks,
        std::span<const BaseLandGrassDefinition> grassDefinitions,
        const WaterResolution& water,
        const BaseLandCompileSettings& settings = {},
        const GrassSceneQuery* sceneQuery = nullptr,
        const GrassSceneCellIdentity* cellIdentity = nullptr,
        const NeighborLandscapeProvider* neighbors = nullptr);
}
