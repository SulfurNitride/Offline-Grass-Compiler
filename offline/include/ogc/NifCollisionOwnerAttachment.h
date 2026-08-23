#pragma once

#include "ogc/CollisionAuthoringInventory.h"
#include "ogc/CollisionGeometry.h"
#include "ogc/NifCollisionAssetCatalog.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr std::size_t
        kMaximumNifCollisionOwnerAttachmentPathElements = 4096u;
    inline constexpr std::size_t
        kMaximumNifCollisionOwnerAttachmentAssets = 1024u * 1024u;
    inline constexpr std::size_t
        kMaximumNifCollisionOwnerAttachmentTriangles = 1024u * 1024u;
    inline constexpr std::size_t
        kMaximumNifCollisionOwnerAttachmentRetainedBytes = 256u * 1024u * 1024u;

    enum class NifCollisionOwnerAttachmentStatus : std::uint8_t
    {
        normalizedOwnerSpaceReady,
        localGeometryUnavailable,
        invalidInput,
        catalogUnavailable,
        zeroCollisionOwners,
        multipleCollisionOwners,
        ownerNotReady,
        ownerMismatch,
        malformedPath,
        emptyGeometry,
        nonFiniteInput,
        nonFiniteOutput,
        floatRangeOverflow,
        degenerateAfterFloatConversion,
        arithmeticOverflow,
        resourceLimit,
        allocationFailure,
    };

    // Binary64 is retained here so callers can inspect the exact project
    // composition. This convention is deliberately named normalized
    // owner-space; it is not a native/world/scene transform.
    struct NifNormalizedOwnerTransform
    {
        std::array<double, 3> translation{};
        std::array<double, 9> rotation{};
        double scale{ 1.0 };
    };

    struct NifCollisionOwnerAttachmentLimits
    {
        std::size_t maximumAssets{
            kMaximumNifCollisionOwnerAttachmentAssets };
        std::size_t maximumPathElements{
            kMaximumNifCollisionOwnerAttachmentPathElements };
        std::size_t maximumTriangles{
            kMaximumNifCollisionOwnerAttachmentTriangles };
        std::size_t maximumRetainedBytes{
            kMaximumNifCollisionOwnerAttachmentRetainedBytes };
        // Placement mode opts into fixed content provenance kept in a
        // parallel vector, preserving the default entry layout and budget.
        bool retainAssetContentProvenance{};
    };

    struct NifCollisionOwnerAttachmentStorage
    {
        // These are retained vector capacities, not a host allocator census.
        std::size_t pathBytes{};
        std::size_t triangleBytes{};
        std::size_t stringBytes{};
        std::size_t estimatedOwnedBytes{};
    };

    struct NifCollisionOwnerAttachmentResult
    {
        NifCollisionOwnerAttachmentStatus status{
            NifCollisionOwnerAttachmentStatus::invalidInput };
        std::uint32_t ownerBlockIndex{};
        NifCollisionChainStatus chainStatus{
            NifCollisionChainStatus::invalidDirectory };
        NifCollisionSemanticBlocker semanticBlockers{
            NifCollisionSemanticBlocker::none };
        // Exact serialized rigid-body filter byte. Its use as a runtime NGIO
        // collision layer remains an explicitly unverified later boundary.
        std::optional<std::uint8_t> serializedCollisionLayer;
        NifCollisionOwnerPathStatus pathStatus{
            NifCollisionOwnerPathStatus::notAttempted };
        std::vector<NifCollisionOwnerPathElement> rootToOwnerPath;
        std::vector<CollisionTriangle> triangles;
        NifNormalizedOwnerTransform composedTransform{};
        std::string geometryDigest;
        std::size_t failingPathElement{ static_cast<std::size_t>(-1) };
        std::size_t failingTriangle{ static_cast<std::size_t>(-1) };
        std::size_t failingCoordinate{ static_cast<std::size_t>(-1) };
        NifCollisionOwnerAttachmentStorage storage;
        std::string error;

        // This only establishes the project-normalized owner-space result.
        // Native transform composition, body association, MOPP/Havok, world,
        // scene, and query readiness remain explicitly unknown.
        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status ==
                NifCollisionOwnerAttachmentStatus::normalizedOwnerSpaceReady;
        }
    };

    [[nodiscard]] NifCollisionOwnerAttachmentResult
        AttachNifCollisionOwnerSpace(
            const NifCollisionAssetEntry& asset,
            std::span<const CollisionTriangle> localTriangles,
            const NifCollisionOwnerAttachmentLimits& limits = {});

    // SHA-256 over canonical little-endian uint64 key and binary32 vertex
    // fields. This is a diagnostic digest only; it does not expose source
    // bytes or imply native collision identity.
    [[nodiscard]] std::string ComputeNifCollisionOwnerGeometryDigest(
        std::span<const CollisionTriangle> triangles,
        std::size_t maximumBytes =
            kMaximumNifCollisionOwnerAttachmentRetainedBytes);

    struct NifCollisionOwnerAttachmentEntry
    {
        std::size_t assetIndex{};
        CollisionAuthoringLocalGeometryStatus localGeometryStatus{
            CollisionAuthoringLocalGeometryStatus::notAttempted };
        NifCollisionOwnerAttachmentResult attachment;
    };

    struct NifCollisionOwnerAttachmentProvenance
    {
        // Exact source-content provenance; this is not a native body identity.
        std::size_t assetBytes{};
        std::array<std::uint8_t, 32> assetSha256{};
        bool hasAssetSha256{};
        NifCollisionAssetStatus catalogStatus{
            NifCollisionAssetStatus::assetNotFound };
        CollisionAuthoringLocalGeometryStatus localGeometryStatus{
            CollisionAuthoringLocalGeometryStatus::notAttempted };
    };

    struct NifCollisionOwnerAttachmentCounters
    {
        std::size_t assets{};
        std::size_t evaluated{};
        std::size_t normalizedOwnerSpaceReady{};
        std::size_t localGeometryUnavailable{};
        std::size_t failed{};
        std::size_t emptyGeometry{};
        std::size_t malformedPaths{};
        std::size_t rowsWithSemanticBlockers{};
        std::uint32_t combinedSemanticBlockerMask{};
        std::size_t triangles{};
    };

    struct NifCollisionOwnerAttachmentIndexStorage
    {
        std::size_t entryBytes{};
        std::size_t pathBytes{};
        std::size_t triangleBytes{};
        std::size_t provenanceBytes{};
        std::size_t stringBytes{};
        std::size_t estimatedOwnedBytes{};
    };

    struct NifCollisionOwnerAttachmentIndexResult;

    class NifCollisionOwnerAttachmentIndex
    {
    public:
        [[nodiscard]] std::span<const NifCollisionOwnerAttachmentEntry> Entries()
            const noexcept;
        [[nodiscard]] const NifCollisionOwnerAttachmentEntry* Entry(
            std::size_t index) const noexcept;
        [[nodiscard]] const NifCollisionOwnerAttachmentProvenance* Provenance(
            std::size_t index) const noexcept;
        [[nodiscard]] std::span<const NifCollisionOwnerAttachmentProvenance>
            Provenances() const noexcept;
        [[nodiscard]] const NifCollisionOwnerAttachmentCounters& Counters()
            const noexcept;
        [[nodiscard]] const NifCollisionOwnerAttachmentIndexStorage& Storage()
            const noexcept;

    private:
        friend struct NifCollisionOwnerAttachmentIndexResult;
        friend NifCollisionOwnerAttachmentIndexResult
            BuildNifCollisionOwnerAttachmentIndex(
                const CollisionAuthoringInventory&,
                const NifCollisionAssetCatalog&,
                const NifCollisionOwnerAttachmentLimits&);

        std::vector<NifCollisionOwnerAttachmentEntry> entries_;
        std::vector<NifCollisionOwnerAttachmentProvenance> provenances_;
        NifCollisionOwnerAttachmentCounters counters_;
        NifCollisionOwnerAttachmentIndexStorage storage_;
    };

    enum class NifCollisionOwnerAttachmentIndexStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct NifCollisionOwnerAttachmentIndexResult
    {
        NifCollisionOwnerAttachmentIndexStatus status{
            NifCollisionOwnerAttachmentIndexStatus::invalidInput };
        NifCollisionOwnerAttachmentIndex index;
        std::size_t assetIndex{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifCollisionOwnerAttachmentIndexStatus::ready;
        }
    };

    // Evaluates each catalog asset once in catalog order. It is a diagnostic
    // layer over the existing local-geometry inventory and never changes
    // membership or supplies a collision scene/provider.
    [[nodiscard]] NifCollisionOwnerAttachmentIndexResult
        BuildNifCollisionOwnerAttachmentIndex(
            const CollisionAuthoringInventory& inventory,
            const NifCollisionAssetCatalog& catalog,
            const NifCollisionOwnerAttachmentLimits& limits = {});
}
