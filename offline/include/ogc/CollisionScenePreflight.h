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

    // Assemble one cell on demand. The temporary scene owns transformed
    // triangles only until this call returns; the result retains counters and
    // blocker/status evidence but no geometry.
    [[nodiscard]] CollisionScenePreflightCellResult
        BuildCollisionScenePreflightCell(
            const CollisionScenePreflightContext& context,
            const GrassSceneCellIdentity& identity);
}
