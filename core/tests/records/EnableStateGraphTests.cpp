#include "ogc/records/EnableStateGraph.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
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
        std::array<ogc::PluginIndex, 1> indexes;
        std::vector<ogc::ResolvedRecord> winners;
        ogc::PlacedReferenceInventory inventory;

        std::size_t AddWinner(
            std::uint32_t localId,
            std::uint32_t type,
            bool deleted = false)
        {
            const auto recordIndex = indexes[0].records.size();
            indexes[0].records.push_back(ogc::PluginRecord{
                type,
                localId,
                deleted ? ogc::kPlacedReferenceDeleted : 0u,
            });
            winners.push_back(ogc::ResolvedRecord{
                ogc::FormKey{ "Fixture.esp", localId },
                0u,
                recordIndex,
                deleted,
            });
            return recordIndex;
        }

        void AddDecodedNode(
            std::uint32_t localId,
            std::size_t recordIndex,
            bool initiallyDisabled,
            std::optional<std::uint32_t> parentLocalId = {},
            std::uint8_t parentFlags = 0u,
            std::array<std::uint8_t, 3> trailing = {})
        {
            ogc::PlacedReferenceRecord placed;
            placed.kind = ogc::PlacedReferenceKind::object;
            placed.formId = localId;
            placed.flags = initiallyDisabled ?
                ogc::kPlacedReferenceInitiallyDisabled : 0u;
            placed.initiallyDisabled = initiallyDisabled;
            if (parentLocalId) {
                placed.enableParent = ogc::PlacedReferenceEnableParent{
                    *parentLocalId,
                    parentFlags,
                    trailing,
                };
            }

            ogc::PlacedReferenceInventoryEntry entry;
            entry.key = ogc::FormKey{ "Fixture.esp", localId };
            entry.pluginIndex = 0u;
            entry.recordIndex = recordIndex;
            entry.status = ogc::PlacedReferenceInventoryStatus::decoded;
            entry.record = placed;
            if (parentLocalId) {
                entry.enableParent =
                    ogc::FormKey{ "Fixture.esp", *parentLocalId };
            }
            inventory.entries.push_back(std::move(entry));
        }
    };

    void TestAuthoringGraphClassification()
    {
        Fixture fixture;
        for (std::uint32_t localId = 0x100u;
             localId <= 0x10Bu;
             ++localId) {
            fixture.AddWinner(localId, Type("REFR"));
        }
        const auto deletedParentRecord =
            fixture.AddWinner(0x500u, Type("REFR"), true);
        fixture.AddWinner(0x600u, Type("STAT"));
        fixture.AddWinner(0x700u, Type("PLYR"));
        const auto unavailableParentRecord =
            fixture.AddWinner(0x800u, Type("REFR"));

        fixture.AddDecodedNode(0x100u, 0u, false);
        fixture.AddDecodedNode(0x101u, 1u, true);
        fixture.AddDecodedNode(0x102u, 2u, true, 0x100u);
        fixture.AddDecodedNode(
            0x103u,
            3u,
            false,
            0x102u,
            0x87u,
            { 1u, 2u, 3u });
        fixture.AddDecodedNode(0x104u, 4u, false, 0x900u);
        fixture.AddDecodedNode(0x105u, 5u, false, 0x500u);
        fixture.AddDecodedNode(0x106u, 6u, false, 0x600u);
        fixture.AddDecodedNode(0x107u, 7u, false, 0x700u);
        fixture.AddDecodedNode(0x108u, 8u, false, 0x800u);
        fixture.AddDecodedNode(0x109u, 9u, false, 0x10Au);
        fixture.AddDecodedNode(0x10Au, 10u, false, 0x109u);
        fixture.AddDecodedNode(0x10Bu, 11u, false, 0x109u);

        ogc::PlacedReferenceInventoryEntry deletedEntry;
        deletedEntry.key = { "Fixture.esp", 0x500u };
        deletedEntry.pluginIndex = 0u;
        deletedEntry.recordIndex = deletedParentRecord;
        deletedEntry.status = ogc::PlacedReferenceInventoryStatus::deleted;
        fixture.inventory.entries.push_back(std::move(deletedEntry));

        ogc::PlacedReferenceInventoryEntry unavailableEntry;
        unavailableEntry.key = { "Fixture.esp", 0x800u };
        unavailableEntry.pluginIndex = 0u;
        unavailableEntry.recordIndex = unavailableParentRecord;
        unavailableEntry.status =
            ogc::PlacedReferenceInventoryStatus::malformedRecord;
        fixture.inventory.entries.push_back(std::move(unavailableEntry));

        const auto winning = ogc::WinningRecordIndex::Create(
            fixture.winners,
            fixture.indexes);
        Require(static_cast<bool>(winning), "create graph winning index");
        const auto graph = ogc::EnableStateAuthoringGraph::Create(
            fixture.inventory,
            winning.value);
        Require(static_cast<bool>(graph), "create enable-state authoring graph");

        const auto nodes = graph.value.Nodes();
        const auto& counters = graph.value.Counters();
        Require(nodes.size() == 12u, "only decoded active entries become nodes");
        Require(
            counters.inputEntries == 14u &&
                counters.activeDecodedNodes == 12u &&
                counters.skippedNonDecodedEntries == 2u &&
                counters.noParentInitiallyEnabled == 1u &&
                counters.noParentInitiallyDisabled == 1u,
            "graph input and no-parent counters");
        Require(
            counters.parentRelations == 10u &&
                counters.oppositeRelations == 1u &&
                counters.popInRelations == 1u &&
                counters.unknownFlagRelations == 1u &&
                counters.nonzeroTrailingRelations == 1u,
            "raw XESP relation counters");
        Require(
            counters.graphNodeParents == 5u &&
                counters.externalPlacedParents == 1u &&
                counters.missingParents == 1u &&
                counters.deletedParents == 1u &&
                counters.invalidParentTypes == 1u &&
                counters.unavailablePlacedParents == 1u,
            "parent target counters");

        Require(
            nodes[0].termination ==
                    ogc::EnableStateGraphTermination::noParent &&
                !nodes[0].initiallyDisabled && !nodes[0].parent &&
                nodes[1].initiallyDisabled && !nodes[1].parent,
            "initially enabled and disabled roots remain declarations");
        Require(
            nodes[2].initiallyDisabled && nodes[2].parent &&
                nodes[2].parent->targetStatus ==
                    ogc::EnableStateParentTargetStatus::graphNode &&
                nodes[2].parent->graphParentNodeIndex == 0u &&
                nodes[2].termination ==
                    ogc::EnableStateGraphTermination::noParent &&
                nodes[2].decodedParentHops == 1u,
            "same-state relation and chain-to-root metadata");
        Require(
            nodes[3].parent && nodes[3].parent->rawFlags == 0x87u &&
                nodes[3].parent->oppositeOfParent &&
                nodes[3].parent->popIn &&
                nodes[3].parent->unknownFlagBits == 0x84u &&
                nodes[3].parent->trailingBytes ==
                    std::array<std::uint8_t, 3>{ 1u, 2u, 3u } &&
                nodes[3].parent->hasNonzeroTrailingBytes &&
                nodes[3].decodedParentHops == 2u,
            "opposite Pop-In unknown bits and trailing bytes preserved");
        Require(
            nodes[4].parent->targetStatus ==
                    ogc::EnableStateParentTargetStatus::missing &&
                nodes[4].termination ==
                    ogc::EnableStateGraphTermination::missingParent &&
                !nodes[4].parent->winner,
            "missing parent preserved");
        Require(
            nodes[5].parent->targetStatus ==
                    ogc::EnableStateParentTargetStatus::deleted &&
                nodes[5].termination ==
                    ogc::EnableStateGraphTermination::deletedParent &&
                nodes[5].parent->winner &&
                nodes[5].parent->winner->deleted &&
                nodes[5].parent->winner->type == Type("REFR"),
            "deleted parent and winning provenance preserved");
        Require(
            nodes[6].parent->targetStatus ==
                    ogc::EnableStateParentTargetStatus::invalidType &&
                nodes[6].termination ==
                    ogc::EnableStateGraphTermination::invalidParentType &&
                nodes[6].parent->winner &&
                nodes[6].parent->winner->type == Type("STAT"),
            "invalid parent type preserved");
        Require(
            nodes[7].parent->targetStatus ==
                    ogc::EnableStateParentTargetStatus::externalPlacedReference &&
                nodes[7].termination ==
                    ogc::EnableStateGraphTermination::externalPlacedParent &&
                nodes[7].parent->winner &&
                nodes[7].parent->winner->type == Type("PLYR"),
            "valid external placed parent preserved");
        Require(
            nodes[8].parent->targetStatus ==
                    ogc::EnableStateParentTargetStatus::unavailablePlacedReference &&
                nodes[8].termination ==
                    ogc::EnableStateGraphTermination::unavailablePlacedParent,
            "live but non-decoded placed parent preserved");

        Require(
            nodes[9].termination == ogc::EnableStateGraphTermination::cycle &&
                nodes[10].termination ==
                    ogc::EnableStateGraphTermination::cycle &&
                nodes[9].cycleLength == 2u && nodes[10].cycleLength == 2u &&
                nodes[9].cycleRepresentativeNodeIndex == 9u &&
                nodes[10].cycleRepresentativeNodeIndex == 9u &&
                nodes[9].decodedParentHops == 0u &&
                nodes[10].decodedParentHops == 0u,
            "cycle members classified without recursion");
        Require(
            nodes[11].termination == ogc::EnableStateGraphTermination::cycle &&
                nodes[11].decodedParentHops == 1u &&
                nodes[11].cycleRepresentativeNodeIndex == 9u &&
                nodes[11].cycleLength == 2u &&
                counters.cycleComponents == 1u && counters.cycleNodes == 2u &&
                counters.nodesLeadingToCycles == 1u,
            "chain leading to cycle preserved separately");
    }

    void TestInputValidation()
    {
        Fixture fixture;
        fixture.AddWinner(0x100u, Type("REFR"));
        fixture.AddDecodedNode(0x100u, 0u, false);
        const auto winning = ogc::WinningRecordIndex::Create(
            fixture.winners,
            fixture.indexes);
        Require(static_cast<bool>(winning), "create validation winning index");

        auto inconsistentFlag = fixture.inventory;
        inconsistentFlag.entries[0].record->initiallyDisabled = true;
        Require(
            !ogc::EnableStateAuthoringGraph::Create(
                inconsistentFlag,
                winning.value),
            "reject inconsistent initial-disable fields");

        auto unresolvedXesp = fixture.inventory;
        unresolvedXesp.entries[0].record->enableParent =
            ogc::PlacedReferenceEnableParent{ 0x200u, 0u, {} };
        Require(
            !ogc::EnableStateAuthoringGraph::Create(
                unresolvedXesp,
                winning.value),
            "reject raw XESP without resolved parent key");

        auto duplicate = fixture.inventory;
        duplicate.entries.push_back(duplicate.entries[0]);
        Require(
            !ogc::EnableStateAuthoringGraph::Create(
                duplicate,
                winning.value),
            "reject duplicate decoded node keys");
    }
}

int main()
{
    TestAuthoringGraphClassification();
    TestInputValidation();
    std::cout << "enable-state authoring graph tests passed\n";
    return EXIT_SUCCESS;
}
