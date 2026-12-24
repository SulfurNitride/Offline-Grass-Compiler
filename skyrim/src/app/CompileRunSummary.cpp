#include "CompileRun.h"

#include "CheckedAccumulate.h"
#include "Events.h"

#include "ogc/cgid/GrassCacheFilename.h"

#include <algorithm>
#include <array>
#include <map>
#include <string_view>
#include <vector>

namespace ogc
{
    namespace
    {
        struct WorldspaceSummary
        {
            FormKey key;
            std::string editorId;
            std::size_t cells{};
            std::array<std::int32_t, 2> minimum{};
            std::array<std::int32_t, 2> maximum{};
            bool initialized{};
            std::size_t grassCells{};
        };

        std::string PlacementTypeSummariesJson(
            std::span<const PlacementTypeSummary> summaries)
        {
            std::string json = "[";
            for (std::size_t index = 0; index < summaries.size(); ++index) {
                if (index != 0) {
                    json += ',';
                }
                const auto& summary = summaries[index];
                const auto total = summary.quadrantInstances[0] +
                    summary.quadrantInstances[1] +
                    summary.quadrantInstances[2] +
                    summary.quadrantInstances[3];
                json += "{\"form_key\":" +
                    JsonString(FormKeyText(summary.key)) +
                    ",\"runtime_form_id\":" +
                    std::to_string(summary.runtimeFormId) +
                    ",\"instances\":" + std::to_string(total) +
                    ",\"quadrants\":[" +
                    std::to_string(summary.quadrantInstances[0]) + ',' +
                    std::to_string(summary.quadrantInstances[1]) + ',' +
                    std::to_string(summary.quadrantInstances[2]) + ',' +
                    std::to_string(summary.quadrantInstances[3]) +
                    "],\"packed_fnv1a64\":" +
                    JsonString(Hex64(summary.packedDigest)) + "}";
            }
            json += ']';
            return json;
        }

        std::string_view WaterResolutionStatusText(
            WaterResolutionStatus status)
        {
            switch (status) {
            case WaterResolutionStatus::resolvedCell:
                return "resolved-cell";
            case WaterResolutionStatus::resolvedWorldspace:
                return "resolved-worldspace";
            case WaterResolutionStatus::noWater:
                return "no-water";
            case WaterResolutionStatus::interior:
                return "interior";
            case WaterResolutionStatus::missingCellFlags:
                return "missing-cell-flags";
            case WaterResolutionStatus::missingWorldspace:
                return "missing-worldspace";
            case WaterResolutionStatus::missingParent:
                return "missing-parent";
            case WaterResolutionStatus::missingWorldspaceDefault:
                return "missing-worldspace-default";
            case WaterResolutionStatus::parentCycle:
                return "parent-cycle";
            }
            return "unknown";
        }

        std::string_view GrassLinkSelectionStatusText(const CellJob& job)
        {
            if (job.perTextureCappedAnchorLinks != 0 ||
                job.totalCappedAnchorLinks != 0) {
                return "capped";
            }
            if (job.selectedAnchorGrassLinks == 0) {
                return "empty";
            }
            return "ready";
        }

        // The per-cell counters summed over the build.
        struct Totals
        {
            static constexpr std::size_t kWaterResolutionStatusCount = 9;
            std::array<std::size_t, kWaterResolutionStatusCount> waterStatusCounts{};
            std::size_t invalidCacheFilenames{};
            std::size_t overwrittenBaseLayers{};
            std::size_t overwrittenAlphaLayers{};
            std::size_t inactiveAlphaAnchorLinks{};
            std::size_t selectedAnchorGrassLinks{};
            std::size_t perTextureCappedAnchorLinks{};
            std::size_t totalCappedAnchorLinks{};
            std::size_t cappedGrassCells{};
            std::size_t placementReadyCells{};
            std::size_t placementFailedCells{};
            std::size_t unresolvedTextureLayersTotal{};
            std::size_t unresolvedTextureCells{};
            std::uint64_t placementCandidates{};
            std::uint64_t placementInstances{};
            std::uint64_t placementPayloadBytes{};
            std::uint64_t placementSceneQueries{};
            std::uint64_t placementSceneAcceptedUnchanged{};
            std::uint64_t placementSceneRejected{};
            std::uint64_t placementSceneRelocated{};
            std::uint64_t placementSceneUnsupported{};
            std::uint64_t placementSceneErrors{};

