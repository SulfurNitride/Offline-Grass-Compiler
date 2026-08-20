#include "ogc/NifCollisionAssetSelector.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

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

    ogc::ResolvedRecord Winner(
        std::string plugin,
        std::uint32_t localId,
        std::size_t recordIndex)
    {
        return ogc::ResolvedRecord{
            ogc::FormKey{ std::move(plugin), localId },
            0u,
            recordIndex,
            false,
        };
    }

    ogc::BaseObjectInventoryEntry Model(
        std::uint32_t localId,
        std::size_t recordIndex,
        std::string path)
    {
        ogc::BaseObjectInventoryEntry entry{};
        entry.key = ogc::FormKey{ "base.esm", localId };
        entry.pluginIndex = 0u;
        entry.recordIndex = recordIndex;
        entry.type = Type("STAT");
        entry.referenceCount = 1u;
        entry.status = ogc::BaseObjectRecordStatus::decodedModel;
        entry.definition = ogc::BaseObjectDefinition{
            Type("STAT"),
            ogc::BaseObjectModelSchema::genericModel,
            {},
            std::move(path),
        };
        return entry;
    }

    ogc::WinningRecordIndex MakeIndex()
    {
        ogc::PluginIndex index;
        index.records.push_back(ogc::PluginRecord{ Type("STAT"), 0x100u, 0u });
        index.records.push_back(ogc::PluginRecord{ Type("STAT"), 0x200u, 0u });
        const std::array winners{
            Winner("base.esm", 0x100u, 0u),
            Winner("base.esm", 0x200u, 1u),
        };
        const std::array indexes{ std::move(index) };
        const auto created = ogc::WinningRecordIndex::Create(winners, indexes);
        Require(static_cast<bool>(created), "create synthetic winning index");
        return std::move(created.value);
    }

    void TestOrderAndStatusSelection()
    {
        auto winningIndex = MakeIndex();
        auto skipped = Model(0x300u, 0u, "ignored.nif");
        skipped.status = ogc::BaseObjectRecordStatus::noDeclaredModel;
        std::array inventory{
            Model(0x200u, 1u, "Meshes\\Second.NIF"),
            skipped,
            Model(0x100u, 0u, "meshes/First.nif"),
        };
        inventory[0].firstReferenceEntry = 4u;
        inventory[1].firstReferenceEntry = 5u;
        inventory[2].firstReferenceEntry = 9u;

        const auto result = ogc::BuildNifCollisionAssetRequests(
            inventory,
            winningIndex);
        Require(static_cast<bool>(result), "select decoded generic models");
        Require(
            result.counters.inventoryEntries == 3u &&
                result.counters.decodedModels == 2u &&
                result.counters.selectedRequests == 2u &&
                result.counters.skippedEntries == 1u &&
                result.counters.modelPathBytes ==
                    std::string("Meshes\\Second.NIF").size() +
                        std::string("meshes/First.nif").size(),
            "selector counters retain status and byte totals");
        Require(
            result.requests.size() == 2u &&
                result.requests[0].base.value == 1u &&
                result.requests[0].modelPath == "Meshes\\Second.NIF" &&
                result.requests[1].base.value == 0u &&
                result.requests[1].modelPath == "meshes/First.nif",
            "selector preserves inventory order and opaque winning IDs");
    }

    void TestEmptyAndLimits()
    {
        auto winningIndex = MakeIndex();
        const std::array<ogc::BaseObjectInventoryEntry, 0> empty{};
        const auto emptyResult = ogc::BuildNifCollisionAssetRequests(
            empty,
            winningIndex);
        Require(
            emptyResult && emptyResult.requests.empty() &&
                emptyResult.counters.inventoryEntries == 0u,
            "empty inventory is a valid empty selection");

        const std::array inventory{ Model(0x100u, 0u, "meshes/one.nif") };
        auto pathLimits = ogc::NifCollisionAssetSelectionLimits{};
        pathLimits.maximumModelPathBytes = 3u;
        const auto pathLimited = ogc::BuildNifCollisionAssetRequests(
            inventory,
            winningIndex,
            pathLimits);
        Require(
            !pathLimited &&
                pathLimited.status ==
                    ogc::NifCollisionAssetSelectionStatus::resourceLimit &&
                pathLimited.entryIndex == 0u,
            "model path byte limit fails closed");

        auto requestLimits = ogc::NifCollisionAssetSelectionLimits{};
        requestLimits.maximumRequests = 0u;
        const auto requestLimited = ogc::BuildNifCollisionAssetRequests(
            inventory,
            winningIndex,
            requestLimits);
        Require(
            !requestLimited &&
                requestLimited.status ==
                    ogc::NifCollisionAssetSelectionStatus::resourceLimit,
            "request count limit fails closed");

        auto entryLimits = ogc::NifCollisionAssetSelectionLimits{};
        entryLimits.maximumInventoryEntries = 0u;
        const auto entryLimited = ogc::BuildNifCollisionAssetRequests(
            inventory,
            winningIndex,
            entryLimits);
        Require(
            !entryLimited &&
                entryLimited.status ==
                    ogc::NifCollisionAssetSelectionStatus::resourceLimit,
            "inventory count limit fails closed");

        auto totalPathLimits = ogc::NifCollisionAssetSelectionLimits{};
        totalPathLimits.maximumTotalModelPathBytes = 2u;
        const auto totalPathLimited = ogc::BuildNifCollisionAssetRequests(
            inventory,
            winningIndex,
            totalPathLimits);
        Require(
            !totalPathLimited &&
                totalPathLimited.status ==
                    ogc::NifCollisionAssetSelectionStatus::resourceLimit,
            "aggregate model path byte limit fails closed");
    }

    void TestInconsistentWinningSnapshotFailsClosed()
    {
        auto winningIndex = MakeIndex();
        auto missing = Model(0x999u, 0u, "meshes/missing.nif");
        const std::array missingInventory{ missing };
        const auto missingResult = ogc::BuildNifCollisionAssetRequests(
            missingInventory,
            winningIndex);
        Require(
            !missingResult &&
                missingResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                missingResult.requests.empty(),
            "decoded model without live winner fails closed");

        auto disagreement = Model(0x100u, 1u, "meshes/disagree.nif");
        const std::array disagreementInventory{ disagreement };
        const auto disagreementResult =
            ogc::BuildNifCollisionAssetRequests(
                disagreementInventory,
                winningIndex);
        Require(
            !disagreementResult &&
                disagreementResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                disagreementResult.requests.empty(),
            "inventory provenance disagreement fails closed");

        auto typeMismatch = Model(0x100u, 0u, "meshes/type-mismatch.nif");
        typeMismatch.type = Type("TREE");
        const std::array typeMismatchInventory{ typeMismatch };
        const auto typeMismatchResult = ogc::BuildNifCollisionAssetRequests(
            typeMismatchInventory,
            winningIndex);
        Require(
            !typeMismatchResult &&
                typeMismatchResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                typeMismatchResult.requests.empty(),
            "inventory type disagreement fails closed");

        auto schemaMismatch = Model(0x100u, 0u, "meshes/schema-mismatch.nif");
        schemaMismatch.definition->modelSchema =
            ogc::BaseObjectModelSchema::armorWorldModels;
        const std::array schemaMismatchInventory{ schemaMismatch };
        const auto schemaMismatchResult =
            ogc::BuildNifCollisionAssetRequests(
                schemaMismatchInventory,
                winningIndex);
        Require(
            !schemaMismatchResult &&
                schemaMismatchResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                schemaMismatchResult.requests.empty(),
            "inventory model schema disagreement fails closed");

        auto duplicate = Model(0x100u, 0u, "meshes/duplicate.nif");
        duplicate.firstReferenceEntry = 1u;
        const std::array duplicateInventory{
            Model(0x100u, 0u, "a.nif"), duplicate };
        const auto duplicateResult = ogc::BuildNifCollisionAssetRequests(
            duplicateInventory,
            winningIndex);
        Require(
            !duplicateResult &&
                duplicateResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                duplicateResult.entryIndex == 1u,
            "duplicate winning bases fail closed");
    }

    void TestMalformedSnapshotMetadataFailsClosed()
    {
        auto winningIndex = MakeIndex();

        auto missingDefinition = Model(0x100u, 0u, "meshes/missing.nif");
        missingDefinition.definition.reset();
        const std::array missingDefinitionInventory{ missingDefinition };
        const auto missingDefinitionResult =
            ogc::BuildNifCollisionAssetRequests(
                missingDefinitionInventory,
                winningIndex);
        Require(
            !missingDefinitionResult &&
                missingDefinitionResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                missingDefinitionResult.entryIndex == 0u &&
                missingDefinitionResult.base.localId == 0x100u &&
                missingDefinitionResult.requests.empty(),
            "decoded model without definition identifies the invalid entry");

        auto missingModel = Model(0x100u, 0u, "meshes/missing.nif");
        missingModel.definition->model.reset();
        const std::array missingModelInventory{ missingModel };
        const auto missingModelResult = ogc::BuildNifCollisionAssetRequests(
            missingModelInventory,
            winningIndex);
        Require(
            !missingModelResult &&
                missingModelResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                missingModelResult.entryIndex == 0u &&
                missingModelResult.requests.empty(),
            "decoded model without model path fails closed");

        auto emptyModel = Model(0x100u, 0u, "meshes/missing.nif");
        emptyModel.definition->model = std::string{};
        const std::array emptyModelInventory{ emptyModel };
        const auto emptyModelResult = ogc::BuildNifCollisionAssetRequests(
            emptyModelInventory,
            winningIndex);
        Require(
            !emptyModelResult &&
                emptyModelResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                emptyModelResult.entryIndex == 0u &&
                emptyModelResult.requests.empty(),
            "decoded model with empty model path fails closed");

        auto missingPlugin = Model(0x100u, 0u, "meshes/missing.nif");
        missingPlugin.pluginIndex.reset();
        const std::array missingPluginInventory{ missingPlugin };
        const auto missingPluginResult = ogc::BuildNifCollisionAssetRequests(
            missingPluginInventory,
            winningIndex);
        Require(
            !missingPluginResult &&
                missingPluginResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                missingPluginResult.requests.empty(),
            "decoded model without plugin provenance fails closed");

        auto missingRecord = Model(0x100u, 0u, "meshes/missing.nif");
        missingRecord.recordIndex.reset();
        const std::array missingRecordInventory{ missingRecord };
        const auto missingRecordResult = ogc::BuildNifCollisionAssetRequests(
            missingRecordInventory,
            winningIndex);
        Require(
            !missingRecordResult &&
                missingRecordResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                missingRecordResult.requests.empty(),
            "decoded model without record provenance fails closed");

        auto missingType = Model(0x100u, 0u, "meshes/missing.nif");
        missingType.type.reset();
        const std::array missingTypeInventory{ missingType };
        const auto missingTypeResult = ogc::BuildNifCollisionAssetRequests(
            missingTypeInventory,
            winningIndex);
        Require(
            !missingTypeResult &&
                missingTypeResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                missingTypeResult.requests.empty(),
            "decoded model without type provenance fails closed");
    }

    void TestReferenceInventoryInvariantsFailClosed()
    {
        auto winningIndex = MakeIndex();

        auto zeroReferences = Model(0x100u, 0u, "meshes/zero.nif");
        zeroReferences.referenceCount = 0u;
        const std::array zeroReferenceInventory{ zeroReferences };
        const auto zeroReferenceResult = ogc::BuildNifCollisionAssetRequests(
            zeroReferenceInventory,
            winningIndex);
        Require(
            !zeroReferenceResult &&
                zeroReferenceResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                zeroReferenceResult.entryIndex == 0u &&
                zeroReferenceResult.requests.empty(),
            "zero reference count fails closed");

        auto first = Model(0x100u, 0u, "meshes/first.nif");
        auto second = Model(0x200u, 1u, "meshes/second.nif");
        first.firstReferenceEntry = 4u;
        second.firstReferenceEntry = 3u;
        const std::array outOfOrder{ first, second };
        const auto outOfOrderResult = ogc::BuildNifCollisionAssetRequests(
            outOfOrder,
            winningIndex);
        Require(
            !outOfOrderResult &&
                outOfOrderResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                outOfOrderResult.entryIndex == 1u &&
                outOfOrderResult.base.localId == 0x200u &&
                outOfOrderResult.requests.empty(),
            "out-of-order first reference entries fail closed");

        second.firstReferenceEntry = 4u;
        const std::array equal{ first, second };
        const auto equalResult = ogc::BuildNifCollisionAssetRequests(
            equal,
            winningIndex);
        Require(
            !equalResult &&
                equalResult.status ==
                    ogc::NifCollisionAssetSelectionStatus::invalidInput &&
                equalResult.entryIndex == 1u && equalResult.requests.empty(),
            "equal first reference entries fail closed");
    }
}

int main()
{
    TestOrderAndStatusSelection();
    TestEmptyAndLimits();
    TestInconsistentWinningSnapshotFailsClosed();
    TestMalformedSnapshotMetadataFailsClosed();
    TestReferenceInventoryInvariantsFailClosed();
    std::cout << "All NIF collision asset selector tests passed\n";
    return EXIT_SUCCESS;
}
