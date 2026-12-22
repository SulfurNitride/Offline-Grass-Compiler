#include "CompileRun.h"

#include "Events.h"
#include "ParallelFor.h"

#include "ogc/records/RecordReader.h"

#include <limits>
#include <mutex>
#include <string_view>
#include <tuple>

namespace ogc
{
    namespace
    {
        std::string_view BaseLandCompileStatusText(
            BaseLandCompileStatus status)
        {
            switch (status) {
            case BaseLandCompileStatus::ready:
                return "ready";
            case BaseLandCompileStatus::invalidInput:
                return "invalid-input";
            case BaseLandCompileStatus::unsupportedWater:
                return "unsupported-water";
            case BaseLandCompileStatus::missingGrassDefinition:
                return "missing-grass-definition";
            case BaseLandCompileStatus::invalidGrassDefinition:
                return "invalid-grass-definition";
            case BaseLandCompileStatus::missingHeightData:
                return "missing-height-data";
            case BaseLandCompileStatus::missingNormalData:
                return "missing-normal-data";
            case BaseLandCompileStatus::invalidSurface:
                return "invalid-surface";
            case BaseLandCompileStatus::unsupportedSurfaceFallback:
                return "unsupported-surface-fallback";
            case BaseLandCompileStatus::unsupportedScene:
                return "unsupported-scene";
            case BaseLandCompileStatus::sceneQueryFailed:
                return "scene-query-failed";
            case BaseLandCompileStatus::workLimitExceeded:
                return "work-limit-exceeded";
            }
            return "unknown";
        }

        // Copies a placement's status, counters and per-type summaries into its
        // job. Returns false if the payload size overflows.
        bool ApplyPlacementSummary(CellJob& job, const BaseLandCompileResult& placement)
        {
            job.placementStatus = std::string(
                BaseLandCompileStatusText(placement.status));
            job.placementError = placement.error;
            if (!placement) {
                job.placementFailedGrass = placement.location.grass;
            }
            job.placementTypes = placement.encounteredGrasses.size();
            job.placementParameterBatches = placement.parameterBatches.size();
            job.placementCandidates = placement.counters.candidatesTested;
            job.placementDensityPasses =
                placement.counters.candidatesPassingDensity;
            job.placementWaterRejected = placement.counters.waterRejected;
            job.placementSlopeRejected = placement.counters.slopeRejected;
            job.placementSceneQueries = placement.counters.sceneQueries;
            job.placementSceneAcceptedUnchanged =
                placement.counters.sceneAcceptedUnchanged;
            job.placementSceneRejected = placement.counters.sceneRejected;
            job.placementSceneRelocated = placement.counters.sceneRelocated;
            job.placementSceneUnsupported =
                placement.counters.sceneUnsupported;
            job.placementSceneErrors = placement.counters.sceneErrors;
            job.placementInstances = placement.counters.acceptedInstances;
            constexpr std::uint64_t kPackedInstanceBytes =
                kGrassInstanceHalfwordStride * sizeof(std::uint16_t);
            if (job.placementInstances >
                (std::numeric_limits<std::uint64_t>::max)() /
                    kPackedInstanceBytes) {
                return false;
            }
            job.placementPayloadBytes =
                job.placementInstances * kPackedInstanceBytes;
            job.placementTypeSummaries.clear();
            job.placementTypeSummaries.reserve(
                placement.encounteredGrasses.size());
            for (const auto& encountered : placement.encounteredGrasses) {
                PlacementTypeSummary summary{
                    encountered.key,
                    encountered.runtimeFormId,
                    {},
                    kPackedWordsFnv1a64Offset,
                };
                for (const auto& batch : placement.parameterBatches) {
                    if (batch.grass == encountered.key &&
                        batch.quadrant < summary.quadrantInstances.size()) {
                        summary.quadrantInstances[batch.quadrant] +=
                            batch.packedWords.size() /
                            kGrassInstanceHalfwordStride;
                        summary.packedDigest = UpdatePackedWordsFnv1a64(
                            summary.packedDigest,
                            batch.packedWords);
                    }
                }
                job.placementTypeSummaries.push_back(std::move(summary));
            }
            if (!placement) {
                job.assemblyStatus = "blocked-placement";
                job.assemblyError = placement.error;
            }
            return true;
        }
    }

