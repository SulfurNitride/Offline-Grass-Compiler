#include "CompileRun.h"

#include "Events.h"
#include "ParallelFor.h"

#include "ogc/cgid/GrassGeometryCatalog.h"
#include "ogc/records/RecordReader.h"
#include "ogc/settings/GrassSettings.h"

#include <chrono>
#include <set>
#include <string_view>

namespace ogc
{
    namespace
    {
        std::string_view LogicalCgidAssemblyStatusText(
            LogicalCgidAssemblyStatus status)
        {
            switch (status) {
            case LogicalCgidAssemblyStatus::ready:
                return "ready";
            case LogicalCgidAssemblyStatus::invalidPlacement:
                return "invalid-placement";
            case LogicalCgidAssemblyStatus::invalidInput:
                return "invalid-input";
            case LogicalCgidAssemblyStatus::missingGeometry:
                return "missing-geometry";
            case LogicalCgidAssemblyStatus::invalidGeometry:
                return "invalid-geometry";
            case LogicalCgidAssemblyStatus::parameterBatchTooLarge:
                return "parameter-batch-too-large";
            case LogicalCgidAssemblyStatus::patchConstructionFailed:
                return "patch-construction-failed";
            }
            return "unknown";
        }
    }

    // Reads the models of the grasses placed.
    bool CompileRun::ResolveGeometry()
    {
        phases.Mark("assemble");
        generationEstimateComplete = true;
        std::set<Key> requestedKeys;
        std::vector<GrassGeometryRequest> requests;
        for (const auto& job : jobs) {
            for (const auto& summary : job.placementTypeSummaries) {
                const auto key = MakeKey(summary.key);
                if (!requestedKeys.insert(key).second) {
                    continue;
                }
                const auto grass = grassDefinitions.find(key);
                if (grass == grassDefinitions.end()) {
                    EmitError(
                        "encountered GRAS disappeared before geometry resolution");
                    return false;
                }
                requests.push_back({ summary.key, grass->second.model });
            }
        }
        const auto catalog = ResolveGrassGeometryCatalog(
            requests,
            assetSources.sources);
        if (!catalog) {
            // Name the mod folder or archive that supplied the model.
            std::string from;
            if (catalog.provenance) {
                for (const auto& specification : assetSources.specifications) {
                    if (specification.sourceName == catalog.provenance->sourceName) {
                        from = "; supplied by " + specification.path.string() +
                            (catalog.provenance->location.empty() ? std::string() :
                                " (" + catalog.provenance->location + ")");
                    }
                }
            }
            EmitError(
                "grass geometry " + FormKeyText(catalog.grass) +
                " at request " + std::to_string(catalog.requestIndex) +
                ": " + catalog.error + from);
            return false;
        }
        resolvedGeometry.reserve(catalog.entries.size());
        for (const auto& entry : catalog.entries) {
            resolvedGeometry.push_back(entry.assembly);
            const auto sourceKind = entry.provenance.kind ==
                    AssetSourceKind::looseFile ?
                "loose" :
                (entry.provenance.kind == AssetSourceKind::bsaArchive ?
                    "bsa" : "memory");
            Emit(
                "\"event\":\"grass-geometry\",\"grass\":" +
                JsonString(FormKeyText(entry.assembly.grass)) +
                ",\"model_path\":" +
                JsonString(entry.normalizedModelPath) +
                ",\"source_kind\":" + JsonString(sourceKind) +
                ",\"source_name\":" +
                JsonString(entry.provenance.sourceName) +
                ",\"source_location\":" +
                JsonString(entry.provenance.location) +
                ",\"asset_bytes\":" +
                std::to_string(entry.assetBytes) +
                ",\"asset_sha256\":" +
                JsonString(entry.assetSha256) +
                ",\"root_type\":" + JsonString(entry.rootBlockType) +
                ",\"child_type\":" + JsonString(entry.blockType) +
                ",\"child_block_index\":" +
                std::to_string(entry.childBlockIndex) +
                ",\"triangle_count\":" +
                std::to_string(entry.assembly.triangleCount) +
                ",\"vertex_count\":" +
                std::to_string(entry.assembly.vertexCount));
        }

        return true;
    }

