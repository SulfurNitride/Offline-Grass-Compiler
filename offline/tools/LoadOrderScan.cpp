#include "ogc/BaseObjectRecords.h"
#include "ogc/EnableStateGraph.h"
#include "ogc/GrassRecords.h"
#include "ogc/LargeReferenceOccurrences.h"
#include "ogc/LandscapeRecords.h"
#include "ogc/LoadOrder.h"
#include "ogc/PhysicalReferenceIndex.h"
#include "ogc/PlacedReferenceRecords.h"
#include "ogc/PluginScanner.h"
#include "ogc/RecordReader.h"

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    struct PluginInput
    {
        std::filesystem::path path;
        std::vector<std::byte> bytes;
        ogc::PluginIndex index;
        ogc::PluginHeader header;
    };

    bool ReadFile(const std::filesystem::path& path, std::vector<std::byte>& bytes)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        if (!stream) {
            return false;
        }
        const auto end = stream.tellg();
        if (end < 0) {
            return false;
        }
        bytes.resize(static_cast<std::size_t>(end));
        stream.seekg(0, std::ios::beg);
        stream.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        return static_cast<bool>(stream) || bytes.empty();
    }

    std::string_view BaseObjectStatusName(ogc::BaseObjectRecordStatus status)
    {
        using Status = ogc::BaseObjectRecordStatus;
        switch (status) {
        case Status::decodedModel: return "decoded-model";
        case Status::noDeclaredModel: return "no-declared-model";
        case Status::armorWorldModelSchema: return "armor-schema";
        case Status::noModelSchema: return "no-model-schema";
        case Status::compositeActorSchema: return "actor-schema";
        case Status::missingRequiredBounds: return "missing-obnd";
        case Status::malformedBounds: return "malformed-obnd";
        case Status::malformedModel: return "malformed-model";
        case Status::malformedPayload: return "malformed-payload";
        case Status::unsupportedBaseType: return "unsupported-type";
        case Status::missingWinningRecord: return "missing-winner";
        case Status::deletedWinningRecord: return "deleted-winner";
        }
        return "unknown";
    }
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cerr << "usage: offline_load_order_scan <first.esm> [later.esp ...]\n";
        return EXIT_FAILURE;
    }

    std::vector<PluginInput> inputs;
    inputs.reserve(static_cast<std::size_t>(argc - 1));
    for (int argument = 1; argument < argc; ++argument) {
        PluginInput input{};
        input.path = argv[argument];
        if (!ReadFile(input.path, input.bytes)) {
            std::cerr << "could not read " << input.path << '\n';
            return EXIT_FAILURE;
        }
        auto scan = ogc::ScanPlugin(input.bytes);
        if (!scan) {
            std::cerr << input.path << ": scan failed at 0x" << std::hex
                      << scan.errorOffset << std::dec << ": " << scan.error << '\n';
            return EXIT_FAILURE;
        }
        input.index = std::move(scan.index);
        auto header = ogc::DecodePluginHeader(
            input.bytes,
            input.index,
            input.path.filename().string());
        if (!header) {
            std::cerr << input.path << ": " << header.error << '\n';
            return EXIT_FAILURE;
        }
        input.header = std::move(header.value);
        inputs.push_back(std::move(input));
    }

    std::vector<ogc::PluginHeader> headers;
    std::vector<ogc::PluginIndex> indexes;
    headers.reserve(inputs.size());
    indexes.reserve(inputs.size());
    std::size_t sourceRecordCount = 0;
    for (auto& input : inputs) {
        sourceRecordCount += input.index.records.size() - 1;
        headers.push_back(std::move(input.header));
        indexes.push_back(std::move(input.index));
    }
    auto winners = ogc::ResolveWinningRecords(headers, indexes);
    if (!winners) {
        std::cerr << "load-order resolution failed: " << winners.error << '\n';
        return EXIT_FAILURE;
    }
    const auto formIds = ogc::FormIdResolver::Create(headers);
    if (!formIds) {
        std::cerr << "FormID resolver creation failed: " << formIds.error << '\n';
        return EXIT_FAILURE;
    }
    const auto winningIndex =
        ogc::WinningRecordIndex::Create(
            winners.value,
            indexes,
            formIds.value);
    if (!winningIndex) {
        std::cerr << "compact winning index failed: "
                  << winningIndex.error << '\n';
        return EXIT_FAILURE;
    }
    std::vector<std::span<const std::byte>> pluginViews;
    pluginViews.reserve(inputs.size());
    for (const auto& input : inputs) {
        pluginViews.emplace_back(input.bytes);
    }
    std::map<std::uint32_t, std::size_t> winningTypes;
    std::map<std::pair<std::string, std::uint32_t>, std::uint32_t> winnerKeyTypes;
    std::size_t deletedWinningRecords = 0;
    for (const auto& winner : winners.value) {
        const auto& record =
            indexes[winner.pluginIndex].records[winner.recordIndex];
        ++winningTypes[record.type];
        if (winner.deleted) {
            ++deletedWinningRecords;
            continue;
        }
        winnerKeyTypes.emplace(
            std::pair{ winner.key.plugin, winner.key.localId },
            record.type);
    }

    std::size_t resolvedPayloadReferences = 0;
    std::size_t nullPayloadReferences = 0;
    std::size_t danglingPayloadReferences = 0;
    std::size_t payloadTypeMismatches = 0;
    std::map<std::string, std::size_t> danglingByField;
    std::map<std::string, std::size_t> nullByField;
    const auto inspectReference = [&formIds,
                                   &winnerKeyTypes,
                                   &resolvedPayloadReferences,
                                   &nullPayloadReferences,
                                   &danglingPayloadReferences,
                                   &payloadTypeMismatches,
                                   &danglingByField,
                                   &nullByField](
                                      std::size_t sourcePluginIndex,
                                      std::uint32_t rawFormId,
                                      std::optional<std::uint32_t> expectedType,
                                      std::string_view label) {
        const auto resolved = formIds.value.ResolveReference(
            sourcePluginIndex,
            rawFormId);
        if (!resolved) {
            std::cerr << label << ": " << resolved.error << '\n';
            return false;
        }
        if (!resolved.value) {
            ++nullPayloadReferences;
            ++nullByField[std::string(label)];
            return true;
        }
        ++resolvedPayloadReferences;
        const auto found = winnerKeyTypes.find(std::pair{
            resolved.value->plugin,
            resolved.value->localId });
        if (found == winnerKeyTypes.end()) {
            ++danglingPayloadReferences;
            const auto fieldCount = ++danglingByField[std::string(label)];
            if (fieldCount <= 5) {
                std::cout << "dangling-reference field=" << label
                          << " raw=" << std::hex << rawFormId << std::dec
                          << " resolved=" << resolved.value->plugin << ':'
                          << std::hex << resolved.value->localId << std::dec
                          << " source-plugin-index=" << sourcePluginIndex << '\n';
            }
        } else if (expectedType && found->second != *expectedType) {
            ++payloadTypeMismatches;
        }
        return true;
    };

    constexpr std::uint32_t kGrass = 0x53415247u;
    constexpr std::uint32_t kLandscapeTexture = 0x5845544Cu;
    constexpr std::uint32_t kLandscape = 0x444E414Cu;
    constexpr std::uint32_t kWorldspace = 0x444C5257u;
    constexpr std::uint32_t kCell = 0x4C4C4543u;
    for (const auto& winner : winners.value) {
        const auto& input = inputs[winner.pluginIndex];
        const auto& record =
            indexes[winner.pluginIndex].records[winner.recordIndex];
        if (winner.deleted) {
            continue;
        }
        if (record.type != 0x53415247u ||
            (winner.key.localId != 0x48749u &&
             winner.key.localId != 0x173F4u &&
             winner.key.localId != 0xBC025u)) {
            if (record.type == kLandscapeTexture) {
                const auto payload = ogc::ReadRecordPayload(input.bytes, record);
                if (!payload) {
                    std::cerr << input.path << ": " << payload.error << '\n';
                    return EXIT_FAILURE;
                }
                const auto texture = ogc::DecodeLandscapeTextureRecord(
                    payload.bytes,
                    record);
                if (!texture) {
                    std::cerr << input.path << ": " << texture.error << '\n';
                    return EXIT_FAILURE;
                }
                for (const auto grassFormId : texture.value.grasses) {
                    if (!inspectReference(
                            winner.pluginIndex,
                            grassFormId,
                            kGrass,
                            "LTEX GNAM")) {
                        return EXIT_FAILURE;
                    }
                }
            } else if (record.type == kLandscape) {
                const auto payload = ogc::ReadRecordPayload(input.bytes, record);
                if (!payload) {
                    std::cerr << input.path << ": " << payload.error << '\n';
                    return EXIT_FAILURE;
                }
                const auto landscape = ogc::DecodeLandscapeRecord(
                    payload.bytes,
                    record);
                if (!landscape) {
                    std::cerr << input.path << ": " << landscape.error << '\n';
                    return EXIT_FAILURE;
                }
                if (!inspectReference(
                        winner.pluginIndex,
                        landscape.value.worldspaceFormId,
                        kWorldspace,
                        "LAND worldspace") ||
                    !inspectReference(
                        winner.pluginIndex,
                        landscape.value.cellFormId,
                        kCell,
                        "LAND cell")) {
                    return EXIT_FAILURE;
                }
                for (const auto& layer : landscape.value.layers) {
                    if (!inspectReference(
                            winner.pluginIndex,
                            layer.textureFormId,
                            kLandscapeTexture,
                            "LAND BTXT/ATXT")) {
                        return EXIT_FAILURE;
                    }
                }
                for (const auto textureFormId : landscape.value.textureFormIds) {
                    if (!inspectReference(
                            winner.pluginIndex,
                            textureFormId,
                            kLandscapeTexture,
                            "LAND VTEX")) {
                        return EXIT_FAILURE;
                    }
                }
            }
            continue;
        }
        const auto payload = ogc::ReadRecordPayload(input.bytes, record);
        if (!payload) {
            std::cerr << input.path << ": " << payload.error << '\n';
            return EXIT_FAILURE;
        }
        const auto grass = ogc::DecodeGrassRecord(payload.bytes, record);
        if (!grass) {
            std::cerr << input.path << ": " << grass.error << '\n';
            return EXIT_FAILURE;
        }
        std::cout << "winning-grass=" << std::hex << winner.key.localId
                  << std::dec << ':' << winner.key.plugin
                  << " supplied-by=" << headers[winner.pluginIndex].name
                  << " density=" << static_cast<unsigned>(grass.value.data.density)
                  << '\n';
    }

    const auto winningRecordCount = winners.value.size();
    winners.value.clear();
    winners.value.shrink_to_fit();
    const auto placedReferences =
        ogc::BuildWinningPlacedReferenceInventory(
            pluginViews,
            indexes,
            formIds.value,
            winningIndex.value);
    if (!placedReferences) {
        std::cerr << "placed-reference inventory failed: "
                  << placedReferences.error << '\n';
        return EXIT_FAILURE;
    }
    ogc::EnableStateGraphCounters enable{};
    ogc::PhysicalReferenceIndexCounters physical{};
    ogc::PhysicalReferenceIndexStorage physicalStorage{};
    auto physicalGlobalBlockers = ogc::PhysicalReferenceBlocker::none;
    {
        const auto enableState = ogc::EnableStateAuthoringGraph::Create(
            placedReferences.value,
            winningIndex.value);
        if (!enableState) {
            std::cerr << "enable-state authoring graph failed: "
                      << enableState.error << '\n';
            return EXIT_FAILURE;
        }
        const auto physicalReferences = ogc::PhysicalReferenceIndex::Create(
            pluginViews,
            indexes,
            formIds.value,
            winningIndex.value,
            placedReferences.value,
            &enableState.value);
        if (!physicalReferences) {
            std::cerr << "physical-reference index failed: "
                      << physicalReferences.error << '\n';
            return EXIT_FAILURE;
        }
        enable = enableState.value.Counters();
        physical = physicalReferences.value.Counters();
        physicalStorage = physicalReferences.value.Storage();
        physicalGlobalBlockers =
            physicalReferences.value.GlobalBlockers();
    }

    ogc::LargeReferenceOccurrenceCounters large{};
    ogc::LargeReferenceOccurrenceStorage largeStorage{};
    {
        std::vector<ogc::WorldspaceLargeReferenceDefinition>
            largeReferenceDefinitions;
        for (std::size_t pluginIndex = 0u;
             pluginIndex < indexes.size(); ++pluginIndex) {
            for (std::size_t recordIndex = 0u;
                 recordIndex < indexes[pluginIndex].records.size();
                 ++recordIndex) {
                const auto& record = indexes[pluginIndex].records[recordIndex];
                if (record.type != kWorldspace) {
                    continue;
                }
                const auto payload = ogc::ReadRecordPayload(
                    pluginViews[pluginIndex],
                    record);
                if (!payload) {
                    std::cerr << inputs[pluginIndex].path
                              << ": WRLD source record " << recordIndex
                              << " payload failed: " << payload.error << '\n';
                    return EXIT_FAILURE;
                }
                auto definition =
                    ogc::DecodeWorldspaceLargeReferenceDefinition(
                        payload.bytes,
                        record,
                        pluginIndex,
                        recordIndex);
                if (!definition) {
                    std::cerr << inputs[pluginIndex].path
                              << ": WRLD source record " << recordIndex
                              << " RNAM decode failed: " << definition.error
                              << '\n';
                    return EXIT_FAILURE;
                }
                largeReferenceDefinitions.push_back(
                    std::move(definition.value));
            }
        }
        const auto largeReferences =
            ogc::LargeReferenceOccurrenceIndex::Create(
                largeReferenceDefinitions,
                formIds.value,
                winningIndex.value);
        if (!largeReferences) {
            std::cerr << "large-reference occurrence index failed: "
                      << largeReferences.error << '\n';
            return EXIT_FAILURE;
        }
        large = largeReferences.value.Counters();
        largeStorage = largeReferences.value.Storage();
    }

    const auto baseObjects = ogc::BuildWinningBaseObjectInventory(
        pluginViews,
        indexes,
        winningIndex.value,
        placedReferences.value);
    if (!baseObjects) {
        std::cerr << "base-object inventory failed: "
                  << baseObjects.error << '\n';
        return EXIT_FAILURE;
    }

    std::cout << "plugins=" << inputs.size()
              << " source-records=" << sourceRecordCount
              << " winning-records=" << winningRecordCount
              << " deleted-winners=" << deletedWinningRecords
              << " overridden-records=" << sourceRecordCount - winningRecordCount
              << '\n';
    const auto compactStorage = winningIndex.value.Storage();
    std::cout << "winning-index-entries=" << compactStorage.entryCount
              << " winning-index-plugins=" << compactStorage.pluginNameCount
              << " winning-index-row-bytes=" << compactStorage.packedEntryBytes
              << " winning-index-owned-bytes="
              << compactStorage.estimatedOwnedBytes << '\n';
    std::cout << "resolved-payload-references=" << resolvedPayloadReferences
              << " null-payload-references=" << nullPayloadReferences
              << " dangling-payload-references=" << danglingPayloadReferences
              << " payload-type-mismatches=" << payloadTypeMismatches
              << '\n';
    const auto& placed = placedReferences.value.counters;
    std::cout << "winning-refr=" << placed.winningObjects
              << " winning-achr=" << placed.winningNpcs
              << " placed-decoded=" << placed.decoded
              << " placed-deleted=" << placed.deleted
              << " placed-missing-required=" << placed.missingRequiredData
              << " placed-malformed-payload=" << placed.malformedPayloads
              << " placed-malformed-record=" << placed.malformedRecords
              << " placed-unresolved=" << placed.unresolvedReferences
              << " placed-missing-base=" << placed.missingBaseRecords
              << " placed-deleted-base=" << placed.deletedBaseRecords
              << " placed-invalid-base-type=" << placed.invalidBaseTypes
              << '\n';
    std::cout << "placed-persistent=" << placed.persistentFlags
              << " placed-initially-disabled="
              << placed.initiallyDisabledFlags
              << " placed-group8=" << placed.persistentChildGroups
              << " placed-group9=" << placed.temporaryChildGroups
              << " placed-group10=" << placed.visibleDistantChildGroups
              << " placed-missing-group=" << placed.missingChildGroups
              << " placed-xesp=" << placed.enableParents
              << " placed-xown=" << placed.gameplayOwners
              << '\n';
    std::cout << "enable-input=" << enable.inputEntries
              << " enable-nodes=" << enable.activeDecodedNodes
              << " enable-skipped=" << enable.skippedNonDecodedEntries
              << " enable-root-clear=" << enable.noParentInitiallyEnabled
              << " enable-root-disabled=" << enable.noParentInitiallyDisabled
              << " enable-relations=" << enable.parentRelations
              << " enable-opposite=" << enable.oppositeRelations
              << " enable-pop-in=" << enable.popInRelations
              << " enable-unknown-flags=" << enable.unknownFlagRelations
              << " enable-nonzero-trailing=" << enable.nonzeroTrailingRelations
              << '\n';
    std::cout << "enable-parent-nodes=" << enable.graphNodeParents
              << " enable-parent-external=" << enable.externalPlacedParents
              << " enable-parent-missing=" << enable.missingParents
              << " enable-parent-deleted=" << enable.deletedParents
              << " enable-parent-invalid=" << enable.invalidParentTypes
              << " enable-parent-unavailable="
              << enable.unavailablePlacedParents
              << " enable-cycle-components=" << enable.cycleComponents
              << " enable-cycle-nodes=" << enable.cycleNodes
              << " enable-leading-to-cycle=" << enable.nodesLeadingToCycles
              << '\n';
    std::cout << "physical-winning-cells=" << physical.winningCells
              << " physical-cell-buckets=" << physical.cellBuckets
              << " physical-interior=" << physical.interiorCells
              << " physical-exterior=" << physical.exteriorCells
              << " physical-malformed=" << physical.malformedCells
              << " physical-ambiguous=" << physical.ambiguousCoordinateCells
              << " physical-blocked-cells=" << physical.blockedCells
              << " physical-incomplete-cells="
              << physical.incompleteDirectCells
              << " physical-persistent-unknown-cells="
              << physical.persistentAttachmentUnknownCells
              << " physical-distant-unknown-cells="
              << physical.visibleDistantAttachmentUnknownCells
              << " physical-enable-unknown-cells="
              << physical.enableStateRuntimeUnknownCells
              << " physical-rnam-unknown="
              << physical.largeReferenceUnknownCells
              << '\n';
    std::cout << "physical-reference-input="
              << physical.inputReferenceEntries
              << " physical-decoded=" << physical.decodedReferences
              << " physical-indexed=" << physical.indexedDirectReferences
              << " physical-deleted=" << physical.deletedReferencesExcluded
              << " physical-local-incomplete="
              << physical.localizedNonDecodedReferences
              << " physical-global-incomplete="
              << physical.globalNonDecodedReferences
              << " physical-decoded-rejected="
              << physical.decodedReferencesRejected
              << " physical-group8=" << physical.persistentChildReferences
              << " physical-group9=" << physical.temporaryChildReferences
              << " physical-group10="
              << physical.visibleDistantChildReferences
              << " physical-xesp=" << physical.enableParentReferences
              << " physical-initially-disabled="
              << physical.initiallyDisabledReferences
              << '\n';
    std::cout << "physical-global-blockers="
              << static_cast<std::uint32_t>(
                     physicalGlobalBlockers)
              << " physical-storage-buckets=" << physicalStorage.bucketCount
              << " physical-storage-rows="
              << physicalStorage.referenceRowCount
              << " physical-bucket-bytes=" << physicalStorage.bucketBytes
              << " physical-row-bytes=" << physicalStorage.referenceRowBytes
              << " physical-bucket-storage="
              << physicalStorage.bucketStorageBytes
              << " physical-reference-storage="
              << physicalStorage.referenceStorageBytes
              << " physical-dense-storage="
              << physicalStorage.denseLookupStorageBytes
              << " physical-owned-bytes="
              << physicalStorage.estimatedOwnedBytes
              << '\n';
    std::cout << "large-reference-definitions=" << large.definitions
              << " large-reference-blocks=" << large.blocks
              << " large-reference-occurrences=" << large.occurrences
              << " large-world-live=" << large.liveWorldspaces
              << " large-world-missing=" << large.missingWorldspaces
              << " large-world-deleted=" << large.deletedWorldspaces
              << " large-world-invalid-type=" << large.invalidWorldspaceTypes
              << " large-world-invalid-formid="
              << large.invalidWorldspaceFormIds
              << '\n';
    std::cout << "large-reference-live=" << large.liveReferences
              << " large-reference-missing=" << large.missingReferences
              << " large-reference-deleted=" << large.deletedReferences
              << " large-reference-invalid-type="
              << large.invalidReferenceTypes
              << " large-reference-invalid-formid="
              << large.invalidReferenceFormIds
              << " large-duplicate-grids=" << large.duplicateGridBlocks
              << " large-duplicate-formids="
              << large.duplicateReferenceFormIds
              << " large-duplicate-exact=" << large.duplicateExactEntries
              << " large-coordinate-mismatches="
              << large.coordinateMismatchCandidates
              << '\n';
    std::cout << "large-definition-row-bytes="
              << largeStorage.definitionRowBytes
              << " large-block-row-bytes=" << largeStorage.blockRowBytes
              << " large-occurrence-row-bytes="
              << largeStorage.occurrenceRowBytes
              << " large-definition-used-bytes="
              << largeStorage.usedDefinitionBytes
              << " large-block-used-bytes=" << largeStorage.usedBlockBytes
              << " large-occurrence-used-bytes="
              << largeStorage.usedOccurrenceBytes
              << " large-definition-reserved-bytes="
              << largeStorage.reservedDefinitionBytes
              << " large-block-reserved-bytes="
              << largeStorage.reservedBlockBytes
              << " large-occurrence-reserved-bytes="
              << largeStorage.reservedOccurrenceBytes
              << " large-snapshot-bytes="
              << largeStorage.snapshotDescriptorBytes
              << " large-logical-used-bytes="
              << largeStorage.logicalUsedBytes
              << '\n';
    const auto& base = baseObjects.value.counters;
    std::cout << "base-object-requests=" << base.requestedReferences
              << " base-object-skipped=" << base.skippedReferenceEntries
              << " unique-bases=" << base.uniqueBases
              << " base-models=" << base.decodedModels
              << " base-no-model=" << base.noDeclaredModels
              << " base-armor-schema=" << base.armorWorldModelSchemas
              << " base-no-model-schema=" << base.noModelSchemas
              << " base-actor-schema=" << base.compositeActorSchemas
              << " base-missing-obnd=" << base.missingRequiredBounds
              << " base-malformed-obnd=" << base.malformedBounds
              << " base-malformed-model=" << base.malformedModels
              << " base-malformed-payload=" << base.malformedPayloads
              << " base-unsupported=" << base.unsupportedBaseTypes
              << " base-missing-winner=" << base.missingWinningRecords
              << " base-deleted-winner=" << base.deletedWinningRecords
              << '\n';
    for (const auto& entry : baseObjects.value.entries) {
        if (entry.error.empty()) {
            continue;
        }
        std::cout << "base-object-diagnostic=" << entry.key.plugin << ':'
                  << std::hex << entry.key.localId << std::dec
                  << " status=" << BaseObjectStatusName(entry.status)
                  << " supplied-by=";
        if (entry.pluginIndex && *entry.pluginIndex < headers.size()) {
            std::cout << headers[*entry.pluginIndex].name;
        } else {
            std::cout << "none";
        }
        std::cout << " references=" << entry.referenceCount
                  << " first-reference=";
        if (entry.firstReferenceEntry < placedReferences.value.entries.size()) {
            const auto& reference = placedReferences.value.entries[
                entry.firstReferenceEntry];
            std::cout << reference.key.plugin << ':' << std::hex
                      << reference.key.localId << std::dec;
        } else {
            std::cout << "invalid-index";
        }
        std::cout << " error=" << entry.error << '\n';
    }
    for (const auto& [field, count] : danglingByField) {
        std::cout << "dangling-by-field=" << field << ':' << count << '\n';
    }
    for (const auto& [field, count] : nullByField) {
        std::cout << "null-by-field=" << field << ':' << count << '\n';
    }
    for (const auto& [type, count] : winningTypes) {
        std::cout << ogc::FourCC(type) << '=' << count << '\n';
    }
    return EXIT_SUCCESS;
}
