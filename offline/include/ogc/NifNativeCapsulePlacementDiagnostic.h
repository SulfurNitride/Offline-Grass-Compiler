#pragma once

#include "ogc/NifCollisionAssetCatalog.h"
#include "ogc/NativeCapsulePlacement.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    inline constexpr std::string_view
        kNifNativeCapsulePlacementDiagnosticContract =
            "nif-catalog-to-native-capsule-placement-diagnostic-v3-target-owner-contract";
    inline constexpr std::size_t
        kMaximumNifNativeCapsulePlacementDiagnosticAssets = 1024u * 1024u;

    enum class NifNativeCapsulePlacementDiagnosticStatus : std::uint8_t
    {
        ready,
        assetUnavailable,
        ownerCountMismatch,
        ownerChainNotReady,
        primitiveChainNotReady,
        primitiveShapeUnsupported,
        ownerPathUnavailable,
        ownerPathMalformed,
        unsupportedAncestorTransform,
        unsupportedOwnerRotation,
        invalidBlockIdentity,
        targetOwnerMismatch,
        invalidCapsule,
        invalidRigidTranslation,
        placementRefused,
    };

    [[nodiscard]] std::string_view NifNativeCapsulePlacementDiagnosticStatusName(
        NifNativeCapsulePlacementDiagnosticStatus status) noexcept;

    struct NifNativeCapsulePlacementDiagnosticEntry
    {
        // This is the immutable catalog ordinal, not an input or private path.
        std::size_t assetIndex{};
        NifNativeCapsulePlacementDiagnosticStatus status{
            NifNativeCapsulePlacementDiagnosticStatus::assetUnavailable};
        // The primitive decoder's unresolved semantic obligations are copied
        // verbatim. A ready diagnostic candidate therefore remains visibly
        // non-production; this boundary never clears or interprets them.
        NifPrimitiveSemanticBlocker primitiveSemanticBlockers{
            NifPrimitiveSemanticBlocker::none};
        // Refusal entries retain a zero/empty placement result. This is a
        // value result, never a pointer into the catalog or a source buffer.
        NativeCapsulePlacementResult placement{};
    };

    struct NifNativeCapsulePlacementDiagnosticCounters
    {
        std::size_t assets{};
        std::size_t ready{};
        std::size_t readyWithSemanticBlockers{};
        std::size_t refused{};
        std::size_t assetUnavailable{};
        std::size_t ownerCountMismatch{};
        std::size_t ownerChainNotReady{};
        std::size_t primitiveChainNotReady{};
        std::size_t primitiveShapeUnsupported{};
        std::size_t ownerPathUnavailable{};
        std::size_t ownerPathMalformed{};
        std::size_t unsupportedAncestorTransform{};
        std::size_t unsupportedOwnerRotation{};
        std::size_t invalidBlockIdentity{};
        std::size_t targetOwnerMismatch{};
        std::size_t capsuleTargetNull{};
        std::size_t capsuleTargetOwner{};
        std::size_t capsuleTargetOtherReachableAvObject{};
        std::size_t capsuleTargetOtherAvObject{};
        std::size_t invalidCapsule{};
        std::size_t invalidRigidTranslation{};
        std::size_t placementRefused{};
        NifPrimitiveSemanticBlocker combinedSemanticBlockerMask{
            NifPrimitiveSemanticBlocker::none};
    };

    struct NifNativeCapsulePlacementDiagnosticStorage
    {
        std::size_t entryBytes{};
        // Subset of entryBytes retained by the value placement result. It is
        // reported separately for review but is not charged twice.
        std::size_t placementBytes{};
        std::size_t estimatedOwnedBytes{};
    };

    struct NifNativeCapsulePlacementDiagnosticLimits;
    struct NifNativeCapsulePlacementDiagnosticResult;

    class NifNativeCapsulePlacementDiagnosticIndex
    {
    public:
        [[nodiscard]] std::span<const NifNativeCapsulePlacementDiagnosticEntry>
            Entries() const noexcept;
        [[nodiscard]] const NifNativeCapsulePlacementDiagnosticCounters&
            Counters() const noexcept;
        [[nodiscard]] const NifNativeCapsulePlacementDiagnosticStorage&
            Storage() const noexcept;

    private:
        friend NifNativeCapsulePlacementDiagnosticResult
            BuildNifNativeCapsulePlacementDiagnostic(
                const NifCollisionAssetCatalog&,
                const NifNativeCapsulePlacementDiagnosticLimits&);
        std::vector<NifNativeCapsulePlacementDiagnosticEntry> entries_;
        NifNativeCapsulePlacementDiagnosticCounters counters_;
        NifNativeCapsulePlacementDiagnosticStorage storage_;
    };

    enum class NifNativeCapsulePlacementDiagnosticBuildStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct NifNativeCapsulePlacementDiagnosticLimits
    {
        std::size_t maximumAssets{
            kMaximumNifNativeCapsulePlacementDiagnosticAssets};
        std::size_t maximumPathElements{
            kMaximumNifCollisionAssetCatalogPathElementsPerOwner};
        std::size_t maximumRetainedBytes{ 128u * 1024u * 1024u };
    };

    struct NifNativeCapsulePlacementDiagnosticResult
    {
        NifNativeCapsulePlacementDiagnosticBuildStatus status{
            NifNativeCapsulePlacementDiagnosticBuildStatus::invalidInput};
        NifNativeCapsulePlacementDiagnosticIndex index;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status ==
                NifNativeCapsulePlacementDiagnosticBuildStatus::ready;
        }
    };

    // Evaluates every distinct catalog asset exactly once, in catalog order.
    // The adapter consumes decoded metadata only and performs no matrix
    // composition: ancestor transforms must be exact identity rotation/unit
    // scale and the final owner rotation must be one of the three existing
    // NativeOwnerRotationBridge inputs. Native/engine ownership, collision
    // query, filtering, membership, and CGID semantics remain unresolved.
    [[nodiscard]] NifNativeCapsulePlacementDiagnosticResult
        BuildNifNativeCapsulePlacementDiagnostic(
            const NifCollisionAssetCatalog& catalog,
            const NifNativeCapsulePlacementDiagnosticLimits& limits = {});
}
