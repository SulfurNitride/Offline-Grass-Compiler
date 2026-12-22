#include "ogc/records/EnableStateGraph.h"

#include <algorithm>
#include <functional>
#include <string_view>
#include <unordered_map>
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

        constexpr std::uint32_t kPlacedObject =
            RecordType('R', 'E', 'F', 'R');
        constexpr std::uint32_t kPlacedNpc =
            RecordType('A', 'C', 'H', 'R');

        [[nodiscard]] bool IsEnableParentType(std::uint32_t type) noexcept
        {
            switch (type) {
            case RecordType('P', 'L', 'Y', 'R'):
            case kPlacedNpc:
            case kPlacedObject:
            case RecordType('P', 'G', 'R', 'E'):
            case RecordType('P', 'H', 'Z', 'D'):
            case RecordType('P', 'M', 'I', 'S'):
            case RecordType('P', 'A', 'R', 'W'):
            case RecordType('P', 'B', 'A', 'R'):
            case RecordType('P', 'B', 'E', 'A'):
            case RecordType('P', 'C', 'O', 'N'):
            case RecordType('P', 'F', 'L', 'A'):
                return true;
            default:
                return false;
            }
        }

        struct NodeLookupKey
        {
            std::string_view plugin;
            std::uint32_t localId{};
        };

        struct NodeLookupHash
        {
            [[nodiscard]] std::size_t operator()(
                const NodeLookupKey& key) const noexcept
            {
                const auto first = std::hash<std::string_view>{}(key.plugin);
                const auto second = std::hash<std::uint32_t>{}(key.localId);
                return first ^
                    (second + 0x9E3779B9u + (first << 6u) + (first >> 2u));
            }
        };

        struct NodeLookupEqual
        {
            [[nodiscard]] bool operator()(
                const NodeLookupKey& left,
                const NodeLookupKey& right) const noexcept
            {
                return left.plugin == right.plugin &&
                    left.localId == right.localId;
            }
        };

        [[nodiscard]] EnableStateGraphTermination TerminationFor(
            EnableStateParentTargetStatus status) noexcept
        {
            switch (status) {
            case EnableStateParentTargetStatus::externalPlacedReference:
                return EnableStateGraphTermination::externalPlacedParent;
            case EnableStateParentTargetStatus::missing:
                return EnableStateGraphTermination::missingParent;
            case EnableStateParentTargetStatus::deleted:
                return EnableStateGraphTermination::deletedParent;
            case EnableStateParentTargetStatus::invalidType:
                return EnableStateGraphTermination::invalidParentType;
            case EnableStateParentTargetStatus::unavailablePlacedReference:
                return EnableStateGraphTermination::unavailablePlacedParent;
            case EnableStateParentTargetStatus::graphNode:
                break;
            }
            return EnableStateGraphTermination::cycle;
        }
    }

    LoadOrderResult<EnableStateAuthoringGraph>
        EnableStateAuthoringGraph::Create(
            const PlacedReferenceInventory& placedReferences,
            const WinningRecordIndex& winningRecords)
    {
        LoadOrderResult<EnableStateAuthoringGraph> result;
        auto& graph = result.value;
        auto& counters = graph.counters_;
        counters.inputEntries = placedReferences.entries.size();

        for (const auto& entry : placedReferences.entries) {
            counters.activeDecodedNodes += entry.DecodedRecord() != nullptr;
        }
        counters.skippedNonDecodedEntries =
            counters.inputEntries - counters.activeDecodedNodes;
        graph.nodes_.reserve(counters.activeDecodedNodes);

        for (std::size_t inventoryIndex = 0;
             inventoryIndex < placedReferences.entries.size();
             ++inventoryIndex) {
            const auto& entry = placedReferences.entries[inventoryIndex];
            const auto* placed = entry.DecodedRecord();
            if (!placed) {
                continue;
            }
            if (entry.key.plugin.empty()) {
                result.error =
                    "enable-state graph decoded entry has an empty FormKey";
                return result;
            }
            if (placed->deleted) {
                result.error =
                    "enable-state graph decoded entry is marked deleted";
                return result;
            }
            if (placed->initiallyDisabled !=
                ((placed->flags & kPlacedReferenceInitiallyDisabled) != 0u)) {
                result.error =
                    "enable-state graph initial-disable flag is inconsistent";
                return result;
            }
            const auto selfWinner = winningRecords.Lookup(entry.key);
            const auto expectedType = placed->kind == PlacedReferenceKind::npc ?
                kPlacedNpc : kPlacedObject;
            if (selfWinner.status != WinningRecordLookupStatus::live ||
                !selfWinner.record || selfWinner.record->type != expectedType ||
                selfWinner.record->pluginIndex != entry.pluginIndex ||
                selfWinner.record->recordIndex != entry.recordIndex) {
                result.error =
                    "enable-state graph decoded entry disagrees with winning index";
                return result;
            }
            if (placed->enableParent.has_value() !=
                entry.enableParent.has_value()) {
                result.error =
                    "enable-state graph XESP raw and resolved parents disagree";
                return result;
            }

            EnableStateAuthoringNode node;
            node.key = entry.key;
            node.placedInventoryIndex = inventoryIndex;
            node.sourcePluginIndex = entry.pluginIndex;
            node.sourceRecordIndex = entry.recordIndex;
            node.kind = placed->kind;
            node.rawRecordFlags = placed->flags;
            node.initiallyDisabled = placed->initiallyDisabled;
            if (!placed->enableParent) {
                if (node.initiallyDisabled) {
                    ++counters.noParentInitiallyDisabled;
                } else {
                    ++counters.noParentInitiallyEnabled;
                }
            } else {
                const auto& raw = *placed->enableParent;
                EnableStateParentRelation relation;
                relation.rawParentFormId = raw.parentFormId;
                relation.resolvedParent = *entry.enableParent;
                relation.rawFlags = raw.flags;
                relation.oppositeOfParent =
                    (raw.flags & kEnableParentOpposite) != 0u;
                relation.popIn =
                    (raw.flags & kEnableParentPopIn) != 0u;
                relation.unknownFlagBits = static_cast<std::uint8_t>(
                    raw.flags & ~kEnableParentKnownFlags);
                relation.trailingBytes = raw.trailingBytes;
                relation.hasNonzeroTrailingBytes = std::ranges::any_of(
                    raw.trailingBytes,
                    [](std::uint8_t value) { return value != 0u; });
                node.parent = std::move(relation);
                ++counters.parentRelations;
                counters.oppositeRelations += node.parent->oppositeOfParent;
                counters.popInRelations += node.parent->popIn;
                counters.unknownFlagRelations +=
                    node.parent->unknownFlagBits != 0u;
                counters.nonzeroTrailingRelations +=
                    node.parent->hasNonzeroTrailingBytes;
            }
            graph.nodes_.push_back(std::move(node));
        }

        std::unordered_map<
            NodeLookupKey,
            std::size_t,
            NodeLookupHash,
            NodeLookupEqual>
            nodeIndexes;
        nodeIndexes.reserve(graph.nodes_.size());
        for (std::size_t nodeIndex = 0;
             nodeIndex < graph.nodes_.size();
             ++nodeIndex) {
            const auto& key = graph.nodes_[nodeIndex].key;
            if (!nodeIndexes.emplace(
                     NodeLookupKey{ key.plugin, key.localId },
                     nodeIndex).second) {
                result.error =
                    "enable-state graph contains duplicate decoded FormKeys";
                return result;
            }
        }

        for (auto& node : graph.nodes_) {
            if (!node.parent) {
                continue;
            }
            auto& relation = *node.parent;
            const auto winner = winningRecords.Lookup(relation.resolvedParent);
            if (winner.status == WinningRecordLookupStatus::missing ||
                !winner.record) {
                relation.targetStatus = EnableStateParentTargetStatus::missing;
                ++counters.missingParents;
                continue;
            }
            relation.winner = EnableStateParentWinnerProvenance{
                winner.record->type,
                winner.record->pluginIndex,
                winner.record->recordIndex,
                winner.record->deleted,
            };
            if (winner.status == WinningRecordLookupStatus::deleted) {
                relation.targetStatus = EnableStateParentTargetStatus::deleted;
                ++counters.deletedParents;
                continue;
            }
            if (!IsEnableParentType(winner.record->type)) {
                relation.targetStatus = EnableStateParentTargetStatus::invalidType;
                ++counters.invalidParentTypes;
                continue;
            }
            const auto parentNode = nodeIndexes.find(NodeLookupKey{
                relation.resolvedParent.plugin,
                relation.resolvedParent.localId,
            });
            if (parentNode != nodeIndexes.end()) {
                relation.targetStatus = EnableStateParentTargetStatus::graphNode;
                relation.graphParentNodeIndex = parentNode->second;
                ++counters.graphNodeParents;
            } else if (winner.record->type == kPlacedObject ||
                       winner.record->type == kPlacedNpc) {
                relation.targetStatus =
                    EnableStateParentTargetStatus::unavailablePlacedReference;
                ++counters.unavailablePlacedParents;
            } else {
                relation.targetStatus =
                    EnableStateParentTargetStatus::externalPlacedReference;
                ++counters.externalPlacedParents;
            }
        }

        std::vector<std::uint8_t> visitState(graph.nodes_.size());
        std::vector<std::size_t> activeTraversal(graph.nodes_.size());
        std::vector<std::size_t> activePosition(graph.nodes_.size());
        std::size_t traversal = 0u;
        for (std::size_t start = 0; start < graph.nodes_.size(); ++start) {
            if (visitState[start] == 2u) {
                continue;
            }
            ++traversal;
            std::vector<std::size_t> path;
            auto current = start;
            while (visitState[current] == 0u) {
                visitState[current] = 1u;
                activeTraversal[current] = traversal;
                activePosition[current] = path.size();
                path.push_back(current);

                auto& node = graph.nodes_[current];
                if (!node.parent) {
                    node.termination = EnableStateGraphTermination::noParent;
                    node.decodedParentHops = 0u;
                    visitState[current] = 2u;
                    break;
                }
                if (node.parent->targetStatus !=
                    EnableStateParentTargetStatus::graphNode) {
                    node.termination = TerminationFor(
                        node.parent->targetStatus);
                    node.decodedParentHops = 0u;
                    visitState[current] = 2u;
                    break;
                }
                current = *node.parent->graphParentNodeIndex;
            }

            if (visitState[current] == 1u &&
                activeTraversal[current] == traversal) {
                const auto cycleStart = activePosition[current];
                const auto cycleLength = path.size() - cycleStart;
                auto representative = path[cycleStart];
                for (std::size_t position = cycleStart;
                     position < path.size();
                     ++position) {
                    representative = (std::min)(representative, path[position]);
                }
                for (std::size_t position = cycleStart;
                     position < path.size();
                     ++position) {
                    auto& cycleNode = graph.nodes_[path[position]];
                    cycleNode.termination = EnableStateGraphTermination::cycle;
                    cycleNode.decodedParentHops = 0u;
                    cycleNode.cycleRepresentativeNodeIndex = representative;
                    cycleNode.cycleLength = cycleLength;
                    visitState[path[position]] = 2u;
                    ++counters.cycleNodes;
                }
                ++counters.cycleComponents;
            }

            for (auto iterator = path.rbegin(); iterator != path.rend(); ++iterator) {
                const auto nodeIndex = *iterator;
                if (visitState[nodeIndex] == 2u) {
                    continue;
                }
                auto& node = graph.nodes_[nodeIndex];
                const auto parentIndex = *node.parent->graphParentNodeIndex;
                const auto& parent = graph.nodes_[parentIndex];
                node.termination = parent.termination;
                node.decodedParentHops = parent.decodedParentHops + 1u;
                node.cycleRepresentativeNodeIndex =
                    parent.cycleRepresentativeNodeIndex;
                node.cycleLength = parent.cycleLength;
                visitState[nodeIndex] = 2u;
                counters.nodesLeadingToCycles +=
                    node.termination == EnableStateGraphTermination::cycle;
            }
        }
        return result;
    }

    std::span<const EnableStateAuthoringNode>
        EnableStateAuthoringGraph::Nodes() const noexcept
    {
        return nodes_;
    }

    const EnableStateGraphCounters&
        EnableStateAuthoringGraph::Counters() const noexcept
    {
        return counters_;
    }
}
