#include "ogc/records/LargeReferenceOccurrences.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    constexpr std::uint32_t Type(std::string_view value) noexcept
    {
        return static_cast<std::uint32_t>(value[0]) |
            (static_cast<std::uint32_t>(value[1]) << 8u) |
            (static_cast<std::uint32_t>(value[2]) << 16u) |
            (static_cast<std::uint32_t>(value[3]) << 24u);
    }

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    struct Fixture
    {
        std::array<ogc::PluginHeader, 2> headers{
            ogc::PluginHeader{ "Base.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{
                "Patch.esp",
                ogc::PluginStyle::full,
                { "Base.esm" },
            },
        };
        std::array<ogc::PluginIndex, 2> indexes;
        std::vector<ogc::ResolvedRecord> winners;

        Fixture()
        {
            indexes[0].records = {
                ogc::PluginRecord{ Type("WRLD"), 0x00000100u, 0u },
                ogc::PluginRecord{ Type("REFR"), 0x00000200u, 0u },
                ogc::PluginRecord{ Type("REFR"), 0x00000201u, 0u },
                ogc::PluginRecord{ Type("REFR"), 0x00000202u, 0x20u },
                ogc::PluginRecord{ Type("STAT"), 0x00000203u, 0u },
                ogc::PluginRecord{ Type("WRLD"), 0x00000300u, 0x20u },
                ogc::PluginRecord{ Type("STAT"), 0x00000400u, 0u },
            };
            indexes[1].records = {
                ogc::PluginRecord{ Type("WRLD"), 0x00000100u, 0u },
                ogc::PluginRecord{ Type("REFR"), 0x00000200u, 0u },
            };
            winners = {
                Winner("base.esm", 0x100u, 1u, 0u),
                Winner("base.esm", 0x200u, 1u, 1u),
                Winner("base.esm", 0x201u, 0u, 2u),
                Winner("base.esm", 0x202u, 0u, 3u, true),
                Winner("base.esm", 0x203u, 0u, 4u),
                Winner("base.esm", 0x300u, 0u, 5u, true),
                Winner("base.esm", 0x400u, 0u, 6u),
            };
        }

        static ogc::ResolvedRecord Winner(
            std::string plugin,
            std::uint32_t localId,
            std::size_t pluginIndex,
            std::size_t recordIndex,
            bool deleted = false)
        {
            return ogc::ResolvedRecord{
                ogc::FormKey{ std::move(plugin), localId },
                pluginIndex,
                recordIndex,
                deleted,
            };
        }
    };

    ogc::WorldspaceLargeReferenceEntry Entry(
        std::uint32_t rawFormId,
        std::int16_t x,
        std::int16_t y,
        std::size_t sourceEntryIndex,
        bool duplicateFormId = false,
        bool duplicateExact = false)
    {
        return ogc::WorldspaceLargeReferenceEntry{
            rawFormId,
            { x, y },
            sourceEntryIndex,
            duplicateFormId,
            duplicateExact,
        };
    }

    ogc::WorldspaceLargeReferenceBlock Block(
        std::int16_t x,
        std::int16_t y,
        std::size_t sourceSubrecordIndex,
        std::size_t sourceRnamIndex,
        bool duplicateGrid,
        std::vector<ogc::WorldspaceLargeReferenceEntry> entries)
    {
        ogc::WorldspaceLargeReferenceBlock block;
        block.gridCell = { x, y };
        block.sourceSubrecordIndex = sourceSubrecordIndex;
        block.sourceRnamIndex = sourceRnamIndex;
        block.duplicateGridCell = duplicateGrid;
        block.entries = std::move(entries);
        return block;
    }

    ogc::WorldspaceLargeReferenceDefinition Definition(
        std::uint32_t rawWorldspaceFormId,
        std::size_t sourcePluginIndex,
        std::size_t sourceRecordIndex,
        std::vector<ogc::WorldspaceLargeReferenceBlock> blocks = {})
    {
        ogc::WorldspaceLargeReferenceDefinition definition;
        definition.rawWorldspaceFormId = rawWorldspaceFormId;
        definition.recordFlags = 0x12345678u +
            static_cast<std::uint32_t>(sourceRecordIndex);
        definition.sourcePluginIndex = sourcePluginIndex;
        definition.sourceRecordIndex = sourceRecordIndex;
        definition.blocks = std::move(blocks);
        return definition;
    }

    std::vector<ogc::WorldspaceLargeReferenceDefinition>
        SolitudeLikeDefinitions()
    {
        std::vector<ogc::WorldspaceLargeReferenceDefinition> definitions;
        definitions.push_back(Definition(
            0x00000100u,
            0u,
            0u,
            {
                Block(
                    -14,
                    25,
                    7u,
                    0u,
                    false,
                    {
                        Entry(0x00000200u, -14, 25, 0u),
                        Entry(0x00000201u, -13, 25, 1u),
                        Entry(0x00000202u, -14, 25, 2u),
                        Entry(0x00000203u, -14, 25, 3u),
                        Entry(0x00000299u, -14, 25, 4u),
                        Entry(0u, -14, 25, 5u),
                        Entry(0x01000200u, -14, 25, 6u),
                    }),
                Block(
                    -14,
                    25,
                    9u,
                    1u,
                    true,
                    {
                        Entry(
                            0x00000200u,
                            -14,
                            25,
                            0u,
                            true,
                            true),
                    }),
            }));
        // Patch.esp index zero resolves through its Base.esm master context.
        // The repeated occurrence remains a distinct raw definition row.
        definitions.push_back(Definition(
            0x00000100u,
            1u,
            0u,
            {
                Block(
                    -14,
                    25,
                    4u,
                    0u,
                    false,
                    { Entry(0x00000200u, -14, 25, 0u) }),
            }));
        definitions.push_back(Definition(0x00000300u, 0u, 5u));
        definitions.push_back(Definition(0x00000400u, 0u, 6u));
        definitions.push_back(Definition(0x00000500u, 0u, 99u));
        return definitions;
    }

    void TestOccurrenceInventory()
    {
        Fixture fixture;
        const auto resolver = ogc::FormIdResolver::Create(fixture.headers);
        Require(static_cast<bool>(resolver), "create occurrence resolver");
        const auto winners = ogc::WinningRecordIndex::Create(
            fixture.winners,
            fixture.indexes,
            resolver.value);
        Require(static_cast<bool>(winners), "create bound occurrence winners");
        const auto source = SolitudeLikeDefinitions();
        const auto created = ogc::LargeReferenceOccurrenceIndex::Create(
            source,
            resolver.value,
            winners.value);
        Require(static_cast<bool>(created), "create occurrence inventory");

        const auto definitions = created.value.Definitions();
        const auto blocks = created.value.Blocks();
        const auto occurrences = created.value.Occurrences();
        Require(
            definitions.size() == 5u && blocks.size() == 3u &&
                occurrences.size() == 9u,
            "every definition block and occurrence is preserved");
        Require(
            definitions[0].rawWorldspaceFormId == 0x100u &&
                definitions[0].recordFlags == 0x12345678u &&
                definitions[0].sourcePluginIndex == 0u &&
                definitions[0].sourceRecordIndex == 0u &&
                definitions[0].firstBlockIndex == 0u &&
                definitions[0].blockCount == 2u &&
                definitions[0].firstOccurrenceIndex == 0u &&
                definitions[0].occurrenceCount == 8u,
            "definition provenance and contiguous ranges");
        Require(
            definitions[1].sourcePluginIndex == 1u &&
                definitions[1].firstBlockIndex == 2u &&
                definitions[1].firstOccurrenceIndex == 8u &&
                definitions[1].occurrenceCount == 1u,
            "cross-definition order and source context retained");
        Require(
            definitions[0].worldspace.status ==
                    ogc::LargeReferenceTargetStatus::live &&
                definitions[0].worldspace.WinningRecord() &&
                definitions[1].worldspace.WinningRecord() ==
                    definitions[0].worldspace.WinningRecord(),
            "master and override definitions resolve the same winning world");
        Require(
            definitions[2].worldspace.status ==
                    ogc::LargeReferenceTargetStatus::deleted &&
                definitions[2].worldspace.WinningRecord() &&
                definitions[3].worldspace.status ==
                    ogc::LargeReferenceTargetStatus::invalidType &&
                !definitions[3].worldspace.WinningRecord() &&
                definitions[4].worldspace.status ==
                    ogc::LargeReferenceTargetStatus::missing,
            "deleted invalid-type and missing worldspace statuses");

        Require(
            blocks[0].definitionIndex == 0u &&
                blocks[0].outerCell.x == -14 &&
                blocks[0].outerCell.y == 25 &&
                blocks[0].sourceSubrecordIndex == 7u &&
                blocks[0].sourceRnamIndex == 0u &&
                blocks[0].firstOccurrenceIndex == 0u &&
                blocks[0].occurrenceCount == 7u &&
                !blocks[0].DuplicateGridCell() &&
                blocks[1].DuplicateGridCell(),
            "block order provenance ranges and duplicate flag");
        Require(
            occurrences[0].definitionIndex == 0u &&
                occurrences[0].blockIndex == 0u &&
                occurrences[0].rawReferenceFormId == 0x200u &&
                occurrences[0].sourceEntryIndex == 0u &&
                occurrences[0].outerCell.x == -14 &&
                occurrences[0].containingCell.y == 25 &&
                occurrences[0].reference.status ==
                    ogc::LargeReferenceTargetStatus::live &&
                occurrences[0].reference.WinningRecord(),
            "live occurrence raw fields and compact winner identity");
        Require(
            occurrences[1].FilteredOutCandidate() &&
                occurrences[1].reference.status ==
                    ogc::LargeReferenceTargetStatus::live &&
                occurrences[1].outerCell.x == -14 &&
                occurrences[1].containingCell.x == -13,
            "outer-containing mismatch is marked but retained");
        Require(
            occurrences[2].reference.status ==
                    ogc::LargeReferenceTargetStatus::deleted &&
                occurrences[2].reference.WinningRecord() &&
                occurrences[3].reference.status ==
                    ogc::LargeReferenceTargetStatus::invalidType &&
                !occurrences[3].reference.WinningRecord() &&
                occurrences[4].reference.status ==
                    ogc::LargeReferenceTargetStatus::missing &&
                occurrences[5].reference.status ==
                    ogc::LargeReferenceTargetStatus::invalidFormId &&
                occurrences[6].reference.status ==
                    ogc::LargeReferenceTargetStatus::invalidFormId,
            "deleted invalid missing null and out-of-context statuses");
        Require(
            occurrences[7].DuplicateReferenceFormId() &&
                occurrences[7].DuplicateExactEntry() &&
                !occurrences[7].FilteredOutCandidate() &&
                occurrences[8].definitionIndex == 1u &&
                !occurrences[8].DuplicateReferenceFormId() &&
                occurrences[8].reference.WinningRecord() ==
                    occurrences[0].reference.WinningRecord(),
            "source duplicate flags and cross-definition repetition retained");

        const auto& counters = created.value.Counters();
        Require(
            counters.definitions == 5u && counters.blocks == 3u &&
                counters.occurrences == 9u &&
                counters.liveWorldspaces == 2u &&
                counters.missingWorldspaces == 1u &&
                counters.deletedWorldspaces == 1u &&
                counters.invalidWorldspaceTypes == 1u &&
                counters.invalidWorldspaceFormIds == 0u,
            "worldspace and structural counters");
        Require(
            counters.liveReferences == 4u &&
                counters.missingReferences == 1u &&
                counters.deletedReferences == 1u &&
                counters.invalidReferenceTypes == 1u &&
                counters.invalidReferenceFormIds == 2u &&
                counters.duplicateGridBlocks == 1u &&
                counters.duplicateReferenceFormIds == 1u &&
                counters.duplicateExactEntries == 1u &&
                counters.coordinateMismatchCandidates == 1u,
            "reference classification and source-flag counters");

        const auto storage = created.value.Storage();
        Require(
            storage.definitionRowBytes == 40u &&
                storage.blockRowBytes == 28u &&
                storage.occurrenceRowBytes == 36u &&
                storage.usedDefinitionBytes == 5u * 40u &&
                storage.usedBlockBytes == 3u * 28u &&
                storage.usedOccurrenceBytes == 9u * 36u &&
                storage.logicalUsedBytes ==
                    storage.usedDefinitionBytes + storage.usedBlockBytes +
                        storage.usedOccurrenceBytes +
                        storage.snapshotDescriptorBytes &&
                storage.reservedDefinitionBytes >=
                    storage.usedDefinitionBytes &&
                created.value.SnapshotDescriptor() ==
                    resolver.value.SnapshotDescriptor(),
            "exact compact storage and snapshot metadata");
    }

    void TestSnapshotAndOrdinalValidation()
    {
        Fixture fixture;
        const auto resolver = ogc::FormIdResolver::Create(fixture.headers);
        Require(static_cast<bool>(resolver), "create validation resolver");
        const auto bound = ogc::WinningRecordIndex::Create(
            fixture.winners,
            fixture.indexes,
            resolver.value);
        const auto unbound = ogc::WinningRecordIndex::Create(
            fixture.winners,
            fixture.indexes);
        Require(bound && unbound, "create validation winner indexes");
        const auto definitions = SolitudeLikeDefinitions();
        Require(
            !ogc::LargeReferenceOccurrenceIndex::Create(
                definitions,
                resolver.value,
                unbound.value),
            "reject an unbound winning index");

        const std::array otherHeaders{
            ogc::PluginHeader{ "Other.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{
                "OtherPatch.esp",
                ogc::PluginStyle::full,
                { "Other.esm" },
            },
        };
        const auto otherResolver = ogc::FormIdResolver::Create(otherHeaders);
        Require(
            otherResolver &&
                !ogc::LargeReferenceOccurrenceIndex::Create(
                    definitions,
                    otherResolver.value,
                    bound.value),
            "reject same-sized but different resolver snapshot");

        auto invalidPlugin = definitions;
        invalidPlugin[0].sourcePluginIndex = 2u;
        Require(
            !ogc::LargeReferenceOccurrenceIndex::Create(
                invalidPlugin,
                resolver.value,
                bound.value),
            "reject source plugin ordinal outside resolver");

        if constexpr (
            std::numeric_limits<std::size_t>::max() >
            std::numeric_limits<std::uint32_t>::max()) {
            constexpr auto tooWide = static_cast<std::size_t>(
                std::numeric_limits<std::uint32_t>::max()) + 1u;
            auto invalidRecord = definitions;
            invalidRecord[0].sourceRecordIndex = tooWide;
            Require(
                !ogc::LargeReferenceOccurrenceIndex::Create(
                    invalidRecord,
                    resolver.value,
                    bound.value),
                "reject wide source record ordinal");

            auto invalidSubrecord = definitions;
            invalidSubrecord[0].blocks[0].sourceSubrecordIndex = tooWide;
            Require(
                !ogc::LargeReferenceOccurrenceIndex::Create(
                    invalidSubrecord,
                    resolver.value,
                    bound.value),
                "reject wide source subrecord ordinal");

            auto invalidRnam = definitions;
            invalidRnam[0].blocks[0].sourceRnamIndex = tooWide;
            Require(
                !ogc::LargeReferenceOccurrenceIndex::Create(
                    invalidRnam,
                    resolver.value,
                    bound.value),
                "reject wide source RNAM ordinal");

            auto invalidEntry = definitions;
            invalidEntry[0].blocks[0].entries[0].sourceEntryIndex = tooWide;
            Require(
                !ogc::LargeReferenceOccurrenceIndex::Create(
                    invalidEntry,
                    resolver.value,
                    bound.value),
                "reject wide source entry ordinal");
        }
    }
}

int main()
{
    TestOccurrenceInventory();
    TestSnapshotAndOrdinalValidation();
    std::cout << "large-reference occurrence tests passed\n";
    return EXIT_SUCCESS;
}
