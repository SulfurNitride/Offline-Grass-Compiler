#include "ogc/NifNestedCapsulePlacementDiagnostic.h"
#include "ogc/NifPrimitiveChainOwnerIdentity.h"

#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kPositiveZero = 0u;
        constexpr std::uint32_t kPositiveOne = 0x3F800000u;
        constexpr std::uint32_t kNegativeOne = 0xBF800000u;
        [[nodiscard]] bool ExactSignedPermutation(
            const std::array<float, 9>& matrix) noexcept
        {
            std::array<int, 3> columnSigns{};
            for (std::size_t row = 0u; row < 3u; ++row) {
                int nonzero = 0;
                for (std::size_t column = 0u; column < 3u; ++column) {
                    const auto bits = std::bit_cast<std::uint32_t>(
                        matrix[row * 3u + column]);
                    if (bits == kPositiveZero) continue;
                    if (bits != kPositiveOne && bits != kNegativeOne)
                        return false;
                    ++nonzero;
                    ++columnSigns[column];
                }
                if (nonzero != 1) {
                    return false;
                }
            }
            for (const auto count : columnSigns) {
                if (count != 1) return false;
            }

            // For a signed permutation, the determinant is the permutation
            // parity multiplied by the three nonzero signs. Compute it from
            // the exact integer matrix to reject reflections.
            // Compute the determinant as exact integers, avoiding
            // floating-point orthogonality decisions.
            const auto value = [](float item) noexcept {
                const auto bits = std::bit_cast<std::uint32_t>(item);
                return bits == kPositiveOne ? 1 :
                    bits == kNegativeOne ? -1 : 0;
            };
            const int determinant = value(matrix[0]) *
                    (value(matrix[4]) * value(matrix[8]) -
                     value(matrix[5]) * value(matrix[7])) -
                value(matrix[1]) *
                    (value(matrix[3]) * value(matrix[8]) -
                     value(matrix[5]) * value(matrix[6])) +
                value(matrix[2]) *
                    (value(matrix[3]) * value(matrix[7]) -
                     value(matrix[4]) * value(matrix[6]));
            return determinant == 1;
        }

        [[nodiscard]] bool ExactPositiveZeroVector(
            const std::array<float, 3>& values) noexcept
        {
            for (const auto value : values) {
                if (std::bit_cast<std::uint32_t>(value) != kPositiveZero)
                    return false;
            }
            return true;
        }

        [[nodiscard]] bool ExactUnitScale(float value) noexcept
        {
            return std::bit_cast<std::uint32_t>(value) == kPositiveOne;
        }

        [[nodiscard]] bool ExactIdentity(
            const std::array<float, 9>& matrix) noexcept
        {
            constexpr std::array<std::uint32_t, 9> identity{
                kPositiveOne, kPositiveZero, kPositiveZero,
                kPositiveZero, kPositiveOne, kPositiveZero,
                kPositiveZero, kPositiveZero, kPositiveOne};
            for (std::size_t index = 0u; index < matrix.size(); ++index) {
                if (std::bit_cast<std::uint32_t>(matrix[index]) !=
                    identity[index]) return false;
            }
            return true;
        }

        [[nodiscard]] bool ExactFinalRotation(
            const NifNormalizedOwnerTransform& transform,
            std::array<float, 9>& output) noexcept
        {
            for (std::size_t index = 0u; index < output.size(); ++index) {
                const double value = transform.rotation[index];
                if (value == 0.0) {
                    // A signed zero in binary64 is not admitted as a
                    // positive-zero composed result.
                    if (std::signbit(value)) return false;
                    output[index] = 0.0F;
                } else if (value == 1.0) {
                    output[index] = 1.0F;
                } else if (value == -1.0) {
                    output[index] = -1.0F;
                } else {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool Finite(
            const std::array<float, 4>& values) noexcept
        {
            for (const auto value : values) {
                if (!std::isfinite(value)) return false;
            }
            return true;
        }

        [[nodiscard]] bool Finite(const std::array<float, 3>& values) noexcept
        {
            for (const auto value : values) {
                if (!std::isfinite(value)) return false;
            }
            return true;
        }

        [[nodiscard]] NifNestedCapsulePlacementDiagnosticStatus EvaluateAsset(
            const NifCollisionAssetEntry& asset,
            NifNestedCapsulePlacementDiagnosticEntry& entry,
            std::size_t maximumPathElements) noexcept
        {
            entry.primitiveSemanticBlockers =
                NifPrimitiveSemanticBlocker::none;
            entry.composedTransform.reset();
            entry.placement = {};
            for (const auto& candidate : asset.collisionOwners) {
                if (candidate.primitiveChain) {
                    entry.primitiveSemanticBlockers =
                        static_cast<NifPrimitiveSemanticBlocker>(
                            static_cast<std::uint32_t>(
                                entry.primitiveSemanticBlockers) |
                            static_cast<std::uint32_t>(
                                candidate.primitiveChain->semanticBlockers));
                }
            }
            if (asset.status != NifCollisionAssetStatus::decoded)
                return NifNestedCapsulePlacementDiagnosticStatus::assetUnavailable;
            if (asset.collisionOwners.size() != 1u)
                return NifNestedCapsulePlacementDiagnosticStatus::ownerCountMismatch;
            const auto& owner = asset.collisionOwners.front();
            if (owner.status != NifCollisionChainStatus::serializedReady &&
                owner.status != NifCollisionChainStatus::wrongBlockType)
                return NifNestedCapsulePlacementDiagnosticStatus::ownerChainNotReady;
            if (owner.primitiveStatus != NifCollisionChainStatus::serializedReady ||
                !owner.primitiveChain)
                return NifNestedCapsulePlacementDiagnosticStatus::primitiveChainNotReady;
            const auto& chain = *owner.primitiveChain;
            entry.primitiveSemanticBlockers = chain.semanticBlockers;
            if (entry.primitiveSemanticBlockers ==
                NifPrimitiveSemanticBlocker::none)
                return NifNestedCapsulePlacementDiagnosticStatus::placementRefused;
            const auto* capsule = std::get_if<NifCapsuleShapeRecord>(&chain.shape);
            if (capsule == nullptr)
                return NifNestedCapsulePlacementDiagnosticStatus::primitiveShapeUnsupported;
            if (owner.pathStatus != NifCollisionOwnerPathStatus::complete ||
                owner.rootToOwnerPath.empty())
                return NifNestedCapsulePlacementDiagnosticStatus::ownerPathUnavailable;
            if (owner.rootToOwnerPath.size() > maximumPathElements)
                return NifNestedCapsulePlacementDiagnosticStatus::ownerPathMalformed;
            if (owner.rootToOwnerPath.size() < 2u)
                return NifNestedCapsulePlacementDiagnosticStatus::nonNestedPath;
            if (owner.rootToOwnerPath.back().blockIndex != owner.ownerBlockIndex)
                return NifNestedCapsulePlacementDiagnosticStatus::ownerPathMalformed;
            const auto identityStatus =
                ValidateNifPrimitiveChainOwnerIdentity(
                    owner, chain, capsule->blockIndex);
            if (identityStatus ==
                NifPrimitiveChainOwnerIdentityStatus::targetOwnerMismatch)
                return NifNestedCapsulePlacementDiagnosticStatus::targetOwnerMismatch;
            if (identityStatus != NifPrimitiveChainOwnerIdentityStatus::valid)
                return NifNestedCapsulePlacementDiagnosticStatus::invalidBlockIdentity;

            bool nonidentityAncestor = false;
            for (std::size_t index = 0u;
                 index < owner.rootToOwnerPath.size(); ++index) {
                const auto& path = owner.rootToOwnerPath[index];
                if ((index == 0u && path.parentBlockIndex != kNifNoReference) ||
                    (index != 0u && path.parentBlockIndex !=
                        owner.rootToOwnerPath[index - 1u].blockIndex))
                    return NifNestedCapsulePlacementDiagnosticStatus::ownerPathMalformed;
                for (std::size_t prior = 0u; prior < index; ++prior) {
                    if (owner.rootToOwnerPath[prior].blockIndex == path.blockIndex)
                        return NifNestedCapsulePlacementDiagnosticStatus::ownerPathMalformed;
                }
                if (!ExactPositiveZeroVector(path.transform.translation) ||
                    !ExactUnitScale(path.transform.scale) ||
                    !ExactSignedPermutation(path.transform.rotation))
                    return NifNestedCapsulePlacementDiagnosticStatus::unsupportedPathTransform;
                if (index + 1u < owner.rootToOwnerPath.size() &&
                    !ExactIdentity(path.transform.rotation))
                    nonidentityAncestor = true;
            }
            if (!nonidentityAncestor)
                return NifNestedCapsulePlacementDiagnosticStatus::nonNestedPath;

            const auto composition = ComposeNifNormalizedOwnerTransform(
                owner.rootToOwnerPath, maximumPathElements);
            if (!composition)
                return NifNestedCapsulePlacementDiagnosticStatus::sharedCompositionFailure;
            std::array<float, 9> composedRotation{};
            if (!ExactFinalRotation(composition.transform, composedRotation))
                return NifNestedCapsulePlacementDiagnosticStatus::sharedCompositionFailure;
            NativeCapsulePlacementInput input;
            input.vertexA = { capsule->point1[0], capsule->point1[1],
                              capsule->point1[2], 0.0F };
            input.vertexB = { capsule->point2[0], capsule->point2[1],
                              capsule->point2[2], 0.0F };
            input.radius = capsule->radius;
            input.serializedRigidTranslation = chain.rigidBody.translation;
            input.ownerWorldRotation = composedRotation;
            if (!Finite(input.vertexA) || !Finite(input.vertexB) ||
                !std::isfinite(input.radius) || input.radius <= 0.0F ||
                !std::isfinite(capsule->radius1) ||
                !std::isfinite(capsule->radius2) ||
                std::bit_cast<std::uint32_t>(capsule->radius1) !=
                    std::bit_cast<std::uint32_t>(capsule->radius) ||
                std::bit_cast<std::uint32_t>(capsule->radius2) !=
                    std::bit_cast<std::uint32_t>(capsule->radius) ||
                !Finite(capsule->point1) || !Finite(capsule->point2))
                return NifNestedCapsulePlacementDiagnosticStatus::invalidCapsule;
            if (!Finite(chain.rigidBody.translation) ||
                !Finite(chain.rigidBody.rotation) ||
                std::bit_cast<std::uint32_t>(chain.rigidBody.translation[3]) !=
                    kPositiveZero)
                return NifNestedCapsulePlacementDiagnosticStatus::invalidRigidTranslation;
            const auto placement = EvaluateNativeCapsulePlacementCandidate(input);
            if (placement.status == NativeCapsulePlacementStatus::unsupportedOwnerRotation)
                return NifNestedCapsulePlacementDiagnosticStatus::unsupportedComposedRotation;
            if (!placement)
                return NifNestedCapsulePlacementDiagnosticStatus::placementRefused;
            entry.composedTransform = composition.transform;
            entry.placement = placement;
            return NifNestedCapsulePlacementDiagnosticStatus::ready;
        }

        void CountCapsuleTargets(
            NifNestedCapsulePlacementDiagnosticCounters& counters,
            const NifCollisionAssetEntry& asset) noexcept
        {
            // Match the diagnostic's selected-owner domain: one owner per
            // asset, corresponding to the catalog's sole-owner capsule
            // asset count, not all owner records in multi-owner assets.
            if (asset.collisionOwners.size() != 1u) return;
            for (const auto& owner : asset.collisionOwners) {
                if (!owner.primitiveChain) continue;
                if (std::get_if<NifCapsuleShapeRecord>(
                        &owner.primitiveChain->shape) == nullptr)
                    continue;
                switch (ClassifyNifPrimitiveChainOwnerTarget(
                    owner, *owner.primitiveChain)) {
                case NifPrimitiveChainOwnerTargetRelation::null:
                    ++counters.capsuleTargetNull;
                    break;
                case NifPrimitiveChainOwnerTargetRelation::exactOwner:
                    ++counters.capsuleTargetOwner;
                    break;
                case NifPrimitiveChainOwnerTargetRelation::otherReachableAvObject:
                    ++counters.capsuleTargetOtherReachableAvObject;
                    break;
                case NifPrimitiveChainOwnerTargetRelation::otherAvObject:
                    ++counters.capsuleTargetOtherAvObject;
                    break;
                }
            }
        }

        void Count(
            NifNestedCapsulePlacementDiagnosticCounters& counters,
            NifNestedCapsulePlacementDiagnosticStatus status) noexcept
        {
            switch (status) {
            case NifNestedCapsulePlacementDiagnosticStatus::ready:
                ++counters.ready;
                return;
            case NifNestedCapsulePlacementDiagnosticStatus::assetUnavailable:
                ++counters.assetUnavailable; break;
            case NifNestedCapsulePlacementDiagnosticStatus::ownerCountMismatch:
                ++counters.ownerCountMismatch; break;
            case NifNestedCapsulePlacementDiagnosticStatus::ownerChainNotReady:
                ++counters.ownerChainNotReady; break;
            case NifNestedCapsulePlacementDiagnosticStatus::primitiveChainNotReady:
                ++counters.primitiveChainNotReady; break;
            case NifNestedCapsulePlacementDiagnosticStatus::primitiveShapeUnsupported:
                ++counters.primitiveShapeUnsupported; break;
            case NifNestedCapsulePlacementDiagnosticStatus::ownerPathUnavailable:
                ++counters.ownerPathUnavailable; break;
            case NifNestedCapsulePlacementDiagnosticStatus::ownerPathMalformed:
                ++counters.ownerPathMalformed; break;
            case NifNestedCapsulePlacementDiagnosticStatus::nonNestedPath:
                ++counters.nonNestedPath; break;
            case NifNestedCapsulePlacementDiagnosticStatus::unsupportedPathTransform:
                ++counters.unsupportedPathTransform; break;
            case NifNestedCapsulePlacementDiagnosticStatus::sharedCompositionFailure:
                ++counters.sharedCompositionFailure; break;
            case NifNestedCapsulePlacementDiagnosticStatus::unsupportedComposedRotation:
                ++counters.unsupportedComposedRotation; break;
            case NifNestedCapsulePlacementDiagnosticStatus::invalidBlockIdentity:
                ++counters.invalidBlockIdentity; break;
            case NifNestedCapsulePlacementDiagnosticStatus::targetOwnerMismatch:
                ++counters.targetOwnerMismatch; break;
            case NifNestedCapsulePlacementDiagnosticStatus::invalidCapsule:
                ++counters.invalidCapsule; break;
            case NifNestedCapsulePlacementDiagnosticStatus::invalidRigidTranslation:
                ++counters.invalidRigidTranslation; break;
            case NifNestedCapsulePlacementDiagnosticStatus::placementRefused:
                ++counters.placementRefused; break;
            }
            ++counters.refused;
        }

        [[nodiscard]] bool ValidLimits(
            const NifNestedCapsulePlacementDiagnosticLimits& limits) noexcept
        {
            return limits.maximumAssets != 0u &&
                limits.maximumAssets <=
                    kMaximumNifNestedCapsulePlacementDiagnosticAssets &&
                limits.maximumPathElements != 0u &&
                limits.maximumPathElements <=
                    kMaximumNifCollisionAssetCatalogPathElementsPerOwner &&
                limits.maximumRetainedBytes >=
                    sizeof(NifNestedCapsulePlacementDiagnosticEntry);
        }

        [[nodiscard]] bool MultiplyChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left != 0u &&
                right > (std::numeric_limits<std::size_t>::max)() / left)
                return false;
            result = left * right;
            return true;
        }
    }

    std::string_view NifNestedCapsulePlacementDiagnosticStatusName(
        NifNestedCapsulePlacementDiagnosticStatus status) noexcept
    {
        using Status = NifNestedCapsulePlacementDiagnosticStatus;
        switch (status) {
        case Status::ready: return "ready";
        case Status::assetUnavailable: return "asset-unavailable";
        case Status::ownerCountMismatch: return "owner-count-mismatch";
        case Status::ownerChainNotReady: return "owner-chain-not-ready";
        case Status::primitiveChainNotReady: return "primitive-chain-not-ready";
        case Status::primitiveShapeUnsupported: return "primitive-shape-unsupported";
        case Status::ownerPathUnavailable: return "owner-path-unavailable";
        case Status::ownerPathMalformed: return "owner-path-malformed";
        case Status::nonNestedPath: return "non-nested-path";
        case Status::unsupportedPathTransform: return "unsupported-path-transform";
        case Status::sharedCompositionFailure: return "shared-composition-failure";
        case Status::unsupportedComposedRotation: return "unsupported-composed-rotation";
        case Status::invalidBlockIdentity: return "invalid-block-identity";
        case Status::targetOwnerMismatch: return "target-owner-mismatch";
        case Status::invalidCapsule: return "invalid-capsule";
        case Status::invalidRigidTranslation: return "invalid-rigid-translation";
        case Status::placementRefused: return "placement-refused";
        }
        return "unknown";
    }

    std::span<const NifNestedCapsulePlacementDiagnosticEntry>
        NifNestedCapsulePlacementDiagnosticIndex::Entries() const noexcept
    {
        return entries_;
    }

    const NifNestedCapsulePlacementDiagnosticCounters&
        NifNestedCapsulePlacementDiagnosticIndex::Counters() const noexcept
    {
        return counters_;
    }

    const NifNestedCapsulePlacementDiagnosticStorage&
        NifNestedCapsulePlacementDiagnosticIndex::Storage() const noexcept
    {
        return storage_;
    }

    NifNestedCapsulePlacementDiagnosticResult
        BuildNifNestedCapsulePlacementDiagnostic(
            const NifCollisionAssetCatalog& catalog,
            const NifNestedCapsulePlacementDiagnosticLimits& limits)
    {
        NifNestedCapsulePlacementDiagnosticResult result;
        if (!ValidLimits(limits) || catalog.Assets().size() !=
                catalog.Counters().distinctAssets) {
            result.status =
                NifNestedCapsulePlacementDiagnosticBuildStatus::invalidInput;
            result.error = "catalog or nested diagnostic limit is invalid";
            return result;
        }
        if (catalog.Assets().size() > limits.maximumAssets) {
            result.status =
                NifNestedCapsulePlacementDiagnosticBuildStatus::resourceLimit;
            result.error = "catalog asset count exceeds nested diagnostic limit";
            return result;
        }
        try {
            if (catalog.Assets().size() >
                limits.maximumRetainedBytes /
                    sizeof(NifNestedCapsulePlacementDiagnosticEntry)) {
                result.status =
                    NifNestedCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "nested diagnostic entry storage exceeds the bounded limit";
                return result;
            }
            result.index.entries_.reserve(catalog.Assets().size());
            const auto capacity = result.index.entries_.capacity();
            if (capacity > (std::numeric_limits<std::size_t>::max)() /
                    sizeof(NifNestedCapsulePlacementDiagnosticEntry)) {
                result.status =
                    NifNestedCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "nested diagnostic entry storage accounting overflow";
                result.index = {};
                return result;
            }
            const auto entryBytes = capacity *
                sizeof(NifNestedCapsulePlacementDiagnosticEntry);
            if (entryBytes > limits.maximumRetainedBytes) {
                result.status =
                    NifNestedCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "nested diagnostic entry storage exceeds the bounded limit";
                result.index = {};
                return result;
            }
            for (std::size_t assetIndex = 0u;
                 assetIndex < catalog.Assets().size(); ++assetIndex) {
                NifNestedCapsulePlacementDiagnosticEntry entry;
                entry.assetIndex = assetIndex;
                entry.status = EvaluateAsset(
                    catalog.Assets()[assetIndex], entry,
                    limits.maximumPathElements);
                result.index.entries_.push_back(std::move(entry));
                ++result.index.counters_.assets;
                CountCapsuleTargets(
                    result.index.counters_, catalog.Assets()[assetIndex]);
                Count(result.index.counters_,
                    result.index.entries_.back().status);
                const auto blockers = result.index.entries_.back().primitiveSemanticBlockers;
                result.index.counters_.combinedSemanticBlockerMask =
                    static_cast<NifPrimitiveSemanticBlocker>(
                        static_cast<std::uint32_t>(
                            result.index.counters_.combinedSemanticBlockerMask) |
                        static_cast<std::uint32_t>(blockers));
                if (result.index.entries_.back().status ==
                        NifNestedCapsulePlacementDiagnosticStatus::ready)
                    ++result.index.counters_.readyWithSemanticBlockers;
            }
            result.index.storage_.entryBytes = entryBytes;
            if (!MultiplyChecked(
                    result.index.entries_.size(),
                    sizeof(NativeCapsulePlacementResult),
                    result.index.storage_.placementBytes) ||
                !MultiplyChecked(
                    result.index.counters_.ready,
                    sizeof(NifNormalizedOwnerTransform),
                    result.index.storage_.composedTransformBytes)) {
                result.index = {};
                result.status =
                    NifNestedCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "nested diagnostic storage accounting overflow";
                return result;
            }
            result.index.storage_.estimatedOwnedBytes = entryBytes;
            result.status =
                NifNestedCapsulePlacementDiagnosticBuildStatus::ready;
            return result;
        } catch (const std::bad_alloc&) {
            result.index = {};
            result.status =
                NifNestedCapsulePlacementDiagnosticBuildStatus::allocationFailure;
            result.error = "nested diagnostic storage allocation failed";
            return result;
        } catch (const std::length_error&) {
            result.index = {};
            result.status =
                NifNestedCapsulePlacementDiagnosticBuildStatus::resourceLimit;
            result.error = "nested diagnostic storage exceeds the bounded limit";
            return result;
        }
    }
}
