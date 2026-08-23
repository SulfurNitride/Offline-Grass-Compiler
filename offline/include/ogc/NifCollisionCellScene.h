#pragma once

#include "ogc/CollisionAuthoringInventory.h"
#include "ogc/NifCollisionOwnerAttachment.h"
#include "ogc/NifCollisionReferencePlacement.h"
#include "ogc/NormalizedCollisionSceneProvider.h"
#include "ogc/PhysicalReferenceIndex.h"
#include "ogc/WinningRecordIndex.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    // This is only the normalized direct-CELL static-reference slice. Rows
    // classified as actors, persistent/large, visible-distant, enabled-state
    // unknown, or otherwise unsupported are counted but never inferred into or
    // out of a native Skyrim scene.
    enum class NifCollisionCellSceneStatus : std::uint8_t
    {
        normalizedDirectSliceReady,
        invalidInput,
        unsupportedCellIdentity,
        incompleteDirectReferences,
        unsupportedCollisionLayer,
        resourceLimit,
        allocationFailure,
    };

    struct NifCollisionCellSceneLimits
    {
        std::size_t maximumReferences{ 4096u };
        std::size_t maximumTriangles{ 65536u };
        std::size_t maximumWork{ 65536u };
        std::size_t maximumRetainedBytes{ 64u * 1024u * 1024u };
    };

    struct NifCollisionCellSceneCounters
    {
        std::size_t references{};
        std::size_t excludedNonDirectReferences{};
        std::size_t directCandidates{};
        std::size_t normalizedReferences{};
        std::size_t triangles{};
    };

    struct NifCollisionCellSceneResult
    {
        NifCollisionCellSceneStatus status{
            NifCollisionCellSceneStatus::invalidInput };
        GrassSceneCellIdentity identity;
        std::vector<CollisionTriangle> triangles;
        std::vector<NgioBodyMetadata> bodies;
        NifCollisionCellSceneCounters counters;
        NifCollisionReferencePlacementStatus referenceStatus{
            NifCollisionReferencePlacementStatus::notAttempted };
        std::size_t cellIndex{};
        std::size_t referenceIndex{};
        std::size_t assetIndex{};
        std::size_t retainedBytes{};
        PhysicalReferenceBlocker unresolvedPhysicalBlockers{
            PhysicalReferenceBlocker::none };
        // This builder never establishes Skyrim's native large-reference or
        // runtime membership result. A successful direct slice must not be
        // treated as a complete native collision scene.
        bool nativeSceneComplete{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status ==
                NifCollisionCellSceneStatus::normalizedDirectSliceReady;
        }

        [[nodiscard]] NormalizedCollisionSceneDefinition Definition() const
            noexcept
        {
            return { identity, triangles, bodies };
        }
    };

    // Builds one cell on demand so corpus-wide transformed triangles are never
    // retained. A non-ready direct candidate fails the whole cell slice; no
    // partial scene is returned. Non-direct rows remain explicitly counted and
    // keep this result from claiming native scene completeness.
    [[nodiscard]] NifCollisionCellSceneResult BuildNifCollisionDirectCellScene(
        std::size_t cellIndex,
        const PhysicalReferenceIndex& physicalReferences,
        const CollisionAuthoringInventory& authoring,
        const NifCollisionOwnerAttachmentIndex& ownerAttachments,
        const WinningRecordIndex& winningRecords,
        const NifCollisionCellSceneLimits& limits = {});
}
