#pragma once

#include "ogc/AssetProvider.h"
#include "ogc/CollisionAuthoringInventory.h"
#include "ogc/GrassSceneQuery.h"
#include "ogc/NifCollisionCellScene.h"
#include "ogc/NifCollisionOwnerAttachment.h"
#include "ogc/PhysicalReferenceIndex.h"
#include "ogc/PluginScanner.h"
#include "ogc/WinningRecordIndex.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace ogc
{
    // This is a compile-plan diagnostic boundary. It joins the same immutable
    // plugin/load-order snapshot used by the real cell jobs to the existing
    // bounded normalized direct-CELL scene components. It does not retain
    // transformed triangles between cells and never establishes native
    // Skyrim/Havok scene membership.
    struct CollisionScenePreflightIdentityLess
    {
        [[nodiscard]] bool operator()(
            const GrassSceneCellIdentity& left,
            const GrassSceneCellIdentity& right) const noexcept
        {
            if (left.worldspace.plugin != right.worldspace.plugin) {
                return left.worldspace.plugin < right.worldspace.plugin;
            }
            if (left.worldspace.localId != right.worldspace.localId) {
                return left.worldspace.localId < right.worldspace.localId;
            }
            if (left.cell.plugin != right.cell.plugin) {
                return left.cell.plugin < right.cell.plugin;
            }
            if (left.cell.localId != right.cell.localId) {
                return left.cell.localId < right.cell.localId;
            }
            if (left.coordinates[0] != right.coordinates[0]) {
                return left.coordinates[0] < right.coordinates[0];
            }
            return left.coordinates[1] < right.coordinates[1];
        }
    };

    struct CollisionScenePreflightContext
    {
        WinningRecordIndex winningRecords;
        PhysicalReferenceIndex physicalReferences;
        CollisionAuthoringInventory authoring;
        NifCollisionOwnerAttachmentIndex ownerAttachments;
        std::map<GrassSceneCellIdentity, std::size_t,
            CollisionScenePreflightIdentityLess> cellIndexes;

        [[nodiscard]] std::optional<std::size_t> FindCell(
            const GrassSceneCellIdentity& identity) const noexcept
        {
            const auto found = cellIndexes.find(identity);
            return found == cellIndexes.end() ?
                std::nullopt : std::optional<std::size_t>(found->second);
        }
    };

    enum class CollisionScenePreflightBuildStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct CollisionScenePreflightBuildResult
    {
        CollisionScenePreflightBuildStatus status{
            CollisionScenePreflightBuildStatus::invalidInput };
        CollisionScenePreflightContext context;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CollisionScenePreflightBuildStatus::ready;
        }
    };

    // Build all collision prerequisites exactly once for one compile-plan
    // snapshot. The ordered opaque snapshot pointers are the only input for
    // bytes, indexes, headers, winners, and resolver; callers cannot cross-bind
    // those components. The returned context owns only bounded indexes/
    // metadata and no corpus-wide transformed geometry.
    [[nodiscard]] CollisionScenePreflightBuildResult
        BuildCollisionScenePreflight(
            std::span<const ScannedPluginSnapshot* const> plugins,
            std::span<const AssetSourcePtr> orderedSources);

    enum class CollisionScenePreflightCellStatus : std::uint8_t
    {
        ready,
        missingPhysicalCell,
        invalidInput,
        unsupportedCellIdentity,
        incompleteDirectReferences,
        unsupportedCollisionLayer,
        resourceLimit,
        allocationFailure,
    };

    struct CollisionScenePreflightCellResult
    {
        CollisionScenePreflightCellStatus status{
            CollisionScenePreflightCellStatus::invalidInput };
        NifCollisionCellSceneCounters counters;
        NifCollisionReferencePlacementStatus referenceStatus{
            NifCollisionReferencePlacementStatus::notAttempted };
        std::size_t bodies{};
        std::size_t retainedBytes{};
        bool providerReady{};
        std::size_t providerSceneCount{};
        std::size_t providerQueryHitWorkspace{};
        PhysicalReferenceBlocker unresolvedPhysicalBlockers{
            PhysicalReferenceBlocker::none };
        // This boundary is intentionally never native-complete, including a
        // ready normalized slice or an empty/excluded-only cell.
        bool nativeSceneComplete{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CollisionScenePreflightCellStatus::ready;
        }
    };

    // A successful result owns one transformed cell scene and the normalized
    // provider built from that exact scene.  It is deliberately move-only:
    // callers cannot copy a provider or replace its scene, identity, or body
    // metadata independently.  The object is intended to live only for the
    // duration of one cell query; no corpus-wide geometry is retained by the
    // preflight context.
    struct CollisionScenePreflightCellOwnedResult;

    class CollisionScenePreflightCellSnapshot final
    {
    public:
        CollisionScenePreflightCellSnapshot(
            const CollisionScenePreflightCellSnapshot&) = delete;
        CollisionScenePreflightCellSnapshot& operator=(
            const CollisionScenePreflightCellSnapshot&) = delete;
        CollisionScenePreflightCellSnapshot(
            CollisionScenePreflightCellSnapshot&&) noexcept;
        CollisionScenePreflightCellSnapshot& operator=(
            CollisionScenePreflightCellSnapshot&&) noexcept;
        ~CollisionScenePreflightCellSnapshot();

        [[nodiscard]] const NifCollisionCellSceneResult* Scene() const noexcept;
        [[nodiscard]] const NormalizedCollisionSceneProvider* Provider()
            const noexcept;
        [[nodiscard]] const GrassSceneCellIdentity* Identity() const noexcept;
        [[nodiscard]] NifCollisionCellSceneStatus SceneStatus() const noexcept;
        [[nodiscard]] const NifCollisionCellSceneCounters* Counters()
            const noexcept;
        [[nodiscard]] NifCollisionReferencePlacementStatus ReferenceStatus()
            const noexcept;
        [[nodiscard]] std::size_t BodyCount() const noexcept;
        [[nodiscard]] std::size_t RetainedBytes() const noexcept;
        [[nodiscard]] PhysicalReferenceBlocker UnresolvedPhysicalBlockers()
            const noexcept;
        [[nodiscard]] bool NativeSceneComplete() const noexcept;
        [[nodiscard]] bool ProviderReady() const noexcept;
        [[nodiscard]] std::size_t ProviderSceneCount() const noexcept;
        [[nodiscard]] std::size_t ProviderQueryHitWorkspace() const noexcept;

        // These wrappers preserve the provider's borrowed-result lifetime
        // contract while returning an explicit unsupported result if the
        // snapshot has been moved from.
        [[nodiscard]] NgioSceneAvailabilityResult CheckScene(
            const GrassSceneCellIdentity& identity) const;
        [[nodiscard]] NgioHitBatchResult QueryRay(
            const GrassSceneCellIdentity& identity,
            const NgioCastRequest& request) const;
        [[nodiscard]] NgioHitBatchResult QueryPhantom(
            const GrassSceneCellIdentity& identity,
            const NgioCastRequest& request) const;

    private:
        struct Owned;
        std::unique_ptr<Owned> owned_;

        explicit CollisionScenePreflightCellSnapshot(std::unique_ptr<Owned>);
        friend CollisionScenePreflightCellOwnedResult
            BuildCollisionScenePreflightCellSnapshot(
                const CollisionScenePreflightContext&,
                const GrassSceneCellIdentity&);
    };

    struct CollisionScenePreflightCellOwnedResult
    {
        CollisionScenePreflightCellResult summary;
        std::optional<CollisionScenePreflightCellSnapshot> snapshot;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return static_cast<bool>(summary) && snapshot.has_value();
        }
    };

    // Build one bounded direct slice and the provider from the same owned
    // scene.  Failure is transactional: no snapshot is returned and the
    // summary carries the precise preflight/provider refusal status.
    [[nodiscard]] CollisionScenePreflightCellOwnedResult
        BuildCollisionScenePreflightCellSnapshot(
            const CollisionScenePreflightContext& context,
            const GrassSceneCellIdentity& identity);

    // Assemble one cell on demand. This compatibility projection uses the
    // authoritative owned-scene/provider construction path and returns only
    // counters and blocker/status evidence; transformed geometry/provider
    // ownership ends before this call returns.
    [[nodiscard]] CollisionScenePreflightCellResult
        BuildCollisionScenePreflightCell(
            const CollisionScenePreflightContext& context,
            const GrassSceneCellIdentity& identity);
}