    // The cell's cache file, from its planned placement or placed again.
    LogicalCgidAssemblyResult CompileRun::AssembleJob(const CellJob& job)
    {
        if (job.placementResult) {
            // The plan's placement for exactly these inputs.
            return AssembleNgioLogicalCgid(
                ExpandPlacement(*job.placementResult),
                resolvedGeometry,
                job.coordinates,
                CgidTriangleTotalPolicy::canonicalZero,
                typeDuplicationPolicy);
        }
        LogicalCgidAssemblyResult failed;
        failed.status = LogicalCgidAssemblyStatus::invalidPlacement;
        if (job.winningPluginIndex >= inputs.size()) {
            failed.error = "winning LAND plugin index is invalid";
            return failed;
        }
        const auto& input = inputs[job.winningPluginIndex];
        if (job.winningRecordIndex >= input.snapshot.Index().records.size()) {
            failed.error = "winning LAND record index is invalid";
            return failed;
        }
        const auto& record =
            input.snapshot.Index().records[job.winningRecordIndex];
        const auto payload = ReadRecordPayload(input.snapshot.Bytes(), record);
        if (!payload) {
            failed.error = payload.error;
            return failed;
        }
        auto landscape = DecodeLandscapeRecord(
            payload.bytes, record);
        if (!landscape) {
            failed.error = landscape.error;
            return failed;
        }
        if (job.missingHeightLandDefault &&
            !ApplyMissingHeightLandInitialization(
                landscape.value,
                *job.missingHeightLandDefault)) {
            failed.error =
                "planned missing-height LAND initialization was rejected";
            return failed;
        }
        const auto worldspaceDefinition = worldspaceDefinitions.find(
            MakeKey(job.worldspace));
        const auto cellDefinition = cellDefinitions.find(
            MakeKey(job.cell));
        const bool hasSoulCairnInitialization =
            job.soulCairnInitializationIndex !=
            kNoSoulCairnInitialization;
        if (hasSoulCairnInitialization &&
            static_cast<std::size_t>(job.soulCairnInitializationIndex) >=
                soulCairnInitializationContexts.size()) {
            failed.error =
                "assembly Soul Cairn initialization context index is invalid";
            return failed;
        }
        const bool missingAssemblyContext =
            worldspaceDefinition == worldspaceDefinitions.end() ||
            cellDefinition == cellDefinitions.end() ||
            !cellDefinition->second.record.coordinates;
        if (missingAssemblyContext) {
            if (!hasSoulCairnInitialization) {
                const auto placement = CompileBaseLandCell(
                    LandscapeSurfaceCellView{
                        job.coordinates,
                        &landscape.value,
                    },
                    job.effectiveGrassLinks,
                    baseLandGrassDefinitions,
                    job.waterResolution,
                    compileSettings);
                return AssembleNgioLogicalCgid(
                    placement,
                    resolvedGeometry,
                    job.coordinates,
                    CgidTriangleTotalPolicy::canonicalZero,
                    typeDuplicationPolicy);
            }
            if (hasSoulCairnInitialization) {
                failed.error =
                    "assembly snapshot lost Soul Cairn worldspace or cell definition";
                return failed;
            }
        }
        else {
            const auto assemblyContext =
                BuildSoulCairnInitializationContext(
                job.landscape,
                landscape.value,
                job.winningPluginIndex,
                job.winningRecordIndex,
                input.snapshot.Header().name,
                job.worldspace,
                worldspaceDefinition->second,
                job.cell,
                cellDefinition->second,
                job.coordinates,
                landscape.value.layers.size());
            if (!hasSoulCairnInitialization) {
                if (assemblyContext) {
                    failed.error =
                        "assembly found an unplanned Soul Cairn initialization context";
                    return failed;
                }
            } else {
                const auto& plannedContext =
                    soulCairnInitializationContexts[
                        job.soulCairnInitializationIndex];
                if (!assemblyContext || *assemblyContext != plannedContext) {
                    failed.error =
                        "assembly Soul Cairn initialization context disagrees with plan snapshot";
                    return failed;
                }
                if (!ApplyConfirmedSoulCairnRuntimeInitialization(
                        landscape.value,
                        plannedContext)) {
                    failed.error =
                        "assembly Soul Cairn initialization context was rejected";
                    return failed;
                }
            }
        }
        const auto placement = PlaceCell(job, landscape.value);
        if (!placement) {
            failed.error = placement.error;
            return failed;
        }

        return AssembleNgioLogicalCgid(
            placement,
            resolvedGeometry,
            job.coordinates,
            CgidTriangleTotalPolicy::canonicalZero,
            typeDuplicationPolicy);
    }

