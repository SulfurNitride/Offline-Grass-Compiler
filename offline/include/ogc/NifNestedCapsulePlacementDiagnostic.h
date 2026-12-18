#pragma once

#include "ogc/NifCollisionAssetCatalog.h"
#include "ogc/NifNormalizedOwnerTransformComposition.h"
#include "ogc/NativeCapsulePlacement.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    inline constexpr std::string_view
        kNifNestedCapsulePlacementDiagnosticContract =
            "nif-catalog-to-native-capsule-placement-diagnostic-v4-target-owner-contract-nested-project-normalized-signed-permutation";
    inline constexpr std::size_t
        kMaximumNifNestedCapsulePlacementDiagnosticAssets = 1024u * 1024u;

    enum class NifNestedCapsulePlacementDiagnosticStatus : std::uint8_t
    {
        ready,
        assetUnavailable,
        ownerCountMismatch,
        ownerChainNotReady,
        primitiveChainNotReady,
        primitiveShapeUnsupported,
        ownerPathUnavailable,
        ownerPathMalformed,
        nonNestedPath,
        unsupportedPathTransform,
        sharedCompositionFailure,
        unsupportedComposedRotation,
        invalidBlockIdentity,
        targetOwnerMismatch,
        invalidCapsule,
        invalidRigidTranslation,
        placementRefused,
    };

    [[nodiscard]] std::string_view
        NifNestedCapsulePlacementDiagnosticStatusName(
            NifNestedCapsulePlacementDiagnosticStatus status) noexcept;

    struct NifNestedCapsulePlacementDiagnosticEntry
    {
        // Immutable catalog ordinal; no source path or private bytes are
        // retained by this diagnostic.
        std::size_t assetIndex{};
        NifNestedCapsulePlacementDiagnosticStatus status{
            NifNestedCapsulePlacementDiagnosticStatus::assetUnavailable};
        NifPrimitiveSemanticBlocker primitiveSemanticBlockers{
            NifPrimitiveSemanticBlocker::none};
        // Set only for ready entries. Refusal entries retain no derived
        // composed transform and a zero placement value.
        std::optional<NifNormalizedOwnerTransform> composedTransform;
        NativeCapsulePlacementResult placement{};
    };

    struct NifNestedCapsulePlacementDiagnosticCounters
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
        std::size_t nonNestedPath{};
        std::size_t unsupportedPathTransform{};
        std::size_t sharedCompositionFailure{};
        std::size_t unsupportedComposedRotation{};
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

    struct NifNestedCapsulePlacementDiagnosticStorage
    {
        std::size_t entryBytes{};
        std::size_t placementBytes{};
        std::size_t composedTransformBytes{};
        std::size_t estimatedOwnedBytes{};
    };

    struct NifNestedCapsulePlacementDiagnosticLimits
    {
        std::size_t maximumAssets{
            kMaximumNifNestedCapsulePlacementDiagnosticAssets};
        std::size_t maximumPathElements{
            kMaximumNifCollisionAssetCatalogPathElementsPerOwner};
        std::size_t maximumRetainedBytes{ 128u * 1024u * 1024u };
    };

    struct NifNestedCapsulePlacementDiagnosticResult;

    class NifNestedCapsulePlacementDiagnosticIndex
    {
    public:
        [[nodiscard]] std::span<const NifNestedCapsulePlacementDiagnosticEntry>
            Entries() const noexcept;
        [[nodiscard]] const NifNestedCapsulePlacementDiagnosticCounters&
            Counters() const noexcept;
        [[nodiscard]] const NifNestedCapsulePlacementDiagnosticStorage&
            Storage() const noexcept;

    private:
        friend struct NifNestedCapsulePlacementDiagnosticResult;
        friend NifNestedCapsulePlacementDiagnosticResult
            BuildNifNestedCapsulePlacementDiagnostic(
                const NifCollisionAssetCatalog&,
                const NifNestedCapsulePlacementDiagnosticLimits&);
        std::vector<NifNestedCapsulePlacementDiagnosticEntry> entries_;
        NifNestedCapsulePlacementDiagnosticCounters counters_;
        NifNestedCapsulePlacementDiagnosticStorage storage_;
    };

    enum class NifNestedCapsulePlacementDiagnosticBuildStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct NifNestedCapsulePlacementDiagnosticResult
    {
        NifNestedCapsulePlacementDiagnosticBuildStatus status{
            NifNestedCapsulePlacementDiagnosticBuildStatus::invalidInput};
        NifNestedCapsulePlacementDiagnosticIndex index;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status ==
                NifNestedCapsulePlacementDiagnosticBuildStatus::ready;
        }
    };

    // Evaluates decoded catalog metadata once per asset in immutable order.
    // Only exact signed-permutation SO(3) path elements with positive-zero
    // translations and +1 scales are admitted. The composed rotation is
    // routed through the existing exact capsule-placement bridge; this is a
    // project-normalized diagnostic candidate, not a native/body/CGID claim.
    [[nodiscard]] NifNestedCapsulePlacementDiagnosticResult
        BuildNifNestedCapsulePlacementDiagnostic(
            const NifCollisionAssetCatalog& catalog,
            const NifNestedCapsulePlacementDiagnosticLimits& limits = {});
}
