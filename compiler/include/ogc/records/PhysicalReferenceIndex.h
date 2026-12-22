#pragma once

#include "ogc/records/EnableStateGraph.h"
#include "ogc/records/PlacedReferenceRecords.h"
#include "ogc/records/WinningRecordIndex.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace ogc
{
    enum class PhysicalReferenceBlocker : std::uint32_t
    {
        none = 0u,
        malformedCell = 1u << 0u,
        ambiguousCoordinates = 1u << 1u,
        incompleteDirectInventory = 1u << 2u,
        persistentAttachmentUnknown = 1u << 3u,
        visibleDistantAttachmentUnknown = 1u << 4u,
        enableStateRuntimeUnknown = 1u << 5u,
        largeReferenceMergeUnknown = 1u << 6u,
        unsupportedChildGroup = 1u << 7u,
    };

    [[nodiscard]] constexpr PhysicalReferenceBlocker operator|(
        PhysicalReferenceBlocker left,
        PhysicalReferenceBlocker right) noexcept
    {
        return static_cast<PhysicalReferenceBlocker>(
            static_cast<std::uint32_t>(left) |
            static_cast<std::uint32_t>(right));
    }

    constexpr PhysicalReferenceBlocker& operator|=(
        PhysicalReferenceBlocker& left,
        PhysicalReferenceBlocker right) noexcept
    {
        left = left | right;
        return left;
    }

    [[nodiscard]] constexpr bool HasPhysicalReferenceBlocker(
        PhysicalReferenceBlocker value,
        PhysicalReferenceBlocker blocker) noexcept
    {
        return (static_cast<std::uint32_t>(value) &
                static_cast<std::uint32_t>(blocker)) != 0u;
    }

    enum class PhysicalReferenceKind : std::uint8_t
    {
        object,
        npc,
    };

    struct PhysicalReferenceRow
    {
        WinningRecordId reference;
        WinningRecordId base;
        std::array<float, 3> position{};
        std::array<float, 3> rotationRadians{};
        float scale{ 1.0F };
        std::uint32_t recordFlags{};
        std::uint8_t childGroupType{};
        PhysicalReferenceKind kind{ PhysicalReferenceKind::object };
        bool hasEnableParent{};
        bool initiallyDisabled{};
    };
    static_assert(sizeof(PhysicalReferenceRow) == 44u);

    enum class PhysicalCellLookupStatus
    {
        found,
        missingCell,
        identityMismatch,
    };

    struct PhysicalCellBucketView
    {
        WinningRecordId cell;
        std::optional<WinningRecordId> worldspace;
        std::optional<std::array<std::int32_t, 2>> coordinates;
        std::optional<std::uint16_t> cellFlags;
        PhysicalReferenceBlocker blockers{ PhysicalReferenceBlocker::none };
        // Blockers authored by this CELL bucket before the index-wide blocker
        // set is applied. `blockers` remains the effective view for existing
        // callers; this field makes the distinction auditable to downstream
        // authoring inventories.
        PhysicalReferenceBlocker rawBlockers{
            PhysicalReferenceBlocker::none };
        std::span<const PhysicalReferenceRow> directReferences;
    };

    struct PhysicalCellLookup
    {
        PhysicalCellLookupStatus status{ PhysicalCellLookupStatus::missingCell };
        std::optional<PhysicalCellBucketView> bucket;
    };

    struct PhysicalReferenceIndexCounters
    {
        std::size_t winningCells{};
        std::size_t cellBuckets{};
        std::size_t interiorCells{};
        std::size_t exteriorCells{};
        std::size_t malformedCells{};
        std::size_t ambiguousCoordinateCells{};
        std::size_t blockedCells{};
        std::size_t incompleteDirectCells{};
        std::size_t persistentAttachmentUnknownCells{};
        std::size_t visibleDistantAttachmentUnknownCells{};
        std::size_t enableStateRuntimeUnknownCells{};
        std::size_t inputReferenceEntries{};
        std::size_t decodedReferences{};
        std::size_t indexedDirectReferences{};
        std::size_t deletedReferencesExcluded{};
        std::size_t localizedNonDecodedReferences{};
        std::size_t globalNonDecodedReferences{};
        std::size_t decodedReferencesRejected{};
        std::size_t persistentChildReferences{};
        std::size_t temporaryChildReferences{};
        std::size_t visibleDistantChildReferences{};
        std::size_t enableParentReferences{};
        std::size_t initiallyDisabledReferences{};
        std::size_t largeReferenceUnknownCells{};
        std::size_t unsupportedChildGroupReferences{};
    };

    struct PhysicalReferenceIndexStorage
    {
        std::size_t bucketCount{};
        std::size_t referenceRowCount{};
        std::size_t bucketBytes{};
        std::size_t referenceRowBytes{};
        std::size_t bucketStorageBytes{};
        std::size_t referenceStorageBytes{};
        std::size_t denseLookupStorageBytes{};
        std::size_t estimatedOwnedBytes{};
    };

    // Immutable authoring index. A row only states that a decoded winning
    // record directly names a CELL. Blockers deny scene-readiness; neither a
    // group relationship nor XESP is converted into runtime membership.
    class PhysicalReferenceIndex
    {
    public:
        [[nodiscard]] static LoadOrderResult<PhysicalReferenceIndex> Create(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginIndex> indexes,
            const FormIdResolver& resolver,
            const WinningRecordIndex& winningRecords,
            const PlacedReferenceInventory& placedReferences,
            const EnableStateAuthoringGraph* enableStateGraph = nullptr);

        [[nodiscard]] PhysicalCellLookup LookupCell(
            std::optional<WinningRecordId> worldspace,
            WinningRecordId cell,
            std::optional<std::array<std::int32_t, 2>> coordinates) const;
        [[nodiscard]] std::size_t CellCount() const noexcept;
        [[nodiscard]] std::optional<PhysicalCellBucketView> CellAt(
            std::size_t index) const noexcept;
        [[nodiscard]] const PhysicalReferenceIndexCounters& Counters()
            const noexcept;
        [[nodiscard]] PhysicalReferenceIndexStorage Storage() const noexcept;
        [[nodiscard]] PhysicalReferenceBlocker GlobalBlockers() const noexcept;

    private:
        struct CellBucket
        {
            WinningRecordId cell;
            std::optional<WinningRecordId> worldspace;
            std::optional<std::array<std::int32_t, 2>> coordinates;
            std::optional<std::uint16_t> cellFlags;
            PhysicalReferenceBlocker blockers{ PhysicalReferenceBlocker::none };
            std::uint32_t firstReference{};
            std::uint32_t referenceCount{};
        };

        std::vector<CellBucket> buckets_;
        std::vector<PhysicalReferenceRow> references_;
        std::vector<std::uint32_t> bucketByWinningId_;
        PhysicalReferenceIndexCounters counters_;
        PhysicalReferenceBlocker globalBlockers_{
            PhysicalReferenceBlocker::none };

        [[nodiscard]] PhysicalCellBucketView View(
            const CellBucket& bucket) const noexcept;
    };
}