            // False if a sum overflows.
            [[nodiscard]] bool Add(const CellJob& job);
        };

        bool Totals::Add(const CellJob& job)
        {
            const auto waterStatusIndex =
                static_cast<std::size_t>(job.waterResolution.status);
            if (waterStatusIndex < waterStatusCounts.size()) {
                ++waterStatusCounts[waterStatusIndex];
            }
            if (!CheckedAccumulate(
                    overwrittenBaseLayers, job.overwrittenBaseLayers) ||
                !CheckedAccumulate(
                    overwrittenAlphaLayers, job.overwrittenAlphaLayers) ||
                !CheckedAccumulate(
                    inactiveAlphaAnchorLinks, job.inactiveAlphaAnchorLinks) ||
                !CheckedAccumulate(
                    selectedAnchorGrassLinks, job.selectedAnchorGrassLinks) ||
                !CheckedAccumulate(
                    perTextureCappedAnchorLinks,
                    job.perTextureCappedAnchorLinks) ||
                !CheckedAccumulate(
                    totalCappedAnchorLinks, job.totalCappedAnchorLinks) ||
                !CheckedAccumulate(
                    unresolvedTextureLayersTotal,
                    job.unresolvedTextureLayers) ||
                !CheckedAccumulate(
                    unresolvedTextureCells,
                    std::size_t{ job.unresolvedTextureLayers != 0 }) ||
                !CheckedAccumulate(
                    cappedGrassCells,
                    std::size_t{
                        job.perTextureCappedAnchorLinks != 0 ||
                        job.totalCappedAnchorLinks != 0 }) ||
                !CheckedAccumulate(
                    placementReadyCells,
                    std::size_t{ job.placementStatus == "ready" }) ||
                !CheckedAccumulate(
                    placementFailedCells,
                    std::size_t{
                        job.placementStatus != "ready" }) ||
                !CheckedAccumulate(
                    placementCandidates, job.placementCandidates) ||
                !CheckedAccumulate(
                    placementSceneQueries, job.placementSceneQueries) ||
                !CheckedAccumulate(
                    placementSceneAcceptedUnchanged,
                    job.placementSceneAcceptedUnchanged) ||
                !CheckedAccumulate(
                    placementSceneRejected, job.placementSceneRejected) ||
                !CheckedAccumulate(
                    placementSceneRelocated, job.placementSceneRelocated) ||
                !CheckedAccumulate(
                    placementSceneUnsupported,
                    job.placementSceneUnsupported) ||
                !CheckedAccumulate(
                    placementSceneErrors, job.placementSceneErrors) ||
                !CheckedAccumulate(
                    placementInstances, job.placementInstances) ||
                !CheckedAccumulate(
                    placementPayloadBytes, job.placementPayloadBytes)) {
                return false;
            }
            invalidCacheFilenames += !BuildGrassCacheFilename(
                job.worldspaceEditorId, job.coordinates[0], job.coordinates[1]);
            return true;
        }

