#include "ogc/records/LargeReferenceOccurrences.h"

#include <limits>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t RecordType(
            char first,
            char second,
            char third,
            char fourth) noexcept
        {
            return static_cast<std::uint32_t>(first) |
                (static_cast<std::uint32_t>(second) << 8u) |
                (static_cast<std::uint32_t>(third) << 16u) |
                (static_cast<std::uint32_t>(fourth) << 24u);
        }

        constexpr std::uint32_t kWorldspace =
            RecordType('W', 'R', 'L', 'D');
        constexpr std::uint32_t kPlacedReference =
            RecordType('R', 'E', 'F', 'R');
        constexpr auto kCompactLimit =
            static_cast<std::size_t>(
                std::numeric_limits<std::uint32_t>::max());

        [[nodiscard]] bool FitsCompact(std::size_t value) noexcept
        {
            return value <= kCompactLimit;
        }

        [[nodiscard]] bool SameCell(
            const WorldspaceLargeReferenceCell& left,
            const WorldspaceLargeReferenceCell& right) noexcept
        {
            return left.x == right.x && left.y == right.y;
        }

        LargeReferenceResolvedTarget ClassifyWinner(
            const FormKey& key,
            std::uint32_t expectedType,
            const WinningRecordIndex& winners)
        {
            LargeReferenceResolvedTarget target;
            const auto lookup = winners.Lookup(key);
            if (lookup.status == WinningRecordLookupStatus::missing ||
                !lookup.record) {
                target.status = LargeReferenceTargetStatus::missing;
                return target;
            }
            if (lookup.status == WinningRecordLookupStatus::deleted) {
                target.status = LargeReferenceTargetStatus::deleted;
                target.winningRecord = lookup.record->id;
                return target;
            }
            if (lookup.record->type != expectedType) {
                target.status = LargeReferenceTargetStatus::invalidType;
                return target;
            }
            target.status = LargeReferenceTargetStatus::live;
            target.winningRecord = lookup.record->id;
            return target;
        }

        void CountWorldspace(
            LargeReferenceTargetStatus status,
            LargeReferenceOccurrenceCounters& counters)
        {
            switch (status) {
            case LargeReferenceTargetStatus::live:
                ++counters.liveWorldspaces;
                break;
            case LargeReferenceTargetStatus::missing:
                ++counters.missingWorldspaces;
                break;
            case LargeReferenceTargetStatus::deleted:
                ++counters.deletedWorldspaces;
                break;
            case LargeReferenceTargetStatus::invalidType:
                ++counters.invalidWorldspaceTypes;
                break;
            case LargeReferenceTargetStatus::invalidFormId:
                ++counters.invalidWorldspaceFormIds;
                break;
            }
        }

        void CountReference(
            LargeReferenceTargetStatus status,
            LargeReferenceOccurrenceCounters& counters)
        {
            switch (status) {
            case LargeReferenceTargetStatus::live:
                ++counters.liveReferences;
                break;
            case LargeReferenceTargetStatus::missing:
                ++counters.missingReferences;
                break;
            case LargeReferenceTargetStatus::deleted:
                ++counters.deletedReferences;
                break;
            case LargeReferenceTargetStatus::invalidType:
                ++counters.invalidReferenceTypes;
                break;
            case LargeReferenceTargetStatus::invalidFormId:
                ++counters.invalidReferenceFormIds;
                break;
            }
        }
    }

    std::optional<WinningRecordId>
        LargeReferenceResolvedTarget::WinningRecord() const noexcept
    {
        if (status != LargeReferenceTargetStatus::live &&
            status != LargeReferenceTargetStatus::deleted) {
            return std::nullopt;
        }
        return winningRecord;
    }

    bool LargeReferenceBlockRow::DuplicateGridCell() const noexcept
    {
        return (flags & kLargeReferenceDuplicateGrid) != 0u;
    }

    bool LargeReferenceOccurrenceRow::DuplicateReferenceFormId() const noexcept
    {
        return (flags & kLargeReferenceDuplicateFormId) != 0u;
    }

    bool LargeReferenceOccurrenceRow::DuplicateExactEntry() const noexcept
    {
        return (flags & kLargeReferenceDuplicateExact) != 0u;
    }

    bool LargeReferenceOccurrenceRow::FilteredOutCandidate() const noexcept
    {
        return (flags & kLargeReferenceCoordinateMismatch) != 0u;
    }

    LoadOrderResult<LargeReferenceOccurrenceIndex>
        LargeReferenceOccurrenceIndex::Create(
            std::span<const WorldspaceLargeReferenceDefinition> definitions,
            const FormIdResolver& resolver,
            const WinningRecordIndex& winningRecords)
    {
        LoadOrderResult<LargeReferenceOccurrenceIndex> result;
        const auto resolverSnapshot = resolver.SnapshotDescriptor();
        const auto winningSnapshot = winningRecords.SnapshotDescriptor();
        if (resolverSnapshot.empty() || winningSnapshot.empty() ||
            resolverSnapshot != winningSnapshot) {
            result.error =
                "large-reference inputs do not share a bound resolver snapshot";
            return result;
        }
        if (!FitsCompact(definitions.size())) {
            result.error =
                "large-reference definition count exceeds compact range";
            return result;
        }

        std::size_t totalBlocks = 0u;
        std::size_t totalOccurrences = 0u;
        for (const auto& definition : definitions) {
            if (definition.sourcePluginIndex >= resolver.PluginCount()) {
                result.error =
                    "large-reference source plugin index is out of range";
                return result;
            }
            if (!FitsCompact(definition.sourcePluginIndex) ||
                !FitsCompact(definition.sourceRecordIndex) ||
                !FitsCompact(definition.blocks.size()) ||
                definition.blocks.size() > kCompactLimit - totalBlocks) {
                result.error =
                    "large-reference definition provenance exceeds compact range";
                return result;
            }
            totalBlocks += definition.blocks.size();
            for (const auto& block : definition.blocks) {
                if (!FitsCompact(block.sourceSubrecordIndex) ||
                    !FitsCompact(block.sourceRnamIndex) ||
                    !FitsCompact(block.entries.size()) ||
                    block.entries.size() >
                        kCompactLimit - totalOccurrences) {
                    result.error =
                        "large-reference block provenance exceeds compact range";
                    return result;
                }
                totalOccurrences += block.entries.size();
                for (const auto& entry : block.entries) {
                    if (!FitsCompact(entry.sourceEntryIndex)) {
                        result.error =
                            "large-reference entry provenance exceeds compact range";
                        return result;
                    }
                }
            }
        }

        auto& index = result.value;
        index.definitions_.reserve(definitions.size());
        index.blocks_.reserve(totalBlocks);
        index.occurrences_.reserve(totalOccurrences);
        index.snapshotDescriptor_.assign(resolverSnapshot);

        for (std::size_t definitionIndex = 0u;
             definitionIndex < definitions.size();
             ++definitionIndex) {
            const auto& sourceDefinition = definitions[definitionIndex];
            LargeReferenceDefinitionRow definition;
            definition.rawWorldspaceFormId =
                sourceDefinition.rawWorldspaceFormId;
            definition.recordFlags = sourceDefinition.recordFlags;
            definition.sourcePluginIndex = static_cast<std::uint32_t>(
                sourceDefinition.sourcePluginIndex);
            definition.sourceRecordIndex = static_cast<std::uint32_t>(
                sourceDefinition.sourceRecordIndex);
            definition.firstBlockIndex = static_cast<std::uint32_t>(
                index.blocks_.size());
            definition.blockCount = static_cast<std::uint32_t>(
                sourceDefinition.blocks.size());
            definition.firstOccurrenceIndex = static_cast<std::uint32_t>(
                index.occurrences_.size());

            const auto worldspaceKey = resolver.ResolveRecord(
                sourceDefinition.sourcePluginIndex,
                sourceDefinition.rawWorldspaceFormId);
            if (!worldspaceKey) {
                definition.worldspace.status =
                    LargeReferenceTargetStatus::invalidFormId;
            } else {
                definition.worldspace = ClassifyWinner(
                    worldspaceKey.value,
                    kWorldspace,
                    winningRecords);
            }
            CountWorldspace(definition.worldspace.status, index.counters_);

            for (const auto& sourceBlock : sourceDefinition.blocks) {
                LargeReferenceBlockRow block;
                block.definitionIndex = static_cast<std::uint32_t>(
                    definitionIndex);
                block.outerCell = sourceBlock.gridCell;
                block.sourceSubrecordIndex = static_cast<std::uint32_t>(
                    sourceBlock.sourceSubrecordIndex);
                block.sourceRnamIndex = static_cast<std::uint32_t>(
                    sourceBlock.sourceRnamIndex);
                block.firstOccurrenceIndex = static_cast<std::uint32_t>(
                    index.occurrences_.size());
                block.occurrenceCount = static_cast<std::uint32_t>(
                    sourceBlock.entries.size());
                if (sourceBlock.duplicateGridCell) {
                    block.flags |= kLargeReferenceDuplicateGrid;
                    ++index.counters_.duplicateGridBlocks;
                }
                const auto blockIndex = static_cast<std::uint32_t>(
                    index.blocks_.size());

                for (const auto& sourceEntry : sourceBlock.entries) {
                    LargeReferenceOccurrenceRow occurrence;
                    occurrence.definitionIndex = static_cast<std::uint32_t>(
                        definitionIndex);
                    occurrence.blockIndex = blockIndex;
                    occurrence.rawReferenceFormId =
                        sourceEntry.referenceFormId;
                    occurrence.outerCell = sourceBlock.gridCell;
                    occurrence.containingCell = sourceEntry.containingCell;
                    occurrence.sourceEntryIndex = static_cast<std::uint32_t>(
                        sourceEntry.sourceEntryIndex);
                    if (sourceEntry.duplicateReferenceFormId) {
                        occurrence.flags |= kLargeReferenceDuplicateFormId;
                        ++index.counters_.duplicateReferenceFormIds;
                    }
                    if (sourceEntry.duplicateExactEntry) {
                        occurrence.flags |= kLargeReferenceDuplicateExact;
                        ++index.counters_.duplicateExactEntries;
                    }
                    if (!SameCell(
                            occurrence.outerCell,
                            occurrence.containingCell)) {
                        occurrence.flags |= kLargeReferenceCoordinateMismatch;
                        ++index.counters_.coordinateMismatchCandidates;
                    }

                    const auto referenceKey = resolver.ResolveReference(
                        sourceDefinition.sourcePluginIndex,
                        sourceEntry.referenceFormId);
                    if (!referenceKey || !referenceKey.value) {
                        occurrence.reference.status =
                            LargeReferenceTargetStatus::invalidFormId;
                    } else {
                        occurrence.reference = ClassifyWinner(
                            *referenceKey.value,
                            kPlacedReference,
                            winningRecords);
                    }
                    CountReference(
                        occurrence.reference.status,
                        index.counters_);
                    index.occurrences_.push_back(occurrence);
                }
                index.blocks_.push_back(block);
            }
            definition.occurrenceCount = static_cast<std::uint32_t>(
                index.occurrences_.size() -
                definition.firstOccurrenceIndex);
            index.definitions_.push_back(definition);
        }

        index.counters_.definitions = index.definitions_.size();
        index.counters_.blocks = index.blocks_.size();
        index.counters_.occurrences = index.occurrences_.size();
        return result;
    }

    std::span<const LargeReferenceDefinitionRow>
        LargeReferenceOccurrenceIndex::Definitions() const noexcept
    {
        return definitions_;
    }

    std::span<const LargeReferenceBlockRow>
        LargeReferenceOccurrenceIndex::Blocks() const noexcept
    {
        return blocks_;
    }

    std::span<const LargeReferenceOccurrenceRow>
        LargeReferenceOccurrenceIndex::Occurrences() const noexcept
    {
        return occurrences_;
    }

    const LargeReferenceOccurrenceCounters&
        LargeReferenceOccurrenceIndex::Counters() const noexcept
    {
        return counters_;
    }

    LargeReferenceOccurrenceStorage
        LargeReferenceOccurrenceIndex::Storage() const noexcept
    {
        LargeReferenceOccurrenceStorage storage;
        storage.definitionRowBytes = sizeof(LargeReferenceDefinitionRow);
        storage.blockRowBytes = sizeof(LargeReferenceBlockRow);
        storage.occurrenceRowBytes = sizeof(LargeReferenceOccurrenceRow);
        storage.usedDefinitionBytes =
            definitions_.size() * sizeof(LargeReferenceDefinitionRow);
        storage.usedBlockBytes =
            blocks_.size() * sizeof(LargeReferenceBlockRow);
        storage.usedOccurrenceBytes =
            occurrences_.size() * sizeof(LargeReferenceOccurrenceRow);
        storage.reservedDefinitionBytes =
            definitions_.capacity() * sizeof(LargeReferenceDefinitionRow);
        storage.reservedBlockBytes =
            blocks_.capacity() * sizeof(LargeReferenceBlockRow);
        storage.reservedOccurrenceBytes =
            occurrences_.capacity() * sizeof(LargeReferenceOccurrenceRow);
        storage.snapshotDescriptorBytes = snapshotDescriptor_.size();
        storage.logicalUsedBytes = storage.usedDefinitionBytes +
            storage.usedBlockBytes + storage.usedOccurrenceBytes +
            storage.snapshotDescriptorBytes;
        return storage;
    }

    std::string_view LargeReferenceOccurrenceIndex::SnapshotDescriptor()
        const noexcept
    {
        return snapshotDescriptor_;
    }
}
