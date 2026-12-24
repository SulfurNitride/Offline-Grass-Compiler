#include "CompileRun.h"

#include "Events.h"

#include "ogc/grass/GrassPlacement.h"
#include "ogc/records/RecordReader.h"

#include <bit>
#include <cstdio>
#include <set>
#include <string_view>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kMaxSoulCairnInitializationContexts = 4u;

        std::optional<std::uint8_t> StoreSoulCairnInitializationContext(
            std::vector<SoulCairnRuntimeInitializationContext>& contexts,
            const SoulCairnRuntimeInitializationContext& context)
        {
            if (contexts.size() >= kMaxSoulCairnInitializationContexts ||
                contexts.size() >=
                    static_cast<std::size_t>(kNoSoulCairnInitialization)) {
                return std::nullopt;
            }
            contexts.push_back(context);
            return static_cast<std::uint8_t>(contexts.size() - 1u);
        }
    }

    std::optional<SoulCairnRuntimeInitializationContext>
        BuildSoulCairnInitializationContext(
            const FormKey& landscapeKey,
            const LandscapeRecord& landscapeRecord,
            std::size_t landscapePluginIndex,
            std::size_t landscapeRecordIndex,
            std::string_view landscapeSourcePlugin,
            const FormKey& worldspaceKey,
            const WorldspaceDefinition& worldspace,
            const FormKey& cellKey,
            const CellDefinition& cell,
            const std::array<std::int32_t, 2>& coordinates,
            std::size_t layerCount)
    {
        SoulCairnRuntimeInitializationContext context{};
        context.landscapeKey = landscapeKey;
        context.worldspaceKey = worldspaceKey;
        context.cellKey = cellKey;
        context.rawLandscapeFormId = landscapeRecord.formId;
        context.rawWorldspaceFormId = worldspace.record.formId;
        context.rawCellFormId = cell.record.formId;
        context.landscapeFlags = landscapeRecord.flags;
        context.cellCoordinates = coordinates;
        context.layerCount = layerCount;
        context.landscapeSource = SoulCairnSourceProvenance{
            NormalizePluginName(landscapeSourcePlugin),
            landscapePluginIndex,
            landscapeRecordIndex,
        };
        context.worldspaceSource = worldspace.source;
        context.cellSource = cell.source;
        if (worldspace.record.landDefaults) {
            context.hasWorldspaceLandDefaults = true;
            context.worldspaceLandHeightBits = std::bit_cast<std::uint32_t>(
                worldspace.record.landDefaults->landHeight);
        }
        if (worldspace.record.parent) {
            context.hasWorldspaceParent = true;
            context.rawWorldspaceParentFormId =
                worldspace.record.parent->worldspaceFormId;
            context.worldspaceParentFlags =
                worldspace.record.parent->flags;
        }
        context.resolvedWorldspaceParent = worldspace.resolvedParent;
        if (!IsConfirmedSoulCairnRuntimeInitializationContext(context)) {
            return std::nullopt;
        }
        return context;
    }

    bool CompileRun::PlanCells()
    {
        soulCairnInitializationContexts.reserve(
            kMaxSoulCairnInitializationContexts);
        jobs.reserve(cellDefinitions.size());
        phases.Mark("plan-cells");
        const auto planningStarted = std::chrono::steady_clock::now();
        double slowestLandSeconds = -1.0;
        std::size_t slowestLand = 0;
        for (std::size_t position = 0; position < winners.size(); ++position) {
            const auto& winner = winners[position];
            const auto& input = inputs[winner.pluginIndex];
            const auto& record = input.snapshot.Index().records[winner.recordIndex];
            if (!winner.deleted && record.type == kLandscape && LandNeeded(winner)) {
                const SlowestTimer landTimer{ slowestLandSeconds, slowestLand, position };
                if (!PlanLandscape(winner)) {
                    return false;
                }
            }
            if ((position + 1) % 4096 == 0 || position + 1 == winners.size()) {
                Emit(
                    "\"event\":\"progress\",\"stage\":\"plan\","
                    "\"completed\":" + std::to_string(position + 1) +
                    ",\"total\":" + std::to_string(winners.size()) +
                    ",\"cells_discovered\":" + std::to_string(jobs.size()) +
                    ",\"eta_seconds\":null");
            }
        }

        {
            auto& detail = phases.details["plan-cells"];
            detail.items = landscapeCount;
            if (slowestLandSeconds >= 0.0) {
                const auto& winner = winners[slowestLand];
                const auto& input = inputs[winner.pluginIndex];
                char formId[16];
                std::snprintf(formId, sizeof formId, "%08X",
                    input.snapshot.Index().records[winner.recordIndex].formId);
                detail.slowest = "LAND " + std::string(formId) + " in " +
                    input.path.filename().string();
                detail.slowestSeconds = slowestLandSeconds;
            }
            detail.parts.emplace_back("landscape records", SecondsSince(planningStarted));
        }
        return true;
    }

    // ID 20483: follow the parent while it exists and PNAM bit 0x1
    // (kUseLandData) is set, then read that WRLD's DNAM land height. A missing
    // DNAM or an unresolved chain is reported, not defaulted.
    std::optional<float> CompileRun::DefaultLandHeight(const FormKey& start) const
    {
        auto current = MakeKey(start);
        for (std::size_t depth = 0; depth <= worldspaceDefinitions.size();
             ++depth) {
            const auto found = worldspaceDefinitions.find(current);
            if (found == worldspaceDefinitions.end()) {
                return std::nullopt;
            }
            const auto& record = found->second.record;
            if (record.parent && (record.parent->flags & 0x1u) != 0u) {
                if (!found->second.resolvedParent) {
                    return std::nullopt;
                }
                current = MakeKey(*found->second.resolvedParent);
                continue;
            }
            if (!record.landDefaults) {
                return std::nullopt;
            }
            return record.landDefaults->landHeight;
        }
        return std::nullopt;
    }

    // A LAND no cell can be made from. The build goes on without that cell.
    void CompileRun::ReportBadLandscape(
        const ResolvedRecord& winner,
        std::string_view status,
        std::string_view error,
        const std::optional<FormKey>& cell) const
    {
        const auto& input = inputs[winner.pluginIndex];
        Emit(
            "\"event\":\"landscape-failure\",\"landscape\":" +
            JsonString(FormKeyText(winner.key)) +
            ",\"cell\":" + JsonFormKey(cell) +
            ",\"plugin\":" + JsonString(input.snapshot.Header().name) +
            ",\"path\":" + JsonString(input.path.string()) +
            ",\"status\":" + JsonString(status) +
            ",\"error\":" + JsonString(error));
    }

    // Whether a worldspace to build uses this LAND.
    bool CompileRun::LandNeeded(const ResolvedRecord& winner) const
    {
        if (!landWorlds) {
            return true;
        }
        const auto& record = inputs[winner.pluginIndex].snapshot.Index()
            .records[winner.recordIndex];
        const auto world = resolver.ResolveReference(
            winner.pluginIndex,
            record.worldspaceFormId,
            OutOfRangeMasterPolicy::resolveToSource);
        // PlanLandscape reports a LAND whose world is not known.
        return !world || !world.value || landWorlds->contains(MakeKey(*world.value));
    }

    bool CompileRun::PlanLandscape(const ResolvedRecord& winner)
    {
        const auto& input = inputs[winner.pluginIndex];
        const auto& record = input.snapshot.Index().records[winner.recordIndex];
        ++landscapeCount;
        const auto payload = ReadRecordPayload(input.snapshot.Bytes(), record);
        if (!payload) {
            ReportBadLandscape(winner, "unreadable-land", payload.error);
            return true;
        }
        auto landscape = DecodeLandscapeRecord(
            payload.bytes,
            record);
        if (!landscape) {
            ReportBadLandscape(winner, "unreadable-land", landscape.error);
            return true;
        }
        const auto effectiveTextures =
            BuildEffectiveLandscapeTextureLayout(landscape.value);
        if (!effectiveTextures) {
            ReportBadLandscape(winner, "unreadable-land", effectiveTextures.error);
            return true;
        }
        const auto alphaPlane =
            ExpandLandscapeAlphaPlane(landscape.value);
        if (!alphaPlane) {
            ReportBadLandscape(winner, "unreadable-land", alphaPlane.error);
            return true;
        }
        const auto worldspace = resolver.ResolveReference(
            winner.pluginIndex,
            landscape.value.worldspaceFormId,
            OutOfRangeMasterPolicy::resolveToSource);
        const auto cell = resolver.ResolveReference(
            winner.pluginIndex,
            landscape.value.cellFormId,
            OutOfRangeMasterPolicy::resolveToSource);
        if (!worldspace || !cell) {
            ReportBadLandscape(winner, "missing-context-reference",
                "failed to resolve the LAND's WRLD or CELL reference");
            return true;
        }
        if (!worldspace.value || !cell.value) {
            ++missingContextReferences;
            ReportBadLandscape(winner, "missing-context-reference",
                "winning LAND has an unresolved WRLD or CELL reference");
            return true;
        }
        CellJob job{};
        if (!ResolveTextureLinks(winner, effectiveTextures.value, job)) {
            return true;  // reported; only this cell is lost
        }
        const auto cellDefinition = cellDefinitions.find(MakeKey(*cell.value));
        if (cellDefinition == cellDefinitions.end() ||
            !cellDefinition->second.record.coordinates) {
            ++missingCellCoordinates;
            ReportBadLandscape(winner, "missing-cell-coordinates",
                "winning LAND CELL has no usable XCLC coordinates", *cell.value);
            return true;
        }
        const auto& cellRecord = cellDefinition->second.record;
        job.worldspace = *worldspace.value;
        job.cell = *cell.value;
        job.landscape = winner.key;
        job.winningPluginIndex = winner.pluginIndex;
        job.winningRecordIndex = winner.recordIndex;
        job.coordinates = *cellRecord.coordinates;
        if (!SelectAnchorLinks(winner, alphaPlane.value, job)) {
            return true;  // reported; only this cell is lost
        }
        const auto worldspaceDefinition =
            worldspaceDefinitions.find(MakeKey(*worldspace.value));
        if (worldspaceDefinition != worldspaceDefinitions.end()) {
            const auto& world = worldspaceDefinition->second;
            job.worldspaceEditorId = world.record.editorId;
            job.rawWorldspaceFlags = world.record.flags;
            if (world.record.landDefaults) {
                job.worldspaceDefaultWaterHeight =
                    world.record.landDefaults->waterHeight;
            }
            if (world.record.parent) {
                job.rawWorldspaceParentFormId =
                    world.record.parent->worldspaceFormId;
                job.rawWorldspaceParentFlags = world.record.parent->flags;
            }
            job.resolvedWorldspaceParent = world.resolvedParent;
            InitializeSoulCairn(
                world, cellDefinition->second, landscape.value, job);
        }
        InitializeMissingHeights(landscape.value, job);

        std::optional<std::size_t> worldspaceIndex;
        const auto indexedWorldspace = worldspaceNodeIndexes.find(
            MakeKey(*worldspace.value));
        if (indexedWorldspace != worldspaceNodeIndexes.end()) {
            worldspaceIndex = indexedWorldspace->second;
        }
        job.cellFlags = cellRecord.flags;
        job.cellWaterLevel = cellRecord.waterLevel;
        job.waterResolution = ResolveExteriorCellWater(
            cellRecord.flags,
            cellRecord.waterLevel,
            worldspaceWaterNodes,
            worldspaceIndex);
        if (job.waterResolution.sourceWorldspaceIndex &&
            *job.waterResolution.sourceWorldspaceIndex <
                worldspaceNodeKeys.size()) {
            const auto& source = worldspaceNodeKeys[
                *job.waterResolution.sourceWorldspaceIndex];
            job.waterSourceWorldspace = FormKey{ source.first, source.second };
        }
        job.layerCount = landscape.value.layers.size();
        job.hasHeights = landscape.value.heightDeltas.has_value();
        job.hasNormals = landscape.value.normals.has_value();
        job.hasColors = landscape.value.colors.has_value();
        job.overwrittenBaseLayers = effectiveTextures.value.overwrittenBaseLayers;
        job.overwrittenAlphaLayers = effectiveTextures.value.overwrittenAlphaLayers;
        jobs.push_back(std::move(job));
        return true;
    }

    // The grasses of each texture layer the LAND uses.
    bool CompileRun::ResolveTextureLinks(
        const ResolvedRecord& winner,
        const EffectiveLandscapeTextureLayout& textures,
        CellJob& job)
    {
        std::set<Key> unresolvedTextures;
        const auto resolveTexture = [&]
            (const std::optional<LandscapeLayer>& layer,
             std::optional<ResolvedGrassLinks>& destination) {
            if (!layer) {
                return true;
            }
            ++job.effectiveTextureSlots;
            const auto texture = resolver.ResolveReference(
                winner.pluginIndex,
                layer->textureFormId,
                OutOfRangeMasterPolicy::resolveToSource);
            if (!texture) {
                return false;
            }
            if (!texture.value) {
                return true;
            }
            const auto found = textureGrasses.find(MakeKey(*texture.value));
            if (found == textureGrasses.end()) {
                ++job.unresolvedTextureLayers;
                unresolvedTextures.insert(MakeKey(*texture.value));
                return true;
            }
            destination.emplace();
            if (!found->second.empty()) {
                ++job.grassTextureLayers;
                job.grassLinks += found->second.size();
                destination->reserve(found->second.size());
                for (const auto& key : found->second) {
                    destination->push_back(FormKey{ key.first, key.second });
                }
            }
            return true;
        };
        auto& links = job.effectiveGrassLinks;
        bool resolved = true;
        for (std::size_t quadrant = 0;
             quadrant < kLandscapeQuadrantCount;
             ++quadrant) {
            resolved = resolveTexture(
                textures.baseTextures[quadrant],
                links.baseTextures[quadrant]) && resolved;
            for (std::size_t slot = 0;
                 slot < kLandscapeAlphaLayerCount;
                 ++slot) {
                resolved = resolveTexture(
                    textures.alphaTextures[quadrant][slot],
                    links.alphaTextures[quadrant][slot]) && resolved;
            }
        }
        if (!resolved) {
            ReportBadLandscape(
                winner, "unreadable-land", "failed to resolve LAND texture layer");
            return false;
        }
        for (const auto& [plugin, localId] : unresolvedTextures) {
            job.unresolvedTextureKeys.push_back(FormKey{ plugin, localId });
        }
        return true;
    }

    // What each grass anchor of the cell selects, summed for the report.
    bool CompileRun::SelectAnchorLinks(
        const ResolvedRecord& winner,
        const std::array<std::uint8_t, kLandscapeAlphaPlaneSize>& alphaPlane,
        CellJob& job)
    {
        const auto anchors = BuildGrassPatchAnchors(job.coordinates, 1, 128);
        if (!anchors) {
            ReportBadLandscape(
                winner, "unreadable-land", "failed to construct the grass anchors");
            return false;
        }
        job.grassAnchors = anchors->size();
        std::set<Key> grassTypes;
        for (const auto& anchor : *anchors) {
            const auto selection = SelectLandscapeGrassLinksForAnchor(
                job.effectiveGrassLinks,
                alphaPlane,
                anchor.quadrant,
                anchor.landscapePosition,
                compileSettings.maxGrassTypesPerTexture);
            if (!selection) {
                ReportBadLandscape(winner, "unreadable-land", selection.error);
                return false;
            }
            const auto& selected = selection.value;
            job.activeAnchorTextureSlots += selected.activeTextureSlots;
            job.inactiveAlphaAnchorTextureSlots +=
                selected.inactiveAlphaTextureSlots;
            job.inactiveAlphaAnchorLinks += selected.inactiveAlphaLinks;
            job.selectedAnchorGrassLinks += selected.parameters.size();
            job.perTextureCappedAnchorLinks += selected.perTextureCappedLinks;
            job.totalCappedAnchorLinks += selected.totalCappedLinks;
            for (const auto& parameter : selected.parameters) {
                grassTypes.insert(MakeKey(parameter.grass));
            }
        }
        job.grassTypes = grassTypes.size();
        return true;
    }

    // The Soul Cairn LANDs without heights that the engine initializes itself.
    void CompileRun::InitializeSoulCairn(
        const WorldspaceDefinition& worldspace,
        const CellDefinition& cell,
        LandscapeRecord& landscape,
        CellJob& job)
    {
        const auto context = BuildSoulCairnInitializationContext(
            job.landscape,
            landscape,
            job.winningPluginIndex,
            job.winningRecordIndex,
            inputs[job.winningPluginIndex].snapshot.Header().name,
            job.worldspace,
            worldspace,
            job.cell,
            cell,
            job.coordinates,
            landscape.layers.size());
        if (!context) {
            return;
        }
        const auto index = StoreSoulCairnInitializationContext(
            soulCairnInitializationContexts, *context);
        if (!index) {
            return;
        }
        if (!ApplyConfirmedSoulCairnRuntimeInitialization(
                landscape, soulCairnInitializationContexts[*index])) {
            soulCairnInitializationContexts.pop_back();
            return;
        }
        job.soulCairnInitializationIndex = *index;
    }

    // Any other LAND without heights lies flat at its worldspace's default
    // land height (ID 18788).
    void CompileRun::InitializeMissingHeights(
        LandscapeRecord& landscape,
        CellJob& job)
    {
        if (job.soulCairnInitializationIndex != kNoSoulCairnInitialization ||
            landscape.heightOffset || landscape.heightDeltas ||
            (landscape.flags & 0x1u) != 0u) {
            return;
        }
        const auto defaultHeight = DefaultLandHeight(job.worldspace);
        if (!defaultHeight ||
            !ApplyMissingHeightLandInitialization(landscape, *defaultHeight)) {
            ++missingHeightLandUnresolved;
            return;
        }
        job.missingHeightLandDefault = *defaultHeight;
        ++missingHeightLandCells;
        auto& world = missingHeightLandByWorld[MakeKey(job.worldspace)];
        ++world.first;
        world.second = *defaultHeight;
    }
}
