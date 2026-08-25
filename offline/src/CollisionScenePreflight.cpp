#include "ogc/CollisionScenePreflight.h"

#include "ogc/BaseObjectRecords.h"
#include "ogc/EnableStateGraph.h"
#include "ogc/NifCollisionAssetSelector.h"
#include "ogc/PlacedReferenceRecords.h"
#include "ogc/LoadOrder.h"

#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ogc
{
    namespace
    {
        CollisionScenePreflightCellStatus CellStatus(
            NifCollisionCellSceneStatus status) noexcept
        {
            switch (status) {
            case NifCollisionCellSceneStatus::normalizedDirectSliceReady:
                return CollisionScenePreflightCellStatus::ready;
            case NifCollisionCellSceneStatus::invalidInput:
                return CollisionScenePreflightCellStatus::invalidInput;
            case NifCollisionCellSceneStatus::unsupportedCellIdentity:
                return CollisionScenePreflightCellStatus::unsupportedCellIdentity;
            case NifCollisionCellSceneStatus::incompleteDirectReferences:
                return CollisionScenePreflightCellStatus::incompleteDirectReferences;
            case NifCollisionCellSceneStatus::unsupportedCollisionLayer:
                return CollisionScenePreflightCellStatus::unsupportedCollisionLayer;
            case NifCollisionCellSceneStatus::resourceLimit:
                return CollisionScenePreflightCellStatus::resourceLimit;
            case NifCollisionCellSceneStatus::allocationFailure:
                return CollisionScenePreflightCellStatus::allocationFailure;
            }
            return CollisionScenePreflightCellStatus::invalidInput;
        }

        CollisionScenePreflightBuildResult BuildFailure(
            CollisionScenePreflightBuildStatus status,
            std::string error)
        {
            CollisionScenePreflightBuildResult result;
            result.status = status;
            result.error = std::move(error);
            return result;
        }
    }

    CollisionScenePreflightBuildResult BuildCollisionScenePreflight(
        std::span<const ScannedPluginSnapshot* const> plugins,
        std::span<const AssetSourcePtr> orderedSources)
    {
        CollisionScenePreflightBuildResult result;
        try {
            if (plugins.empty()) {
                return BuildFailure(
                    CollisionScenePreflightBuildStatus::invalidInput,
                    "collision preflight requires an ordered scanned snapshot");
            }
            std::vector<std::span<const std::byte>> pluginViews;
            std::vector<PluginIndex> indexes;
            std::vector<PluginHeader> headers;
            pluginViews.reserve(plugins.size());
            indexes.reserve(plugins.size());
            headers.reserve(plugins.size());
            for (const auto* plugin : plugins) {
                if (plugin == nullptr || plugin->Bytes().empty()) {
                    return BuildFailure(
                        CollisionScenePreflightBuildStatus::invalidInput,
                        "collision preflight contains a null or empty scanned snapshot");
                }
                pluginViews.push_back(plugin->Bytes());
                indexes.push_back(plugin->Index());
                headers.push_back(plugin->Header());
            }
            const auto resolver = FormIdResolver::Create(headers);
            if (!resolver) {
                return BuildFailure(
                    CollisionScenePreflightBuildStatus::invalidInput,
                    "collision preflight resolver failed: " + resolver.error);
            }
            const auto winners = ResolveWinningRecords(headers, indexes);
            if (!winners) {
                return BuildFailure(
                    CollisionScenePreflightBuildStatus::invalidInput,
                    "collision preflight winning-record resolution failed: " +
                        winners.error);
            }
            const auto winningIndex = WinningRecordIndex::Create(
                winners.value, indexes, resolver.value);
            if (!winningIndex) {
                return BuildFailure(
                    CollisionScenePreflightBuildStatus::invalidInput,
                    "collision preflight winning-record index failed: " +
                        winningIndex.error);
            }
            auto& context = result.context;
            context.winningRecords = std::move(winningIndex.value);

            const auto references = BuildWinningPlacedReferenceInventory(
                pluginViews, indexes, resolver.value, context.winningRecords);
            if (!references) {
                return BuildFailure(
                    CollisionScenePreflightBuildStatus::invalidInput,
                    "collision preflight placed-reference inventory failed: " +
                        references.error);
            }
            const auto baseObjects = BuildWinningBaseObjectInventory(
                pluginViews, indexes, context.winningRecords, references.value);
            if (!baseObjects) {
                return BuildFailure(
                    CollisionScenePreflightBuildStatus::invalidInput,
                    "collision preflight base-object inventory failed: " +
                        baseObjects.error);
            }
            const auto selection = BuildNifCollisionAssetRequests(
                baseObjects.value.entries, context.winningRecords);
            if (!selection) {
                const auto status =
                    selection.status == NifCollisionAssetSelectionStatus::resourceLimit ?
                    CollisionScenePreflightBuildStatus::resourceLimit :
                    selection.status == NifCollisionAssetSelectionStatus::allocationFailure ?
                    CollisionScenePreflightBuildStatus::allocationFailure :
                    CollisionScenePreflightBuildStatus::invalidInput;
                return BuildFailure(status,
                    "collision preflight asset selection failed: " +
                        selection.error);
            }
            const auto catalog = BuildNifCollisionAssetCatalog(
                selection.requests, orderedSources);
            if (!catalog) {
                const auto status =
                    catalog.status == NifCollisionAssetCatalogStatus::resourceLimit ?
                    CollisionScenePreflightBuildStatus::resourceLimit :
                    catalog.status == NifCollisionAssetCatalogStatus::allocationFailure ?
                    CollisionScenePreflightBuildStatus::allocationFailure :
                    CollisionScenePreflightBuildStatus::invalidInput;
                return BuildFailure(status,
                    "collision preflight asset catalog failed: " +
                        catalog.error);
            }
            const auto enableState = EnableStateAuthoringGraph::Create(
                references.value, context.winningRecords);
            if (!enableState) {
                return BuildFailure(
                    CollisionScenePreflightBuildStatus::invalidInput,
                    "collision preflight enable-state graph failed: " +
                        enableState.error);
            }
            const auto physical = PhysicalReferenceIndex::Create(
                pluginViews, indexes, resolver.value, context.winningRecords,
                references.value, &enableState.value);
            if (!physical) {
                return BuildFailure(
                    CollisionScenePreflightBuildStatus::invalidInput,
                    "collision preflight physical-reference index failed: " +
                        physical.error);
            }
            context.physicalReferences = std::move(physical.value);

            CollisionAuthoringInventoryLimits authoringLimits;
            authoringLimits.retainPhysicalPlacementBits = true;
            authoringLimits.demandNormalizedDirectSlices = true;
            const auto authoring = BuildCollisionAuthoringInventory(
                context.physicalReferences, catalog.catalog, authoringLimits);
            if (!authoring) {
                const auto status =
                    authoring.status == CollisionAuthoringInventoryStatus::resourceLimit ?
                    CollisionScenePreflightBuildStatus::resourceLimit :
                    authoring.status == CollisionAuthoringInventoryStatus::allocationFailure ?
                    CollisionScenePreflightBuildStatus::allocationFailure :
                    CollisionScenePreflightBuildStatus::invalidInput;
                return BuildFailure(status,
                    "collision preflight authoring inventory failed: " +
                        authoring.error);
            }
            context.authoring = std::move(authoring.inventory);

            NifCollisionOwnerAttachmentLimits attachmentLimits;
            attachmentLimits.retainAssetContentProvenance = true;
            const auto attachments = BuildNifCollisionOwnerAttachmentIndex(
                context.authoring, catalog.catalog, attachmentLimits);
            if (!attachments) {
                const auto status =
                    attachments.status == NifCollisionOwnerAttachmentIndexStatus::resourceLimit ?
                    CollisionScenePreflightBuildStatus::resourceLimit :
                    attachments.status == NifCollisionOwnerAttachmentIndexStatus::allocationFailure ?
                    CollisionScenePreflightBuildStatus::allocationFailure :
                    CollisionScenePreflightBuildStatus::invalidInput;
                return BuildFailure(status,
                    "collision preflight owner attachment failed: " +
                        attachments.error);
            }
            context.ownerAttachments = std::move(attachments.index);

            for (std::size_t index = 0u;
                 index < context.authoring.Cells().size(); ++index) {
                const auto cell = context.authoring.Cells()[index];
                if (!cell.worldspace || !cell.coordinates) {
                    continue;
                }
                const auto worldspace = context.winningRecords.EntryAt(
                    *cell.worldspace);
                const auto cellRecord = context.winningRecords.EntryAt(cell.cell);
                if (!worldspace || !cellRecord || worldspace->deleted ||
                    cellRecord->deleted || worldspace->plugin.empty() ||
                    cellRecord->plugin.empty()) {
                    return BuildFailure(
                        CollisionScenePreflightBuildStatus::invalidInput,
                        "collision preflight cell identity is not live in the snapshot");
                }
                const GrassSceneCellIdentity identity{
                    FormKey{ std::string(worldspace->plugin), worldspace->localId },
                    FormKey{ std::string(cellRecord->plugin), cellRecord->localId },
                    *cell.coordinates,
                };
                if (!context.cellIndexes.emplace(identity, index).second) {
                    return BuildFailure(
                        CollisionScenePreflightBuildStatus::invalidInput,
                        "collision preflight contains duplicate cell identities");
                }
            }
            result.status = CollisionScenePreflightBuildStatus::ready;
            return result;
        } catch (const std::bad_alloc&) {
            return BuildFailure(
                CollisionScenePreflightBuildStatus::allocationFailure,
                "collision preflight allocation failed");
        } catch (const std::length_error&) {
            return BuildFailure(
                CollisionScenePreflightBuildStatus::allocationFailure,
                "collision preflight length limit failed");
        }
    }

    CollisionScenePreflightCellResult BuildCollisionScenePreflightCell(
        const CollisionScenePreflightContext& context,
        const GrassSceneCellIdentity& identity)
    {
        CollisionScenePreflightCellResult result;
        try {
            const auto cellIndex = context.FindCell(identity);
            if (!cellIndex) {
                result.status =
                    CollisionScenePreflightCellStatus::missingPhysicalCell;
                result.error =
                    "compile-plan cell has no matching physical collision cell snapshot";
                return result;
            }
            const auto scene = BuildNifCollisionDirectCellScene(
                *cellIndex,
                context.physicalReferences,
                context.authoring,
                context.ownerAttachments,
                context.winningRecords);
            result.status = CellStatus(scene.status);
            result.counters = scene.counters;
            result.referenceStatus = scene.referenceStatus;
            result.bodies = scene.bodies.size();
            result.retainedBytes = scene.retainedBytes;
            result.unresolvedPhysicalBlockers =
                scene.unresolvedPhysicalBlockers;
            result.nativeSceneComplete = false;
            result.error = scene.error;
            return result;
        } catch (const std::bad_alloc&) {
            result.status = CollisionScenePreflightCellStatus::allocationFailure;
            result.error = "collision preflight cell allocation failed";
            return result;
        } catch (const std::length_error&) {
            result.status = CollisionScenePreflightCellStatus::allocationFailure;
            result.error = "collision preflight cell length limit failed";
            return result;
        }
    }
}
