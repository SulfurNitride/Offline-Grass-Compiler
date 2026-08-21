#pragma once

#include "ogc/LargeReferenceOccurrences.h"
#include "ogc/PhysicalReferenceIndex.h"
#include "ogc/PlacedReferenceRecords.h"
#include "ogc/WinningRecordIndex.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    // These are caller-narrowable defensive policies. They are not Skyrim,
    // Havok, or native large-reference merge limits.
    inline constexpr std::size_t kMaximumLargeReferenceAuditOccurrences =
        4u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumLargeReferenceAuditGroups =
        4u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumLargeReferenceAuditCells =
        4u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumLargeReferenceAuditWorkItems =
        16u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumLargeReferenceAuditWorkBytes =
        512u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumLargeReferenceAuditRetainedBytes =
        512u * 1024u * 1024u;

    enum class LargeReferenceAuditResolutionStatus : std::uint8_t
    {
        notAvailable,
        live,
        missing,
        deleted,
        invalidType,
        invalidFormId,
    };

    enum class LargeReferenceAuditPhysicalStatus : std::uint8_t
    {
        notAvailable,
        missing,
        found,
        ambiguous,
    };

    enum class LargeReferenceAuditPositionStatus : std::uint8_t
    {
        notAvailable,
        valid,
        nonFinite,
        outOfRange,
    };

    enum class LargeReferenceAuditRowStatus : std::uint8_t
    {
        notComparable,
        authoringMismatch,
        uniqueAuthoringMatch,
    };

    // Independent facts are retained as bits. In particular, the two
    // runtime/merge unknown bits are unconditional nonclaims, including on a
    // row that happens to be a unique authoring match.
    inline constexpr std::uint64_t kLargeReferenceAuditRuntimeMembershipUnknown =
        1ull << 0u;
    inline constexpr std::uint64_t kLargeReferenceAuditNativeMergeUnknown =
        1ull << 1u;
    inline constexpr std::uint64_t kLargeReferenceAuditWorldspaceNotLive =
        1ull << 2u;
    inline constexpr std::uint64_t kLargeReferenceAuditReferenceNotLive =
        1ull << 3u;
    inline constexpr std::uint64_t kLargeReferenceAuditPlacedMissing =
        1ull << 4u;
    inline constexpr std::uint64_t kLargeReferenceAuditPlacedUnavailable =
        1ull << 5u;
    inline constexpr std::uint64_t kLargeReferenceAuditDirectWorldspaceMismatch =
        1ull << 6u;
    inline constexpr std::uint64_t kLargeReferenceAuditDirectCellMismatch =
        1ull << 7u;
    inline constexpr std::uint64_t kLargeReferenceAuditPhysicalMissing =
        1ull << 8u;
    inline constexpr std::uint64_t kLargeReferenceAuditPhysicalAmbiguous =
        1ull << 9u;
    inline constexpr std::uint64_t kLargeReferenceAuditOuterContainingMismatch =
        1ull << 10u;
    inline constexpr std::uint64_t kLargeReferenceAuditOuterCellMismatch =
        1ull << 11u;
    inline constexpr std::uint64_t kLargeReferenceAuditContainingCellMismatch =
        1ull << 12u;
    inline constexpr std::uint64_t kLargeReferenceAuditPositionUnavailable =
        1ull << 13u;
    inline constexpr std::uint64_t kLargeReferenceAuditPositionInvalid =
        1ull << 14u;
    inline constexpr std::uint64_t kLargeReferenceAuditPositionCellMismatch =
        1ull << 15u;
    inline constexpr std::uint64_t kLargeReferenceAuditDuplicateSameDefinition =
        1ull << 16u;
    inline constexpr std::uint64_t kLargeReferenceAuditDuplicateCrossDefinition =
        1ull << 17u;
    inline constexpr std::uint64_t kLargeReferenceAuditActorCollisionUnsupported =
        1ull << 18u;
    inline constexpr std::uint64_t kLargeReferenceAuditPersistentGroupUnknown =
        1ull << 19u;
    inline constexpr std::uint64_t kLargeReferenceAuditVisibleDistantGroupUnknown =
        1ull << 20u;
    inline constexpr std::uint64_t kLargeReferenceAuditUnknownGroup =
        1ull << 21u;
    inline constexpr std::uint64_t kLargeReferenceAuditPersistentFlag =
        1ull << 22u;
    inline constexpr std::uint64_t kLargeReferenceAuditEnableParent =
        1ull << 23u;
    inline constexpr std::uint64_t kLargeReferenceAuditInitiallyDisabled =
        1ull << 24u;
    inline constexpr std::uint64_t kLargeReferenceAuditPhysicalBlocked =
        1ull << 25u;
    inline constexpr std::uint64_t kLargeReferenceAuditDuplicateGridCell =
        1ull << 26u;
    inline constexpr std::uint64_t
        kLargeReferenceAuditOccurrenceDirectWorldspaceMismatch = 1ull << 27u;
    inline constexpr std::uint64_t
        kLargeReferenceAuditOccurrencePhysicalWorldspaceMismatch = 1ull << 28u;

    struct LargeReferenceAuditLimits
    {
        // maximumWorkItems covers the conservative element-count upper bound
        // for indexed input and simultaneously live scratch vectors.
        // maximumWorkBytes covers the simultaneously live scratch vectors
        // used by the build (locator, physical fact/order, pair-member, and
        // group-index element capacities). It excludes allocator bookkeeping
        // and stack frames, which are not measured by this API.
        std::size_t maximumOccurrences{
            kMaximumLargeReferenceAuditOccurrences };
        std::size_t maximumGroups{ kMaximumLargeReferenceAuditGroups };
        std::size_t maximumCells{ kMaximumLargeReferenceAuditCells };
        std::size_t maximumWorkItems{
            kMaximumLargeReferenceAuditWorkItems };
        std::size_t maximumWorkBytes{
            kMaximumLargeReferenceAuditWorkBytes };
        std::size_t maximumRetainedBytes{
            kMaximumLargeReferenceAuditRetainedBytes };
    };

    struct LargeReferenceAuditGroup
    {
        WinningRecordId worldspace;
        WinningRecordId reference;
        std::size_t occurrenceCount{};
        std::size_t distinctSourceDefinitions{};
        bool sameDefinitionDuplicate{};
        bool crossDefinitionDuplicate{};
    };

    struct LargeReferenceAuditCell
    {
        WinningRecordId cell;
        std::optional<WinningRecordId> worldspace;
        std::optional<std::array<std::int32_t, 2>> coordinates;
        std::optional<std::uint16_t> cellFlags;
        PhysicalReferenceBlocker rawBlockers{ PhysicalReferenceBlocker::none };
        PhysicalReferenceBlocker effectiveBlockers{
            PhysicalReferenceBlocker::none };
        std::size_t physicalCellIndex{};
        std::size_t directReferenceCount{};
    };

    struct LargeReferenceAuditRow
    {
        std::size_t occurrenceIndex{};
        std::uint32_t definitionIndex{};
        std::uint32_t blockIndex{};
        std::uint32_t sourcePluginIndex{};
        std::uint32_t sourceRecordIndex{};
        std::uint32_t sourceSubrecordIndex{};
        std::uint32_t sourceRnamIndex{};
        std::uint32_t sourceEntryIndex{};
        std::uint32_t rawWorldspaceFormId{};
        std::uint32_t rawReferenceFormId{};
        LargeReferenceTargetStatus worldspaceStatus{
            LargeReferenceTargetStatus::missing };
        LargeReferenceTargetStatus referenceStatus{
            LargeReferenceTargetStatus::missing };
        WinningRecordId worldspace{ kNoLargeReferenceWinningRecord };
        WinningRecordId reference{ kNoLargeReferenceWinningRecord };
        WorldspaceLargeReferenceCell outerCell;
        WorldspaceLargeReferenceCell containingCell;
        std::uint8_t occurrenceFlags{};
        bool duplicateGridBlock{};
        bool outerEqualsContaining{};
        std::optional<std::size_t> groupIndex;
        LargeReferenceAuditRowStatus status{
            LargeReferenceAuditRowStatus::notComparable };
        std::uint64_t flags{
            kLargeReferenceAuditRuntimeMembershipUnknown |
            kLargeReferenceAuditNativeMergeUnknown };

        bool placedEntryPresent{};
        std::optional<std::size_t> placedInventoryIndex;
        PlacedReferenceInventoryStatus placedStatus{
            PlacedReferenceInventoryStatus::missingRequiredData };
        bool placedDecoded{};
        PhysicalReferenceKind kind{ PhysicalReferenceKind::object };
        std::uint32_t childGroupType{};
        bool persistent{};
        bool initiallyDisabled{};
        bool hasEnableParent{};

        LargeReferenceAuditResolutionStatus directWorldspaceStatus{
            LargeReferenceAuditResolutionStatus::notAvailable };
        LargeReferenceAuditResolutionStatus directCellStatus{
            LargeReferenceAuditResolutionStatus::notAvailable };
        std::optional<WinningRecordId> directWorldspace;
        std::optional<WinningRecordId> directCell;

        LargeReferenceAuditPhysicalStatus physicalStatus{
            LargeReferenceAuditPhysicalStatus::notAvailable };
        std::optional<WinningRecordId> physicalCell;
        std::optional<WinningRecordId> physicalWorldspace;
        std::optional<std::array<std::int32_t, 2>> physicalCoordinates;
        PhysicalReferenceBlocker rawPhysicalBlockers{
            PhysicalReferenceBlocker::none };
        PhysicalReferenceBlocker effectivePhysicalBlockers{
            PhysicalReferenceBlocker::none };

        std::array<float, 3> position{};
        bool hasPosition{};
        LargeReferenceAuditPositionStatus positionStatus{
            LargeReferenceAuditPositionStatus::notAvailable };
        std::optional<std::array<std::int32_t, 2>> positionCell;
        bool directWorldspaceMatchesPhysical{};
        bool directCellMatchesPhysical{};
        // These compare the serialized RNAM/definition worldspace with each
        // independent final/direct and physical source. They are authoring
        // diagnostics only; they do not establish native merge membership.
        bool occurrenceWorldspaceMatchesDirect{};
        bool occurrenceWorldspaceMatchesPhysical{};
        bool outerCellMatchesPhysicalCoordinates{};
        bool containingCellMatchesPhysicalCoordinates{};
        bool positionCellMatchesPhysicalCoordinates{};
    };

    struct LargeReferenceAuditCounters
    {
        std::size_t occurrences{};
        std::size_t comparablePairs{};
        std::size_t groups{};
        std::size_t sameDefinitionDuplicates{};
        std::size_t crossDefinitionDuplicates{};
        std::size_t uniqueAuthoringMatches{};
        std::size_t authoringMismatches{};
        std::size_t notComparable{};
        std::size_t placedEntriesPresent{};
        std::size_t placedEntriesMissing{};
        std::size_t placedEntriesUnavailable{};
        std::size_t worldspaceNotLiveRows{};
        std::size_t referenceNotLiveRows{};
        std::size_t physicalFound{};
        std::size_t physicalMissing{};
        std::size_t physicalAmbiguous{};
        std::size_t directWorldspaceMatches{};
        std::size_t directCellMatches{};
        std::size_t occurrenceDirectWorldspaceMismatches{};
        std::size_t occurrencePhysicalWorldspaceMismatches{};
        std::size_t physicalBlockedRows{};
        std::size_t actorRows{};
        std::size_t persistentGroupRows{};
        std::size_t visibleDistantGroupRows{};
        std::size_t unknownGroupRows{};
        std::size_t persistentFlagRows{};
        std::size_t enableParentRows{};
        std::size_t initiallyDisabledRows{};
        std::size_t outerContainingMismatches{};
        std::size_t outerCoordinateMismatches{};
        std::size_t containingCoordinateMismatches{};
        std::size_t positionInvalidRows{};
        std::size_t positionCoordinateMismatches{};
    };

    struct LargeReferenceAuditStorage
    {
        std::size_t rowBytes{};
        std::size_t groupBytes{};
        std::size_t cellBytes{};
        std::size_t rowStorageBytes{};
        std::size_t groupStorageBytes{};
        std::size_t cellStorageBytes{};
        std::size_t snapshotBytes{};
        // Peak scratch-vector element storage observed during construction;
        // this is separate from retained output ownership below.
        std::size_t workStorageBytes{};
        std::size_t estimatedOwnedBytes{};
    };

    struct LargeReferenceAuditResult;

    class LargeReferenceAuditIndex
    {
    public:
        [[nodiscard]] std::span<const LargeReferenceAuditRow> Rows()
            const noexcept;
        [[nodiscard]] std::span<const LargeReferenceAuditGroup> Groups()
            const noexcept;
        [[nodiscard]] std::span<const LargeReferenceAuditCell> Cells()
            const noexcept;
        [[nodiscard]] const LargeReferenceAuditCounters& Counters()
            const noexcept;
        [[nodiscard]] const LargeReferenceAuditStorage& Storage()
            const noexcept;
        [[nodiscard]] PhysicalReferenceBlocker GlobalBlockers()
            const noexcept;
        [[nodiscard]] std::string_view SnapshotDescriptor()
            const noexcept;

    private:
        friend struct LargeReferenceAuditResult;
        friend LargeReferenceAuditResult BuildLargeReferenceAuditIndex(
            const LargeReferenceOccurrenceIndex&,
            const PlacedReferenceInventory&,
            const PhysicalReferenceIndex&,
            const WinningRecordIndex&,
            const LargeReferenceAuditLimits&);

        std::vector<LargeReferenceAuditRow> rows_;
        std::vector<LargeReferenceAuditGroup> groups_;
        std::vector<LargeReferenceAuditCell> cells_;
        LargeReferenceAuditCounters counters_;
        LargeReferenceAuditStorage storage_;
        PhysicalReferenceBlocker globalBlockers_{
            PhysicalReferenceBlocker::none };
        std::string snapshotDescriptor_;
    };

    enum class LargeReferenceAuditStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct LargeReferenceAuditResult
    {
        LargeReferenceAuditStatus status{
            LargeReferenceAuditStatus::invalidInput };
        LargeReferenceAuditIndex audit;
        std::size_t rowIndex{};
        std::size_t groupIndex{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == LargeReferenceAuditStatus::ready;
        }
    };

    // Builds a diagnostic-only authoring comparison. It preserves occurrence
    // order, never chooses a merge winner, and never establishes scene or
    // runtime membership. Returned spans remain valid while `audit` is alive
    // and unmoved.
    [[nodiscard]] LargeReferenceAuditResult BuildLargeReferenceAuditIndex(
        const LargeReferenceOccurrenceIndex& occurrences,
        const PlacedReferenceInventory& placedReferences,
        const PhysicalReferenceIndex& physicalReferences,
        const WinningRecordIndex& winningRecords,
        const LargeReferenceAuditLimits& limits = {});
}