        void ReportCell(const CellJob& job)
        {
            const auto cacheFilename = BuildGrassCacheFilename(
                job.worldspaceEditorId,
                job.coordinates[0],
                job.coordinates[1]);
            Emit(
                "\"event\":\"cell\",\"worldspace\":" +
                JsonString(FormKeyText(job.worldspace)) +
                ",\"worldspace_editor_id\":" +
                JsonString(job.worldspaceEditorId) +
                ",\"cell\":" + JsonString(FormKeyText(job.cell)) +
                ",\"landscape\":" + JsonString(FormKeyText(job.landscape)) +
                ",\"x\":" + std::to_string(job.coordinates[0]) +
                ",\"y\":" + std::to_string(job.coordinates[1]) +
                ",\"cache_filename\":" +
                (cacheFilename ? JsonString(cacheFilename.filename) : "null") +
                ",\"cache_filename_status\":" +
                JsonString(cacheFilename ? "ready" : cacheFilename.error) +
                ",\"raw_cell_flags\":" + JsonUnsigned(job.cellFlags) +
                ",\"raw_worldspace_flags\":" +
                JsonUnsigned(job.rawWorldspaceFlags) +
                ",\"raw_cell_water_level\":" + JsonFloat(job.cellWaterLevel) +
                ",\"raw_worldspace_default_water_height\":" +
                JsonFloat(job.worldspaceDefaultWaterHeight) +
                ",\"raw_worldspace_parent_form_id\":" +
                JsonUnsigned(job.rawWorldspaceParentFormId) +
                ",\"raw_worldspace_parent_flags\":" +
                JsonUnsigned(job.rawWorldspaceParentFlags) +
                ",\"resolved_worldspace_parent\":" +
                JsonFormKey(job.resolvedWorldspaceParent) +
                ",\"effective_water_level\":" +
                JsonFloat(job.waterResolution.waterHeight) +
                ",\"water_resolution_status\":" +
                JsonString(WaterResolutionStatusText(
                    job.waterResolution.status)) +
                ",\"water_source_worldspace\":" +
                JsonFormKey(job.waterSourceWorldspace) +
                ",\"layers\":" + std::to_string(job.layerCount) +
                ",\"has_heights\":" + (job.hasHeights ? "true" : "false") +
                ",\"has_normals\":" + (job.hasNormals ? "true" : "false") +
                ",\"has_colors\":" + (job.hasColors ? "true" : "false") +
                ",\"grass_texture_layers\":" +
                std::to_string(job.grassTextureLayers) +
                ",\"grass_types\":" + std::to_string(job.grassTypes) +
                ",\"grass_links\":" + std::to_string(job.grassLinks) +
                ",\"unresolved_texture_layers\":" +
                std::to_string(job.unresolvedTextureLayers) +
                ",\"unresolved_texture_form_keys\":" +
                JsonFormKeyList(job.unresolvedTextureKeys) +
                ",\"effective_texture_slots\":" +
                std::to_string(job.effectiveTextureSlots) +
                ",\"overwritten_base_layers\":" +
                std::to_string(job.overwrittenBaseLayers) +
                ",\"overwritten_alpha_layers\":" +
                std::to_string(job.overwrittenAlphaLayers) +
                ",\"dropped_texture_layers\":" +
                std::to_string(
                    job.overwrittenBaseLayers + job.overwrittenAlphaLayers) +
                ",\"grass_anchors\":" + std::to_string(job.grassAnchors) +
                ",\"active_anchor_texture_slots\":" +
                std::to_string(job.activeAnchorTextureSlots) +
                ",\"inactive_alpha_anchor_texture_slots\":" +
                std::to_string(job.inactiveAlphaAnchorTextureSlots) +
                ",\"inactive_alpha_anchor_links\":" +
                std::to_string(job.inactiveAlphaAnchorLinks) +
                ",\"selected_anchor_grass_links\":" +
                std::to_string(job.selectedAnchorGrassLinks) +
                ",\"per_texture_capped_anchor_links\":" +
                std::to_string(job.perTextureCappedAnchorLinks) +
                ",\"total_capped_anchor_links\":" +
                std::to_string(job.totalCappedAnchorLinks) +
                ",\"grass_link_selection_status\":" +
                JsonString(GrassLinkSelectionStatusText(job)) +
                ",\"placement_status\":" +
                JsonString(job.placementStatus) +
                ",\"placement_error\":" +
                (job.placementError.empty() ? "null" :
                    JsonString(job.placementError)) +
                ",\"placement_types\":" +
                std::to_string(job.placementTypes) +
                ",\"placement_parameter_batches\":" +
                std::to_string(job.placementParameterBatches) +
                ",\"placement_candidates\":" +
                std::to_string(job.placementCandidates) +
                ",\"placement_density_passes\":" +
                std::to_string(job.placementDensityPasses) +
                ",\"placement_water_rejected\":" +
                std::to_string(job.placementWaterRejected) +
                ",\"placement_slope_rejected\":" +
                std::to_string(job.placementSlopeRejected) +
                ",\"placement_scene_queries\":" +
                std::to_string(job.placementSceneQueries) +
                ",\"placement_scene_accepted_unchanged\":" +
                std::to_string(job.placementSceneAcceptedUnchanged) +
                ",\"placement_scene_rejected\":" +
                std::to_string(job.placementSceneRejected) +
                ",\"placement_scene_relocated\":" +
                std::to_string(job.placementSceneRelocated) +
                ",\"placement_scene_unsupported\":" +
                std::to_string(job.placementSceneUnsupported) +
                ",\"placement_scene_errors\":" +
                std::to_string(job.placementSceneErrors) +
                ",\"placement_instances\":" +
                std::to_string(job.placementInstances) +
                ",\"placement_payload_bytes\":" +
                std::to_string(job.placementPayloadBytes) +
                ",\"placement_type_summaries\":" +
                PlacementTypeSummariesJson(job.placementTypeSummaries) +
                ",\"assembly_status\":" + JsonString(job.assemblyStatus) +
                ",\"assembly_error\":" +
                (job.assemblyError.empty() ? "null" :
                    JsonString(job.assemblyError)) +
                ",\"assembly_types\":" +
                std::to_string(job.assemblyTypes) +
                ",\"assembly_duplicate_types\":" +
                std::to_string(job.assemblyDuplicateTypes) +
                ",\"assembly_skipped_append_batches\":" +
                std::to_string(job.assemblySkippedAppendBatches) +
                ",\"assembly_skipped_append_instances\":" +
                std::to_string(job.assemblySkippedAppendInstances) +
                ",\"assembly_patches\":" +
                std::to_string(job.assemblyPatches) +
                ",\"assembly_instances\":" +
                std::to_string(job.assemblyInstances) +
                ",\"assembly_bytes\":" +
                std::to_string(job.assemblyBytes) +
                ",\"assembly_sha256\":" +
                (job.assemblySha256.empty() ? "null" :
                    JsonString(job.assemblySha256)) +
                ",\"publication_status\":" +
                JsonString(job.publicationStatus) +
                ",\"publication_error\":" +
                (job.publicationError.empty() ? "null" :
                    JsonString(job.publicationError)) +
                ",\"published_path\":" +
                (job.publishedPath.empty() ? "null" :
                    JsonString(job.publishedPath)));
        }

