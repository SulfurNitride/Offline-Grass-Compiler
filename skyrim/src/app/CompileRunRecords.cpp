#include "CompileRun.h"

#include "Events.h"

#include "ogc/cgid/GrassGeometryCatalog.h"
#include "ogc/nif/NifGeometry.h"
#include "ogc/records/RecordReader.h"

#include <utility>

namespace ogc
{
    bool CompileRun::IndexWorldspaces()
    {
        for (const auto& winner : winners) {
            const auto& input = inputs[winner.pluginIndex];
            const auto& record = input.snapshot.Index().records[winner.recordIndex];
            if (winner.deleted || record.type != kWorldspace) {
                continue;
            }
            const auto payload = ReadRecordPayload(input.snapshot.Bytes(), record);
            if (!payload) {
                EmitError(input.path.string() + ": " + payload.error);
                return false;
            }
            const auto worldspace = DecodeWorldspaceRecord(
                payload.bytes,
                record);
            if (!worldspace) {
                EmitError(input.path.string() + ": " + worldspace.error);
                return false;
            }
            WorldspaceDefinition definition{};
            if (worldspace.value.parent) {
                const auto parent = resolver.ResolveReference(
                    winner.pluginIndex,
                    worldspace.value.parent->worldspaceFormId,
                    OutOfRangeMasterPolicy::resolveToSource);
                if (!parent && worldspace.value.parent->flags == 0) {
                    // A parent the world inherits nothing from (PNAM flags 0)
                    // cannot change its land, water or grass. Report the broken
                    // link and keep the world without a parent. Seen in
                    // Gray Fox Cowl.esm (mannyGFL, WNAM 03200000 with two masters).
                    Emit(
                        "\"event\":\"worldspace-parent-unresolved\",\"plugin\":" +
                        JsonString(input.snapshot.Header().name) +
                        ",\"worldspace\":" + JsonString(FormKeyText(winner.key)) +
                        ",\"editor_id\":" + JsonString(worldspace.value.editorId) +
                        ",\"raw_parent_form_id\":" +
                        std::to_string(worldspace.value.parent->worldspaceFormId) +
                        ",\"parent_flags\":0,\"policy\":\"ignored-no-inherited-data\"");
                }
                else if (!parent) {
                    EmitError(
                        input.path.string() +
                        ": failed to resolve WRLD WNAM parent FormID");
                    return false;
                }
                else {
                    definition.resolvedParent = std::move(parent.value);
                }
            }
            definition.record = std::move(worldspace.value);
            definition.source = SoulCairnSourceProvenance{
                NormalizePluginName(input.snapshot.Header().name),
                winner.pluginIndex,
                winner.recordIndex,
            };
            worldspaceDefinitions.insert_or_assign(
                MakeKey(winner.key), std::move(definition));
        }
        return true;
    }

    // True when no grass is placed for this model; reported either way.
    bool CompileRun::SkipGrassModel(
        const FormKey& formKey,
        const std::string& model) const
    {
        bool modelMissing = false;
        // Only a model that resolves cleanly to "not found" is
        // skipped; invalid paths and read errors still fail below.
        const auto normalized =
            NormalizeGrassModelVirtualPath(model);
        if (normalized) {
            const auto asset = ResolveGrassModelAsset(
                normalized.path,
                assetSources.sources);
            if (asset.status == AssetReadStatus::notFound) {
                modelMissing = true;
                Emit(
                    "\"event\":\"missing-grass-model\",\"grass\":" +
                    JsonString(FormKeyText(formKey)) +
                    ",\"model_path\":" +
                    JsonString(normalized.path) +
                    ",\"policy\":\"skip-parameter\""
                    ",\"evidence\":\"engine-tested\"");
            } else if (asset.status == AssetReadStatus::found &&
                cli.skipUnreadableGrassModels) {
                // A model the compiler cannot decode is skipped like
                // a missing one when asked. That the engine also
                // skips a NIF it cannot load is an inference, so the
                // event says so.
                const auto geometry =
                    DecodeSseGrassNifGeometry(asset.bytes);
                if (!geometry) {
                    modelMissing = true;
                    std::string source = asset.provenance.sourceName;
                    for (const auto& specification : assetSources.specifications) {
                        if (specification.sourceName == asset.provenance.sourceName) {
                            source = specification.path.string();
                        }
                    }
                    Emit(
                        "\"event\":\"unreadable-grass-model\",\"grass\":" +
                        JsonString(FormKeyText(formKey)) +
                        ",\"model_path\":" +
                        JsonString(normalized.path) +
                        ",\"source\":" + JsonString(source) +
                        ",\"bytes\":" + std::to_string(asset.bytes.size()) +
                        ",\"error\":" + JsonString(geometry.error) +
                        ",\"policy\":\"skip-parameter\""
                        ",\"evidence\":\"inference\"");
                }
            }
        }
        return modelMissing;
    }

