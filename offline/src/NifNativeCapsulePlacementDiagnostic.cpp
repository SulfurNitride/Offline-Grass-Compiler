#include "ogc/NifNativeCapsulePlacementDiagnostic.h"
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

        [[nodiscard]] bool Finite(float value) noexcept
        {
            return std::isfinite(value);
        }

        template <std::size_t Size>
        [[nodiscard]] bool Finite(const std::array<float, Size>& values) noexcept
        {
            for (const auto value : values) {
                if (!Finite(value)) return false;
            }
            return true;
        }

        [[nodiscard]] bool ExactIdentityRotation(
            const std::array<float, 9>& rotation) noexcept
        {
            constexpr std::array<std::uint32_t, 9> identity{
                kPositiveOne, kPositiveZero, kPositiveZero,
                kPositiveZero, kPositiveOne, kPositiveZero,
                kPositiveZero, kPositiveZero, kPositiveOne };
            for (std::size_t index = 0u; index < rotation.size(); ++index) {
                if (std::bit_cast<std::uint32_t>(rotation[index]) !=
                    identity[index]) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool ExactUnitScale(float scale) noexcept
        {
            return std::bit_cast<std::uint32_t>(scale) == kPositiveOne;
        }

        [[nodiscard]] NifNativeCapsulePlacementDiagnosticStatus EvaluateAsset(
            const NifCollisionAssetEntry& asset,
            NativeCapsulePlacementResult& placement,
            NifPrimitiveSemanticBlocker& primitiveSemanticBlockers,
            std::size_t maximumPathElements) noexcept
        {
            primitiveSemanticBlockers = NifPrimitiveSemanticBlocker::none;
            // Preserve decoder obligations before any asset/owner status gate.
            // A parser may retain a primitive branch while the surrounding
            // graph is incomplete; that branch must not become an unannotated
            // diagnostic refusal.
            for (const auto& candidate : asset.collisionOwners) {
                if (candidate.primitiveChain) {
                    const auto existing = static_cast<std::uint32_t>(
                        primitiveSemanticBlockers);
                    const auto added = static_cast<std::uint32_t>(
                        candidate.primitiveChain->semanticBlockers);
                    primitiveSemanticBlockers =
                        static_cast<NifPrimitiveSemanticBlocker>(
                            existing | added);
                }
            }
            if (asset.status != NifCollisionAssetStatus::decoded)
                return NifNativeCapsulePlacementDiagnosticStatus::assetUnavailable;
            if (asset.collisionOwners.size() != 1u) {
                return NifNativeCapsulePlacementDiagnosticStatus::ownerCountMismatch;
            }
            const auto& owner = asset.collisionOwners.front();
            // The direct primitive decoder intentionally reports the MOPP
            // branch as wrongBlockType. That is not a failure of the
            // independent primitive branch; accept only those two exact
            // statuses and never infer a primitive from another status.
            if (owner.status != NifCollisionChainStatus::serializedReady &&
                owner.status != NifCollisionChainStatus::wrongBlockType)
                return NifNativeCapsulePlacementDiagnosticStatus::ownerChainNotReady;
            if (owner.primitiveStatus !=
                    NifCollisionChainStatus::serializedReady ||
                !owner.primitiveChain) {
                if (owner.primitiveChain) {
                    primitiveSemanticBlockers =
                        owner.primitiveChain->semanticBlockers;
                }
                return NifNativeCapsulePlacementDiagnosticStatus::primitiveChainNotReady;
            }
            const auto& chain = *owner.primitiveChain;
            primitiveSemanticBlockers = chain.semanticBlockers;
            // A decoded primitive chain is required to carry its mandatory
            // unresolved semantic obligations. Accepting a ready placement
            // with an empty mask would erase that boundary, so fail closed.
            if (primitiveSemanticBlockers == NifPrimitiveSemanticBlocker::none)
                return NifNativeCapsulePlacementDiagnosticStatus::placementRefused;
            const auto* capsule = std::get_if<NifCapsuleShapeRecord>(&chain.shape);
            if (capsule == nullptr)
                return NifNativeCapsulePlacementDiagnosticStatus::primitiveShapeUnsupported;

            if (owner.pathStatus != NifCollisionOwnerPathStatus::complete ||
                owner.rootToOwnerPath.empty()) {
                return NifNativeCapsulePlacementDiagnosticStatus::ownerPathUnavailable;
            }
            if (owner.rootToOwnerPath.size() > maximumPathElements) {
                return NifNativeCapsulePlacementDiagnosticStatus::ownerPathMalformed;
            }
            for (std::size_t pathIndex = 0u;
                 pathIndex < owner.rootToOwnerPath.size(); ++pathIndex) {
                const auto& path = owner.rootToOwnerPath[pathIndex];
                for (std::size_t prior = 0u; prior < pathIndex; ++prior) {
                    if (owner.rootToOwnerPath[prior].blockIndex ==
                        path.blockIndex)
                        return NifNativeCapsulePlacementDiagnosticStatus::ownerPathMalformed;
                }
                if ((pathIndex == 0u &&
                     path.parentBlockIndex != kNifNoReference) ||
                    (pathIndex != 0u &&
                     path.parentBlockIndex !=
                         owner.rootToOwnerPath[pathIndex - 1u].blockIndex) ||
                    !Finite(path.transform.translation) ||
                    !Finite(path.transform.rotation) ||
                    !Finite(path.transform.scale) ||
                    !ExactUnitScale(path.transform.scale)) {
                    return NifNativeCapsulePlacementDiagnosticStatus::ownerPathMalformed;
                }
                if (pathIndex + 1u != owner.rootToOwnerPath.size() &&
                    !ExactIdentityRotation(path.transform.rotation)) {
                    return NifNativeCapsulePlacementDiagnosticStatus::unsupportedAncestorTransform;
                }
            }
            if (owner.rootToOwnerPath.back().blockIndex != owner.ownerBlockIndex)
                return NifNativeCapsulePlacementDiagnosticStatus::ownerPathMalformed;
            const auto identityStatus =
                ValidateNifPrimitiveChainOwnerIdentity(
                    owner, chain, capsule->blockIndex);
            if (identityStatus ==
                NifPrimitiveChainOwnerIdentityStatus::targetOwnerMismatch)
                return NifNativeCapsulePlacementDiagnosticStatus::targetOwnerMismatch;
            if (identityStatus != NifPrimitiveChainOwnerIdentityStatus::valid)
                return NifNativeCapsulePlacementDiagnosticStatus::invalidBlockIdentity;

            const auto radiusBits = std::bit_cast<std::uint32_t>(capsule->radius);
            if (!Finite(capsule->radius) || !Finite(capsule->radius1) ||
                !Finite(capsule->radius2) || capsule->radius <= 0.0F ||
                std::bit_cast<std::uint32_t>(capsule->radius1) != radiusBits ||
                std::bit_cast<std::uint32_t>(capsule->radius2) != radiusBits ||
                !Finite(capsule->point1) || !Finite(capsule->point2)) {
                return NifNativeCapsulePlacementDiagnosticStatus::invalidCapsule;
            }
            if (!Finite(chain.rigidBody.translation) ||
                !Finite(chain.rigidBody.rotation) ||
                std::bit_cast<std::uint32_t>(chain.rigidBody.translation[3]) !=
                    kPositiveZero) {
                return NifNativeCapsulePlacementDiagnosticStatus::invalidRigidTranslation;
            }

            NativeCapsulePlacementInput input;
            input.vertexA = { capsule->point1[0], capsule->point1[1],
                              capsule->point1[2], 0.0F };
            input.vertexB = { capsule->point2[0], capsule->point2[1],
                              capsule->point2[2], 0.0F };
            input.radius = capsule->radius;
            input.serializedRigidTranslation = chain.rigidBody.translation;
            input.ownerWorldRotation =
                owner.rootToOwnerPath.back().transform.rotation;
            placement = EvaluateNativeCapsulePlacementCandidate(input);
            if (placement.status ==
                NativeCapsulePlacementStatus::unsupportedOwnerRotation) {
                return NifNativeCapsulePlacementDiagnosticStatus::unsupportedOwnerRotation;
            }
            if (!placement)
                return NifNativeCapsulePlacementDiagnosticStatus::placementRefused;
            return NifNativeCapsulePlacementDiagnosticStatus::ready;
        }

        void CountCapsuleTargets(
            NifNativeCapsulePlacementDiagnosticCounters& counters,
            const NifCollisionAssetEntry& asset) noexcept
        {
            // The public candidate diagnostic evaluates only one selected
            // catalog owner per asset. Keep target census in that same
            // sole-owner capsule domain (the catalog's 48-stock-asset
            // primitive capsule count), rather than counting every owner
            // record in multi-owner assets.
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
            NifNativeCapsulePlacementDiagnosticCounters& counters,
            NifNativeCapsulePlacementDiagnosticStatus status) noexcept
        {
            switch (status) {
            case NifNativeCapsulePlacementDiagnosticStatus::ready:
                ++counters.ready;
                return;
            case NifNativeCapsulePlacementDiagnosticStatus::assetUnavailable:
                ++counters.assetUnavailable;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::ownerCountMismatch:
                ++counters.ownerCountMismatch;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::ownerChainNotReady:
                ++counters.ownerChainNotReady;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::primitiveChainNotReady:
                ++counters.primitiveChainNotReady;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::primitiveShapeUnsupported:
                ++counters.primitiveShapeUnsupported;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::ownerPathUnavailable:
                ++counters.ownerPathUnavailable;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::ownerPathMalformed:
                ++counters.ownerPathMalformed;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::unsupportedAncestorTransform:
                ++counters.unsupportedAncestorTransform;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::unsupportedOwnerRotation:
                ++counters.unsupportedOwnerRotation;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::invalidBlockIdentity:
                ++counters.invalidBlockIdentity;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::targetOwnerMismatch:
                ++counters.targetOwnerMismatch;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::invalidCapsule:
                ++counters.invalidCapsule;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::invalidRigidTranslation:
                ++counters.invalidRigidTranslation;
                break;
            case NifNativeCapsulePlacementDiagnosticStatus::placementRefused:
                ++counters.placementRefused;
                break;
            }
            ++counters.refused;
        }

        [[nodiscard]] bool ValidLimits(
            const NifNativeCapsulePlacementDiagnosticLimits& limits) noexcept
        {
            return limits.maximumAssets != 0u &&
                limits.maximumAssets <=
                    kMaximumNifNativeCapsulePlacementDiagnosticAssets &&
                limits.maximumPathElements != 0u &&
                limits.maximumPathElements <=
                    kMaximumNifCollisionAssetCatalogPathElementsPerOwner &&
                limits.maximumRetainedBytes >=
                    sizeof(NifNativeCapsulePlacementDiagnosticEntry);
        }
    }

    std::string_view NifNativeCapsulePlacementDiagnosticStatusName(
        NifNativeCapsulePlacementDiagnosticStatus status) noexcept
    {
        using Status = NifNativeCapsulePlacementDiagnosticStatus;
        switch (status) {
        case Status::ready: return "ready";
        case Status::assetUnavailable: return "asset-unavailable";
        case Status::ownerCountMismatch: return "owner-count-mismatch";
        case Status::ownerChainNotReady: return "owner-chain-not-ready";
        case Status::primitiveChainNotReady: return "primitive-chain-not-ready";
        case Status::primitiveShapeUnsupported: return "primitive-shape-unsupported";
        case Status::ownerPathUnavailable: return "owner-path-unavailable";
        case Status::ownerPathMalformed: return "owner-path-malformed";
        case Status::unsupportedAncestorTransform: return "unsupported-ancestor-transform";
        case Status::unsupportedOwnerRotation: return "unsupported-owner-rotation";
        case Status::invalidBlockIdentity: return "invalid-block-identity";
        case Status::targetOwnerMismatch: return "target-owner-mismatch";
        case Status::invalidCapsule: return "invalid-capsule";
        case Status::invalidRigidTranslation: return "invalid-rigid-translation";
        case Status::placementRefused: return "placement-refused";
        }
        return "unknown";
    }

    std::span<const NifNativeCapsulePlacementDiagnosticEntry>
        NifNativeCapsulePlacementDiagnosticIndex::Entries() const noexcept
    {
        return entries_;
    }

    const NifNativeCapsulePlacementDiagnosticCounters&
        NifNativeCapsulePlacementDiagnosticIndex::Counters() const noexcept
    {
        return counters_;
    }

    const NifNativeCapsulePlacementDiagnosticStorage&
        NifNativeCapsulePlacementDiagnosticIndex::Storage() const noexcept
    {
        return storage_;
    }

    NifNativeCapsulePlacementDiagnosticResult
        BuildNifNativeCapsulePlacementDiagnostic(
            const NifCollisionAssetCatalog& catalog,
            const NifNativeCapsulePlacementDiagnosticLimits& limits)
    {
        NifNativeCapsulePlacementDiagnosticResult result;
        if (!ValidLimits(limits) || catalog.Assets().size() !=
                catalog.Counters().distinctAssets) {
            result.status =
                NifNativeCapsulePlacementDiagnosticBuildStatus::invalidInput;
            result.error = "catalog or diagnostic limit is invalid";
            return result;
        }
        if (catalog.Assets().size() > limits.maximumAssets) {
            result.status =
                NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit;
            result.error = "catalog asset count exceeds diagnostic limit";
            return result;
        }
        try {
            if (catalog.Assets().size() >
                limits.maximumRetainedBytes /
                    sizeof(NifNativeCapsulePlacementDiagnosticEntry)) {
                result.status =
                    NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "diagnostic entry storage exceeds the bounded limit";
                return result;
            }
            result.index.entries_.reserve(catalog.Assets().size());
            if (result.index.entries_.capacity() >
                (std::numeric_limits<std::size_t>::max)() /
                    sizeof(NifNativeCapsulePlacementDiagnosticEntry)) {
                result.index = {};
                result.status =
                    NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "diagnostic entry storage accounting overflow";
                return result;
            }
            const auto capacityBytes = result.index.entries_.capacity() *
                sizeof(NifNativeCapsulePlacementDiagnosticEntry);
            if (capacityBytes > limits.maximumRetainedBytes) {
                result.status =
                    NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "diagnostic entry storage exceeds the bounded limit";
                return result;
            }
            for (std::size_t assetIndex = 0u;
                 assetIndex < catalog.Assets().size(); ++assetIndex) {
                NifNativeCapsulePlacementDiagnosticEntry entry;
                entry.assetIndex = assetIndex;
                entry.status = EvaluateAsset(
                    catalog.Assets()[assetIndex],
                    entry.placement,
                    entry.primitiveSemanticBlockers,
                    limits.maximumPathElements);
                result.index.entries_.push_back(entry);
                ++result.index.counters_.assets;
                CountCapsuleTargets(
                    result.index.counters_, catalog.Assets()[assetIndex]);
                Count(result.index.counters_, entry.status);
                if (entry.primitiveSemanticBlockers !=
                    NifPrimitiveSemanticBlocker::none) {
                    const auto existing = static_cast<std::uint32_t>(
                        result.index.counters_.combinedSemanticBlockerMask);
                    const auto added = static_cast<std::uint32_t>(
                        entry.primitiveSemanticBlockers);
                    result.index.counters_.combinedSemanticBlockerMask =
                        static_cast<NifPrimitiveSemanticBlocker>(existing | added);
                    if (entry.status ==
                            NifNativeCapsulePlacementDiagnosticStatus::ready) {
                        ++result.index.counters_.readyWithSemanticBlockers;
                    }
                }
            }
            if (result.index.counters_.readyWithSemanticBlockers <
                result.index.counters_.ready) {
                result.index = {};
                result.status =
                    NifNativeCapsulePlacementDiagnosticBuildStatus::invalidInput;
                result.error =
                    "ready diagnostic entries lost primitive semantic blockers";
                return result;
            }
            result.index.storage_.entryBytes = capacityBytes;
            if (result.index.entries_.size() >
                (std::numeric_limits<std::size_t>::max)() /
                    sizeof(NativeCapsulePlacementResult)) {
                result.index = {};
                result.status =
                    NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "diagnostic placement storage accounting overflow";
                return result;
            }
            result.index.storage_.placementBytes = result.index.entries_.size() *
                sizeof(NativeCapsulePlacementResult);
            if (result.index.storage_.entryBytes > limits.maximumRetainedBytes) {
                result.index = {};
                result.status =
                    NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit;
                result.error = "diagnostic placement storage exceeds the bounded limit";
                return result;
            }
            result.index.storage_.estimatedOwnedBytes =
                result.index.storage_.entryBytes;
            result.status =
                NifNativeCapsulePlacementDiagnosticBuildStatus::ready;
            return result;
        } catch (const std::bad_alloc&) {
            result.index = {};
            result.status =
                NifNativeCapsulePlacementDiagnosticBuildStatus::allocationFailure;
            result.error = "diagnostic storage allocation failed";
            return result;
        } catch (const std::length_error&) {
            // A conforming implementation may report an unrepresentable
            // vector reservation as length_error rather than bad_alloc. Keep
            // the same transactional no-partial-index guarantee and expose
            // it as the bounded resource refusal it is.
            result.index = {};
            result.status =
                NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit;
            result.error = "diagnostic storage exceeds the bounded limit";
            return result;
        }
    }
}