        void ReportWater(const Totals& totals)
        {
            Emit(
                "\"event\":\"water-resolution\",\"resolved_cell\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::resolvedCell)]) +
                ",\"resolved_worldspace\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::resolvedWorldspace)]) +
                ",\"no_water\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::noWater)]) +
                ",\"interior\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::interior)]) +
                ",\"missing_cell_flags\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::missingCellFlags)]) +
                ",\"missing_worldspace\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::missingWorldspace)]) +
                ",\"missing_parent\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::missingParent)]) +
                ",\"missing_worldspace_default\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::missingWorldspaceDefault)]) +
                ",\"parent_cycle\":" +
                std::to_string(totals.waterStatusCounts[static_cast<std::size_t>(
                    WaterResolutionStatus::parentCycle)]));
        }
    }

    // Returns how many worldspaces have cells.
    std::size_t CompileRun::ReportWorldspaces() const
    {
        std::map<Key, WorldspaceSummary> worldspaces;
        for (const auto& job : jobs) {
            auto& world = worldspaces[MakeKey(job.worldspace)];
            world.key = job.worldspace;
            if (world.editorId.empty()) {
                world.editorId = job.worldspaceEditorId;
            }
            ++world.cells;
            world.grassCells += job.grassTypes != 0;
            if (!world.initialized) {
                world.minimum = job.coordinates;
                world.maximum = job.coordinates;
                world.initialized = true;
            } else {
                for (std::size_t axis = 0; axis < 2; ++axis) {
                    world.minimum[axis] = (std::min)(
                        world.minimum[axis], job.coordinates[axis]);
                    world.maximum[axis] = (std::max)(
                        world.maximum[axis], job.coordinates[axis]);
                }
            }
        }
        for (const auto& [key, world] : worldspaces) {
            static_cast<void>(key);
            Emit(
                "\"event\":\"worldspace\",\"form_key\":" +
                JsonString(FormKeyText(world.key)) +
                ",\"editor_id\":" + JsonString(world.editorId) +
                ",\"cells\":" + std::to_string(world.cells) +
                ",\"grass_cells\":" + std::to_string(world.grassCells) +
                ",\"min_x\":" + std::to_string(world.minimum[0]) +
                ",\"min_y\":" + std::to_string(world.minimum[1]) +
                ",\"max_x\":" + std::to_string(world.maximum[0]) +
                ",\"max_y\":" + std::to_string(world.maximum[1]));
        }
        return worldspaces.size();
    }

