#pragma once

#include "ogc/NifCompressedMeshGeometry.h"
#include "ogc/NifCollisionAssetCatalog.h"
#include "ogc/PhysicalReferenceIndex.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    // These are defensive inventory policies, not Skyrim or Havok limits.
    inline constexpr std::size_t kMaximumCollisionAuthoringAssets =
        1024u * 1024u;
    inline constexpr std::size_t kMaximumCollisionAuthoringCells =
        1024u * 1024u;
    inline constexpr std::size_t kMaximumCollisionAuthoringReferences =
        4u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumCollisionAuthoringTriangles =
        kMaximumNifCompressedMeshGeometryTriangles;
    inline constexpr std::size_t kMaximumCollisionAuthoringInputElements =
        kMaximumNifCompressedMeshGeometryInputElements;
    inline constexpr std::size_t kMaximumCollisionAuthoringInputBytes =
        kMaximumNifCompressedMeshGeometryInputBytes;
    inline constexpr std::size_t kMaximumCollisionAuthoringRetainedBytes =
        512u * 1024u * 1024u;

    enum class CollisionAuthoringLocalGeometryStatus : std::uint8_t
    {
        notAttempted,
        ready,
        // A sole serialized-ready CMSD chain exists, but no physically
        // eligible direct-cell reference demands local materialization.
        notDemanded,
        catalogUnavailable,
        zeroCollisionOwners,
        multipleCollisionOwners,
        ownerNotReady,
        invalidInput,
        malformedInput,
        invalidIndex,
        unsupportedTransform,
        unsupportedReference,
        nonFiniteCoordinate,
        degenerateTriangle,
        arithmeticOverflow,
        resourceLimit,
        allocationFailure,
    };

    // Serialized-catalog coverage only. This deliberately does not mean that
    // a primitive can be converted, placed, queried, or generated.
    enum class CollisionAuthoringPrimitiveStatus : std::uint8_t
    {
        notAttempted,
        serializedReady,
        catalogUnavailable,
        zeroCollisionOwners,
        multipleCollisionOwners,
        ownerNotReady,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    enum class CollisionAuthoringMembershipStatus : std::uint8_t
    {
        directCellCandidate,
        blockedCell,
        unsupportedActorCollision,
        persistentAttachmentUnknown,
        visibleDistantAttachmentUnknown,
        unsupportedGroup,
    };

    struct CollisionAuthoringInventoryLimits
    {
        std::size_t maximumAssets{ kMaximumCollisionAuthoringAssets };
        std::size_t maximumCells{ kMaximumCollisionAuthoringCells };
        std::size_t maximumReferences{ kMaximumCollisionAuthoringReferences };
        std::size_t maximumTriangles{ kMaximumCollisionAuthoringTriangles };
        std::size_t maximumInputElements{
            kMaximumCollisionAuthoringInputElements };
        std::size_t maximumInputBytes{ kMaximumCollisionAuthoringInputBytes };
        std::size_t maximumRetainedBytes{
            kMaximumCollisionAuthoringRetainedBytes };
        // Placement mode opts into retaining exact raw DATA/XSCL bits aligned
        // with ReferencesForCell. Default inventory behavior remains off.
        bool retainPhysicalPlacementBits{};
        // Diagnostic direct-slice mode may decode temporary object geometry
        // when the sole CELL blocker is the explicitly unresolved native
        // large-reference merge. It does not clear that blocker or promote
        // the row to native scene membership.
        bool demandNormalizedDirectSlices{};
    };

    struct CollisionAuthoringOwner
    {
        std::uint32_t ownerBlockIndex{};
        NifCollisionChainStatus chainStatus{
            NifCollisionChainStatus::invalidDirectory };
        bool hasChain{};
        NifCollisionSemanticBlocker semanticBlockers{
            NifCollisionSemanticBlocker::none };
        std::string error;
        NifCollisionChainStatus primitiveChainStatus{
            NifCollisionChainStatus::invalidDirectory };
        CollisionAuthoringPrimitiveStatus primitiveSerializedStatus{
            CollisionAuthoringPrimitiveStatus::notAttempted };
        bool hasPrimitiveChain{};
        NifPrimitiveSemanticBlocker primitiveSemanticBlockers{
            NifPrimitiveSemanticBlocker::none };
        std::optional<NifPrimitiveShapeKind> primitiveKind;
        std::string primitiveError;
    };

    struct CollisionAuthoringAsset
    {
        // This index is the catalog ordinal and is stable for the lifetime of
        // the inventory. Catalog assets are evaluated exactly once in this
        // order; no reference transforms or world-space conversion occur.
        std::size_t assetIndex{};
        std::string normalizedModelPath;
        NifCollisionAssetStatus catalogStatus{
            NifCollisionAssetStatus::assetNotFound };
        std::string catalogError;
        std::size_t assetBytes{};
        std::string assetSha256;
        std::vector<CollisionAuthoringOwner> owners;
        NifCollisionSemanticBlocker semanticBlockers{
            NifCollisionSemanticBlocker::none };
        CollisionAuthoringPrimitiveStatus primitiveSerializedStatus{
            CollisionAuthoringPrimitiveStatus::notAttempted };
        NifPrimitiveSemanticBlocker primitiveSemanticBlockers{
            NifPrimitiveSemanticBlocker::none };
        std::optional<NifPrimitiveShapeKind> soleOwnerPrimitiveKind;
        CollisionAuthoringLocalGeometryStatus localGeometryStatus{
            CollisionAuthoringLocalGeometryStatus::notAttempted };
        bool localGeometryDemanded{};
        NifCompressedMeshGeometryStatus decoderStatus{
            NifCompressedMeshGeometryStatus::invalidInput };
        std::string localGeometryError;
        std::optional<std::uint32_t> soleOwnerBlockIndex;
        NifCollisionChainStatus soleOwnerChainStatus{
            NifCollisionChainStatus::invalidDirectory };
        std::vector<CollisionTriangle> triangles;
    };

    struct CollisionAuthoringReference
    {
        WinningRecordId reference;
        WinningRecordId base;
        PhysicalReferenceKind kind{ PhysicalReferenceKind::object };
        std::uint8_t childGroupType{};
        bool hasEnableParent{};
        bool initiallyDisabled{};
        CollisionAuthoringMembershipStatus membership{
            CollisionAuthoringMembershipStatus::unsupportedGroup };
        PhysicalReferenceBlocker rawBlockers{
            PhysicalReferenceBlocker::none };
        PhysicalReferenceBlocker effectiveBlockers{
            PhysicalReferenceBlocker::none };
        std::optional<std::size_t> assetIndex;
        CollisionAuthoringLocalGeometryStatus localGeometryStatus{
            CollisionAuthoringLocalGeometryStatus::catalogUnavailable };
        bool localGeometryDemanded{};
        CollisionAuthoringPrimitiveStatus primitiveSerializedStatus{
            CollisionAuthoringPrimitiveStatus::catalogUnavailable };
    };

    struct CollisionAuthoringCell
    {
        WinningRecordId cell;
        std::optional<WinningRecordId> worldspace;
        std::optional<std::array<std::int32_t, 2>> coordinates;
        std::optional<std::uint16_t> cellFlags;
        PhysicalReferenceBlocker rawBlockers{
            PhysicalReferenceBlocker::none };
        PhysicalReferenceBlocker effectiveBlockers{
            PhysicalReferenceBlocker::none };
        std::uint32_t firstReference{};
        std::uint32_t referenceCount{};
    };

    struct CollisionAuthoringInventoryCounters
    {
        std::size_t assets{};
        std::size_t assetsReady{};
        std::size_t assetsCatalogUnavailable{};
        std::size_t assetsZeroOwners{};
        std::size_t assetsMultipleOwners{};
        std::size_t assetsOwnerNotReady{};
        std::size_t assetsGeometryFailed{};
        std::size_t assetsUnsupportedTransforms{};
        std::size_t assetsUnsupportedReferences{};
        std::size_t assetsMalformedGeometry{};
        std::size_t assetsInvalidGeometryIndices{};
        std::size_t assetsNonFiniteGeometry{};
        std::size_t assetsDegenerateGeometry{};
        std::size_t assetsGeometryArithmeticOverflows{};
        // Raw demand is the number of catalog ordinals marked by the
        // physical-reference prepass, including assets whose structural
        // catalog/owner status prevents CMSD decoding.
        std::size_t assetsGeometryDemanded{};
        // These counters classify only otherwise-decodable sole-owner,
        // serialized-ready CMSD assets.
        std::size_t assetsGeometryDecodeAttempted{};
        std::size_t assetsGeometryDecodeSkippedNotDemanded{};
        std::size_t requestedInputElements{};
        std::size_t requestedInputBytes{};
        std::size_t assetsPrimitiveSerializedReady{};
        std::size_t assetsPrimitiveCatalogUnavailable{};
        std::size_t assetsPrimitiveZeroOwners{};
        std::size_t assetsPrimitiveMultipleOwners{};
        std::size_t assetsPrimitiveOwnerNotReady{};
        std::size_t assetsPrimitiveBox{};
        std::size_t assetsPrimitiveSphere{};
        std::size_t assetsPrimitiveCapsule{};
        std::size_t assetsPrimitiveConvexVertices{};
        std::size_t referencesPrimitiveSerializedReady{};
        std::size_t referencesPrimitiveCatalogUnavailable{};
        std::size_t referencesPrimitiveZeroOwners{};
        std::size_t referencesPrimitiveMultipleOwners{};
        std::size_t referencesPrimitiveOwnerNotReady{};
        std::size_t referencesPrimitiveMissingAssetBinding{};
        std::size_t referencesPrimitiveBox{};
        std::size_t referencesPrimitiveSphere{};
        std::size_t referencesPrimitiveCapsule{};
        std::size_t referencesPrimitiveConvexVertices{};
        std::size_t cells{};
        std::size_t references{};
        std::size_t directCellCandidates{};
        std::size_t blockedCells{};
        std::size_t unsupportedActors{};
        std::size_t persistentAttachmentsUnknown{};
        std::size_t visibleDistantAttachmentsUnknown{};
        std::size_t unsupportedGroups{};
        std::size_t referencesMissingAssetBinding{};
        std::size_t referencesUnavailableAsset{};
        std::size_t referencesAmbiguousAsset{};
        std::size_t triangles{};
        std::size_t inputElements{};
        std::size_t inputBytes{};
    };

    struct CollisionAuthoringInventoryStorage
    {
        // These categories use actual vector capacities multiplied by their
        // element sizes, and string capacities in bytes, after construction.
        // Inline string storage is conservatively counted in both its owning
        // entry and `stringBytes`; allocator bookkeeping is not included.
        std::size_t assetEntryBytes{};
        std::size_t ownerEntryBytes{};
        std::size_t cellEntryBytes{};
        std::size_t referenceEntryBytes{};
        std::size_t stringBytes{};
        std::size_t triangleBytes{};
        std::size_t placementBitsBytes{};
        // Sum of the retained capacities above; a successful build never
        // returns this above the caller's retained-byte limit.
        std::size_t estimatedOwnedBytes{};
    };

    struct CollisionAuthoringInventoryResult;

    class CollisionAuthoringInventory
    {
    public:
        [[nodiscard]] std::span<const CollisionAuthoringAsset> Assets()
            const noexcept;
        [[nodiscard]] const CollisionAuthoringAsset* Asset(
            std::size_t index) const noexcept;
        [[nodiscard]] std::span<const CollisionAuthoringCell> Cells()
            const noexcept;
        [[nodiscard]] std::optional<CollisionAuthoringCell> CellAt(
            std::size_t index) const noexcept;
        [[nodiscard]] std::span<const CollisionAuthoringReference>
            ReferencesForCell(std::size_t index) const noexcept;
        [[nodiscard]] const CollisionAuthoringInventoryCounters& Counters()
            const noexcept;
        [[nodiscard]] const CollisionAuthoringInventoryStorage& Storage()
            const noexcept;
        [[nodiscard]] PhysicalReferenceBlocker GlobalBlockers() const noexcept;
        [[nodiscard]] std::span<const std::array<std::uint32_t, 7>>
            PhysicalPlacementBitsForCell(std::size_t index) const noexcept;

    private:
        friend struct CollisionAuthoringInventoryResult;
        friend CollisionAuthoringInventoryResult
            BuildCollisionAuthoringInventory(
                const PhysicalReferenceIndex&,
                const NifCollisionAssetCatalog&,
                const CollisionAuthoringInventoryLimits&);

        std::vector<CollisionAuthoringAsset> assets_;
        std::vector<CollisionAuthoringCell> cells_;
        std::vector<CollisionAuthoringReference> references_;
        CollisionAuthoringInventoryCounters counters_;
        CollisionAuthoringInventoryStorage storage_;
        PhysicalReferenceBlocker globalBlockers_{
            PhysicalReferenceBlocker::none };
        std::vector<std::array<std::uint32_t, 7>> physicalPlacementBits_;
    };

    enum class CollisionAuthoringInventoryStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct CollisionAuthoringInventoryResult
    {
        CollisionAuthoringInventoryStatus status{
            CollisionAuthoringInventoryStatus::invalidInput };
        CollisionAuthoringInventory inventory;
        std::size_t assetIndex{};
        std::size_t cellIndex{};
        std::size_t referenceIndex{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CollisionAuthoringInventoryStatus::ready;
        }
    };

    // Joins a physical authoring index to a decoded collision-asset catalog.
    // The output is deliberately an authoring/local inventory: ready triangles
    // are CMSD-local only, while membership remains independently classified.
    // Builds are all-or-nothing and all borrowed views are valid while the
    // returned inventory object is alive and unmodified.
    [[nodiscard]] CollisionAuthoringInventoryResult
        BuildCollisionAuthoringInventory(
            const PhysicalReferenceIndex& physicalReferences,
            const NifCollisionAssetCatalog& collisionAssets,
            const CollisionAuthoringInventoryLimits& limits = {});
}
