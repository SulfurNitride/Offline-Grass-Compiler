#pragma once

#include "ogc/records/WinningRecordIndex.h"
#include "ogc/records/WorldspaceRecords.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    inline constexpr WinningRecordId kNoLargeReferenceWinningRecord{
        std::numeric_limits<std::uint32_t>::max(),
    };

    enum class LargeReferenceTargetStatus : std::uint8_t
    {
        live,
        missing,
        deleted,
        invalidType,
        invalidFormId,
    };

    struct LargeReferenceResolvedTarget
    {
        WinningRecordId winningRecord{ kNoLargeReferenceWinningRecord };
        LargeReferenceTargetStatus status{
            LargeReferenceTargetStatus::missing };

        [[nodiscard]] std::optional<WinningRecordId> WinningRecord()
            const noexcept;
    };
    static_assert(sizeof(LargeReferenceResolvedTarget) == 8u);

    inline constexpr std::uint8_t kLargeReferenceDuplicateGrid = 1u << 0u;
    inline constexpr std::uint8_t kLargeReferenceDuplicateFormId = 1u << 0u;
    inline constexpr std::uint8_t kLargeReferenceDuplicateExact = 1u << 1u;
    inline constexpr std::uint8_t kLargeReferenceCoordinateMismatch = 1u << 2u;

    struct LargeReferenceDefinitionRow
    {
        std::uint32_t rawWorldspaceFormId{};
        std::uint32_t recordFlags{};
        std::uint32_t sourcePluginIndex{};
        std::uint32_t sourceRecordIndex{};
        std::uint32_t firstBlockIndex{};
        std::uint32_t blockCount{};
        std::uint32_t firstOccurrenceIndex{};
        std::uint32_t occurrenceCount{};
        LargeReferenceResolvedTarget worldspace;
    };
    static_assert(sizeof(LargeReferenceDefinitionRow) == 40u);

    struct LargeReferenceBlockRow
    {
        std::uint32_t definitionIndex{};
        WorldspaceLargeReferenceCell outerCell;
        std::uint32_t sourceSubrecordIndex{};
        std::uint32_t sourceRnamIndex{};
        std::uint32_t firstOccurrenceIndex{};
        std::uint32_t occurrenceCount{};
        std::uint8_t flags{};

        [[nodiscard]] bool DuplicateGridCell() const noexcept;
    };
    static_assert(sizeof(LargeReferenceBlockRow) == 28u);

    struct LargeReferenceOccurrenceRow
    {
        std::uint32_t definitionIndex{};
        std::uint32_t blockIndex{};
        std::uint32_t rawReferenceFormId{};
        LargeReferenceResolvedTarget reference;
        WorldspaceLargeReferenceCell outerCell;
        WorldspaceLargeReferenceCell containingCell;
        std::uint32_t sourceEntryIndex{};
        std::uint8_t flags{};

        [[nodiscard]] bool DuplicateReferenceFormId() const noexcept;
        [[nodiscard]] bool DuplicateExactEntry() const noexcept;
        [[nodiscard]] bool FilteredOutCandidate() const noexcept;
    };
    static_assert(sizeof(LargeReferenceOccurrenceRow) == 36u);

    struct LargeReferenceOccurrenceCounters
    {
        std::size_t definitions{};
        std::size_t blocks{};
        std::size_t occurrences{};
        std::size_t liveWorldspaces{};
        std::size_t missingWorldspaces{};
        std::size_t deletedWorldspaces{};
        std::size_t invalidWorldspaceTypes{};
        std::size_t invalidWorldspaceFormIds{};
        std::size_t liveReferences{};
        std::size_t missingReferences{};
        std::size_t deletedReferences{};
        std::size_t invalidReferenceTypes{};
        std::size_t invalidReferenceFormIds{};
        std::size_t duplicateGridBlocks{};
        std::size_t duplicateReferenceFormIds{};
        std::size_t duplicateExactEntries{};
        std::size_t coordinateMismatchCandidates{};
    };

    struct LargeReferenceOccurrenceStorage
    {
        std::size_t definitionRowBytes{};
        std::size_t blockRowBytes{};
        std::size_t occurrenceRowBytes{};
        std::size_t usedDefinitionBytes{};
        std::size_t usedBlockBytes{};
        std::size_t usedOccurrenceBytes{};
        std::size_t reservedDefinitionBytes{};
        std::size_t reservedBlockBytes{};
        std::size_t reservedOccurrenceBytes{};
        std::size_t snapshotDescriptorBytes{};
        std::size_t logicalUsedBytes{};
    };

    // Immutable raw-occurrence inventory. Coordinate mismatches are marked as
    // confirmed filter candidates, but no row is merged, deduplicated,
    // reordered, attached, or classified as scene membership.
    class LargeReferenceOccurrenceIndex
    {
    public:
        [[nodiscard]] static LoadOrderResult<LargeReferenceOccurrenceIndex>
            Create(
                std::span<const WorldspaceLargeReferenceDefinition> definitions,
                const FormIdResolver& resolver,
                const WinningRecordIndex& winningRecords);

        [[nodiscard]] std::span<const LargeReferenceDefinitionRow> Definitions()
            const noexcept;
        [[nodiscard]] std::span<const LargeReferenceBlockRow> Blocks()
            const noexcept;
        [[nodiscard]] std::span<const LargeReferenceOccurrenceRow> Occurrences()
            const noexcept;
        [[nodiscard]] const LargeReferenceOccurrenceCounters& Counters()
            const noexcept;
        [[nodiscard]] LargeReferenceOccurrenceStorage Storage() const noexcept;
        [[nodiscard]] std::string_view SnapshotDescriptor() const noexcept;

    private:
        std::vector<LargeReferenceDefinitionRow> definitions_;
        std::vector<LargeReferenceBlockRow> blocks_;
        std::vector<LargeReferenceOccurrenceRow> occurrences_;
        LargeReferenceOccurrenceCounters counters_;
        std::string snapshotDescriptor_;
    };
}