    std::vector<CompileRun::RecordSource> CompileRun::CellSources(const CellJob& job) const
    {
        // A child world's cell is built from its parent's job, so its own
        // worldspace is the one with the job's editor id.
        auto world = worldspaceDefinitions.find(MakeKey(job.worldspace));
        if (world == worldspaceDefinitions.end() ||
            world->second.record.editorId != job.worldspaceEditorId) {
            const auto named = std::ranges::find_if(worldspaceDefinitions,
                [&](const auto& entry) {
                    return entry.second.record.editorId == job.worldspaceEditorId;
                });
            if (named != worldspaceDefinitions.end()) {
                world = named;
            }
        }
        std::vector<RecordSource> sources{
            { "LAND", job.landscape, job.winningPluginIndex } };
        const bool child = world != worldspaceDefinitions.end() &&
            world->first != MakeKey(job.worldspace);
        if (!child) {
            if (const auto cell = cellDefinitions.find(MakeKey(job.cell));
                cell != cellDefinitions.end()) {
                sources.push_back({ "CELL", job.cell, cell->second.source.pluginIndex });
            }
        }
        auto cause = std::string_view("LAND");
        if (world != worldspaceDefinitions.end()) {
            // Water may come from a parent worldspace; name the one it stops at.
            auto source = world;
            const auto water = job.waterResolution.status;
            if (job.placementStatus == "unsupported-water") {
                cause = water == WaterResolutionStatus::missingCellFlags ||
                        water == WaterResolutionStatus::interior ? "CELL" : "WRLD";
                const auto index = job.waterResolution.sourceWorldspaceIndex;
                if (index && *index < worldspaceNodeKeys.size()) {
                    source = worldspaceDefinitions.find(worldspaceNodeKeys[*index]);
                }
            } else if (job.publicationStatus == "missing-worldspace-data-flags" ||
                job.publicationStatus == "invalid-filename") {
                cause = "WRLD";
            }
            sources.push_back({ "WRLD",
                FormKey{ source->first.first, source->first.second },
                source->second.source.pluginIndex });
        }
        if (job.placementFailedGrass.localId != 0) {
            const auto grass = std::ranges::find_if(winners, [&](const auto& winner) {
                return winner.key == job.placementFailedGrass;
            });
            if (grass != winners.end()) {
                sources.push_back({ "GRAS", grass->key, grass->pluginIndex });
                if (job.placementStatus == "invalid-grass-definition" ||
                    job.placementStatus == "work-limit-exceeded") {
                    cause = "GRAS";
                }
            }
        }
        std::ranges::stable_partition(sources, [&](const RecordSource& source) {
            return source.type == cause;
        });
        return sources;
    }

