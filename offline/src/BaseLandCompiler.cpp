#include "ogc/BaseLandCompiler.h"

#include <cstdio>
#include <cstdlib>

#include "ogc/GrassPlacement.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool IsSupportedWater(
            const WaterResolution& water) noexcept
        {
            switch (water.status) {
            case WaterResolutionStatus::resolvedCell:
            case WaterResolutionStatus::resolvedWorldspace:
            case WaterResolutionStatus::noWater:
                return water.waterHeight.has_value() &&
                    std::isfinite(*water.waterHeight);
            case WaterResolutionStatus::interior:
            case WaterResolutionStatus::missingCellFlags:
            case WaterResolutionStatus::missingWorldspace:
            case WaterResolutionStatus::missingParent:
            case WaterResolutionStatus::missingWorldspaceDefault:
            case WaterResolutionStatus::parentCycle:
                return false;
            }
            return false;
        }

        [[nodiscard]] BaseLandEncounteredGrass* FindEncounteredGrass(
            std::vector<BaseLandEncounteredGrass>& grasses,
            const FormKey& key) noexcept
        {
            const auto found = std::ranges::find_if(
                grasses,
                [&](const BaseLandEncounteredGrass& grass) {
                    return grass.key == key;
                });
            return found == grasses.end() ? nullptr : &*found;
        }

        [[nodiscard]] std::optional<GrassDensityGrid> BuildParameterDensity(
            std::span<const std::uint8_t> alphaPlane,
            const GrassPatchAnchor& anchor,
            const LandscapeGrassParamLink& parameter,
            const GrassRecord& grass,
            float textureThreshold) noexcept
        {
            if (parameter.alphaSlot) {
                const auto coverage = SampleLandscapeAlphaGrid(
                    alphaPlane,
                    anchor.quadrant,
                    anchor.landscapePosition,
                    *parameter.alphaSlot);
                if (!coverage) {
                    return std::nullopt;
                }
                return BuildGrassDensityGrid(
                    *coverage,
                    grass.data.density,
                    textureThreshold);
            }

            const auto coverage = SampleLandscapeBaseGrid(
                alphaPlane,
                anchor.quadrant,
                anchor.landscapePosition);
            if (!coverage) {
                return std::nullopt;
            }
            return BuildGrassDensityGrid(
                *coverage,
                grass.data.density,
                textureThreshold);
        }

        // Within the 5x5 grid NGIO keeps loaded around the cell.
        [[nodiscard]] bool IsNearOwningCell(
            const std::array<float, 2>& position,
            const std::array<std::int32_t, 2>& cell) noexcept
        {
            for (std::size_t axis = 0; axis < 2; ++axis) {
                // A 9x9 window: a 5x5 loaded grid can reach 4 cells from a
                // cell on its edge.
                const double low =
                    (static_cast<double>(cell[axis]) - 4.0) * 4096.0;
                const double high =
                    (static_cast<double>(cell[axis]) + 5.0) * 4096.0;
                if (!std::isfinite(position[axis]) ||
                    position[axis] < low || position[axis] >= high) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] BaseLandCompileResult Failure(
            BaseLandCompileResult result,
            BaseLandCompileStatus status,
            std::string error,
            std::size_t anchorIndex = 0,
            const GrassPatchAnchor* anchor = nullptr,
            const FormKey* grass = nullptr)
        {
            result.status = status;
            result.error = std::move(error);
            result.location.anchorIndex = anchorIndex;
            if (anchor != nullptr) {
                result.location.quadrant = anchor->quadrant;
                result.location.landscapePosition =
                    anchor->landscapePosition;
            }
            if (grass != nullptr) {
                result.location.grass = *grass;
            }
            return result;
        }
    }

    bool CanAppendGrassQuadrantInstances(
        std::size_t currentInstanceCount,
        std::size_t newInstanceCount,
        std::uint32_t halfwordStride) noexcept
    {
        if (halfwordStride == 0 ||
            newInstanceCount >
                (std::numeric_limits<std::size_t>::max)() -
                    currentInstanceCount) {
            return false;
        }
        const auto totalInstances = currentInstanceCount + newInstanceCount;
        if (totalInstances >
            (std::numeric_limits<std::size_t>::max)() / halfwordStride) {
            return false;
        }
        const auto totalWords =
            totalInstances * static_cast<std::size_t>(halfwordStride);
        return totalWords <=
                (std::numeric_limits<std::size_t>::max)() /
                    sizeof(std::uint16_t) &&
            totalWords * sizeof(std::uint16_t) <
                kGrassQuadrantStagingBytes;
    }

    BaseLandCompileResult CompileBaseLandCell(
        const LandscapeSurfaceCellView& owningCell,
        const EffectiveLandscapeGrassLinks& grassLinks,
        std::span<const BaseLandGrassDefinition> grassDefinitions,
        const WaterResolution& water,
        const BaseLandCompileSettings& settings,
        const GrassSceneQuery* sceneQuery,
        const GrassSceneCellIdentity* cellIdentity,
        const NeighborLandscapeProvider* neighbors)
    {
        BaseLandCompileResult result;
        if (owningCell.landscape == nullptr) {
            return Failure(
                std::move(result),
                BaseLandCompileStatus::invalidInput,
                "base-LAND compilation requires an owning LAND record");
        }
        if (!IsSupportedWater(water)) {
            return Failure(
                std::move(result),
                BaseLandCompileStatus::unsupportedWater,
                "base-LAND compilation requires resolved exterior water");
        }
        if (settings.sceneQueryPolicy ==
                GrassSceneQueryPolicy::primaryTerrainOnly &&
            sceneQuery != nullptr) {
            return Failure(
                std::move(result),
                BaseLandCompileStatus::invalidInput,
                "primary-terrain-only compilation cannot receive a scene query");
        }
        if (settings.sceneQueryPolicy ==
                GrassSceneQueryPolicy::requireQuery &&
            sceneQuery == nullptr) {
            return Failure(
                std::move(result),
                BaseLandCompileStatus::unsupportedScene,
                "collision-aware compilation requires a scene query");
        }
        if (sceneQuery != nullptr) {
            const auto& identity = sceneQuery->CellIdentity();
            if (cellIdentity == nullptr ||
                cellIdentity->worldspace.plugin.empty() ||
                cellIdentity->worldspace.localId == 0 ||
                cellIdentity->cell.plugin.empty() ||
                cellIdentity->cell.localId == 0 ||
                cellIdentity->coordinates != owningCell.coordinates ||
                identity.worldspace.plugin.empty() ||
                identity.worldspace.localId == 0 ||
                identity.cell.plugin.empty() || identity.cell.localId == 0 ||
                identity != *cellIdentity) {
                return Failure(
                    std::move(result),
                    BaseLandCompileStatus::invalidInput,
                    "scene query is not bound to this explicit WRLD/CELL");
            }
        }
        if (!std::isfinite(settings.textureThreshold) ||
            settings.vertexInset != kCapturedGrassVertexInset ||
            settings.halfExtent != kCapturedGrassHalfExtent ||
            settings.minGrassSize <= 0 ||
            settings.minGrassSize >
                static_cast<std::int32_t>(settings.halfExtent * 2u) ||
            settings.maximumCandidatesPerParameter == 0) {
            return Failure(
                std::move(result),
                BaseLandCompileStatus::invalidInput,
                "base-LAND settings require captured inset 1/half-extent 128, "
                "min grass size 1..256, and a positive work limit");
        }
        using DefinitionKey = std::pair<std::string, std::uint32_t>;
        std::map<DefinitionKey, const BaseLandGrassDefinition*> definitions;
        for (const auto& definition : grassDefinitions) {
            if (definition.record == nullptr) {
                return Failure(
                    std::move(result),
                    BaseLandCompileStatus::invalidInput,
                    "base-LAND grass definition has no GRAS record");
            }
            if (!definitions.emplace(
                    DefinitionKey{ definition.key.plugin, definition.key.localId },
                    &definition).second) {
                return Failure(
                    std::move(result),
                    BaseLandCompileStatus::invalidInput,
                    "base-LAND grass definitions contain duplicate FormKeys");
            }
        }

        const auto alphaPlane = ExpandLandscapeAlphaPlane(*owningCell.landscape);
        if (!alphaPlane) {
            return Failure(
                std::move(result),
                BaseLandCompileStatus::invalidInput,
                "base-LAND alpha expansion failed: " + alphaPlane.error);
        }
        const auto anchors = BuildGrassPatchAnchors(
            owningCell.coordinates,
            settings.vertexInset,
            settings.halfExtent);
        if (!anchors) {
            return Failure(
                std::move(result),
                BaseLandCompileStatus::invalidInput,
                "base-LAND anchor settings are unsupported");
        }

        const auto blockOrigin = ComputeGrassBlockOrigin(owningCell.coordinates);
        const auto slopeTable = BuildGrassSlopeTable();
        const auto seed =
            static_cast<std::uint32_t>(owningCell.coordinates[0]) *
            static_cast<std::uint32_t>(owningCell.coordinates[1]);
        GrassRandom random(seed);
        result.counters.anchors = anchors->size();
        std::optional<std::array<float, kLandscapeVertexCount>>
            reconstructedHeights;

        for (std::size_t anchorIndex = 0;
             anchorIndex < anchors->size();
             ++anchorIndex) {
            const auto& anchor = (*anchors)[anchorIndex];
            const auto selection = SelectLandscapeGrassLinksForAnchor(
                grassLinks,
                alphaPlane.value,
                anchor.quadrant,
                anchor.landscapePosition,
                settings.maxGrassTypesPerTexture);
            if (!selection) {
                return Failure(
                    std::move(result),
                    BaseLandCompileStatus::invalidInput,
                    "base-LAND grass selection failed: " + selection.error,
                    anchorIndex,
                    &anchor);
            }
            result.counters.activeTextureSlots +=
                selection.value.activeTextureSlots;
            result.counters.inactiveAlphaTextureSlots +=
                selection.value.inactiveAlphaTextureSlots;
            result.counters.inactiveAlphaLinks +=
                selection.value.inactiveAlphaLinks;
            result.counters.perTextureCappedLinks +=
                selection.value.perTextureCappedLinks;
            result.counters.totalCappedLinks +=
                selection.value.totalCappedLinks;

            for (const auto& parameter : selection.value.parameters) {
                ++result.counters.parameterRuns;
                const auto definitionPosition = definitions.find(
                    DefinitionKey{
                        parameter.grass.plugin,
                        parameter.grass.localId,
                    });
                if (definitionPosition == definitions.end()) {
                    return Failure(
                        std::move(result),
                        BaseLandCompileStatus::missingGrassDefinition,
                        "base-LAND grass link has no resolved GRAS definition",
                        anchorIndex,
                        &anchor,
                        &parameter.grass);
                }
                const auto* definition = definitionPosition->second;
                if (definition->modelMissing) {
                    // The parameter keeps its slot in the selection, but
                    // nothing is drawn or emitted for it.
                    ++result.counters.missingModelParameterRuns;
                    continue;
                }
                const auto& grass = *definition->record;
                if (grass.data.waterState > 7u ||
                    !std::isfinite(grass.data.positionRange) ||
                    grass.data.positionRange <= 0.0F ||
                    !std::isfinite(grass.data.heightRange) ||
                    !std::isfinite(grass.data.colorRange)) {
                    return Failure(
                        std::move(result),
                        BaseLandCompileStatus::invalidGrassDefinition,
                        "base-LAND GRAS DATA is outside the supported domain",
                        anchorIndex,
                        &anchor,
                        &parameter.grass);
                }

                auto* encountered = FindEncounteredGrass(
                    result.encounteredGrasses,
                    parameter.grass);
                if (encountered == nullptr) {
                    result.encounteredGrasses.push_back(
                        BaseLandEncounteredGrass{
                        parameter.grass,
                        grass,
                        definition->runtimeFormId,
                    });
                }

                const auto density = BuildParameterDensity(
                    alphaPlane.value,
                    anchor,
                    parameter,
                    grass,
                    settings.textureThreshold);
                if (!density) {
                    return Failure(
                        std::move(result),
                        BaseLandCompileStatus::invalidInput,
                        "base-LAND parameter density sampling failed",
                        anchorIndex,
                        &anchor,
                        &parameter.grass);
                }
                const auto grid = BuildGrassCandidateGrid(
                    settings.halfExtent,
                    grass.data.positionRange,
                    settings.minGrassSize);
                if (grid.dimension == 0) {
                    return Failure(
                        std::move(result),
                        BaseLandCompileStatus::invalidGrassDefinition,
                        "base-LAND GRAS candidate grid is unsupported",
                        anchorIndex,
                        &anchor,
                        &parameter.grass);
                }
                const auto candidateWork =
                    static_cast<std::uint64_t>(grid.dimension) *
                    static_cast<std::uint64_t>(grid.dimension);
                if (candidateWork >
                    settings.maximumCandidatesPerParameter) {
                    return Failure(
                        std::move(result),
                        BaseLandCompileStatus::workLimitExceeded,
                        "base-LAND candidate grid exceeds the explicit work limit",
                        anchorIndex,
                        &anchor,
                        &parameter.grass);
                }

                BaseLandParameterBatch batch{
                    anchorIndex,
                    anchor.quadrant,
                    anchor.landscapePosition,
                    parameter.grass,
                    parameter.alphaSlot,
                    parameter.sourceLinkOrdinal,
                    {},
                };
                auto parameterFitsToSlope =
                    (grass.data.flags & kGrassFitToSlope) != 0;
                GrassEngineLoopState loop;
                BeginGrassEngineParameter(loop, grid, blockOrigin);
                for (std::uint32_t column = 0;
                     column < grid.dimension;
                     ++column) {
                    BeginGrassEngineColumn(loop, column);
                    for (std::uint32_t row = 0;
                         row < loop.columnRows;
                         ++row) {
                        ++result.counters.candidatesTested;
                        const float traceXmm7 = loop.xmm7;
                        const float traceXmm8 = loop.xmm8;
                        const float traceXmm11 = loop.xmm11;
                        auto candidate = EvaluateGrassEngineCandidate(
                            loop,
                            *density,
                            anchor.worldBase,
                            row,
                            random);
                        if (!candidate) {
                            continue;
                        }
                        candidate->column = column;
                        const bool corrupted =
                            loop.stale || loop.columnCorrupted;
                        static const auto traceCell = []() -> std::optional<std::array<std::int32_t, 2>> {
                            const char* text = std::getenv("OGC_TRACE_CELL");
                            if (!text) {
                                return std::nullopt;
                            }
                            std::array<std::int32_t, 2> value{};
                            if (std::sscanf(text, "%d,%d", &value[0], &value[1]) != 2) {
                                return std::nullopt;
                            }
                            return value;
                        }();
                        if (traceCell && *traceCell == owningCell.coordinates) {
                            std::fprintf(
                                stderr,
                                "trace a=%zu g=%s:%06X c=%u r=%u stale=%d colbad=%d x=%.9g y=%.9g dx=%u dy=%u x7=%.9g x8=%.9g x11=%.9g\n",
                                anchorIndex,
                                parameter.grass.plugin.c_str(),
                                parameter.grass.localId,
                                column,
                                row,
                                loop.stale ? 1 : 0,
                                loop.columnCorrupted ? 1 : 0,
                                static_cast<double>(candidate->worldPosition[0]),
                                static_cast<double>(candidate->worldPosition[1]),
                                candidate->positionDraws[0],
                                candidate->positionDraws[1],
                                static_cast<double>(traceXmm7),
                                static_cast<double>(traceXmm8),
                                static_cast<double>(traceXmm11));
                        }
                        ++result.counters.candidatesPassingDensity;

                        if (!reconstructedHeights) {
                            const auto reconstructed =
                                ReconstructLandscapeHeights(
                                    *owningCell.landscape);
                            if (!reconstructed) {
                                return Failure(
                                    std::move(result),
                                    BaseLandCompileStatus::missingHeightData,
                                    "base-LAND height reconstruction failed: " +
                                        reconstructed.error,
                                    anchorIndex,
                                    &anchor,
                                    &parameter.grass);
                            }
                            reconstructedHeights = reconstructed.value;
                        }
                        if (!owningCell.landscape->normals) {
                            return Failure(
                                std::move(result),
                                BaseLandCompileStatus::missingNormalData,
                                "base-LAND candidate requires LAND VNML data",
                                anchorIndex,
                                &anchor,
                                &parameter.grass);
                        }

                        auto surface = ComposePrimaryLandscapeSurface(
                            *owningCell.landscape,
                            *reconstructedHeights,
                            owningCell.coordinates,
                            candidate->worldPosition);
                        bool neighborSurface = false;
                        if (!surface && corrupted) {
                            // A position built from NGIO-corrupted registers
                            // that leaves the LAND or is not finite (binary16
                            // overflow). The engine then asks TES for a loaded
                            // cell's height (0x14019FFC0), normal
                            // (0x1401A0100) and colour (0x1401A0240), and
                            // drops the candidate when no loaded cell has it.
                            if (!IsNearOwningCell(
                                    candidate->worldPosition,
                                    owningCell.coordinates)) {
                                ++result.counters.ngioCorruptedDiscarded;
                                RestoreGrassEngineRegisters(loop);
                                continue;
                            }
                            ++result.counters.ngioCorruptedNearCandidates;
                            const auto target = ComputeExteriorCellCoordinates(
                                candidate->worldPosition);
                            const LandscapeRecord* other =
                                neighbors != nullptr && target &&
                                    *target != owningCell.coordinates ?
                                (*neighbors)(*target) : nullptr;
                            if (other == nullptr) {
                                RestoreGrassEngineRegisters(loop);
                                continue;
                            }
                            // Inference: the TES height (flags 0) uses the
                            // same triangle as the flags-5 path, and the
                            // normal is the flags-5 selected VNML (F-055).
                            auto otherSurface = ComposePrimaryLandscapeSurface(
                                *other,
                                *target,
                                candidate->worldPosition);
                            const LandscapeSurfaceCellView otherView{
                                *target,
                                other,
                            };
                            const auto otherNormal =
                                ResolveFlags5LandscapeNormals(
                                    otherView,
                                    {},
                                    candidate->worldPosition);
                            if (!otherSurface || !otherNormal) {
                                RestoreGrassEngineRegisters(loop);
                                continue;
                            }
                            otherSurface.value.smoothNormal =
                                otherNormal.value.smoothNormal;
                            otherSurface.value.faceNormal =
                                otherNormal.value.smoothNormal;
                            otherSurface.value.usedFaceNormalBranch = false;
                            // Colour comes from the TES path's blend, not the
                            // selected vertex (0x1402AAE30).
                            const auto tesColor = ComposeTesLandscapeColor(
                                *other,
                                *target,
                                candidate->worldPosition);
                            if (!tesColor) {
                                RestoreGrassEngineRegisters(loop);
                                continue;
                            }
                            otherSurface.value.color = *tesColor;
                            surface = std::move(otherSurface);
                            neighborSurface = true;
                            ++result.counters.ngioCorruptedNeighborSurfaces;
                        }
                        if (!surface) {
                            auto status = BaseLandCompileStatus::invalidSurface;
                            if (surface.status ==
                                    PrimaryLandscapeSurfaceStatus::kOutsideOwningLand ||
                                surface.status ==
                                    PrimaryLandscapeSurfaceStatus::kNeighborLandscapeMissing) {
                                status = BaseLandCompileStatus::unsupportedSurfaceFallback;
                            } else if (surface.status ==
                                PrimaryLandscapeSurfaceStatus::kMissingHeightData) {
                                status = BaseLandCompileStatus::missingHeightData;
                            } else if (surface.status ==
                                PrimaryLandscapeSurfaceStatus::kMissingNormalData) {
                                status = BaseLandCompileStatus::missingNormalData;
                            }
                            return Failure(
                                std::move(result),
                                status,
                                "base-LAND surface composition failed: " +
                                    surface.error,
                                anchorIndex,
                                &anchor,
                                &parameter.grass);
                        }

                        const auto waterMode =
                            static_cast<GrassRuntimeHeightMode>(
                                grass.data.waterState);
                        if (!EvaluateGrassRuntimeHeightConstraint(
                                waterMode,
                                surface.value.height,
                                *water.waterHeight,
                                static_cast<float>(grass.data.unitsFromWater))) {
                            ++result.counters.waterRejected;
                            RestoreGrassEngineRegisters(loop);
                            continue;
                        }

                        const float minimumNormalZ = LookupGrassSlopeCosine(
                            slopeTable,
                            grass.data.maximumSlopeDegrees);
                        const float maximumNormalZ = LookupGrassSlopeCosine(
                            slopeTable,
                            grass.data.minimumSlopeDegrees);
                        if (!EvaluateGrassSlopeConstraint(
                                surface.value.smoothNormal[2],
                                minimumNormalZ,
                                maximumNormalZ)) {
                            ++result.counters.slopeRejected;
                            RestoreGrassEngineRegisters(loop);
                            continue;
                        }

                        auto placementHeight = surface.value.height;
                        auto placementNormal = surface.value.smoothNormal;
                        if (sceneQuery != nullptr) {
                            ++result.counters.sceneQueries;
                            const auto scene = sceneQuery->Evaluate(
                                GrassSceneCandidate{
                                    &parameter.grass,
                                    definition->runtimeFormId,
                                    {
                                        candidate->worldPosition[0],
                                        candidate->worldPosition[1],
                                        surface.value.height,
                                    },
                                    surface.value.smoothNormal,
                                    grass.data.minimumSlopeDegrees,
                                    grass.data.maximumSlopeDegrees,
                                    grass.data.waterState,
                                    grass.objectBounds,
                                    parameterFitsToSlope,
                                });
                            parameterFitsToSlope = parameterFitsToSlope ||
                                scene.forceFitToSlope ||
                                scene.status ==
                                    GrassSceneQueryStatus::relocated;
                            if (scene.status ==
                                    GrassSceneQueryStatus::rejected) {
                                ++result.counters.sceneRejected;
                                // NGIO-NG's reject returns past the
                                // engine's register reload; see
                                // GrassEngineLoopState.
                                if (settings.ngioRejectSkipsRegisterReload) {
                                    LeaveGrassEngineRegistersAfterNgioReject(
                                        loop, *candidate, surface.value.height);
                                } else {
                                    RestoreGrassEngineRegisters(loop);
                                }
                                continue;
                            }
                            if (scene.status ==
                                    GrassSceneQueryStatus::unsupported) {
                                ++result.counters.sceneUnsupported;
                                return Failure(
                                    std::move(result),
                                    BaseLandCompileStatus::unsupportedScene,
                                    scene.error.empty() ?
                                        "grass scene query is unsupported" :
                                        scene.error,
                                    anchorIndex,
                                    &anchor,
                                    &parameter.grass);
                            }
                            if (scene.status ==
                                    GrassSceneQueryStatus::queryError) {
                                ++result.counters.sceneErrors;
                                return Failure(
                                    std::move(result),
                                    BaseLandCompileStatus::sceneQueryFailed,
                                    scene.error.empty() ?
                                        "grass scene query failed" :
                                        scene.error,
                                    anchorIndex,
                                    &anchor,
                                    &parameter.grass);
                            }
                            if (scene.status ==
                                    GrassSceneQueryStatus::relocated) {
                                const auto normalIsFinite =
                                    std::ranges::all_of(
                                        scene.relocatedNormal,
                                        [](float value) {
                                            return std::isfinite(value);
                                        });
                                const double normalLengthSquared =
                                    static_cast<double>(
                                        scene.relocatedNormal[0]) *
                                        static_cast<double>(
                                            scene.relocatedNormal[0]) +
                                    static_cast<double>(
                                        scene.relocatedNormal[1]) *
                                        static_cast<double>(
                                            scene.relocatedNormal[1]) +
                                    static_cast<double>(
                                        scene.relocatedNormal[2]) *
                                        static_cast<double>(
                                            scene.relocatedNormal[2]);
                                if (!std::isfinite(scene.relocatedHeight) ||
                                    scene.relocatedHeight ==
                                        surface.value.height ||
                                    !normalIsFinite ||
                                    !std::isfinite(normalLengthSquared) ||
                                    std::abs(normalLengthSquared - 1.0) >
                                        0.001) {
                                    ++result.counters.sceneErrors;
                                    return Failure(
                                        std::move(result),
                                        BaseLandCompileStatus::sceneQueryFailed,
                                        "grass scene query returned an invalid relocation",
                                        anchorIndex,
                                        &anchor,
                                        &parameter.grass);
                                }
                                placementHeight = scene.relocatedHeight;
                                placementNormal = scene.relocatedNormal;
                                ++result.counters.sceneRelocated;
                            }
                            else if (scene.status ==
                                GrassSceneQueryStatus::accepted) {
                                ++result.counters.sceneAcceptedUnchanged;
                            }
                            else {
                                ++result.counters.sceneErrors;
                                return Failure(
                                    std::move(result),
                                    BaseLandCompileStatus::sceneQueryFailed,
                                    "grass scene query returned an invalid status",
                                    anchorIndex,
                                    &anchor,
                                    &parameter.grass);
                            }
                        }

                        const std::array color{
                            surface.value.color[0],
                            surface.value.color[1],
                            surface.value.color[2],
                        };
                        const auto packed = BuildGrassPackedInstance(
                            *candidate,
                            placementHeight,
                            color,
                            placementNormal,
                            grass.data.colorRange,
                            grass.data.heightRange,
                            parameterFitsToSlope,
                            random);
                        batch.packedWords.insert(
                            batch.packedWords.end(),
                            packed.words.begin(),
                            packed.words.end());
                        ++result.counters.acceptedInstances;
                        if (neighborSurface) {
                            ++result.counters.ngioCorruptedNeighborPlaced;
                        }
                        RestoreGrassEngineRegisters(loop);
                    }
                }
                result.parameterBatches.push_back(std::move(batch));
            }
        }

        result.status = BaseLandCompileStatus::ready;
        return result;
    }
}