    void CompileRun::AssembleCells()
    {
        const auto assemblyStarted = std::chrono::steady_clock::now();
        struct AssemblyOutcome
        {
            LogicalCgidAssemblyResult assembled;
            bool encodeOk{};
            std::string encodeError;
            std::string sha256;
        };
        const auto assemblyWanted = [&](const CellJob& job) {
            return job.placementStatus == "ready";
        };
        const auto computeAssembly = [&](CellJob& job) {
            AssemblyOutcome outcome;
            outcome.assembled = AssembleJob(job);
            job.placementResult.reset();
            if (outcome.assembled) {
                auto encoded = EncodeCgid(outcome.assembled.file);
                outcome.encodeOk = static_cast<bool>(encoded);
                if (encoded) {
                    outcome.sha256 = ComputeSha256(encoded.value);
                } else {
                    outcome.encodeError = encoded.error;
                }
            }
            return outcome;
        };
        std::vector<std::optional<AssemblyOutcome>> outcomes(jobs.size());
        std::vector<float> assembleSeconds(jobs.size(), -1.0F);
        ParallelFor(jobs.size(), cli.threads, [&](std::size_t index) {
            if (assemblyWanted(jobs[index])) {
                const ItemTimer timer{ assembleSeconds[index] };
                outcomes[index] = computeAssembly(jobs[index]);
            }
        });
        phases.Items("assemble", assembleSeconds,
            [&](std::size_t index) { return CellText(jobs[index]); });
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            auto& job = jobs[index];
            if (job.placementStatus != "ready") {
                continue;
            }
            auto& outcome = *outcomes[index];
            const auto& assembled = outcome.assembled;
            job.assemblyStatus = std::string(
                LogicalCgidAssemblyStatusText(assembled.status));
            job.assemblyError = assembled.error;
            if (assembled) {
                if (!outcome.encodeOk) {
                    job.assemblyStatus = "encode-failed";
                    job.assemblyError = outcome.encodeError;
                }
                else {
                    job.assemblyTypes = assembled.counters.grassTypes;
                    job.assemblyDuplicateTypes =
                        assembled.counters.duplicateGrassTypes;
                    job.assemblySkippedAppendBatches =
                        assembled.counters.skippedAppendBatches;
                    job.assemblySkippedAppendInstances =
                        assembled.counters.skippedAppendInstances;
                    job.assemblyPatches = assembled.counters.patches;
                    job.assemblyInstances = assembled.counters.instances;
                    job.assemblyBytes = assembled.counters.measuredBytes;
                    job.assemblySha256 = outcome.sha256;
                    job.publicationStatus = "validated";
                    if (!cli.selfCheck) {
                        job.assembledFile = std::make_shared<const CgidFile>(
                            std::move(outcome.assembled.file));
                    }
                }
            }
            job.placementResult.reset();
            outcomes[index].reset();
            if ((index + 1u) % 256u == 0 || index + 1u == jobs.size()) {
                const auto elapsed = SecondsSince(assemblyStarted);
                Emit(
                    "\"event\":\"progress\",\"stage\":\"assemble\","
                    "\"completed\":" + std::to_string(index + 1u) +
                    ",\"total\":" + std::to_string(jobs.size()) +
                    ",\"current_worldspace\":" +
                    JsonString(job.worldspaceEditorId) +
                    ",\"current_cell\":" +
                    JsonString(FormKeyText(job.cell)) +
                    ",\"current_x\":" +
                    std::to_string(job.coordinates[0]) +
                    ",\"current_y\":" +
                    std::to_string(job.coordinates[1]) +
                    ",\"eta_seconds\":" + std::to_string(
                        EstimateRemaining(elapsed, index + 1u, jobs.size())));
            }
        }
    }
}