    // Why cells could not be built: one event per reason, worldspace and set
    // of plugins, the most cells first.
    void CompileRun::ReportFailedCells() const
    {
        struct Group
        {
            std::size_t cells{};
            std::vector<const CellJob*> examples;
            std::vector<RecordSource> sources;
        };
        constexpr std::size_t kExamples = 5;
        std::map<std::vector<std::string>, Group> groups;
        for (const auto& job : jobs) {
            if (job.publicationStatus != "skipped-failed-cell" &&
                job.publicationStatus != "missing-worldspace-data-flags" &&
                job.publicationStatus != "invalid-filename") {
                continue;
            }
            const auto& status = job.placementStatus != "ready" ? job.placementStatus :
                job.assemblyStatus != "ready" ? job.assemblyStatus : job.publicationStatus;
            auto sources = CellSources(job);
            std::vector<std::string> key{ status, job.publicationError, job.worldspaceEditorId };
            for (const auto& source : sources) {
                key.push_back(std::string(source.type) + std::to_string(source.pluginIndex));
            }
            auto& group = groups[std::move(key)];
            if (++group.cells == 1) {
                group.sources = std::move(sources);
            }
            if (group.examples.size() < kExamples) {
                group.examples.push_back(&job);
            }
        }
        std::vector<const decltype(groups)::value_type*> order;
        for (const auto& entry : groups) {
            order.push_back(&entry);
        }
        std::ranges::stable_sort(order, [](const auto* left, const auto* right) {
            return left->second.cells > right->second.cells;
        });
        for (const auto* entry : order) {
            const auto& [key, group] = *entry;
            const auto& first = *group.examples.front();
            std::string examples;
            for (const auto* job : group.examples) {
                if (!examples.empty()) {
                    examples += ',';
                }
                examples += '[' + std::to_string(job->coordinates[0]) + ',' +
                    std::to_string(job->coordinates[1]) + ']';
            }
            std::string records;
            for (const auto& source : group.sources) {
                const auto& input = inputs[source.pluginIndex];
                if (!records.empty()) {
                    records += ',';
                }
                records += "{\"type\":" + JsonString(source.type) +
                    ",\"form_key\":" + JsonString(FormKeyText(source.key)) +
                    ",\"plugin\":" + JsonString(input.snapshot.Header().name) +
                    ",\"path\":" + JsonString(input.path.string()) + "}";
            }
            Emit(
                "\"event\":\"failed-cells\",\"status\":" + JsonString(key[0]) +
                ",\"error\":" + JsonString(key[1]) +
                ",\"water_status\":" + JsonString(
                    WaterResolutionStatusText(first.waterResolution.status)) +
                ",\"worldspace_editor_id\":" + JsonString(key[2]) +
                ",\"cells\":" + std::to_string(group.cells) +
                ",\"examples\":[" + examples + "]" +
                // The likely cause first; forms are the first example's.
                ",\"records\":[" + records + "]");
        }
    }

    // What the inputs left open, and how it was settled.
    void CompileRun::ReportNotes() const
    {
        for (const auto& [world, entry] : missingHeightLandByWorld) {
            Emit(
                "\"event\":\"missing-height-land-worldspace\",\"worldspace\":" +
                JsonString(FormKeyText(FormKey{ world.first, world.second })) +
                ",\"cells\":" + std::to_string(entry.first) +
                ",\"default_land_height\":" + JsonFloat(entry.second));
        }
        if (missingHeightLandCells != 0u || missingHeightLandUnresolved != 0u) {
            Emit(
                "\"event\":\"missing-height-land\",\"initialized_cells\":" +
                std::to_string(missingHeightLandCells) +
                ",\"unresolved_default_cells\":" +
                std::to_string(missingHeightLandUnresolved) +
                ",\"policy\":\"worldspace-default-land-height\"");
        }
        for (std::size_t index = 0; index < inputs.size(); ++index) {
            if (const auto count = resolver.OutOfRangeReferences(index)) {
                Emit(
                    "\"event\":\"out-of-range-master-references\",\"plugin\":" +
                    JsonString(inputs[index].snapshot.Header().name) +
                    ",\"references\":" + std::to_string(count) +
                    ",\"policy\":\"resolved-to-source-plugin-inference\"");
            }
        }
    }

