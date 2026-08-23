#pragma once

#include "ogc/CollisionAuthoringInventory.h"
#include "ogc/NativeRefrRotation.h"
#include "ogc/NifCollisionOwnerAttachment.h"
#include "ogc/PhysicalReferenceIndex.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    // This remains a project-owned placement diagnostic. Its REFR-local
    // rotation matrix is native-equivalent only within ADR-0027's bounded
    // domain; owner attachment, transpose/application, scale, and translation
    // are not promoted as a native world/scene transform.
    inline constexpr std::string_view
        kNormalizedReferenceSpaceConvention =
            "normalized-reference-space-v2-native-refr-rotation-transpose";
    inline constexpr std::string_view kNormalizedReferenceBodyIdentityContract =
        "winning-record-id-plus-one-v1";

    // Snapshot-local, nonzero body identity for merging independently placed
    // reference triangles. WinningRecordId is the stable dense identity for
    // one immutable winning-record snapshot; no native Havok ID is inferred.
    [[nodiscard]] constexpr std::uint64_t
        StableNifCollisionReferenceBodyIdentity(WinningRecordId reference) noexcept
    {
        return static_cast<std::uint64_t>(reference.value) + 1u;
    }

    inline constexpr std::size_t
        kMaximumNifCollisionReferencePlacementTriangles = 4u * 1024u * 1024u;
    inline constexpr std::size_t
        kMaximumNifCollisionReferencePlacementReferences = 4u * 1024u * 1024u;
    inline constexpr std::size_t
        kMaximumNifCollisionReferencePlacementWork = 16u * 1024u * 1024u;
    inline constexpr std::size_t
        kMaximumNifCollisionReferencePlacementStrings = 16u * 1024u * 1024u;
    inline constexpr std::size_t
        kMaximumNifCollisionReferencePlacementRetainedBytes =
            512u * 1024u * 1024u;

    enum class NifCollisionReferencePlacementStatus : std::uint8_t
    {
        normalizedReferenceSpaceReady,
        notAttempted,
        unsupportedMembership,
        physicalBlocked,
        assetUnavailable,
        ownerUnavailable,
        invalidInput,
        nonFiniteInput,
        unsupportedRotationDomain,
        zeroScale,
        arithmeticOverflow,
        nonFiniteOutput,
        floatRangeOverflow,
        degenerateAfterFloatConversion,
        resourceLimit,
        allocationFailure,
    };

    // Summary rows retain a finite diagnostic vocabulary rather than one heap
    // allocation per reference. The public JSON text remains stable through
    // NifCollisionReferencePlacementSummaryErrorMessage().
    enum class NifCollisionReferencePlacementSummaryError : std::uint8_t
    {
        none,
        membershipPhysicallyBlocked,
        membershipNotDirectCellCandidate,
        effectivePhysicalBlockers,
        noCollisionAssetOrdinal,
        ownerAttachmentNotNormalizedReady,
        dataPositionNonFinite,
        dataRotationNonFinite,
        scaleNonFinite,
        zeroScale,
        rotationOutsideBoundedDomain,
        ownerAttachmentNoTriangles,
        ownerTriangleInvalid,
        rotationArithmeticOverflow,
        placementArithmeticOverflow,
        nonFiniteOutput,
        floatRangeOverflow,
        floatConversionFailure,
        triangleInvalidAfterFloatConversion,
        collisionVertexNonFinite,
        collisionBoundsNonFinite,
        collisionBoundsInverted,
        collisionBoundsDoNotEncloseVertices,
        collisionNormalOverflow,
        collisionZeroArea,
    };

    [[nodiscard]] std::string_view
        NifCollisionReferencePlacementSummaryErrorMessage(
            NifCollisionReferencePlacementSummaryError error) noexcept;

    struct NifCollisionReferencePlacementLimits
    {
        std::size_t maximumTriangles{
            kMaximumNifCollisionReferencePlacementTriangles };
        std::size_t maximumWork{
            kMaximumNifCollisionReferencePlacementWork };
        std::size_t maximumRetainedBytes{
            kMaximumNifCollisionReferencePlacementRetainedBytes };
    };

    struct NifCollisionReferencePlacementResult
    {
        NifCollisionReferencePlacementStatus status{
            NifCollisionReferencePlacementStatus::invalidInput };
        std::array<std::uint32_t, 7> rawPlacementBits{};
        std::optional<std::array<std::uint32_t, 9>> nativeRotationBits;
        std::uint64_t stableReferenceBodyIdentity{};
        std::optional<std::uint8_t> serializedCollisionLayer;
        NifCollisionSemanticBlocker ownerSemanticBlockers{
            NifCollisionSemanticBlocker::none };
        std::vector<CollisionTriangle> triangles;
        std::optional<CollisionAabb> bounds;
        std::string geometryDigest;
        std::size_t failingTriangle{ static_cast<std::size_t>(-1) };
        std::size_t failingCoordinate{ static_cast<std::size_t>(-1) };
        std::size_t work{};
        std::size_t triangleBytes{};
        std::size_t stringBytes{};
        std::size_t digestBytes{};
        std::size_t retainedBytes{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status ==
                NifCollisionReferencePlacementStatus::
                    normalizedReferenceSpaceReady;
        }
    };

    // Applies the project convention to one already normalized owner-space
    // attachment. DATA rotation uses the exact bounded native matrix contract;
    // that matrix is transposed for the existing active column-vector
    // diagnostic. Remaining placement arithmetic is evaluated in binary64 and
    // final coordinates are checked before conversion to binary32.
    [[nodiscard]] NifCollisionReferencePlacementResult
        PlaceNifCollisionReference(
            const PhysicalReferenceRow& reference,
            const NifCollisionOwnerAttachmentResult& owner,
            const NifCollisionReferencePlacementLimits& limits = {});

    struct NifCollisionReferencePlacementSummaryRow
    {
        WinningRecordId cell;
        std::optional<WinningRecordId> worldspace;
        std::optional<std::array<std::int32_t, 2>> coordinates;
        std::optional<std::uint16_t> cellFlags;
        WinningRecordId reference;
        WinningRecordId base;
        std::optional<std::size_t> assetIndex;
        CollisionAuthoringMembershipStatus membership{
            CollisionAuthoringMembershipStatus::unsupportedGroup };
        PhysicalReferenceBlocker rawPhysicalBlockers{
            PhysicalReferenceBlocker::none };
        PhysicalReferenceBlocker effectivePhysicalBlockers{
            PhysicalReferenceBlocker::none };
        NifCollisionSemanticBlocker ownerSemanticBlockers{
            NifCollisionSemanticBlocker::none };
        std::array<std::uint32_t, 7> rawPlacementBits{};
        std::optional<std::array<std::uint32_t, 9>> nativeRotationBits;
        NifCollisionReferencePlacementStatus status{
            NifCollisionReferencePlacementStatus::notAttempted };
        NifCollisionOwnerAttachmentStatus ownerStatus{
            NifCollisionOwnerAttachmentStatus::invalidInput };
        std::size_t triangleCount{};
        std::optional<CollisionAabb> bounds;
        std::optional<std::array<std::uint8_t, 32>> geometryDigest;
        NifCollisionReferencePlacementSummaryError error{
            NifCollisionReferencePlacementSummaryError::none };
    };

    struct NifCollisionReferencePlacementIndexLimits
    {
        std::size_t maximumReferences{
            kMaximumNifCollisionReferencePlacementReferences };
        std::size_t maximumTrianglesPerReference{
            kMaximumNifCollisionReferencePlacementTriangles };
        std::size_t maximumTriangles{
            kMaximumNifCollisionReferencePlacementTriangles };
        std::size_t maximumWork{ kMaximumNifCollisionReferencePlacementWork };
        std::size_t maximumStrings{
            kMaximumNifCollisionReferencePlacementStrings };
        std::size_t maximumRetainedBytes{
            kMaximumNifCollisionReferencePlacementRetainedBytes };
    };

    struct NifCollisionReferencePlacementIndexCounters
    {
        std::size_t references{};
        std::size_t normalizedReferenceSpaceReady{};
        std::size_t semanticFailures{};
        std::size_t unsupportedMembership{};
        std::size_t physicalBlocked{};
        std::size_t assetUnavailable{};
        std::size_t ownerUnavailable{};
        std::size_t transformedTriangles{};
        std::size_t work{};
    };

    struct NifCollisionReferencePlacementIndexStorage
    {
        std::size_t rowBytes{};
        // Compact rows own no dynamic strings or digest buffers. Fixed error
        // codes and optional binary digests are included in rowBytes.
        std::size_t stringBytes{};
        std::size_t digestBytes{};
        std::size_t estimatedOwnedBytes{};
    };

    struct NifCollisionReferencePlacementIndexResult;

    class NifCollisionReferencePlacementIndex
    {
    public:
        [[nodiscard]] std::span<const NifCollisionReferencePlacementSummaryRow>
            Rows() const noexcept;
        [[nodiscard]] const NifCollisionReferencePlacementSummaryRow* Row(
            std::size_t index) const noexcept;
        [[nodiscard]] const NifCollisionReferencePlacementIndexCounters&
            Counters() const noexcept;
        [[nodiscard]] const NifCollisionReferencePlacementIndexStorage&
            Storage() const noexcept;

    private:
        friend struct NifCollisionReferencePlacementIndexResult;
        friend NifCollisionReferencePlacementIndexResult
            BuildNifCollisionReferencePlacementIndex(
                const PhysicalReferenceIndex&,
                const CollisionAuthoringInventory&,
                const NifCollisionOwnerAttachmentIndex&,
                const NifCollisionReferencePlacementIndexLimits&);

        std::vector<NifCollisionReferencePlacementSummaryRow> rows_;
        NifCollisionReferencePlacementIndexCounters counters_;
        NifCollisionReferencePlacementIndexStorage storage_;
    };

    enum class NifCollisionReferencePlacementIndexStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct NifCollisionReferencePlacementIndexResult
    {
        NifCollisionReferencePlacementIndexStatus status{
            NifCollisionReferencePlacementIndexStatus::invalidInput };
        NifCollisionReferencePlacementIndex index;
        std::size_t cellIndex{};
        std::size_t referenceIndex{};
        std::size_t assetIndex{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifCollisionReferencePlacementIndexStatus::ready;
        }
    };

    // Joins authoring identity and blocker data, evaluates direct candidates
    // one at a time, and retains summaries only. Structural/resource failures
    // are transactional; semantic failures are represented as non-ready rows.
    // The authoring inventory must have been built with
    // `CollisionAuthoringInventoryLimits::retainPhysicalPlacementBits=true`;
    // this opt-in exact snapshot prevents accepting a different physical
    // transform source with matching compact identities.
    [[nodiscard]] NifCollisionReferencePlacementIndexResult
        BuildNifCollisionReferencePlacementIndex(
            const PhysicalReferenceIndex& physicalReferences,
            const CollisionAuthoringInventory& authoring,
            const NifCollisionOwnerAttachmentIndex& ownerAttachments,
            const NifCollisionReferencePlacementIndexLimits& limits = {});
}
