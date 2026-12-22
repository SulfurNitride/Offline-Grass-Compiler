#pragma once

#include "ogc/records/GrassRecords.h"
#include "ogc/records/LoadOrder.h"
#include "ogc/records/PluginScanner.h"
#include "ogc/records/WinningRecordIndex.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr std::uint32_t kPlacedReferenceDeleted = 0x00000020u;
    inline constexpr std::uint32_t kPlacedReferencePersistent = 0x00000400u;
    inline constexpr std::uint32_t kPlacedReferenceInitiallyDisabled =
        0x00000800u;
    inline constexpr std::uint32_t kCellPersistentChildrenGroup = 8u;
    inline constexpr std::uint32_t kCellTemporaryChildrenGroup = 9u;
    inline constexpr std::uint32_t kCellVisibleDistantChildrenGroup = 10u;

    enum class PlacedReferenceKind
    {
        object,
        npc,
    };

    struct PlacedReferenceTransform
    {
        std::array<float, 3> position{};
        std::array<float, 3> rotationRadians{};
    };

    struct PlacedReferenceEnableParent
    {
        std::uint32_t parentFormId{};
        std::uint8_t flags{};
        std::array<std::uint8_t, 3> trailingBytes{};
    };

    struct PlacedReferenceRecord
    {
        PlacedReferenceKind kind{ PlacedReferenceKind::object };
        std::uint32_t formId{};
        std::uint32_t flags{};
        std::uint32_t worldspaceFormId{};
        std::uint32_t cellFormId{};
        std::uint32_t cellChildGroupType{};
        bool deleted{};
        bool persistent{};
        bool initiallyDisabled{};
        std::optional<std::uint32_t> baseFormId;
        std::optional<PlacedReferenceTransform> transform;
        std::optional<float> rawScale;
        float declaredScale{ 1.0F };
        std::optional<PlacedReferenceEnableParent> enableParent;
        std::optional<std::uint32_t> ownerFormId;
        std::optional<std::int32_t> factionRank;
    };

    enum class PlacedReferenceInventoryStatus
    {
        decoded,
        deleted,
        missingRequiredData,
        malformedPayload,
        malformedRecord,
        unresolvedReference,
        missingBaseRecord,
        deletedBaseRecord,
        invalidBaseType,
    };

    struct PlacedReferenceInventoryEntry
    {
        WinningRecordId id;
        FormKey key;
        std::size_t pluginIndex{};
        std::size_t recordIndex{};
        PlacedReferenceInventoryStatus status{
            PlacedReferenceInventoryStatus::decoded };
        std::optional<PlacedReferenceRecord> record;
        std::optional<FormKey> base;
        std::optional<FormKey> worldspace;
        std::optional<FormKey> cell;
        std::optional<FormKey> enableParent;
        std::optional<FormKey> owner;
        std::optional<std::uint32_t> baseType;
        std::string error;

        [[nodiscard]] const PlacedReferenceRecord* DecodedRecord()
            const noexcept
        {
            return status == PlacedReferenceInventoryStatus::decoded && record ?
                &*record : nullptr;
        }
    };

    struct PlacedReferenceInventoryCounters
    {
        std::size_t winningObjects{};
        std::size_t winningNpcs{};
        std::size_t decoded{};
        std::size_t deleted{};
        std::size_t missingRequiredData{};
        std::size_t malformedPayloads{};
        std::size_t malformedRecords{};
        std::size_t unresolvedReferences{};
        std::size_t missingBaseRecords{};
        std::size_t deletedBaseRecords{};
        std::size_t invalidBaseTypes{};
        std::size_t persistentFlags{};
        std::size_t initiallyDisabledFlags{};
        std::size_t persistentChildGroups{};
        std::size_t temporaryChildGroups{};
        std::size_t visibleDistantChildGroups{};
        std::size_t missingChildGroups{};
        std::size_t enableParents{};
        std::size_t gameplayOwners{};
    };

    struct PlacedReferenceInventory
    {
        std::vector<PlacedReferenceInventoryEntry> entries;
        PlacedReferenceInventoryCounters counters;
    };

    // Deleted winners are tombstones and intentionally do not require NAME or
    // DATA. Active REFR/ACHR records require exactly one of each.
    [[nodiscard]] bool IsValidPlacedReferenceBaseType(
        PlacedReferenceKind kind,
        std::uint32_t type) noexcept;
    [[nodiscard]] DecodeResult<PlacedReferenceRecord> DecodePlacedReferenceRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record);

    // This is a plugin-data inventory only. Resolved links and physical group
    // provenance do not imply runtime enable state, cell attachment, or
    // collision membership.
    [[nodiscard]] LoadOrderResult<PlacedReferenceInventory>
        BuildWinningPlacedReferenceInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginHeader> headers,
            std::span<const PluginIndex> indexes);

    // Reuses an already-resolved load-order snapshot. This avoids duplicating
    // the winning-record vector and resolver in diagnostic/indexing callers.
    [[nodiscard]] LoadOrderResult<PlacedReferenceInventory>
        BuildWinningPlacedReferenceInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginIndex> indexes,
            std::span<const ResolvedRecord> winners,
            const FormIdResolver& resolver);

    [[nodiscard]] LoadOrderResult<PlacedReferenceInventory>
        BuildWinningPlacedReferenceInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginIndex> indexes,
            const FormIdResolver& resolver,
            const WinningRecordIndex& winningIndex);
}