    bool CompileRun::ReportObjectChecks()
    {
        Emit(
            "\"event\":\"object-aware-summary\",\"checks\":" +
            std::to_string(objectChecks.load()) +
            ",\"rejections\":" + std::to_string(objectRejections.load()) +
            ",\"cliff_relocations\":" + std::to_string(objectCliffRelocations.load()));
        if (cli.improvedAudit) {
            WriteImprovedAudit(improvedAuditFile, ImprovedAuditTotal(),
                objectScene.baseModels);
            improvedAuditFile.close();
            if (!improvedAuditFile) {
                EmitError("cannot write the --improved-audit file " + cli.improvedAudit->string());
                return false;
            }
        }
        return true;
    }

    void CompileRun::ReportPhaseTimes()
    {
        phases.Mark("end");
        std::string fields = "\"event\":\"phase-times\",\"phases\":[";
        bool first = true;
        for (const auto& [name, seconds] : phases.done) {
            fields += std::string(first ? "" : ",") + "{\"phase\":" + JsonString(name) +
                ",\"seconds\":" + JsonNumber(static_cast<float>(seconds));
            if (const auto detail = phases.details.find(name);
                detail != phases.details.end()) {
                fields += ",\"items\":" + std::to_string(detail->second.items);
                if (!detail->second.slowest.empty()) {
                    fields += ",\"slowest\":{\"item\":" + JsonString(detail->second.slowest) +
                        ",\"seconds\":" +
                        JsonNumber(static_cast<float>(detail->second.slowestSeconds)) + "}";
                }
                if (!detail->second.parts.empty()) {
                    fields += ",\"parts\":[";
                    for (std::size_t part = 0; part < detail->second.parts.size(); ++part) {
                        fields += std::string(part == 0 ? "" : ",") + "{\"name\":" +
                            JsonString(detail->second.parts[part].first) + ",\"seconds\":" +
                            JsonNumber(static_cast<float>(detail->second.parts[part].second)) + "}";
                    }
                    fields += "]";
                }
            }
            fields += "}";
            first = false;
        }
        fields += "],\"object_scene_build_seconds\":" +
            JsonNumber(static_cast<float>(objectSceneBuildSeconds.load())) +
            ",\"total_seconds\":" + JsonNumber(static_cast<float>(SecondsSince(started)));
        Emit(fields);
    }