    // The LAND of a cell, for candidates that NGIO's reject bug moves into it
    // from a neighbour. Null when the engine would not find it.
    const LandscapeRecord* CompileRun::NeighborLandscape(
        const CellJob& owner,
        const std::array<std::int32_t, 2>& cell)
    {
        const std::scoped_lock lock(neighborCache.mutex);
        if (!neighborCache.indexed) {
            for (std::size_t index = 0; index < jobs.size(); ++index) {
                neighborCache.jobByCell.emplace(
                    std::make_tuple(
                        jobs[index].worldspaceEditorId,
                        jobs[index].coordinates[0],
                        jobs[index].coordinates[1]),
                    index);
            }
            neighborCache.indexed = true;
        }
        const auto found = neighborCache.jobByCell.find(
            std::make_tuple(owner.worldspaceEditorId, cell[0], cell[1]));
        if (found == neighborCache.jobByCell.end()) {
            return nullptr;
        }
        // Only a neighbour first loaded by the same NGIO visit counts. One
        // that an earlier visit loaded is attached by now, and the TES
        // lookup (0x14019FFC0) accepts only cell states 3-7 (Inference:
        // attached is 8). Measured on two engine runs; the square around the
        // load centre loses about 3% of stable leaves.
        const auto& neighborJob = jobs[found->second];
        if (!owner.ngioLoadCenter || !neighborJob.ngioLoadCenter ||
            *owner.ngioLoadCenter != *neighborJob.ngioLoadCenter) {
            return nullptr;
        }
        auto& slot = neighborCache.decoded[found->second];
        if (slot) {
            return slot.get();
        }
        const auto& job = jobs[found->second];
        if (job.soulCairnInitializationIndex != kNoSoulCairnInitialization) {
            return nullptr;
        }
        const auto& input = inputs[job.winningPluginIndex];
        const auto& record =
            input.snapshot.Index().records[job.winningRecordIndex];
        const auto payload =
            ReadRecordPayload(input.snapshot.Bytes(), record);
        if (!payload) {
            return nullptr;
        }
        auto landscape = DecodeLandscapeRecord(payload.bytes, record);
        if (!landscape) {
            return nullptr;
        }
        if (job.missingHeightLandDefault &&
            !ApplyMissingHeightLandInitialization(
                landscape.value,
                *job.missingHeightLandDefault)) {
            return nullptr;
        }
        slot = std::make_unique<LandscapeRecord>(
            std::move(landscape.value));
        return slot.get();
    }

    // The check radius of the NGIO process that generates this cell.
    std::optional<float> CompileRun::LaunchRadius(const CellJob& job) const
    {
        if (objectLaunchRadius.empty()) {
            return std::nullopt;
        }
        std::optional<std::size_t> launch;
        if (job.ngioLoadCenter) {
            const auto found = objectVisitLaunch.find(std::make_tuple(
                MakeKey(job.worldspace), (*job.ngioLoadCenter)[0], (*job.ngioLoadCenter)[1]));
            if (found != objectVisitLaunch.end()) launch = found->second;
        }
        if (!launch) {
            const auto found = objectWorldFirstLaunch.find(MakeKey(job.worldspace));
            if (found != objectWorldFirstLaunch.end()) launch = found->second;
        }
        if (launch && *launch < objectLaunchRadius.size()) {
            return objectLaunchRadius[*launch];
        }
        return std::nullopt;
    }

    // Places one cell. With firstRadius: only finds the check radius that its
    // first candidate gives, if it has a candidate.
    BaseLandCompileResult CompileRun::PlaceCell(
        const CellJob& job,
        const LandscapeRecord& landscapeRecord,
        std::optional<float>* firstRadius)
    {
        if (objectScene.world) {
            const GrassSceneCellIdentity identity{
                job.worldspace,
                job.cell,
                job.coordinates,
            };
            std::optional<std::uint32_t> sceneWorld;
            if (const auto found = objectWorldOf.find(job.worldspaceEditorId);
                found != objectWorldOf.end()) {
                sceneWorld = found->second;
            }
            auto capsule = objectCapsule;
            if (firstRadius) {
                capsule.audit = false;  // the radius search is not a placement
            } else if (const auto radius = LaunchRadius(job)) {
                capsule.radius = *radius;
            }
            capsule.loadCentre = job.ngioLoadCenter;
            const NgioWorldSceneQuery query(
                *objectScene.world, sceneWorld, capsule, identity);
            auto settings = compileSettings;
            settings.sceneQueryPolicy = GrassSceneQueryPolicy::requireQuery;
            const NeighborLandscapeProvider neighbors =
                [&](const std::array<std::int32_t, 2>& cell) {
                    return NeighborLandscape(job, cell);
                };
            auto placed = CompileBaseLandCell(
                LandscapeSurfaceCellView{
                    job.coordinates,
                    &landscapeRecord,
                },
                job.effectiveGrassLinks,
                baseLandGrassDefinitions,
                job.waterResolution,
                settings,
                &query,
                &identity,
                &neighbors);
            objectChecks += query.Checks();
            objectRejections += query.Rejections();
            objectCliffRelocations += query.CliffRelocations();
            if (firstRadius) {
                *firstRadius = query.FirstCandidateRadius();
            }
            return placed;
        }
        return CompileBaseLandCell(
            LandscapeSurfaceCellView{
                job.coordinates,
                &landscapeRecord,
            },
            job.effectiveGrassLinks,
            baseLandGrassDefinitions,
            job.waterResolution,
            compileSettings);
    }

