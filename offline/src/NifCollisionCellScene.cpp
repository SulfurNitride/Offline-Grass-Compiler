#include "ogc/NifCollisionCellScene.h"

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <new>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kHardMaximumReferences = 4096u;
        constexpr std::size_t kHardMaximumTriangles = 65536u;
        constexpr std::size_t kHardMaximumWork = 65536u;
        constexpr std::size_t kHardMaximumRetainedBytes =
            64u * 1024u * 1024u;

        [[nodiscard]] bool AddChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (right > std::numeric_limits<std::size_t>::max() - left) {
                return false;
            }
            result = left + right;
            return true;
        }

        [[nodiscard]] bool MultiplyChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left != 0u &&
                right > std::numeric_limits<std::size_t>::max() / left) {
                return false;
            }
            result = left * right;
            return true;
        }

        [[nodiscard]] bool ValidLimits(
            const NifCollisionCellSceneLimits& limits) noexcept
        {
            return limits.maximumReferences != 0u &&
                limits.maximumReferences <= kHardMaximumReferences &&
                limits.maximumTriangles != 0u &&
                limits.maximumTriangles <= kHardMaximumTriangles &&
                limits.maximumWork != 0u &&
                limits.maximumWork <= kHardMaximumWork &&
                limits.maximumRetainedBytes != 0u &&
                limits.maximumRetainedBytes <= kHardMaximumRetainedBytes;
        }

        [[nodiscard]] std::array<std::uint32_t, 7> PlacementBits(
            const PhysicalReferenceRow& reference) noexcept
        {
            std::array<std::uint32_t, 7> result{};
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                result[axis] =
                    std::bit_cast<std::uint32_t>(reference.position[axis]);
                result[axis + 3u] = std::bit_cast<std::uint32_t>(
                    reference.rotationRadians[axis]);
            }
            result[6u] = std::bit_cast<std::uint32_t>(reference.scale);
            return result;
        }

        [[nodiscard]] bool StructuralReferenceMatch(
            const PhysicalReferenceRow& physical,
            const CollisionAuthoringReference& authoring) noexcept
        {
            return physical.reference == authoring.reference &&
                physical.base == authoring.base &&
                physical.kind == authoring.kind &&
                physical.childGroupType == authoring.childGroupType &&
                physical.hasEnableParent == authoring.hasEnableParent &&
                physical.initiallyDisabled == authoring.initiallyDisabled;
        }

        [[nodiscard]] bool HasBlockerOtherThanNativeMergeUnknown(
            PhysicalReferenceBlocker blockers) noexcept
        {
            constexpr auto nativeMergeUnknown = static_cast<std::uint32_t>(
                PhysicalReferenceBlocker::largeReferenceMergeUnknown);
            return (static_cast<std::uint32_t>(blockers) &
                ~nativeMergeUnknown) != 0u;
        }

        [[nodiscard]] bool IsNormalizedDirectSliceCandidate(
            const CollisionAuthoringReference& reference) noexcept
        {
            if (reference.membership ==
                CollisionAuthoringMembershipStatus::directCellCandidate) {
                return true;
            }
            return reference.membership ==
                    CollisionAuthoringMembershipStatus::blockedCell &&
                !HasBlockerOtherThanNativeMergeUnknown(
                    reference.effectiveBlockers);
        }

        [[nodiscard]] std::uint8_t HexNibble(char value) noexcept
        {
            if (value >= '0' && value <= '9')
                return static_cast<std::uint8_t>(value - '0');
            if (value >= 'a' && value <= 'f')
                return static_cast<std::uint8_t>(value - 'a' + 10);
            if (value >= 'A' && value <= 'F')
                return static_cast<std::uint8_t>(value - 'A' + 10);
            return 0xFFu;
        }

        [[nodiscard]] bool ParseSha256(
            std::string_view text,
            std::array<std::uint8_t, 32>& result) noexcept
        {
            if (text.empty()) {
                result = {};
                return false;
            }
            if (text.size() != 64u) return false;
            for (std::size_t index = 0u; index < result.size(); ++index) {
                const auto high = HexNibble(text[index * 2u]);
                const auto low = HexNibble(text[index * 2u + 1u]);
                if (high == 0xFFu || low == 0xFFu) return false;
                result[index] = static_cast<std::uint8_t>(
                    (high << 4u) | low);
            }
            return true;
        }

        [[nodiscard]] bool OwnerContentMatches(
            const CollisionAuthoringInventory& authoring,
            const NifCollisionOwnerAttachmentIndex& ownerAttachments,
            std::size_t assetIndex) noexcept
        {
            const auto* asset = authoring.Asset(assetIndex);
            const auto* owner = ownerAttachments.Entry(assetIndex);
            const auto* provenance = ownerAttachments.Provenance(assetIndex);
            std::array<std::uint8_t, 32> digest{};
            const bool hasDigest = asset != nullptr &&
                ParseSha256(asset->assetSha256, digest);
            return asset != nullptr && owner != nullptr &&
                provenance != nullptr && owner->assetIndex == assetIndex &&
                provenance->assetBytes == asset->assetBytes &&
                provenance->catalogStatus == asset->catalogStatus &&
                provenance->localGeometryStatus == asset->localGeometryStatus &&
                provenance->hasAssetSha256 == hasDigest &&
                (!hasDigest || provenance->assetSha256 == digest) &&
                (asset->assetSha256.empty() || hasDigest);
        }

        [[nodiscard]] std::optional<FormKey> ResolveFormKey(
            const WinningRecordIndex& winners,
            WinningRecordId id) try
        {
            const auto record = winners.EntryAt(id);
            if (!record || record->deleted || record->plugin.empty()) {
                return std::nullopt;
            }
            return FormKey{ std::string(record->plugin), record->localId };
        } catch (const std::bad_alloc&) {
            throw;
        } catch (const std::length_error&) {
            throw;
        }

        void SetFailure(
            NifCollisionCellSceneResult& result,
            NifCollisionCellSceneStatus status,
            std::size_t referenceIndex,
            std::size_t assetIndex,
            const char* error)
        {
            result.status = status;
            result.referenceIndex = referenceIndex;
            result.assetIndex = assetIndex;
            result.error = error;
        }
    }

    NifCollisionCellSceneResult BuildNifCollisionDirectCellScene(
        std::size_t cellIndex,
        const PhysicalReferenceIndex& physicalReferences,
        const CollisionAuthoringInventory& authoring,
        const NifCollisionOwnerAttachmentIndex& ownerAttachments,
        const WinningRecordIndex& winningRecords,
        const NifCollisionCellSceneLimits& limits)
    {
        NifCollisionCellSceneResult result;
        result.cellIndex = cellIndex;
        try {
            if (!ValidLimits(limits)) {
                SetFailure(result, NifCollisionCellSceneStatus::resourceLimit,
                    0u, 0u, "direct cell scene limits are invalid");
                return result;
            }
            if (ownerAttachments.Entries().size() !=
                    authoring.Assets().size() ||
                ownerAttachments.Provenances().size() !=
                    authoring.Assets().size()) {
                SetFailure(result, NifCollisionCellSceneStatus::invalidInput,
                    0u, 0u,
                    "direct cell scene owner provenance is unavailable");
                return result;
            }
            const auto physicalCell = physicalReferences.CellAt(cellIndex);
            const auto authoringCell = authoring.CellAt(cellIndex);
            const auto authoringReferences = authoring.ReferencesForCell(cellIndex);
            const auto placementBits =
                authoring.PhysicalPlacementBitsForCell(cellIndex);
            if (!physicalCell || !authoringCell ||
                physicalCell->cell != authoringCell->cell ||
                physicalCell->worldspace != authoringCell->worldspace ||
                physicalCell->coordinates != authoringCell->coordinates ||
                physicalCell->cellFlags != authoringCell->cellFlags ||
                physicalCell->rawBlockers != authoringCell->rawBlockers ||
                physicalCell->blockers != authoringCell->effectiveBlockers ||
                physicalCell->directReferences.size() !=
                    authoringReferences.size() ||
                placementBits.size() != authoringReferences.size()) {
                SetFailure(result, NifCollisionCellSceneStatus::invalidInput,
                    0u, 0u, "direct cell scene input snapshots differ");
                return result;
            }
            result.counters.references = authoringReferences.size();
            if (authoringReferences.size() > limits.maximumReferences) {
                SetFailure(result, NifCollisionCellSceneStatus::resourceLimit,
                    0u, 0u, "direct cell scene reference count exceeds policy");
                return result;
            }
            result.unresolvedPhysicalBlockers =
                authoringCell->effectiveBlockers;
            if (HasBlockerOtherThanNativeMergeUnknown(
                    authoringCell->effectiveBlockers)) {
                result.referenceStatus =
                    NifCollisionReferencePlacementStatus::physicalBlocked;
                SetFailure(result,
                    NifCollisionCellSceneStatus::incompleteDirectReferences,
                    0u, 0u, "CELL has effective physical authoring blockers");
                return result;
            }
            if (!authoringCell->worldspace || !authoringCell->coordinates) {
                SetFailure(result,
                    NifCollisionCellSceneStatus::unsupportedCellIdentity,
                    0u, 0u,
                    "direct cell scene requires an exterior worldspace identity");
                return result;
            }
            const auto worldspace =
                ResolveFormKey(winningRecords, *authoringCell->worldspace);
            const auto cell = ResolveFormKey(winningRecords, authoringCell->cell);
            if (!worldspace || !cell) {
                SetFailure(result,
                    NifCollisionCellSceneStatus::unsupportedCellIdentity,
                    0u, 0u,
                    "direct cell scene FormKey identity is unavailable");
                return result;
            }
            result.identity = {
                *worldspace, *cell, *authoringCell->coordinates };

            std::size_t triangleCount{};
            for (std::size_t referenceIndex = 0u;
                 referenceIndex < authoringReferences.size(); ++referenceIndex) {
                const auto& authoringReference =
                    authoringReferences[referenceIndex];
                const auto& physicalReference =
                    physicalCell->directReferences[referenceIndex];
                if (!StructuralReferenceMatch(
                        physicalReference, authoringReference) ||
                    PlacementBits(physicalReference) !=
                        placementBits[referenceIndex]) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::invalidInput,
                        referenceIndex, 0u,
                        "direct cell scene reference identity or placement differs");
                    return result;
                }
                if (!IsNormalizedDirectSliceCandidate(authoringReference)) {
                    ++result.counters.excludedNonDirectReferences;
                    continue;
                }
                ++result.counters.directCandidates;
                if (HasBlockerOtherThanNativeMergeUnknown(
                        authoringReference.effectiveBlockers) ||
                    !authoringReference.assetIndex) {
                    result.referenceStatus = authoringReference.assetIndex ?
                        NifCollisionReferencePlacementStatus::physicalBlocked :
                        NifCollisionReferencePlacementStatus::assetUnavailable;
                    SetFailure(result,
                        NifCollisionCellSceneStatus::incompleteDirectReferences,
                        referenceIndex,
                        authoringReference.assetIndex.value_or(0u),
                        "direct reference lacks complete physical or asset data");
                    return result;
                }
                const auto assetIndex = *authoringReference.assetIndex;
                const auto* owner = ownerAttachments.Entry(assetIndex);
                if (owner == nullptr || owner->assetIndex != assetIndex ||
                    !OwnerContentMatches(
                        authoring, ownerAttachments, assetIndex)) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::invalidInput,
                        referenceIndex, assetIndex,
                        "direct reference owner content provenance differs");
                    return result;
                }
                if (owner->attachment.status !=
                        NifCollisionOwnerAttachmentStatus::
                            normalizedOwnerSpaceReady ||
                    owner->attachment.triangles.empty()) {
                    result.referenceStatus =
                        NifCollisionReferencePlacementStatus::ownerUnavailable;
                    SetFailure(result,
                        NifCollisionCellSceneStatus::incompleteDirectReferences,
                        referenceIndex, assetIndex,
                        "direct reference owner geometry is not normalized-ready");
                    return result;
                }
                if (!owner->attachment.serializedCollisionLayer) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::invalidInput,
                        referenceIndex, assetIndex,
                        "normalized owner lacks its serialized collision layer");
                    return result;
                }
                if (*owner->attachment.serializedCollisionLayer >= 64u) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::unsupportedCollisionLayer,
                        referenceIndex, assetIndex,
                        "serialized collision layer is outside provider metadata");
                    return result;
                }
                std::size_t updatedTriangles{};
                if (!AddChecked(triangleCount,
                        owner->attachment.triangles.size(), updatedTriangles) ||
                    updatedTriangles > limits.maximumTriangles ||
                    updatedTriangles > limits.maximumWork) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::resourceLimit,
                        referenceIndex, assetIndex,
                        "direct cell scene transformed geometry exceeds policy");
                    return result;
                }
                triangleCount = updatedTriangles;
            }

            std::size_t triangleBytes{};
            std::size_t bodyBytes{};
            if (!MultiplyChecked(
                    triangleCount, sizeof(CollisionTriangle), triangleBytes) ||
                !MultiplyChecked(
                    result.counters.directCandidates,
                    sizeof(NgioBodyMetadata), bodyBytes) ||
                !AddChecked(triangleBytes, bodyBytes, result.retainedBytes) ||
                result.retainedBytes > limits.maximumRetainedBytes) {
                SetFailure(result, NifCollisionCellSceneStatus::resourceLimit,
                    0u, 0u, "direct cell scene retained geometry exceeds policy");
                return result;
            }

            std::vector<CollisionTriangle> triangles;
            std::vector<NgioBodyMetadata> bodies;
            triangles.reserve(triangleCount);
            bodies.reserve(result.counters.directCandidates);
            for (std::size_t referenceIndex = 0u;
                 referenceIndex < authoringReferences.size(); ++referenceIndex) {
                const auto& authoringReference =
                    authoringReferences[referenceIndex];
                if (!IsNormalizedDirectSliceCandidate(authoringReference)) {
                    continue;
                }
                const auto assetIndex = *authoringReference.assetIndex;
                const auto& physicalReference =
                    physicalCell->directReferences[referenceIndex];
                const auto* owner = ownerAttachments.Entry(assetIndex);
                NifCollisionReferencePlacementLimits placementLimits;
                placementLimits.maximumTriangles =
                    owner->attachment.triangles.size();
                placementLimits.maximumWork =
                    owner->attachment.triangles.size();
                placementLimits.maximumRetainedBytes =
                    limits.maximumRetainedBytes;
                auto placed = PlaceNifCollisionReference(
                    physicalReference, owner->attachment, placementLimits);
                if (!placed) {
                    result.referenceStatus = placed.status;
                    SetFailure(result,
                        placed.status ==
                                NifCollisionReferencePlacementStatus::resourceLimit ?
                            NifCollisionCellSceneStatus::resourceLimit :
                            placed.status ==
                                    NifCollisionReferencePlacementStatus::
                                        allocationFailure ?
                                NifCollisionCellSceneStatus::allocationFailure :
                                NifCollisionCellSceneStatus::
                                    incompleteDirectReferences,
                        referenceIndex, assetIndex,
                        placed.error.empty() ?
                            "direct reference placement failed" :
                            placed.error.c_str());
                    return result;
                }
                const auto reference =
                    ResolveFormKey(winningRecords, authoringReference.reference);
                const auto base =
                    ResolveFormKey(winningRecords, authoringReference.base);
                const auto expectedBody =
                    StableNifCollisionReferenceBodyIdentity(
                        authoringReference.reference);
                if (!reference || !base ||
                    placed.stableReferenceBodyIdentity != expectedBody ||
                    placed.serializedCollisionLayer !=
                        owner->attachment.serializedCollisionLayer ||
                    std::any_of(placed.triangles.begin(), placed.triangles.end(),
                        [expectedBody](const CollisionTriangle& triangle) {
                            return triangle.key.body != expectedBody;
                        })) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::invalidInput,
                        referenceIndex, assetIndex,
                        "direct reference body metadata or FormKey is inconsistent");
                    return result;
                }
                bodies.push_back({
                    expectedBody,
                    *owner->attachment.serializedCollisionLayer,
                    *reference,
                    *base });
                triangles.insert(
                    triangles.end(),
                    placed.triangles.begin(), placed.triangles.end());
                ++result.counters.normalizedReferences;
            }
            std::sort(bodies.begin(), bodies.end(),
                [](const NgioBodyMetadata& left,
                   const NgioBodyMetadata& right) {
                    return left.bodyId < right.bodyId;
                });
            std::sort(triangles.begin(), triangles.end(),
                [](const CollisionTriangle& left,
                   const CollisionTriangle& right) {
                    return left.key < right.key;
                });
            for (std::size_t index = 1u; index < bodies.size(); ++index) {
                if (bodies[index - 1u].bodyId == bodies[index].bodyId) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::invalidInput,
                        index, 0u,
                        "direct cell scene contains duplicate reference bodies");
                    return result;
                }
            }
            for (std::size_t index = 1u; index < triangles.size(); ++index) {
                if (triangles[index - 1u].key == triangles[index].key) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::invalidInput,
                        index, 0u,
                        "direct cell scene contains duplicate triangle keys");
                    return result;
                }
            }

            std::size_t retained{};
            if (!MultiplyChecked(
                    triangles.capacity(), sizeof(CollisionTriangle), retained) ||
                !MultiplyChecked(
                    bodies.capacity(), sizeof(NgioBodyMetadata), bodyBytes) ||
                !AddChecked(retained, bodyBytes, retained) ||
                !AddChecked(retained,
                    result.identity.worldspace.plugin.capacity(), retained) ||
                !AddChecked(retained,
                    result.identity.cell.plugin.capacity(), retained)) {
                SetFailure(result, NifCollisionCellSceneStatus::resourceLimit,
                    0u, 0u, "direct cell scene storage accounting overflowed");
                return result;
            }
            for (const auto& body : bodies) {
                if (!AddChecked(retained,
                        body.reference ? body.reference->plugin.capacity() : 0u,
                        retained) ||
                    !AddChecked(retained,
                        body.base ? body.base->plugin.capacity() : 0u,
                        retained)) {
                    SetFailure(result,
                        NifCollisionCellSceneStatus::resourceLimit,
                        0u, 0u,
                        "direct cell scene string accounting overflowed");
                    return result;
                }
            }
            if (retained > limits.maximumRetainedBytes) {
                SetFailure(result, NifCollisionCellSceneStatus::resourceLimit,
                    0u, 0u, "direct cell scene retained capacity exceeds policy");
                return result;
            }
            result.retainedBytes = retained;
            result.counters.triangles = triangles.size();
            result.triangles = std::move(triangles);
            result.bodies = std::move(bodies);
            if (result.counters.normalizedReferences != 0u) {
                result.referenceStatus =
                    NifCollisionReferencePlacementStatus::
                        normalizedReferenceSpaceReady;
            }
            result.status =
                NifCollisionCellSceneStatus::normalizedDirectSliceReady;
            return result;
        } catch (const std::bad_alloc&) {
            result = {};
            result.cellIndex = cellIndex;
            result.status = NifCollisionCellSceneStatus::allocationFailure;
            return result;
        } catch (const std::length_error&) {
            result = {};
            result.cellIndex = cellIndex;
            result.status = NifCollisionCellSceneStatus::allocationFailure;
            return result;
        }
    }
}