    bool CompileRun::IndexGrasses()
    {
        for (const auto& winner : winners) {
            const auto& input = inputs[winner.pluginIndex];
            const auto& record = input.snapshot.Index().records[winner.recordIndex];
            if (!winner.deleted && record.type == kGrass) {
                const auto payload = ReadRecordPayload(input.snapshot.Bytes(), record);
                if (!payload) {
                    EmitError(input.path.string() + ": " + payload.error);
                    return false;
                }
                const auto grass = DecodeGrassRecord(payload.bytes, record);
                if (!grass) {
                    EmitError(input.path.string() + ": " + grass.error);
                    return false;
                }
                grassDefinitions.insert_or_assign(
                    MakeKey(winner.key), std::move(grass.value));
            }
        }

        baseLandGrassDefinitions.reserve(grassDefinitions.size());
        for (const auto& [key, grass] : grassDefinitions) {
            const FormKey formKey{ key.first, key.second };
            const auto runtimeFormId =
                resolver.EncodeRuntimeFormId(formKey);
            if (!runtimeFormId) {
                EmitError(
                    "failed to encode GRAS runtime FormID for " +
                    FormKeyText(formKey) + ": " + runtimeFormId.error);
                return false;
            }
            const bool modelMissing = !cli.listWorldspaces &&
                SkipGrassModel(formKey, grass.model);
            baseLandGrassDefinitions.push_back(
                BaseLandGrassDefinition{
                    formKey,
                    &grass,
                    runtimeFormId.value,
                    modelMissing,
                });
        }

        return true;
    }

    void CompileRun::IndexWorldspaceWater()
    {
        worldspaceNodeKeys.reserve(worldspaceDefinitions.size());
        worldspaceWaterNodes.reserve(worldspaceDefinitions.size());
        for (const auto& [key, definition] : worldspaceDefinitions) {
            const auto index = worldspaceNodeKeys.size();
            worldspaceNodeKeys.push_back(key);
            worldspaceNodeIndexes.emplace(key, index);
            worldspaceWaterNodes.push_back(WorldspaceWaterNode{
                definition.record.landDefaults ?
                    std::optional<float>(
                        definition.record.landDefaults->waterHeight) :
                    std::nullopt,
                {},
                definition.record.parent ? definition.record.parent->flags :
                                           std::uint16_t{ 0 },
                definition.record.parent.has_value(),
            });
        }
        for (std::size_t index = 0; index < worldspaceNodeKeys.size(); ++index) {
            const auto& definition = worldspaceDefinitions.at(
                worldspaceNodeKeys[index]);
            if (!definition.resolvedParent) {
                continue;
            }
            const auto parent = worldspaceNodeIndexes.find(
                MakeKey(*definition.resolvedParent));
            if (parent != worldspaceNodeIndexes.end()) {
                worldspaceWaterNodes[index].parentIndex = parent->second;
            }
        }
    }

    bool CompileRun::IndexLandscapeTextures()
    {
        for (const auto& winner : winners) {
            const auto& input = inputs[winner.pluginIndex];
            const auto& record = input.snapshot.Index().records[winner.recordIndex];
            if (winner.deleted || record.type != kLandscapeTexture) {
                continue;
            }
            const auto payload = ReadRecordPayload(input.snapshot.Bytes(), record);
            if (!payload) {
                EmitError(input.path.string() + ": " + payload.error);
                return false;
            }
            const auto texture = DecodeLandscapeTextureRecord(
                payload.bytes,
                record);
            if (!texture) {
                EmitError(input.path.string() + ": " + texture.error);
                return false;
            }
            auto& resolvedGrasses = textureGrasses[MakeKey(winner.key)];
            for (const auto rawGrass : texture.value.grasses) {
                const auto grass = resolver.ResolveReference(
                    winner.pluginIndex,
                    rawGrass,
                    OutOfRangeMasterPolicy::resolveToSource);
                if (!grass) {
                    EmitError(input.path.string() + ": failed to resolve LTEX GNAM: " +
                        grass.error);
                    return false;
                }
                if (!grass.value ||
                    !grassDefinitions.contains(MakeKey(*grass.value))) {
                    ++unresolvedGrassLinks;
                    continue;
                }
                resolvedGrasses.push_back(MakeKey(*grass.value));
            }
        }

        return true;
    }

    bool CompileRun::IndexCells()
    {
        for (const auto& winner : winners) {
            const auto& input = inputs[winner.pluginIndex];
            const auto& record = input.snapshot.Index().records[winner.recordIndex];
            if (winner.deleted || record.type != kCell) {
                continue;
            }
            const auto payload = ReadRecordPayload(input.snapshot.Bytes(), record);
            if (!payload) {
                EmitError(input.path.string() + ": " + payload.error);
                return false;
            }
            const auto cell = DecodeCellRecord(payload.bytes, record);
            if (!cell) {
                EmitError(input.path.string() + ": " + cell.error);
                return false;
            }
            if (cell.value.coordinates) {
                cellDefinitions.insert_or_assign(
                    MakeKey(winner.key),
                    CellDefinition{
                        std::move(cell.value),
                        SoulCairnSourceProvenance{
                            NormalizePluginName(input.snapshot.Header().name),
                            winner.pluginIndex,
                            winner.recordIndex,
                        },
                    });
            }
        }

        return true;
    }
}