    // The LAND as planned: decoded again, with the same initialization.
    std::optional<LandscapeRecord> CompileRun::PlannedLandscape(
        const CellJob& job,
        std::string& error) const
    {
        const auto& input = inputs[job.winningPluginIndex];
        const auto& record =
            input.snapshot.Index().records[job.winningRecordIndex];
        const auto payload =
            ReadRecordPayload(input.snapshot.Bytes(), record);
        if (!payload) {
            error = input.path.string() + ": " + payload.error;
            return std::nullopt;
        }
        auto landscape = DecodeLandscapeRecord(payload.bytes, record);
        if (!landscape) {
            error = input.path.string() + ": " + landscape.error;
            return std::nullopt;
        }
        if (job.soulCairnInitializationIndex != kNoSoulCairnInitialization &&
            !ApplyConfirmedSoulCairnRuntimeInitialization(
                landscape.value,
                soulCairnInitializationContexts[
                    job.soulCairnInitializationIndex])) {
            error = "planned Soul Cairn initialization was rejected on replay";
            return std::nullopt;
        }
        if (job.missingHeightLandDefault &&
            !ApplyMissingHeightLandInitialization(
                landscape.value,
                *job.missingHeightLandDefault)) {
            error = "planned missing-height LAND initialization was rejected on replay";
            return std::nullopt;
        }
        return std::move(landscape.value);
    }

    bool CompileRun::PlaceCells()
    {
        std::vector<std::optional<BaseLandCompileResult>> placements(
            jobs.size());
        // Each result is compacted as soon as its cell is placed, so the
        // full per-batch form of every cell is never held at once.
        std::vector<std::shared_ptr<const CompactPlacement>> compactPlacements(
            jobs.size());
        std::vector<std::string> placementFailures(jobs.size());
        // Each worker writes only its own job; failures are reported in job
        // order below.
        std::vector<char> summaryOverflowed(jobs.size());
        phases.Mark("place-cells");
        std::vector<float> placeSeconds(jobs.size(), -1.0F);
        ParallelFor(jobs.size(), cli.threads, [&](std::size_t index) {
            auto& job = jobs[index];
            const ItemTimer timer{ placeSeconds[index] };
            auto landscape = PlannedLandscape(job, placementFailures[index]);
            if (!landscape) {
                return;
            }
            placements[index] = PlaceCell(job, *landscape);
            if (placements[index] && !ApplyPlacementSummary(job, *placements[index])) {
                summaryOverflowed[index] = 1;
            }
            if (placements[index] && !cli.selfCheck) {
                auto compact = CompactPlacementResult(*placements[index]);
                if (!compact) {
                    placementFailures[index] = "placement result does not fit the compact form";
                    placements[index].reset();
                    return;
                }
                compactPlacements[index] =
                    std::make_shared<const CompactPlacement>(std::move(*compact));
                placements[index].reset();
                placements[index].emplace();  // marks the cell as placed
            }
        });
        phases.Items("place-cells", placeSeconds,
            [&](std::size_t index) { return CellText(jobs[index]); });
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            auto& job = jobs[index];
            if (summaryOverflowed[index] != 0) {
                placementFailures[index] = "logical placement payload size overflowed";
            }
            if (!placementFailures[index].empty() || !placements[index]) {
                // Only this cell is lost; ReportFailedCells says why.
                job.placementStatus = "placement-failed";
                job.placementError = placementFailures[index].empty() ?
                    "deferred placement did not run" : placementFailures[index];
                job.placementTypeSummaries.clear();
                placements[index].reset();
                compactPlacements[index].reset();
                continue;
            }
            if (!cli.selfCheck) {
                job.placementResult = std::move(compactPlacements[index]);
            }
            placements[index].reset();
        }
        return true;
    }
}
