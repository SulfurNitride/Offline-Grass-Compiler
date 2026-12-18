#include "ogc/CollisionScenePreflight.h"

#include "ogc/BaseObjectRecords.h"
#include "ogc/EnableStateGraph.h"
#include "ogc/NifCollisionAssetSelector.h"
#include "ogc/PlacedReferenceRecords.h"
#include "ogc/LoadOrder.h"

#include <new>
#include <memory>
#include <array>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ogc
{
    struct CollisionScenePreflightCellSnapshot::Owned
    {
        NifCollisionCellSceneResult scene;
        std::unique_ptr<NormalizedCollisionSceneProvider> provider;
    };

    CollisionScenePreflightCellSnapshot::CollisionScenePreflightCellSnapshot(
        std::unique_ptr<Owned> owned) : owned_(std::move(owned))
    {}

    CollisionScenePreflightCellSnapshot::CollisionScenePreflightCellSnapshot(
        CollisionScenePreflightCellSnapshot&&) noexcept = default;

    CollisionScenePreflightCellSnapshot&
        CollisionScenePreflightCellSnapshot::operator=(
            CollisionScenePreflightCellSnapshot&&) noexcept = default;

    CollisionScenePreflightCellSnapshot::~CollisionScenePreflightCellSnapshot() =
        default;

    const NifCollisionCellSceneResult*
        CollisionScenePreflightCellSnapshot::Scene() const noexcept
    {
        return owned_ ? &owned_->scene : nullptr;
    }

    const NormalizedCollisionSceneProvider*
        CollisionScenePreflightCellSnapshot::Provider() const noexcept
    {
        return owned_ && owned_->provider ? owned_->provider.get() : nullptr;
    }

    const GrassSceneCellIdentity*
        CollisionScenePreflightCellSnapshot::Identity() const noexcept
    {
        return owned_ ? &owned_->scene.identity : nullptr;
    }

    NifCollisionCellSceneStatus
        CollisionScenePreflightCellSnapshot::SceneStatus() const noexcept
    {
        return owned_ ? owned_->scene.status :
            NifCollisionCellSceneStatus::invalidInput;
    }

    const NifCollisionCellSceneCounters*
        CollisionScenePreflightCellSnapshot::Counters() const noexcept
    {
        return owned_ ? &owned_->scene.counters : nullptr;
    }

    NifCollisionReferencePlacementStatus
        CollisionScenePreflightCellSnapshot::ReferenceStatus() const noexcept
    {
        return owned_ ? owned_->scene.referenceStatus :
            NifCollisionReferencePlacementStatus::notAttempted;
    }

    std::size_t CollisionScenePreflightCellSnapshot::BodyCount()
        const noexcept
    {
        return owned_ ? owned_->scene.bodies.size() : 0u;
    }

    std::size_t CollisionScenePreflightCellSnapshot::RetainedBytes()
        const noexcept
    {
        return owned_ ? owned_->scene.retainedBytes : 0u;
    }

    PhysicalReferenceBlocker
        CollisionScenePreflightCellSnapshot::UnresolvedPhysicalBlockers()
            const noexcept
    {
        return owned_ ? owned_->scene.unresolvedPhysicalBlockers :
            PhysicalReferenceBlocker::none;
    }

    bool CollisionScenePreflightCellSnapshot::NativeSceneComplete()
        const noexcept
    {
        return owned_ && owned_->scene.nativeSceneComplete;
    }

    bool CollisionScenePreflightCellSnapshot::ProviderReady() const noexcept
    {
        return owned_ && owned_->provider && owned_->provider->Ready();
    }

    std::size_t CollisionScenePreflightCellSnapshot::ProviderSceneCount()
        const noexcept
    {
        return owned_ && owned_->provider ? owned_->provider->SceneCount() :
            0u;
    }

    std::size_t
        CollisionScenePreflightCellSnapshot::ProviderQueryHitWorkspace()
            const noexcept
    {
        return owned_ && owned_->provider ?
            owned_->provider->QueryHitWorkspaceCapacity() : 0u;
    }

    NgioSceneAvailabilityResult CollisionScenePreflightCellSnapshot::CheckScene(
        const GrassSceneCellIdentity& identity) const
    {
        if (owned_ && owned_->provider) {
            return owned_->provider->CheckScene(identity);
        }
        return {
            NgioProviderStatus::unsupported,
            nullptr,
            "collision scene preflight snapshot is moved from" };
    }

    NgioHitBatchResult CollisionScenePreflightCellSnapshot::QueryRay(
        const GrassSceneCellIdentity& identity,
        const NgioCastRequest& request) const
    {
        if (owned_ && owned_->provider) {
            return owned_->provider->QueryRay(identity, request);
        }
        return {
            NgioProviderStatus::unsupported,
            nullptr,
            {},
            {},
            "collision scene preflight snapshot is moved from",
            std::nullopt };
    }

    NgioHitBatchResult CollisionScenePreflightCellSnapshot::QueryPhantom(
        const GrassSceneCellIdentity& identity,
        const NgioCastRequest& request) const
    {
        if (owned_ && owned_->provider) {
            return owned_->provider->QueryPhantom(identity, request);
        }
        return {
            NgioProviderStatus::unsupported,
            nullptr,
            {},
            {},
            "collision scene preflight snapshot is moved from",
            std::nullopt };
    }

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

        CollisionScenePreflightCellStatus ProviderCellStatus(
            NormalizedCollisionProviderStatus status) noexcept
        {
            switch (status) {
            case NormalizedCollisionProviderStatus::resourceLimit:
                return CollisionScenePreflightCellStatus::resourceLimit;
            case NormalizedCollisionProviderStatus::bvhFailure:
                return CollisionScenePreflightCellStatus::invalidInput;
            case NormalizedCollisionProviderStatus::allocationFailure:
                return CollisionScenePreflightCellStatus::allocationFailure;
            case NormalizedCollisionProviderStatus::ready:
                return CollisionScenePreflightCellStatus::ready;
            default:
                return CollisionScenePreflightCellStatus::invalidInput;
            }
        }

        void ProjectSceneSummary(
            CollisionScenePreflightCellResult& result,
            const NifCollisionCellSceneResult& scene)
        {
            result.status = CellStatus(scene.status);
            result.counters = scene.counters;
            result.referenceStatus = scene.referenceStatus;
            result.bodies = scene.bodies.size();
            result.retainedBytes = scene.retainedBytes;
            result.unresolvedPhysicalBlockers =
                scene.unresolvedPhysicalBlockers;
            result.nativeSceneComplete = false;
            result.error = scene.error;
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

    CollisionScenePreflightCellOwnedResult
        BuildCollisionScenePreflightCellSnapshot(
            const CollisionScenePreflightContext& context,
            const GrassSceneCellIdentity& identity)
    {
        CollisionScenePreflightCellOwnedResult result;
        try {
            const auto cellIndex = context.FindCell(identity);
            if (!cellIndex) {
                result.summary.status =
                    CollisionScenePreflightCellStatus::missingPhysicalCell;
                result.summary.error =
                    "compile-plan cell has no matching physical collision cell snapshot";
                return result;
            }
            auto scene = BuildNifCollisionDirectCellScene(
                *cellIndex,
                context.physicalReferences,
                context.authoring,
                context.ownerAttachments,
                context.winningRecords);
            ProjectSceneSummary(result.summary, scene);
            if (!scene) {
                return result;
            }

            auto owned = std::make_unique<
                CollisionScenePreflightCellSnapshot::Owned>();
            owned->scene = std::move(scene);
            owned->provider = std::make_unique<NormalizedCollisionSceneProvider>();
            const auto definition = owned->scene.Definition();
            const std::array definitions{ definition };
            const auto providerBuild = owned->provider->Build(definitions);
            const auto sceneCheck = owned->provider->CheckScene(identity);
            const auto providerTriangles = owned->provider->SceneTriangleCount(
                identity);
            const auto providerBodies = owned->provider->SceneBodyCount(identity);
            const bool providerConsistent =
                static_cast<bool>(providerBuild) &&
                owned->provider->Ready() &&
                owned->provider->SceneCount() == 1u &&
                owned->provider->QueryHitWorkspaceCapacity() != 0u &&
                sceneCheck.status == NgioProviderStatus::ready &&
                sceneCheck.reportedIdentity != nullptr &&
                *sceneCheck.reportedIdentity == identity &&
                providerTriangles.has_value() &&
                *providerTriangles == owned->scene.triangles.size() &&
                providerBodies.has_value() &&
                *providerBodies == owned->scene.bodies.size() &&
                !owned->scene.nativeSceneComplete;
            if (!providerConsistent) {
                result.summary.status = ProviderCellStatus(
                    providerBuild.status);
                if (result.summary.status ==
                        CollisionScenePreflightCellStatus::ready) {
                    result.summary.status =
                        CollisionScenePreflightCellStatus::invalidInput;
                }
                result.summary.providerReady = false;
                result.summary.providerSceneCount = 0u;
                result.summary.providerQueryHitWorkspace = 0u;
                result.summary.error = providerBuild.error.empty() ?
                    "normalized collision provider did not establish one matching bounded scene" :
                    "normalized collision provider build failed: " +
                        providerBuild.error;
                return result;
            }
            result.summary.providerReady = true;
            result.summary.providerSceneCount =
                owned->provider->SceneCount();
            result.summary.providerQueryHitWorkspace =
                owned->provider->QueryHitWorkspaceCapacity();
            result.snapshot.emplace(
                CollisionScenePreflightCellSnapshot(std::move(owned)));
            return result;
        } catch (const std::bad_alloc&) {
            result.snapshot.reset();
            result.summary.status =
                CollisionScenePreflightCellStatus::allocationFailure;
            result.summary.providerReady = false;
            result.summary.providerSceneCount = 0u;
            result.summary.providerQueryHitWorkspace = 0u;
            result.summary.error = "collision scene/provider allocation failed";
            return result;
        } catch (const std::length_error&) {
            result.snapshot.reset();
            result.summary.status =
                CollisionScenePreflightCellStatus::allocationFailure;
            result.summary.providerReady = false;
            result.summary.providerSceneCount = 0u;
            result.summary.providerQueryHitWorkspace = 0u;
            result.summary.error = "collision scene/provider length limit failed";
            return result;
        }
    }

    CollisionScenePreflightCellResult BuildCollisionScenePreflightCell(
        const CollisionScenePreflightContext& context,
        const GrassSceneCellIdentity& identity)
    {
        return BuildCollisionScenePreflightCellSnapshot(context, identity).summary;
    }
}
