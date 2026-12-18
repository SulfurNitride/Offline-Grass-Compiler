#include "ogc/LargeReferenceAudit.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <ranges>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t Type(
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

        constexpr auto kWorldspace = Type('W', 'R', 'L', 'D');
        constexpr auto kCell = Type('C', 'E', 'L', 'L');
        constexpr auto kObjectReference = Type('R', 'E', 'F', 'R');
        constexpr auto kNpcReference = Type('A', 'C', 'H', 'R');

        template <class T>
        LargeReferenceAuditResult Failure(
            LargeReferenceAuditStatus status,
            std::string error,
            std::size_t row = 0u,
            std::size_t group = 0u)
        {
            LargeReferenceAuditResult result;
            result.status = status;
            result.error = std::move(error);
            result.rowIndex = row;
            result.groupIndex = group;
            return result;
        }

        LargeReferenceAuditResult Invalid(
            std::string error,
            std::size_t row = 0u,
            std::size_t group = 0u)
        {
            return Failure<LargeReferenceAuditResult>(
                LargeReferenceAuditStatus::invalidInput,
                std::move(error),
                row,
                group);
        }

        LargeReferenceAuditResult Limit(
            std::string error,
            std::size_t row = 0u,
            std::size_t group = 0u)
        {
            return Failure<LargeReferenceAuditResult>(
                LargeReferenceAuditStatus::resourceLimit,
                std::move(error),
                row,
                group);
        }

        bool AddWouldOverflow(std::size_t left, std::size_t right) noexcept
        {
            return right > std::numeric_limits<std::size_t>::max() - left;
        }

        bool MultiplyWouldOverflow(
            std::size_t left,
            std::size_t right) noexcept
        {
            return right != 0u &&
                left > std::numeric_limits<std::size_t>::max() / right;
        }

        bool AddBytes(
            std::size_t& total,
            std::size_t count,
            std::size_t elementBytes) noexcept
        {
            if (MultiplyWouldOverflow(count, elementBytes))
                return false;
            const auto bytes = count * elementBytes;
            if (AddWouldOverflow(total, bytes))
                return false;
            total += bytes;
            return true;
        }

        bool ValidLimits(const LargeReferenceAuditLimits& limits) noexcept
        {
            return limits.maximumOccurrences <=
                    kMaximumLargeReferenceAuditOccurrences &&
                limits.maximumGroups <= kMaximumLargeReferenceAuditGroups &&
                limits.maximumCells <= kMaximumLargeReferenceAuditCells &&
                limits.maximumWorkItems <=
                    kMaximumLargeReferenceAuditWorkItems &&
                limits.maximumWorkBytes <=
                    kMaximumLargeReferenceAuditWorkBytes &&
                limits.maximumRetainedBytes <=
                    kMaximumLargeReferenceAuditRetainedBytes;
        }

        bool IsReferenceType(std::uint32_t type) noexcept
        {
            return type == kObjectReference || type == kNpcReference;
        }

        bool SameSource(
            const WinningRecordView& winner,
            const PlacedReferenceInventoryEntry& entry) noexcept
        {
            return winner.id == entry.id && winner.plugin == entry.key.plugin &&
                winner.localId == entry.key.localId &&
                winner.pluginIndex == entry.pluginIndex &&
                winner.recordIndex == entry.recordIndex;
        }

        LargeReferenceAuditResolutionStatus ClassifyLink(
            const std::optional<FormKey>& key,
            std::uint32_t expectedType,
            const WinningRecordIndex& winningRecords,
            std::optional<WinningRecordId>& id)
        {
            id.reset();
            if (!key) {
                return LargeReferenceAuditResolutionStatus::missing;
            }
            const auto lookup = winningRecords.Lookup(*key);
            if (lookup.status == WinningRecordLookupStatus::missing ||
                !lookup.record) {
                return LargeReferenceAuditResolutionStatus::missing;
            }
            id = lookup.record->id;
            if (lookup.record->type != expectedType) {
                id.reset();
                return LargeReferenceAuditResolutionStatus::invalidType;
            }
            if (lookup.status == WinningRecordLookupStatus::deleted) {
                return LargeReferenceAuditResolutionStatus::deleted;
            }
            return LargeReferenceAuditResolutionStatus::live;
        }

        std::optional<std::array<std::int32_t, 2>> PositionCell(
            const std::array<float, 3>& position,
            LargeReferenceAuditPositionStatus& status) noexcept
        {
            const auto x = static_cast<double>(position[0]);
            const auto y = static_cast<double>(position[1]);
            if (!std::isfinite(x) || !std::isfinite(y)) {
                status = LargeReferenceAuditPositionStatus::nonFinite;
                return std::nullopt;
            }
            const auto cellX = std::floor(x / 4096.0);
            const auto cellY = std::floor(y / 4096.0);
            constexpr auto min = static_cast<double>(
                std::numeric_limits<std::int32_t>::min());
            constexpr auto max = static_cast<double>(
                std::numeric_limits<std::int32_t>::max());
            if (cellX < min || cellX > max || cellY < min || cellY > max) {
                status = LargeReferenceAuditPositionStatus::outOfRange;
                return std::nullopt;
            }
            status = LargeReferenceAuditPositionStatus::valid;
            return std::array<std::int32_t, 2>{
                static_cast<std::int32_t>(cellX),
                static_cast<std::int32_t>(cellY),
            };
        }

        bool SameCell(
            const WorldspaceLargeReferenceCell& cell,
            const std::array<std::int32_t, 2>& coordinates) noexcept
        {
            return static_cast<std::int32_t>(cell.x) == coordinates[0] &&
                static_cast<std::int32_t>(cell.y) == coordinates[1];
        }

        bool HasAuthoringPhysicalBlocker(
            PhysicalReferenceBlocker blockers) noexcept
        {
            // The physical index deliberately marks native RNAM merge as
            // unknown for otherwise usable exterior cells. It remains in the
            // returned raw/effective blocker view and is never cleared here;
            // it is excluded only from the local authoring-comparison label.
            constexpr auto mergeUnknown = static_cast<std::uint32_t>(
                PhysicalReferenceBlocker::largeReferenceMergeUnknown);
            return (static_cast<std::uint32_t>(blockers) & ~mergeUnknown) != 0u;
        }

        struct PlacedLocator
        {
            WinningRecordId id;
            std::size_t inventoryIndex{};
        };

        struct PhysicalFact
        {
            WinningRecordId reference;
            LargeReferenceAuditCell cell;
            PhysicalReferenceRow row;
        };

        struct PairMember
        {
            WinningRecordId worldspace;
            WinningRecordId reference;
            std::uint32_t definitionIndex{};
            std::size_t occurrenceIndex{};
        };
    }

    std::span<const LargeReferenceAuditRow>
        LargeReferenceAuditIndex::Rows() const noexcept
    {
        return rows_;
    }

    std::span<const LargeReferenceAuditGroup>
        LargeReferenceAuditIndex::Groups() const noexcept
    {
        return groups_;
    }

    std::span<const LargeReferenceAuditCell>
        LargeReferenceAuditIndex::Cells() const noexcept
    {
        return cells_;
    }

    const LargeReferenceAuditCounters& LargeReferenceAuditIndex::Counters()
        const noexcept
    {
        return counters_;
    }

    const LargeReferenceAuditStorage& LargeReferenceAuditIndex::Storage()
        const noexcept
    {
        return storage_;
    }

    PhysicalReferenceBlocker LargeReferenceAuditIndex::GlobalBlockers()
        const noexcept
    {
        return globalBlockers_;
    }

    std::string_view LargeReferenceAuditIndex::SnapshotDescriptor()
        const noexcept
    {
        return snapshotDescriptor_;
    }

    LargeReferenceAuditResult BuildLargeReferenceAuditIndex(
        const LargeReferenceOccurrenceIndex& occurrences,
        const PlacedReferenceInventory& placedReferences,
        const PhysicalReferenceIndex& physicalReferences,
        const WinningRecordIndex& winningRecords,
        const LargeReferenceAuditLimits& limits)
    {
        try {
            if (!ValidLimits(limits)) {
                return Invalid("large-reference audit limits exceed hard maxima");
            }
            const auto definitions = occurrences.Definitions();
            const auto blocks = occurrences.Blocks();
            const auto occurrenceRows = occurrences.Occurrences();
            if (occurrences.SnapshotDescriptor().empty() ||
                winningRecords.SnapshotDescriptor().empty() ||
                occurrences.SnapshotDescriptor() !=
                    winningRecords.SnapshotDescriptor()) {
                return Invalid(
                    "large-reference audit inputs do not share a bound snapshot");
            }
            if (occurrenceRows.size() > limits.maximumOccurrences) {
                return Limit("large-reference occurrence cap exceeded");
            }
            const auto& occurrenceCounters = occurrences.Counters();
            if (occurrenceCounters.definitions != definitions.size() ||
                occurrenceCounters.blocks != blocks.size() ||
                occurrenceCounters.occurrences != occurrenceRows.size()) {
                return Invalid(
                    "large-reference occurrence counters disagree with rows");
            }
            if (definitions.size() > std::numeric_limits<std::uint32_t>::max() ||
                blocks.size() > std::numeric_limits<std::uint32_t>::max() ||
                occurrenceRows.size() > std::numeric_limits<std::uint32_t>::max()) {
                return Invalid(
                    "large-reference occurrence rows exceed compact identity range");
            }

            std::size_t expectedBlock = 0u;
            std::size_t expectedOccurrence = 0u;
            for (std::size_t definitionIndex = 0u;
                 definitionIndex < definitions.size(); ++definitionIndex) {
                const auto& definition = definitions[definitionIndex];
                if (definition.firstBlockIndex != expectedBlock ||
                    definition.firstOccurrenceIndex != expectedOccurrence ||
                    AddWouldOverflow(
                        expectedBlock,
                        static_cast<std::size_t>(definition.blockCount)) ||
                    AddWouldOverflow(
                        expectedOccurrence,
                        static_cast<std::size_t>(definition.occurrenceCount)) ||
                    expectedBlock + definition.blockCount > blocks.size() ||
                    expectedOccurrence + definition.occurrenceCount >
                        occurrenceRows.size()) {
                    return Invalid(
                        "large-reference definition ranges are inconsistent",
                        definitionIndex);
                }
                expectedBlock += definition.blockCount;
                expectedOccurrence += definition.occurrenceCount;
                std::size_t definitionOccurrence =
                    definition.firstOccurrenceIndex;
                for (std::size_t blockIndex = definition.firstBlockIndex;
                     blockIndex < definition.firstBlockIndex +
                         definition.blockCount;
                     ++blockIndex) {
                    const auto& block = blocks[blockIndex];
                    if (block.firstOccurrenceIndex != definitionOccurrence ||
                        AddWouldOverflow(
                            definitionOccurrence,
                            static_cast<std::size_t>(block.occurrenceCount))) {
                        return Invalid(
                            "large-reference definition block occurrences are not contiguous",
                            definitionIndex);
                    }
                    definitionOccurrence += block.occurrenceCount;
                }
                if (definitionOccurrence - definition.firstOccurrenceIndex !=
                    definition.occurrenceCount) {
                    return Invalid(
                        "large-reference definition occurrence total is inconsistent",
                        definitionIndex);
                }
            }
            if (expectedBlock != blocks.size() ||
                expectedOccurrence != occurrenceRows.size()) {
                return Invalid(
                    "large-reference definition totals are inconsistent");
            }
            for (std::size_t blockIndex = 0u; blockIndex < blocks.size();
                 ++blockIndex) {
                const auto& block = blocks[blockIndex];
                if (block.definitionIndex >= definitions.size() ||
                    block.firstOccurrenceIndex > occurrenceRows.size() ||
                    block.occurrenceCount > occurrenceRows.size() -
                        block.firstOccurrenceIndex) {
                    return Invalid(
                        "large-reference block range is inconsistent",
                        blockIndex);
                }
                const auto& definition = definitions[block.definitionIndex];
                if (blockIndex < definition.firstBlockIndex ||
                    blockIndex - definition.firstBlockIndex >=
                        definition.blockCount ||
                    block.firstOccurrenceIndex < definition.firstOccurrenceIndex ||
                    block.firstOccurrenceIndex - definition.firstOccurrenceIndex >=
                        definition.occurrenceCount ||
                    block.occurrenceCount > definition.occurrenceCount -
                        (block.firstOccurrenceIndex -
                            definition.firstOccurrenceIndex)) {
                    return Invalid(
                        "large-reference block provenance is inconsistent",
                        blockIndex);
                }
                for (std::size_t index = block.firstOccurrenceIndex;
                     index < block.firstOccurrenceIndex + block.occurrenceCount;
                     ++index) {
                    const auto& row = occurrenceRows[index];
                    if (row.definitionIndex != block.definitionIndex ||
                        row.blockIndex != blockIndex) {
                        return Invalid(
                            "large-reference occurrence provenance is inconsistent",
                            index);
                    }
                }
            }
            for (std::size_t definitionIndex = 0u;
                 definitionIndex < definitions.size(); ++definitionIndex) {
                const auto& definition = definitions[definitionIndex];
                if (definition.worldspace.WinningRecord()) {
                    const auto winner = winningRecords.EntryAt(
                        definition.worldspace.winningRecord);
                    if (!winner || winner->type != kWorldspace) {
                        return Invalid(
                            "large-reference worldspace target identity is inconsistent",
                            definitionIndex);
                    }
                }
            }
            for (std::size_t occurrenceIndex = 0u;
                 occurrenceIndex < occurrenceRows.size(); ++occurrenceIndex) {
                const auto& occurrence = occurrenceRows[occurrenceIndex];
                if (occurrence.reference.WinningRecord()) {
                    const auto winner = winningRecords.EntryAt(
                        occurrence.reference.winningRecord);
                    if (!winner || winner->type != kObjectReference) {
                        return Invalid(
                            "large-reference reference target identity is inconsistent",
                            occurrenceIndex);
                    }
                }
            }

            std::size_t expectedReferenceWinners = 0u;
            for (std::size_t index = 0u; index < winningRecords.Size(); ++index) {
                const auto winner = winningRecords.EntryAt(index);
                if (!winner) {
                    return Invalid(
                        "winning-record dense iteration is inconsistent");
                }
                expectedReferenceWinners += IsReferenceType(winner->type);
            }
            if (placedReferences.entries.size() != expectedReferenceWinners) {
                return Invalid(
                    "placed-reference inventory count disagrees with winning records");
            }
            if (physicalReferences.CellCount() > limits.maximumCells) {
                return Limit("physical-cell cap exceeded");
            }
            const auto expectedPhysicalReferences =
                physicalReferences.Counters().indexedDirectReferences;
            std::size_t preflightRetainedBytes = 0u;
            if (!AddBytes(
                    preflightRetainedBytes,
                    occurrenceRows.size(),
                    sizeof(LargeReferenceAuditRow)) ||
                !AddBytes(
                    preflightRetainedBytes,
                    std::min(occurrenceRows.size(), limits.maximumGroups),
                    sizeof(LargeReferenceAuditGroup)) ||
                !AddBytes(
                    preflightRetainedBytes,
                    physicalReferences.CellCount(),
                    sizeof(LargeReferenceAuditCell))) {
                return Limit("large-reference audit retained-byte preflight overflow");
            }
            const auto snapshotCharacters = occurrences.SnapshotDescriptor().size();
            if (snapshotCharacters == std::numeric_limits<std::size_t>::max() ||
                !AddBytes(
                    preflightRetainedBytes,
                    snapshotCharacters + (snapshotCharacters != 0u),
                    sizeof(char)) ||
                preflightRetainedBytes > limits.maximumRetainedBytes) {
                return Limit(
                    "large-reference audit retained-byte cap fails preflight");
            }

            // This is an upper-bound preflight for all scratch vectors that
            // remain live together. Later checks use their actual capacities
            // to reject allocator over-allocation rather than undercounting it.
            std::size_t preflightWorkItems = 0u;
            const auto addWorkItems = [&preflightWorkItems](std::size_t count) {
                if (AddWouldOverflow(preflightWorkItems, count))
                    return false;
                preflightWorkItems += count;
                return true;
            };
            if (!addWorkItems(occurrenceRows.size()) ||
                !addWorkItems(placedReferences.entries.size()) ||
                !addWorkItems(physicalReferences.CellCount()) ||
                !addWorkItems(expectedPhysicalReferences) ||
                !addWorkItems(placedReferences.entries.size()) ||
                !addWorkItems(expectedPhysicalReferences) ||
                !addWorkItems(expectedPhysicalReferences) ||
                !addWorkItems(occurrenceRows.size()) ||
                !addWorkItems(occurrenceRows.size()) ||
                !addWorkItems(occurrenceRows.size()) ||
                preflightWorkItems > limits.maximumWorkItems) {
                return Limit("large-reference audit input work cap fails preflight");
            }
            std::size_t preflightWorkBytes = 0u;
            if (!AddBytes(
                    preflightWorkBytes,
                    placedReferences.entries.size(),
                    sizeof(PlacedLocator)) ||
                !AddBytes(
                    preflightWorkBytes,
                    expectedPhysicalReferences,
                    sizeof(PhysicalFact)) ||
                !AddBytes(
                    preflightWorkBytes,
                    expectedPhysicalReferences,
                    sizeof(std::size_t)) ||
                !AddBytes(
                    preflightWorkBytes,
                    occurrenceRows.size(),
                    sizeof(PairMember)) ||
                !AddBytes(
                    preflightWorkBytes,
                    occurrenceRows.size(),
                    sizeof(std::optional<std::size_t>)) ||
                preflightWorkBytes > limits.maximumWorkBytes) {
                return Limit("large-reference audit work-byte cap fails preflight");
            }

            LargeReferenceAuditIndex built;
            built.globalBlockers_ = physicalReferences.GlobalBlockers();
            built.snapshotDescriptor_ = std::string(
                occurrences.SnapshotDescriptor());
            built.cells_.reserve(physicalReferences.CellCount());
            built.groups_.reserve(std::min(
                occurrenceRows.size(), limits.maximumGroups));
            built.rows_.reserve(occurrenceRows.size());
            std::size_t reservedOutputBytes = 0u;
            if (!AddBytes(
                    reservedOutputBytes,
                    built.cells_.capacity(),
                    sizeof(LargeReferenceAuditCell)) ||
                !AddBytes(
                    reservedOutputBytes,
                    built.groups_.capacity(),
                    sizeof(LargeReferenceAuditGroup)) ||
                !AddBytes(
                    reservedOutputBytes,
                    built.rows_.capacity(),
                    sizeof(LargeReferenceAuditRow)) ||
                reservedOutputBytes > limits.maximumRetainedBytes) {
                return Limit(
                    "large-reference audit retained allocation exceeds cap");
            }
            const auto snapshotCapacity = built.snapshotDescriptor_.capacity();
            if (snapshotCapacity != 0u &&
                snapshotCapacity == std::numeric_limits<std::size_t>::max()) {
                return Limit("large-reference audit snapshot capacity overflows");
            }
            const auto snapshotBytes = snapshotCapacity +
                (built.snapshotDescriptor_.empty() ? 0u : 1u);
            if (AddWouldOverflow(reservedOutputBytes, snapshotBytes)) {
                return Limit("large-reference audit retained-byte overflow");
            }
            reservedOutputBytes += snapshotBytes;
            if (reservedOutputBytes > limits.maximumRetainedBytes) {
                return Limit(
                    "large-reference audit retained allocation exceeds cap");
            }

            std::vector<PlacedLocator> placedLocators;
            placedLocators.reserve(placedReferences.entries.size());
            for (std::size_t index = 0u;
                 index < placedReferences.entries.size(); ++index) {
                const auto& entry = placedReferences.entries[index];
                const auto winner = winningRecords.EntryAt(entry.id);
                if (!winner || !SameSource(*winner, entry) ||
                    !IsReferenceType(winner->type)) {
                    return Invalid(
                        "placed-reference provenance disagrees with winning index",
                        index);
                }
                if (index > 0u && entry.id.value ==
                        placedLocators.back().id.value) {
                    return Invalid(
                        "placed-reference inventory contains a duplicate winner",
                        index);
                }
                if (entry.status == PlacedReferenceInventoryStatus::deleted) {
                    if (!winner->deleted) {
                        return Invalid(
                            "deleted placed entry names a live winner", index);
                    }
                } else if (winner->deleted) {
                    return Invalid(
                        "active placed entry names a deleted winner", index);
                }
                placedLocators.push_back(PlacedLocator{ entry.id, index });
            }
            std::ranges::sort(
                placedLocators,
                [](const PlacedLocator& left, const PlacedLocator& right) {
                    return left.id.value < right.id.value;
                });
            for (std::size_t index = 1u; index < placedLocators.size(); ++index) {
                if (placedLocators[index - 1u].id.value ==
                    placedLocators[index].id.value) {
                    return Invalid(
                        "placed-reference inventory contains a duplicate winner",
                        placedLocators[index].inventoryIndex);
                }
            }

            if (physicalReferences.CellCount() > limits.maximumWorkItems) {
                return Limit("physical-cell work cap exceeded");
            }
            std::vector<PhysicalFact> physicalFacts;
            physicalFacts.reserve(expectedPhysicalReferences);
            std::size_t physicalReferenceCount = 0u;
            for (std::size_t cellIndex = 0u;
                 cellIndex < physicalReferences.CellCount(); ++cellIndex) {
                const auto bucket = physicalReferences.CellAt(cellIndex);
                if (!bucket) {
                    return Invalid(
                        "physical-reference cell iteration is inconsistent",
                        cellIndex);
                }
                if (AddWouldOverflow(
                        physicalReferenceCount,
                        bucket->directReferences.size())) {
                    return Invalid("physical-reference count overflows");
                }
                physicalReferenceCount += bucket->directReferences.size();
                built.cells_.push_back(LargeReferenceAuditCell{
                    bucket->cell,
                    bucket->worldspace,
                    bucket->coordinates,
                    bucket->cellFlags,
                    bucket->rawBlockers,
                    bucket->blockers,
                    cellIndex,
                    bucket->directReferences.size(),
                });
                for (const auto& direct : bucket->directReferences) {
                    const auto winner = winningRecords.EntryAt(direct.reference);
                    if (!winner || winner->deleted || !IsReferenceType(winner->type) ||
                        (winner->type == kNpcReference &&
                            direct.kind != PhysicalReferenceKind::npc) ||
                        (winner->type == kObjectReference &&
                            direct.kind != PhysicalReferenceKind::object)) {
                        return Invalid(
                            "physical direct row provenance disagrees with winning index",
                            physicalFacts.size());
                    }
                    physicalFacts.push_back(PhysicalFact{
                        direct.reference,
                        built.cells_.back(),
                        direct,
                    });
                }
            }
            if (physicalReferenceCount !=
                    physicalReferences.Counters().indexedDirectReferences) {
                return Invalid(
                    "physical-reference counters disagree with direct rows");
            }
            std::vector<std::size_t> physicalOrder;
            physicalOrder.reserve(physicalFacts.size());
            for (std::size_t index = 0u; index < physicalFacts.size(); ++index)
                physicalOrder.push_back(index);
            std::ranges::sort(
                physicalOrder,
                [&physicalFacts](std::size_t left, std::size_t right) {
                    return physicalFacts[left].reference.value <
                        physicalFacts[right].reference.value;
                });
            for (std::size_t index = 1u; index < physicalOrder.size(); ++index) {
                if (physicalFacts[physicalOrder[index - 1u]].reference.value ==
                    physicalFacts[physicalOrder[index]].reference.value) {
                    // Duplicate direct rows are an auditable ambiguous lookup,
                    // not a reason to pick one as a merge or attachment winner.
                }
            }

            std::vector<PairMember> pairMembers;
            pairMembers.reserve(occurrenceRows.size());
            for (std::size_t occurrenceIndex = 0u;
                 occurrenceIndex < occurrenceRows.size(); ++occurrenceIndex) {
                const auto& row = occurrenceRows[occurrenceIndex];
                if (row.definitionIndex >= definitions.size()) {
                    return Invalid(
                        "large-reference occurrence definition is out of range",
                        occurrenceIndex);
                }
                const auto& definition = definitions[row.definitionIndex];
                if (definition.worldspace.status ==
                        LargeReferenceTargetStatus::live &&
                    row.reference.status == LargeReferenceTargetStatus::live) {
                    pairMembers.push_back(PairMember{
                        definition.worldspace.winningRecord,
                        row.reference.winningRecord,
                        row.definitionIndex,
                        occurrenceIndex,
                    });
                }
            }
            std::ranges::sort(
                pairMembers,
                [](const PairMember& left, const PairMember& right) {
                    return std::tie(
                               left.worldspace.value,
                               left.reference.value,
                               left.definitionIndex,
                               left.occurrenceIndex) <
                        std::tie(
                            right.worldspace.value,
                            right.reference.value,
                            right.definitionIndex,
                            right.occurrenceIndex);
                });
            std::vector<std::optional<std::size_t>> groupForOccurrence(
                occurrenceRows.size());
            std::size_t actualWorkItems = 0u;
            const auto addActualWorkItems = [&actualWorkItems](
                                             std::size_t count) {
                if (AddWouldOverflow(actualWorkItems, count))
                    return false;
                actualWorkItems += count;
                return true;
            };
            if (!addActualWorkItems(placedLocators.capacity()) ||
                !addActualWorkItems(physicalFacts.capacity()) ||
                !addActualWorkItems(physicalOrder.capacity()) ||
                !addActualWorkItems(pairMembers.capacity()) ||
                !addActualWorkItems(groupForOccurrence.capacity()) ||
                actualWorkItems > limits.maximumWorkItems) {
                return Limit("large-reference audit work-item cap exceeded");
            }
            std::size_t actualWorkBytes = 0u;
            if (!AddBytes(
                    actualWorkBytes,
                    placedLocators.capacity(),
                    sizeof(PlacedLocator)) ||
                !AddBytes(
                    actualWorkBytes,
                    physicalFacts.capacity(),
                    sizeof(PhysicalFact)) ||
                !AddBytes(
                    actualWorkBytes,
                    physicalOrder.capacity(),
                    sizeof(std::size_t)) ||
                !AddBytes(
                    actualWorkBytes,
                    pairMembers.capacity(),
                    sizeof(PairMember)) ||
                !AddBytes(
                    actualWorkBytes,
                    groupForOccurrence.capacity(),
                    sizeof(std::optional<std::size_t>)) ||
                actualWorkBytes > limits.maximumWorkBytes) {
                return Limit("large-reference audit work-byte cap exceeded");
            }
            built.storage_.workStorageBytes = actualWorkBytes;
            for (std::size_t begin = 0u; begin < pairMembers.size();) {
                std::size_t end = begin + 1u;
                while (end < pairMembers.size() &&
                    pairMembers[end].worldspace == pairMembers[begin].worldspace &&
                    pairMembers[end].reference == pairMembers[begin].reference) {
                    ++end;
                }
                if (built.groups_.size() >= limits.maximumGroups) {
                    return Limit(
                        "large-reference audit group cap exceeded",
                        0u,
                        built.groups_.size());
                }
                LargeReferenceAuditGroup group{
                    pairMembers[begin].worldspace,
                    pairMembers[begin].reference,
                    end - begin,
                    0u,
                    false,
                    false,
                };
                std::uint32_t previousDefinition =
                    std::numeric_limits<std::uint32_t>::max();
                for (std::size_t index = begin; index < end; ++index) {
                    if (pairMembers[index].definitionIndex != previousDefinition) {
                        ++group.distinctSourceDefinitions;
                        previousDefinition = pairMembers[index].definitionIndex;
                    }
                    groupForOccurrence[pairMembers[index].occurrenceIndex] =
                        built.groups_.size();
                }
                group.sameDefinitionDuplicate =
                    group.distinctSourceDefinitions < group.occurrenceCount;
                group.crossDefinitionDuplicate =
                    group.distinctSourceDefinitions > 1u;
                built.groups_.push_back(group);
                built.counters_.comparablePairs += end - begin;
                built.counters_.sameDefinitionDuplicates +=
                    group.sameDefinitionDuplicate;
                built.counters_.crossDefinitionDuplicates +=
                    group.crossDefinitionDuplicate;
                begin = end;
            }
            built.counters_.groups = built.groups_.size();

            built.rows_.reserve(occurrenceRows.size());
            for (std::size_t occurrenceIndex = 0u;
                 occurrenceIndex < occurrenceRows.size(); ++occurrenceIndex) {
                const auto& occurrence = occurrenceRows[occurrenceIndex];
                const auto& definition = definitions[occurrence.definitionIndex];
                if (occurrence.blockIndex >= blocks.size()) {
                    return Invalid(
                        "large-reference occurrence block is out of range",
                        occurrenceIndex);
                }
                const auto& block = blocks[occurrence.blockIndex];
                LargeReferenceAuditRow row;
                row.occurrenceIndex = occurrenceIndex;
                row.definitionIndex = occurrence.definitionIndex;
                row.blockIndex = occurrence.blockIndex;
                row.sourcePluginIndex = definition.sourcePluginIndex;
                row.sourceRecordIndex = definition.sourceRecordIndex;
                row.sourceSubrecordIndex = block.sourceSubrecordIndex;
                row.sourceRnamIndex = block.sourceRnamIndex;
                row.sourceEntryIndex = occurrence.sourceEntryIndex;
                row.rawWorldspaceFormId = definition.rawWorldspaceFormId;
                row.rawReferenceFormId = occurrence.rawReferenceFormId;
                row.worldspaceStatus = definition.worldspace.status;
                row.referenceStatus = occurrence.reference.status;
                row.outerCell = occurrence.outerCell;
                row.containingCell = occurrence.containingCell;
                row.occurrenceFlags = occurrence.flags;
                row.duplicateGridBlock = block.DuplicateGridCell();
                row.outerEqualsContaining = occurrence.outerCell.x ==
                        occurrence.containingCell.x &&
                    occurrence.outerCell.y == occurrence.containingCell.y;
                row.flags = kLargeReferenceAuditRuntimeMembershipUnknown |
                    kLargeReferenceAuditNativeMergeUnknown;
                row.groupIndex = groupForOccurrence[occurrenceIndex];
                if (definition.worldspace.WinningRecord()) {
                    row.worldspace = definition.worldspace.winningRecord;
                }
                if (occurrence.reference.WinningRecord()) {
                    row.reference = occurrence.reference.winningRecord;
                }
                if (block.DuplicateGridCell()) {
                    row.flags |= kLargeReferenceAuditDuplicateGridCell;
                }
                if (!row.outerEqualsContaining) {
                    row.flags |= kLargeReferenceAuditOuterContainingMismatch;
                    ++built.counters_.outerContainingMismatches;
                }
                if (definition.worldspace.status !=
                    LargeReferenceTargetStatus::live) {
                    row.flags |= kLargeReferenceAuditWorldspaceNotLive;
                    ++built.counters_.worldspaceNotLiveRows;
                }
                if (occurrence.reference.status !=
                    LargeReferenceTargetStatus::live) {
                    row.flags |= kLargeReferenceAuditReferenceNotLive;
                    ++built.counters_.referenceNotLiveRows;
                }
                if (row.groupIndex) {
                    const auto& group = built.groups_[*row.groupIndex];
                    if (group.sameDefinitionDuplicate) {
                        row.flags |= kLargeReferenceAuditDuplicateSameDefinition;
                    }
                    if (group.crossDefinitionDuplicate) {
                        row.flags |= kLargeReferenceAuditDuplicateCrossDefinition;
                    }
                }

                const auto placedIterator = std::lower_bound(
                    placedLocators.begin(),
                    placedLocators.end(),
                    row.reference.value,
                    [](const PlacedLocator& item, std::uint32_t id) {
                        return item.id.value < id;
                    });
                const PlacedReferenceInventoryEntry* placedEntry = nullptr;
                if (placedIterator != placedLocators.end() &&
                    placedIterator->id.value == row.reference.value &&
                    (row.referenceStatus == LargeReferenceTargetStatus::live ||
                     row.referenceStatus == LargeReferenceTargetStatus::deleted)) {
                    row.placedEntryPresent = true;
                    row.placedInventoryIndex = placedIterator->inventoryIndex;
                    placedEntry = &placedReferences.entries[
                        placedIterator->inventoryIndex];
                    row.placedStatus = placedEntry->status;
                    row.placedDecoded = placedEntry->DecodedRecord() != nullptr;
                    ++built.counters_.placedEntriesPresent;
                } else {
                    row.flags |= kLargeReferenceAuditPlacedMissing;
                    ++built.counters_.placedEntriesMissing;
                }
                const auto* placedRecord = placedEntry == nullptr ? nullptr :
                    placedEntry->DecodedRecord();
                if (placedEntry != nullptr && !row.placedDecoded) {
                    row.flags |= kLargeReferenceAuditPlacedUnavailable;
                    ++built.counters_.placedEntriesUnavailable;
                }
                if (placedRecord != nullptr) {
                    row.kind = placedRecord->kind == PlacedReferenceKind::npc ?
                        PhysicalReferenceKind::npc : PhysicalReferenceKind::object;
                    row.childGroupType = placedRecord->cellChildGroupType;
                    row.persistent = placedRecord->persistent;
                    row.initiallyDisabled = placedRecord->initiallyDisabled;
                    row.hasEnableParent = placedRecord->enableParent.has_value();
                    if (row.kind == PhysicalReferenceKind::npc) {
                        row.flags |= kLargeReferenceAuditActorCollisionUnsupported;
                        ++built.counters_.actorRows;
                    }
                    if (row.childGroupType == kCellPersistentChildrenGroup) {
                        row.flags |= kLargeReferenceAuditPersistentGroupUnknown;
                        ++built.counters_.persistentGroupRows;
                    } else if (row.childGroupType ==
                        kCellVisibleDistantChildrenGroup) {
                        row.flags |= kLargeReferenceAuditVisibleDistantGroupUnknown;
                        ++built.counters_.visibleDistantGroupRows;
                    } else if (row.childGroupType != kCellTemporaryChildrenGroup) {
                        row.flags |= kLargeReferenceAuditUnknownGroup;
                        ++built.counters_.unknownGroupRows;
                    }
                    if (row.persistent) {
                        row.flags |= kLargeReferenceAuditPersistentFlag;
                        ++built.counters_.persistentFlagRows;
                    }
                    if (row.hasEnableParent) {
                        row.flags |= kLargeReferenceAuditEnableParent;
                        ++built.counters_.enableParentRows;
                    }
                    if (row.initiallyDisabled) {
                        row.flags |= kLargeReferenceAuditInitiallyDisabled;
                        ++built.counters_.initiallyDisabledRows;
                    }
                    row.directWorldspaceStatus = ClassifyLink(
                        placedEntry->worldspace,
                        kWorldspace,
                        winningRecords,
                        row.directWorldspace);
                    row.directCellStatus = ClassifyLink(
                        placedEntry->cell,
                        kCell,
                        winningRecords,
                        row.directCell);
                    if (placedRecord->transform) {
                        row.hasPosition = true;
                        row.position = placedRecord->transform->position;
                        row.positionCell = PositionCell(
                            row.position,
                            row.positionStatus);
                    }
                }
                if (row.hasPosition && row.positionStatus !=
                        LargeReferenceAuditPositionStatus::valid) {
                    row.flags |= kLargeReferenceAuditPositionInvalid;
                    ++built.counters_.positionInvalidRows;
                } else if (!row.hasPosition) {
                    row.flags |= kLargeReferenceAuditPositionUnavailable;
                }

                const auto physicalIterator = std::lower_bound(
                    physicalOrder.begin(),
                    physicalOrder.end(),
                    row.reference.value,
                    [&physicalFacts](std::size_t index, std::uint32_t id) {
                        return physicalFacts[index].reference.value < id;
                    });
                const auto physicalBegin = static_cast<std::size_t>(
                    physicalIterator - physicalOrder.begin());
                auto physicalEnd = physicalBegin;
                while (physicalEnd < physicalOrder.size() &&
                    physicalFacts[physicalOrder[physicalEnd]].reference.value ==
                        row.reference.value) {
                    ++physicalEnd;
                }
                if (physicalBegin == physicalOrder.size() ||
                    physicalBegin == physicalEnd ||
                    physicalFacts[physicalOrder[physicalBegin]].reference.value !=
                        row.reference.value) {
                    row.physicalStatus = LargeReferenceAuditPhysicalStatus::missing;
                    row.effectivePhysicalBlockers = built.globalBlockers_;
                    row.flags |= kLargeReferenceAuditPhysicalMissing;
                    ++built.counters_.physicalMissing;
                } else if (physicalEnd - physicalBegin > 1u) {
                    row.physicalStatus = LargeReferenceAuditPhysicalStatus::ambiguous;
                    row.effectivePhysicalBlockers = built.globalBlockers_;
                    row.flags |= kLargeReferenceAuditPhysicalAmbiguous;
                    ++built.counters_.physicalAmbiguous;
                } else {
                    const auto& fact = physicalFacts[
                        physicalOrder[physicalBegin]];
                    row.physicalStatus = LargeReferenceAuditPhysicalStatus::found;
                    ++built.counters_.physicalFound;
                    row.physicalCell = fact.cell.cell;
                    row.physicalWorldspace = fact.cell.worldspace;
                    row.physicalCoordinates = fact.cell.coordinates;
                    row.rawPhysicalBlockers = fact.cell.rawBlockers;
                    row.effectivePhysicalBlockers = fact.cell.effectiveBlockers;
                    row.directWorldspaceMatchesPhysical = row.directWorldspace &&
                        fact.cell.worldspace &&
                        *row.directWorldspace == *fact.cell.worldspace;
                    row.directCellMatchesPhysical = row.directCell &&
                        *row.directCell == fact.cell.cell;
                    row.occurrenceWorldspaceMatchesDirect =
                        row.worldspaceStatus == LargeReferenceTargetStatus::live &&
                        row.directWorldspaceStatus ==
                            LargeReferenceAuditResolutionStatus::live &&
                        row.directWorldspace &&
                        *row.directWorldspace == row.worldspace;
                    row.occurrenceWorldspaceMatchesPhysical =
                        row.worldspaceStatus == LargeReferenceTargetStatus::live &&
                        fact.cell.worldspace &&
                        *fact.cell.worldspace == row.worldspace;
                    if (row.directWorldspaceMatchesPhysical)
                        ++built.counters_.directWorldspaceMatches;
                    else
                        row.flags |= kLargeReferenceAuditDirectWorldspaceMismatch;
                    if (row.worldspaceStatus == LargeReferenceTargetStatus::live &&
                        row.directWorldspaceStatus ==
                            LargeReferenceAuditResolutionStatus::live &&
                        !row.occurrenceWorldspaceMatchesDirect) {
                        row.flags |=
                            kLargeReferenceAuditOccurrenceDirectWorldspaceMismatch;
                        ++built.counters_.occurrenceDirectWorldspaceMismatches;
                    }
                    if (row.worldspaceStatus == LargeReferenceTargetStatus::live &&
                        fact.cell.worldspace &&
                        !row.occurrenceWorldspaceMatchesPhysical) {
                        row.flags |=
                            kLargeReferenceAuditOccurrencePhysicalWorldspaceMismatch;
                        ++built.counters_.occurrencePhysicalWorldspaceMismatches;
                    }
                    if (row.directCellMatchesPhysical)
                        ++built.counters_.directCellMatches;
                    else
                        row.flags |= kLargeReferenceAuditDirectCellMismatch;
                    if (fact.cell.coordinates) {
                        row.outerCellMatchesPhysicalCoordinates = SameCell(
                            row.outerCell,
                            *fact.cell.coordinates);
                        row.containingCellMatchesPhysicalCoordinates = SameCell(
                            row.containingCell,
                            *fact.cell.coordinates);
                        if (!row.outerCellMatchesPhysicalCoordinates)
                            row.flags |= kLargeReferenceAuditOuterCellMismatch;
                        if (!row.containingCellMatchesPhysicalCoordinates)
                            row.flags |= kLargeReferenceAuditContainingCellMismatch;
                        if (row.positionCell)
                            row.positionCellMatchesPhysicalCoordinates =
                                *row.positionCell == *fact.cell.coordinates;
                        if (row.positionCell &&
                            !row.positionCellMatchesPhysicalCoordinates) {
                            row.flags |= kLargeReferenceAuditPositionCellMismatch;
                            ++built.counters_.positionCoordinateMismatches;
                        }
                    } else {
                        row.flags |= kLargeReferenceAuditOuterCellMismatch |
                            kLargeReferenceAuditContainingCellMismatch;
                    }
                    if (!row.outerCellMatchesPhysicalCoordinates)
                        ++built.counters_.outerCoordinateMismatches;
                    if (!row.containingCellMatchesPhysicalCoordinates)
                        ++built.counters_.containingCoordinateMismatches;
                }
                if (row.effectivePhysicalBlockers !=
                        PhysicalReferenceBlocker::none) {
                    row.flags |= kLargeReferenceAuditPhysicalBlocked;
                    ++built.counters_.physicalBlockedRows;
                }

                const bool comparable = row.groupIndex.has_value();
                const bool unique = comparable &&
                    row.placedDecoded &&
                    row.kind == PhysicalReferenceKind::object &&
                    row.childGroupType == kCellTemporaryChildrenGroup &&
                    !row.persistent && !row.hasEnableParent &&
                    !row.initiallyDisabled && row.physicalStatus ==
                        LargeReferenceAuditPhysicalStatus::found &&
                    !HasAuthoringPhysicalBlocker(row.effectivePhysicalBlockers) &&
                    row.directWorldspaceStatus ==
                        LargeReferenceAuditResolutionStatus::live &&
                    row.directCellStatus ==
                        LargeReferenceAuditResolutionStatus::live &&
                    row.directWorldspaceMatchesPhysical &&
                    row.directCellMatchesPhysical &&
                    row.occurrenceWorldspaceMatchesDirect &&
                    row.occurrenceWorldspaceMatchesPhysical &&
                    row.outerEqualsContaining &&
                    row.outerCellMatchesPhysicalCoordinates &&
                    row.containingCellMatchesPhysicalCoordinates &&
                    row.positionStatus == LargeReferenceAuditPositionStatus::valid &&
                    row.positionCellMatchesPhysicalCoordinates &&
                    row.occurrenceFlags == 0u && !row.duplicateGridBlock;
                // Duplicate pair flags are independently retained above and
                // are a strict authoring-match blocker.
                const bool duplicate = row.groupIndex &&
                    (built.groups_[*row.groupIndex].sameDefinitionDuplicate ||
                     built.groups_[*row.groupIndex].crossDefinitionDuplicate);
                const bool strictUnique = unique && !duplicate;
                if (!comparable) {
                    row.status = LargeReferenceAuditRowStatus::notComparable;
                    ++built.counters_.notComparable;
                } else if (strictUnique) {
                    row.status = LargeReferenceAuditRowStatus::uniqueAuthoringMatch;
                    ++built.counters_.uniqueAuthoringMatches;
                } else {
                    row.status = LargeReferenceAuditRowStatus::authoringMismatch;
                    ++built.counters_.authoringMismatches;
                }
                built.rows_.push_back(std::move(row));
            }
            built.counters_.occurrences = built.rows_.size();

            built.storage_.rowBytes = sizeof(LargeReferenceAuditRow);
            built.storage_.groupBytes = sizeof(LargeReferenceAuditGroup);
            built.storage_.cellBytes = sizeof(LargeReferenceAuditCell);
            if (MultiplyWouldOverflow(
                    built.rows_.capacity(), sizeof(LargeReferenceAuditRow)) ||
                MultiplyWouldOverflow(
                    built.groups_.capacity(), sizeof(LargeReferenceAuditGroup)) ||
                MultiplyWouldOverflow(
                    built.cells_.capacity(), sizeof(LargeReferenceAuditCell))) {
                return Limit("large-reference audit retained-byte overflow");
            }
            built.storage_.rowStorageBytes =
                built.rows_.capacity() * sizeof(LargeReferenceAuditRow);
            built.storage_.groupStorageBytes =
                built.groups_.capacity() * sizeof(LargeReferenceAuditGroup);
            built.storage_.cellStorageBytes =
                built.cells_.capacity() * sizeof(LargeReferenceAuditCell);
            built.storage_.snapshotBytes = built.snapshotDescriptor_.capacity() +
                (built.snapshotDescriptor_.empty() ? 0u : 1u);
            std::size_t owned = built.storage_.rowStorageBytes;
            if (AddWouldOverflow(owned, built.storage_.groupStorageBytes))
                return Limit("large-reference audit retained-byte overflow");
            owned += built.storage_.groupStorageBytes;
            if (AddWouldOverflow(owned, built.storage_.cellStorageBytes))
                return Limit("large-reference audit retained-byte overflow");
            owned += built.storage_.cellStorageBytes;
            if (AddWouldOverflow(owned, built.storage_.snapshotBytes))
                return Limit("large-reference audit retained-byte overflow");
            owned += built.storage_.snapshotBytes;
            built.storage_.estimatedOwnedBytes = owned;
            if (owned > limits.maximumRetainedBytes) {
                return Limit("large-reference audit retained-byte cap exceeded");
            }
            LargeReferenceAuditResult result;
            result.status = LargeReferenceAuditStatus::ready;
            result.audit = std::move(built);
            return result;
        } catch (const std::bad_alloc&) {
            LargeReferenceAuditResult result;
            result.status = LargeReferenceAuditStatus::allocationFailure;
            return result;
        } catch (const std::length_error&) {
            LargeReferenceAuditResult result;
            result.status = LargeReferenceAuditStatus::allocationFailure;
            return result;
        }
    }
}