    bool CompileRun::Summarize()
    {
        phases.Mark("summary");
        const auto worldspaceCount = ReportWorldspaces();
        Totals totals;
        for (const auto& job : jobs) {
            if (!totals.Add(job)) {
                EmitError("compile-plan aggregate counter overflowed");
                return false;
            }
            ReportCell(job);
        }
        ReportWater(totals);
        ReportNotes();
        ReportFailedCells();
        if (objectScene.world && !ReportObjectChecks()) {
            return false;
        }
        ReportPhaseTimes();
        const auto generationHasFailures =
            generationFailedCells != 0 || generationBlockedCells != 0;
        std::string_view generationEstimateStatus = "exact-published";
        if (!generationEstimateComplete) {
            generationEstimateStatus = "incomplete-preflight";
        }
        else if (generationHasFailures) {
            generationEstimateStatus = outputRun &&
                    outputRun->Progress().filesPublished != 0 ?
                "exact-publication-partial" :
                "exact-preflight-publication-blocked";
        }
        Emit(
            "\"event\":\"complete\",\"worldspaces_total\":" +
            std::to_string(worldspaceCount) +
            ",\"cells_total\":" + std::to_string(jobs.size()) +
            ",\"landscapes_total\":" + std::to_string(landscapeCount) +
            ",\"grass_definitions\":" + std::to_string(grassDefinitions.size()) +
            ",\"worldspace_definitions\":" +
            std::to_string(worldspaceDefinitions.size()) +
            ",\"landscape_textures\":" + std::to_string(textureGrasses.size()) +
            ",\"unresolved_grass_links\":" +
            std::to_string(unresolvedGrassLinks) +
            ",\"missing_cell_coordinates\":" +
            std::to_string(missingCellCoordinates) +
            ",\"missing_context_references\":" +
            std::to_string(missingContextReferences) +
            ",\"placement_omitted_landscapes\":" +
            std::to_string(missingCellCoordinates + missingContextReferences) +
            ",\"unresolved_texture_layers\":" +
            std::to_string(totals.unresolvedTextureLayersTotal) +
            ",\"unresolved_texture_cells\":" +
            std::to_string(totals.unresolvedTextureCells) +
            ",\"invalid_cache_filenames\":" +
            std::to_string(totals.invalidCacheFilenames) +
            ",\"overwritten_base_layers\":" +
            std::to_string(totals.overwrittenBaseLayers) +
            ",\"overwritten_alpha_layers\":" +
            std::to_string(totals.overwrittenAlphaLayers) +
            ",\"dropped_texture_layers\":" +
            std::to_string(totals.overwrittenBaseLayers + totals.overwrittenAlphaLayers) +
            ",\"inactive_alpha_anchor_links\":" +
            std::to_string(totals.inactiveAlphaAnchorLinks) +
            ",\"selected_anchor_grass_links\":" +
            std::to_string(totals.selectedAnchorGrassLinks) +
            ",\"per_texture_capped_anchor_links\":" +
            std::to_string(totals.perTextureCappedAnchorLinks) +
            ",\"total_capped_anchor_links\":" +
            std::to_string(totals.totalCappedAnchorLinks) +
            ",\"capped_grass_cells\":" + std::to_string(totals.cappedGrassCells) +
            ",\"placement_ready_cells\":" +
            std::to_string(totals.placementReadyCells) +
            ",\"placement_failed_cells\":" +
            std::to_string(totals.placementFailedCells) +
            ",\"placement_candidates\":" +
            std::to_string(totals.placementCandidates) +
            ",\"placement_scene_queries\":" +
            std::to_string(totals.placementSceneQueries) +
            ",\"placement_scene_accepted_unchanged\":" +
            std::to_string(totals.placementSceneAcceptedUnchanged) +
            ",\"placement_scene_rejected\":" +
            std::to_string(totals.placementSceneRejected) +
            ",\"placement_scene_relocated\":" +
            std::to_string(totals.placementSceneRelocated) +
            ",\"placement_scene_unsupported\":" +
            std::to_string(totals.placementSceneUnsupported) +
            ",\"placement_scene_errors\":" +
            std::to_string(totals.placementSceneErrors) +
            ",\"placement_instances\":" +
            std::to_string(totals.placementInstances) +
            ",\"placement_payload_bytes\":" +
            std::to_string(totals.placementPayloadBytes) +
            ",\"generation_failed_cells\":" +
            std::to_string(generationFailedCells) +
            ",\"generation_blocked_cells\":" +
            std::to_string(generationBlockedCells) +
            ",\"files_attempted\":" + std::to_string(
                outputRun ? outputRun->Progress().filesAttempted : 0u) +
            ",\"files_published\":" + std::to_string(
                outputRun ? outputRun->Progress().filesPublished : 0u) +
            ",\"files_failed\":" + std::to_string(
                outputRun ? outputRun->Progress().filesFailed : 0u) +
            // Fixed fields of schema 1, from the removed --resume-identical.
            ",\"files_reused\":0,\"files_revalidation_failed\":0"
            ",\"published_bytes\":" + std::to_string(
                outputRun ? outputRun->Progress().bytesPublished : 0u) +
            ",\"reused_bytes\":0"
            ",\"estimated_output_bytes\":" +
            (generationEstimateComplete ?
                std::to_string(generationEstimatedBytes) : "null") +
            ",\"estimate_status\":" +
            JsonString(generationEstimateStatus) +
            ","
            "\"scheduling_policy\":\"deterministic-offline-worldspace-y-x\","
            "\"worldspace_scope\":\"all-winning-primary-land-jobs\","
            "\"ngio_worldspace_filter_status\":" +
            JsonString(cli.onlyWorldspaces.empty() && cli.skipWorldspaces.empty() ?
                "not-applied" : "applied") +
            ",\"ngio_direct_task_grid_status\":\"applied\","
            "\"elapsed_seconds\":" + std::to_string(SecondsSince(started)));
        // Cells left out are reported (failed-cells, landscape-failure) and do
        // not fail the run.
        return !generationHasFailures;
    }
}
