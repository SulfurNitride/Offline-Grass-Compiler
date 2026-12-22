#pragma once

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
    inline constexpr std::uint8_t kEnableParentOpposite = 0x01u;
    inline constexpr std::uint8_t kEnableParentPopIn = 0x02u;
    inline constexpr std::uint8_t kEnableParentKnownFlags =
        kEnableParentOpposite | kEnableParentPopIn;

    enum class EnableStateParentTargetStatus
    {
        graphNode,
        externalPlacedReference,
        missing,
        deleted,
        invalidType,
        unavailablePlacedReference,
    };

    enum class EnableStateGraphTermination
    {
        noParent,
        externalPlacedParent,
        missingParent,
        deletedParent,
        invalidParentType,
        unavailablePlacedParent,
        cycle,
    };

    struct EnableStateParentWinnerProvenance
    {
        std::uint32_t type{};
        std::size_t pluginIndex{};
        std::size_t recordIndex{};
        bool deleted{};
    };

    struct EnableStateParentRelation
    {
        std::uint32_t rawParentFormId{};
        FormKey resolvedParent;
        std::uint8_t rawFlags{};
        bool oppositeOfParent{};
        bool popIn{};
        std::uint8_t unknownFlagBits{};
        std::array<std::uint8_t, 3> trailingBytes{};
        bool hasNonzeroTrailingBytes{};
        EnableStateParentTargetStatus targetStatus{
            EnableStateParentTargetStatus::missing };
        std::optional<EnableStateParentWinnerProvenance> winner;
        std::optional<std::size_t> graphParentNodeIndex;
    };

    struct EnableStateAuthoringNode
    {
        FormKey key;
        std::size_t placedInventoryIndex{};
        std::size_t sourcePluginIndex{};
        std::size_t sourceRecordIndex{};
        PlacedReferenceKind kind{ PlacedReferenceKind::object };
        std::uint32_t rawRecordFlags{};
        bool initiallyDisabled{};
        std::optional<EnableStateParentRelation> parent;
        EnableStateGraphTermination termination{
            EnableStateGraphTermination::noParent };
        std::size_t decodedParentHops{};
        std::optional<std::size_t> cycleRepresentativeNodeIndex;
        std::size_t cycleLength{};
    };

    struct EnableStateGraphCounters
    {
        std::size_t inputEntries{};
        std::size_t activeDecodedNodes{};
        std::size_t skippedNonDecodedEntries{};
        std::size_t noParentInitiallyEnabled{};
        std::size_t noParentInitiallyDisabled{};
        std::size_t parentRelations{};
        std::size_t oppositeRelations{};
        std::size_t popInRelations{};
        std::size_t unknownFlagRelations{};
        std::size_t nonzeroTrailingRelations{};
        std::size_t graphNodeParents{};
        std::size_t externalPlacedParents{};
        std::size_t missingParents{};
        std::size_t deletedParents{};
        std::size_t invalidParentTypes{};
        std::size_t unavailablePlacedParents{};
        std::size_t cycleComponents{};
        std::size_t cycleNodes{};
        std::size_t nodesLeadingToCycles{};
    };

    // Immutable authoring metadata only. No value in this graph states that a
    // reference is runtime-enabled, attached, or present in a collision scene.
    class EnableStateAuthoringGraph
    {
    public:
        [[nodiscard]] static LoadOrderResult<EnableStateAuthoringGraph> Create(
            const PlacedReferenceInventory& placedReferences,
            const WinningRecordIndex& winningRecords);

        [[nodiscard]] std::span<const EnableStateAuthoringNode> Nodes()
            const noexcept;
        [[nodiscard]] const EnableStateGraphCounters& Counters()
            const noexcept;

    private:
        std::vector<EnableStateAuthoringNode> nodes_;
        EnableStateGraphCounters counters_;
    };
}
