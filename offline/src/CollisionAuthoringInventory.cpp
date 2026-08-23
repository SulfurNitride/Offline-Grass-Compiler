#include "ogc/CollisionAuthoringInventory.h"

#include <algorithm>
#include <bit>
#include <limits>
#include <map>
#include <new>
#include <type_traits>
#include <utility>

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool AddChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (right > (std::numeric_limits<std::size_t>::max)() - left) {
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
                right > (std::numeric_limits<std::size_t>::max)() / left) {
                return false;
            }
            result = left * right;
            return true;
        }

        [[nodiscard]] std::array<std::uint32_t, 7> PlacementBits(
            const PhysicalReferenceRow& row) noexcept
        {
            std::array<std::uint32_t, 7> result{};
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                result[axis] = std::bit_cast<std::uint32_t>(row.position[axis]);
                result[axis + 3u] = std::bit_cast<std::uint32_t>(
                    row.rotationRadians[axis]);
            }
            result[6u] = std::bit_cast<std::uint32_t>(row.scale);
            return result;
        }

        [[nodiscard]] CollisionAuthoringInventoryResult Failure(
            CollisionAuthoringInventoryStatus status,
            std::size_t assetIndex,
            std::size_t cellIndex,
            std::size_t referenceIndex,
            std::string error)
        {
            CollisionAuthoringInventoryResult result;
            result.status = status;
            result.assetIndex = assetIndex;
            result.cellIndex = cellIndex;
            result.referenceIndex = referenceIndex;
            result.error = std::move(error);
            return result;
        }

        class Budget
        {
        public:
            explicit Budget(std::size_t maximum) : maximum_(maximum) {}

            [[nodiscard]] bool Consume(std::size_t bytes) noexcept
            {
                std::size_t next{};
                if (!AddChecked(used_, bytes, next) || next > maximum_) {
                    return false;
                }
                used_ = next;
                return true;
            }

            [[nodiscard]] std::size_t Used() const noexcept
            {
                return used_;
            }

            [[nodiscard]] std::size_t Remaining() const noexcept
            {
                return maximum_ - used_;
            }

        private:
            std::size_t maximum_{};
            std::size_t used_{};
        };

        [[nodiscard]] bool AddInputWork(
            std::size_t& elements,
            std::size_t& bytes,
            std::size_t elementCount,
            std::size_t elementSize) noexcept
        {
            std::size_t updatedElements{};
            std::size_t addedBytes{};
            std::size_t updatedBytes{};
            return AddChecked(elements, elementCount, updatedElements) &&
                MultiplyChecked(elementCount, elementSize, addedBytes) &&
                AddChecked(bytes, addedBytes, updatedBytes) &&
                (elements = updatedElements, bytes = updatedBytes, true);
        }

        [[nodiscard]] bool MeasureInputWork(
            const NifCompressedMeshDataRecord& data,
            std::size_t& elements,
            std::size_t& bytes) noexcept
        {
            elements = 0u;
            bytes = 0u;
            if (!AddInputWork(
                    elements, bytes, data.transforms.size(),
                    sizeof(NifCompressedMeshTransform)) ||
                !AddInputWork(
                    elements, bytes, data.bigVertices.size(),
                    sizeof(NifCollisionVector4)) ||
                !AddInputWork(
                    elements, bytes, data.bigTriangles.size(),
                    sizeof(NifCompressedMeshBigTriangle)) ||
                !AddInputWork(
                    elements, bytes, data.chunks.size(),
                    sizeof(NifCompressedMeshChunk))) {
                return false;
            }
            for (const auto& chunk : data.chunks) {
                if (!AddInputWork(
                        elements, bytes, chunk.vertices.size(),
                        sizeof(std::uint16_t)) ||
                    !AddInputWork(
                        elements, bytes, chunk.indices.size(),
                        sizeof(std::uint16_t)) ||
                    !AddInputWork(
                        elements, bytes, chunk.strips.size(),
                        sizeof(std::uint16_t)) ||
                    !AddInputWork(
                        elements, bytes, chunk.weldingInformation.size(),
                        sizeof(std::uint16_t))) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] CollisionAuthoringLocalGeometryStatus MapStatus(
            NifCompressedMeshGeometryStatus status) noexcept
        {
            switch (status) {
            case NifCompressedMeshGeometryStatus::ready:
                return CollisionAuthoringLocalGeometryStatus::ready;
            case NifCompressedMeshGeometryStatus::invalidInput:
                return CollisionAuthoringLocalGeometryStatus::invalidInput;
            case NifCompressedMeshGeometryStatus::malformedInput:
                return CollisionAuthoringLocalGeometryStatus::malformedInput;
            case NifCompressedMeshGeometryStatus::invalidIndex:
                return CollisionAuthoringLocalGeometryStatus::invalidIndex;
            case NifCompressedMeshGeometryStatus::unsupportedTransform:
                return CollisionAuthoringLocalGeometryStatus::unsupportedTransform;
            case NifCompressedMeshGeometryStatus::unsupportedReference:
                return CollisionAuthoringLocalGeometryStatus::unsupportedReference;
            case NifCompressedMeshGeometryStatus::nonFiniteCoordinate:
                return CollisionAuthoringLocalGeometryStatus::nonFiniteCoordinate;
            case NifCompressedMeshGeometryStatus::degenerateTriangle:
                return CollisionAuthoringLocalGeometryStatus::degenerateTriangle;
            case NifCompressedMeshGeometryStatus::arithmeticOverflow:
                return CollisionAuthoringLocalGeometryStatus::arithmeticOverflow;
            case NifCompressedMeshGeometryStatus::resourceLimit:
                return CollisionAuthoringLocalGeometryStatus::resourceLimit;
            case NifCompressedMeshGeometryStatus::allocationFailure:
                return CollisionAuthoringLocalGeometryStatus::allocationFailure;
            }
            return CollisionAuthoringLocalGeometryStatus::invalidInput;
        }

        [[nodiscard]] bool IsUnavailable(
            CollisionAuthoringLocalGeometryStatus status) noexcept
        {
            return status ==
                CollisionAuthoringLocalGeometryStatus::catalogUnavailable;
        }

        [[nodiscard]] bool IsAmbiguous(
            CollisionAuthoringLocalGeometryStatus status) noexcept
        {
            return status ==
                CollisionAuthoringLocalGeometryStatus::multipleCollisionOwners;
        }

        [[nodiscard]] CollisionAuthoringPrimitiveStatus PrimitiveStatusFor(
            const NifCollisionAssetEntry& source) noexcept
        {
            if (source.status != NifCollisionAssetStatus::decoded)
                return CollisionAuthoringPrimitiveStatus::catalogUnavailable;
            if (source.collisionOwners.empty())
                return CollisionAuthoringPrimitiveStatus::zeroCollisionOwners;
            if (source.collisionOwners.size() != 1u)
                return CollisionAuthoringPrimitiveStatus::multipleCollisionOwners;
            const auto& owner = source.collisionOwners.front();
            return owner.primitiveStatus ==
                           NifCollisionChainStatus::serializedReady &&
                    owner.primitiveChain.has_value() ?
                CollisionAuthoringPrimitiveStatus::serializedReady :
                CollisionAuthoringPrimitiveStatus::ownerNotReady;
        }

        [[nodiscard]] bool Increment(std::size_t& value) noexcept
        {
            std::size_t next{};
            if (!AddChecked(value, 1u, next)) return false;
            value = next;
            return true;
        }

        [[nodiscard]] bool AddPrimitiveAssetCounter(
            CollisionAuthoringInventoryCounters& counters,
            CollisionAuthoringPrimitiveStatus status) noexcept
        {
            switch (status) {
            case CollisionAuthoringPrimitiveStatus::serializedReady:
                return Increment(counters.assetsPrimitiveSerializedReady);
            case CollisionAuthoringPrimitiveStatus::catalogUnavailable:
                return Increment(counters.assetsPrimitiveCatalogUnavailable);
            case CollisionAuthoringPrimitiveStatus::zeroCollisionOwners:
                return Increment(counters.assetsPrimitiveZeroOwners);
            case CollisionAuthoringPrimitiveStatus::multipleCollisionOwners:
                return Increment(counters.assetsPrimitiveMultipleOwners);
            case CollisionAuthoringPrimitiveStatus::ownerNotReady:
                return Increment(counters.assetsPrimitiveOwnerNotReady);
            default:
                return true;
            }
        }

        [[nodiscard]] bool AddPrimitiveReferenceCounter(
            CollisionAuthoringInventoryCounters& counters,
            CollisionAuthoringPrimitiveStatus status) noexcept
        {
            switch (status) {
            case CollisionAuthoringPrimitiveStatus::serializedReady:
                return Increment(counters.referencesPrimitiveSerializedReady);
            case CollisionAuthoringPrimitiveStatus::catalogUnavailable:
                return Increment(counters.referencesPrimitiveCatalogUnavailable);
            case CollisionAuthoringPrimitiveStatus::zeroCollisionOwners:
                return Increment(counters.referencesPrimitiveZeroOwners);
            case CollisionAuthoringPrimitiveStatus::multipleCollisionOwners:
                return Increment(counters.referencesPrimitiveMultipleOwners);
            case CollisionAuthoringPrimitiveStatus::ownerNotReady:
                return Increment(counters.referencesPrimitiveOwnerNotReady);
            default:
                return true;
            }
        }

        [[nodiscard]] bool AddPrimitiveKindCounter(
            std::size_t& box,
            std::size_t& sphere,
            std::size_t& capsule,
            std::size_t& convexVertices,
            const std::optional<NifPrimitiveShapeKind>& kind) noexcept
        {
            if (!kind) return true;
            switch (*kind) {
            case NifPrimitiveShapeKind::box: return Increment(box);
            case NifPrimitiveShapeKind::sphere: return Increment(sphere);
            case NifPrimitiveShapeKind::capsule: return Increment(capsule);
            case NifPrimitiveShapeKind::convexVertices:
                return Increment(convexVertices);
            }
            return false;
        }

        [[nodiscard]] CollisionAuthoringMembershipStatus ClassifyMembership(
            const PhysicalReferenceRow& row,
            PhysicalReferenceBlocker effectiveBlockers) noexcept
        {
            if (row.kind == PhysicalReferenceKind::npc) {
                return CollisionAuthoringMembershipStatus::unsupportedActorCollision;
            }
            switch (row.childGroupType) {
            case kCellPersistentChildrenGroup:
                return CollisionAuthoringMembershipStatus::persistentAttachmentUnknown;
            case kCellTemporaryChildrenGroup:
                return effectiveBlockers == PhysicalReferenceBlocker::none ?
                    CollisionAuthoringMembershipStatus::directCellCandidate :
                    CollisionAuthoringMembershipStatus::blockedCell;
            case kCellVisibleDistantChildrenGroup:
                return CollisionAuthoringMembershipStatus::visibleDistantAttachmentUnknown;
            default:
                return CollisionAuthoringMembershipStatus::unsupportedGroup;
            }
        }

        [[nodiscard]] bool IsNormalizedDirectSliceCandidate(
            const PhysicalReferenceRow& row,
            PhysicalReferenceBlocker effectiveBlockers) noexcept
        {
            if (row.kind != PhysicalReferenceKind::object ||
                row.childGroupType != kCellTemporaryChildrenGroup ||
                row.hasEnableParent || row.initiallyDisabled) {
                return false;
            }
            constexpr auto nativeMergeUnknown = static_cast<std::uint32_t>(
                PhysicalReferenceBlocker::largeReferenceMergeUnknown);
            return (static_cast<std::uint32_t>(effectiveBlockers) &
                ~nativeMergeUnknown) == 0u;
        }

        [[nodiscard]] std::uint32_t Bits(
            NifCollisionSemanticBlocker value) noexcept
        {
            return static_cast<std::uint32_t>(value);
        }

        [[nodiscard]] bool ValidateLimits(
            const CollisionAuthoringInventoryLimits& limits) noexcept
        {
            return limits.maximumAssets != 0u &&
                limits.maximumAssets <= kMaximumCollisionAuthoringAssets &&
                limits.maximumCells != 0u &&
                limits.maximumCells <= kMaximumCollisionAuthoringCells &&
                limits.maximumReferences != 0u &&
                limits.maximumReferences <=
                    kMaximumCollisionAuthoringReferences &&
                limits.maximumTriangles != 0u &&
                limits.maximumTriangles <= kMaximumCollisionAuthoringTriangles &&
                limits.maximumInputElements != 0u &&
                limits.maximumInputElements <=
                    kMaximumCollisionAuthoringInputElements &&
                limits.maximumInputBytes != 0u &&
                limits.maximumInputBytes <= kMaximumCollisionAuthoringInputBytes &&
                limits.maximumRetainedBytes != 0u &&
                limits.maximumRetainedBytes <=
                    kMaximumCollisionAuthoringRetainedBytes;
        }

        [[nodiscard]] bool AddCategory(
            Budget& budget,
            std::size_t& category,
            std::size_t bytes) noexcept
        {
            if (!budget.Consume(bytes)) return false;
            std::size_t next{};
            if (!AddChecked(category, bytes, next)) return false;
            category = next;
            return true;
        }

        [[nodiscard]] bool AddCapacity(
            Budget& budget,
            std::size_t& category,
            std::size_t capacity,
            std::size_t elementSize) noexcept
        {
            std::size_t bytes{};
            return MultiplyChecked(capacity, elementSize, bytes) &&
                AddCategory(budget, category, bytes);
        }

        [[nodiscard]] bool AddStringCapacity(
            Budget& budget,
            CollisionAuthoringInventoryStorage& storage,
            std::size_t capacity) noexcept
        {
            return AddCapacity(
                budget, storage.stringBytes, capacity, sizeof(char));
        }

        [[nodiscard]] bool MeasureActualStorage(
            const std::vector<CollisionAuthoringAsset>& assets,
            const std::vector<CollisionAuthoringCell>& cells,
            const std::vector<CollisionAuthoringReference>& references,
            const std::vector<std::array<std::uint32_t, 7>>& placementBits,
            CollisionAuthoringInventoryStorage& storage) noexcept
        {
            storage = {};
            if (!MultiplyChecked(
                    assets.capacity(), sizeof(CollisionAuthoringAsset),
                    storage.assetEntryBytes) ||
                !MultiplyChecked(
                    cells.capacity(), sizeof(CollisionAuthoringCell),
                    storage.cellEntryBytes) ||
                !MultiplyChecked(
                    references.capacity(), sizeof(CollisionAuthoringReference),
                    storage.referenceEntryBytes) ||
                !MultiplyChecked(
                    placementBits.capacity(),
                    sizeof(std::array<std::uint32_t, 7>),
                    storage.placementBitsBytes)) {
                return false;
            }
            for (const auto& asset : assets) {
                std::size_t ownerBytes{};
                std::size_t triangleBytes{};
                if (!MultiplyChecked(
                        asset.owners.capacity(),
                        sizeof(CollisionAuthoringOwner), ownerBytes) ||
                    !AddChecked(
                        storage.ownerEntryBytes, ownerBytes,
                        storage.ownerEntryBytes) ||
                    !MultiplyChecked(
                        asset.triangles.capacity(),
                        sizeof(CollisionTriangle),
                        triangleBytes) ||
                    !AddChecked(
                        storage.triangleBytes, triangleBytes,
                        storage.triangleBytes) ||
                    !AddChecked(
                        storage.stringBytes, asset.normalizedModelPath.capacity(),
                        storage.stringBytes) ||
                    !AddChecked(
                        storage.stringBytes, asset.catalogError.capacity(),
                        storage.stringBytes) ||
                    !AddChecked(
                        storage.stringBytes, asset.assetSha256.capacity(),
                        storage.stringBytes) ||
                    !AddChecked(
                        storage.stringBytes, asset.localGeometryError.capacity(),
                        storage.stringBytes)) {
                    return false;
                }
                for (const auto& owner : asset.owners) {
                    if (!AddChecked(
                            storage.stringBytes, owner.error.capacity(),
                            storage.stringBytes) ||
                        !AddChecked(
                            storage.stringBytes, owner.primitiveError.capacity(),
                            storage.stringBytes)) {
                        return false;
                    }
                }
            }
            std::size_t total{};
            for (const auto category : {
                     storage.assetEntryBytes,
                     storage.ownerEntryBytes,
                     storage.cellEntryBytes,
                     storage.referenceEntryBytes,
                     storage.stringBytes,
                     storage.triangleBytes,
                     storage.placementBitsBytes }) {
                if (!AddChecked(total, category, total)) return false;
            }
            storage.estimatedOwnedBytes = total;
            return true;
        }
    }

    std::span<const CollisionAuthoringAsset>
        CollisionAuthoringInventory::Assets() const noexcept
    {
        return assets_;
    }

    const CollisionAuthoringAsset* CollisionAuthoringInventory::Asset(
        std::size_t index) const noexcept
    {
        return index < assets_.size() ? &assets_[index] : nullptr;
    }

    std::span<const CollisionAuthoringCell>
        CollisionAuthoringInventory::Cells() const noexcept
    {
        return cells_;
    }

    std::optional<CollisionAuthoringCell> CollisionAuthoringInventory::CellAt(
        std::size_t index) const noexcept
    {
        if (index >= cells_.size()) return std::nullopt;
        return cells_[index];
    }

    std::span<const CollisionAuthoringReference>
        CollisionAuthoringInventory::ReferencesForCell(
            std::size_t index) const noexcept
    {
        if (index >= cells_.size()) return {};
        const auto& cell = cells_[index];
        return std::span<const CollisionAuthoringReference>(references_).subspan(
            cell.firstReference, cell.referenceCount);
    }

    const CollisionAuthoringInventoryCounters&
        CollisionAuthoringInventory::Counters() const noexcept
    {
        return counters_;
    }

    const CollisionAuthoringInventoryStorage&
        CollisionAuthoringInventory::Storage() const noexcept
    {
        return storage_;
    }

    PhysicalReferenceBlocker CollisionAuthoringInventory::GlobalBlockers()
        const noexcept
    {
        return globalBlockers_;
    }

    std::span<const std::array<std::uint32_t, 7>>
    CollisionAuthoringInventory::PhysicalPlacementBitsForCell(
        std::size_t index) const noexcept
    {
        if (index >= cells_.size() || physicalPlacementBits_.empty()) return {};
        const auto& cell = cells_[index];
        return std::span<const std::array<std::uint32_t, 7>>(
            physicalPlacementBits_).subspan(
            cell.firstReference, cell.referenceCount);
    }

    CollisionAuthoringInventoryResult BuildCollisionAuthoringInventory(
        const PhysicalReferenceIndex& physicalReferences,
        const NifCollisionAssetCatalog& collisionAssets,
        const CollisionAuthoringInventoryLimits& limits)
    {
        try {
        if (!ValidateLimits(limits)) {
            return Failure(
                CollisionAuthoringInventoryStatus::resourceLimit,
                0u,
                0u,
                0u,
                "collision authoring inventory limit is zero or exceeds hard policy");
        }

        const auto catalogCounters = collisionAssets.Counters();
        if (collisionAssets.Assets().size() != catalogCounters.distinctAssets ||
            collisionAssets.Bindings().size() != catalogCounters.requests) {
            return Failure(
                CollisionAuthoringInventoryStatus::invalidInput,
                0u,
                0u,
                0u,
                "collision asset catalog count accounting is inconsistent");
        }
        std::size_t catalogOwnerCount = 0u;
        std::size_t catalogSerializedOwnerCount = 0u;
        std::size_t catalogDecodedCount = 0u;
        std::size_t catalogIncompleteCount = 0u;
        std::size_t catalogNotFoundCount = 0u;
        std::size_t catalogReadFailureCount = 0u;
        std::size_t catalogInvalidDirectoryCount = 0u;
        std::size_t catalogInvalidSceneGraphCount = 0u;
        std::size_t catalogPrimitiveShapeOwnerCount = 0u;
        std::size_t catalogPrimitiveSerializedOwnerCount = 0u;
        std::size_t catalogPrimitiveBoxCount = 0u;
        std::size_t catalogPrimitiveSphereCount = 0u;
        std::size_t catalogPrimitiveCapsuleCount = 0u;
        std::size_t catalogPrimitiveConvexVerticesCount = 0u;
        std::size_t catalogPrimitiveUnsupportedShapeCount = 0u;
        for (const auto& asset : collisionAssets.Assets()) {
            std::size_t next{};
            if (!AddChecked(catalogOwnerCount, asset.collisionOwners.size(), next)) {
                return Failure(
                    CollisionAuthoringInventoryStatus::invalidInput,
                    0u,
                    0u,
                    0u,
                    "collision asset owner count overflows catalog accounting");
            }
            catalogOwnerCount = next;
            for (const auto& owner : asset.collisionOwners) {
                catalogSerializedOwnerCount +=
                    owner.status == NifCollisionChainStatus::serializedReady;
            }
            catalogDecodedCount +=
                asset.status == NifCollisionAssetStatus::decoded;
            catalogIncompleteCount +=
                asset.status == NifCollisionAssetStatus::sceneGraphIncomplete;
            catalogNotFoundCount +=
                asset.status == NifCollisionAssetStatus::assetNotFound;
            catalogReadFailureCount +=
                asset.status == NifCollisionAssetStatus::assetReadFailed;
            catalogInvalidDirectoryCount +=
                asset.status == NifCollisionAssetStatus::invalidNifDirectory;
            catalogInvalidSceneGraphCount +=
                asset.status == NifCollisionAssetStatus::invalidSceneGraph;
            for (const auto& owner : asset.collisionOwners) {
                if (!IsValidSerializedPrimitiveCollisionResult(
                        owner.primitiveStatus,
                        owner.primitiveChain.has_value())) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        0u,
                        0u,
                        0u,
                        "collision asset primitive status/chain combination is inconsistent");
                }
                if (owner.primitiveChain.has_value()) {
                    if (owner.primitiveChain->ownerBlockIndex !=
                            owner.ownerBlockIndex ||
                        !Increment(catalogPrimitiveShapeOwnerCount) ||
                        (owner.primitiveStatus ==
                             NifCollisionChainStatus::serializedReady &&
                         !Increment(catalogPrimitiveSerializedOwnerCount))) {
                        return Failure(
                            CollisionAuthoringInventoryStatus::invalidInput,
                            0u,
                            0u,
                            0u,
                            "collision asset primitive chain/status accounting is inconsistent");
                    }
                    const auto kind = std::visit(
                        [](const auto& shape) {
                            using Shape = std::decay_t<decltype(shape)>;
                            if constexpr (std::is_same_v<Shape, NifBoxShapeRecord>)
                                return NifPrimitiveShapeKind::box;
                            else if constexpr (std::is_same_v<Shape, NifSphereShapeRecord>)
                                return NifPrimitiveShapeKind::sphere;
                            else if constexpr (std::is_same_v<Shape, NifCapsuleShapeRecord>)
                                return NifPrimitiveShapeKind::capsule;
                            else
                                return NifPrimitiveShapeKind::convexVertices;
                        },
                        owner.primitiveChain->shape);
                    auto* count = kind == NifPrimitiveShapeKind::box ?
                        &catalogPrimitiveBoxCount :
                        kind == NifPrimitiveShapeKind::sphere ?
                        &catalogPrimitiveSphereCount :
                        kind == NifPrimitiveShapeKind::capsule ?
                        &catalogPrimitiveCapsuleCount :
                        &catalogPrimitiveConvexVerticesCount;
                    if (!Increment(*count)) {
                        return Failure(
                            CollisionAuthoringInventoryStatus::invalidInput,
                            0u,
                            0u,
                            0u,
                            "collision asset primitive kind accounting overflows");
                    }
                } else if (owner.primitiveStatus ==
                           NifCollisionChainStatus::serializedReady) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        0u,
                        0u,
                        0u,
                        "serialized-ready primitive owner lacks its chain");
                } else if (
                    owner.primitiveStatus ==
                    NifCollisionChainStatus::unsupportedPrimitiveShapeTopology) {
                    if (!Increment(catalogPrimitiveUnsupportedShapeCount)) {
                        return Failure(
                            CollisionAuthoringInventoryStatus::invalidInput,
                            0u,
                            0u,
                            0u,
                            "collision asset unsupported primitive accounting overflows");
                    }
                }
            }
        }
        if (catalogOwnerCount != catalogCounters.collisionOwners ||
            catalogSerializedOwnerCount != catalogCounters.serializedReadyOwners ||
            catalogDecodedCount != catalogCounters.assetsDecoded ||
            catalogIncompleteCount != catalogCounters.assetsIncomplete ||
            catalogNotFoundCount != catalogCounters.assetsNotFound ||
            catalogReadFailureCount != catalogCounters.assetReadFailures ||
            catalogInvalidDirectoryCount != catalogCounters.invalidDirectories ||
            catalogInvalidSceneGraphCount != catalogCounters.invalidSceneGraphs) {
            return Failure(
                CollisionAuthoringInventoryStatus::invalidInput,
                0u,
                0u,
                0u,
                "collision asset catalog status counters are inconsistent");
        }
        std::size_t catalogPrimitiveKindCount{};
        const bool primitiveKindAccounting =
            AddChecked(
                catalogPrimitiveKindCount,
                catalogPrimitiveBoxCount,
                catalogPrimitiveKindCount) &&
            AddChecked(
                catalogPrimitiveKindCount,
                catalogPrimitiveSphereCount,
                catalogPrimitiveKindCount) &&
            AddChecked(
                catalogPrimitiveKindCount,
                catalogPrimitiveCapsuleCount,
                catalogPrimitiveKindCount) &&
            AddChecked(
                catalogPrimitiveKindCount,
                catalogPrimitiveConvexVerticesCount,
                catalogPrimitiveKindCount);
        if (catalogPrimitiveShapeOwnerCount !=
                catalogCounters.primitiveShapeOwners ||
            catalogPrimitiveSerializedOwnerCount !=
                catalogCounters.primitiveSerializedReadyOwners ||
            catalogPrimitiveBoxCount != catalogCounters.primitiveBoxOwners ||
            catalogPrimitiveSphereCount != catalogCounters.primitiveSphereOwners ||
            catalogPrimitiveCapsuleCount != catalogCounters.primitiveCapsuleOwners ||
            catalogPrimitiveConvexVerticesCount !=
                catalogCounters.primitiveConvexVerticesOwners ||
            catalogPrimitiveUnsupportedShapeCount !=
                catalogCounters.primitiveUnsupportedShapeOwners ||
            !primitiveKindAccounting ||
            catalogPrimitiveKindCount != catalogPrimitiveShapeOwnerCount) {
            return Failure(
                CollisionAuthoringInventoryStatus::invalidInput,
                0u,
                0u,
                0u,
                "collision asset primitive counters or kind accounting is inconsistent");
        }
        if (collisionAssets.Assets().size() > limits.maximumAssets) {
            return Failure(
                CollisionAuthoringInventoryStatus::resourceLimit,
                0u,
                0u,
                0u,
                "collision authoring inventory exceeds the asset limit");
        }

            // Validate the catalog binding relation before producing any
            // output. A duplicate base is invalid even when both rows happen
            // to name the same asset: the relation is not unambiguous.
            std::map<std::uint32_t, std::size_t> bindingByBase;
            bindingByBase.clear();
            for (std::size_t index = 0u;
                 index < collisionAssets.Bindings().size(); ++index) {
                const auto& binding = collisionAssets.Bindings()[index];
                if (binding.assetIndex >= collisionAssets.Assets().size()) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        binding.assetIndex,
                        0u,
                        0u,
                        "collision asset binding names an out-of-range asset");
                }
                if (!bindingByBase.emplace(
                        binding.base.value, binding.assetIndex).second) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        binding.assetIndex,
                        0u,
                        0u,
                        "collision asset catalog has duplicate base bindings");
                }
            }

            std::size_t cellCount = physicalReferences.CellCount();
            if (cellCount > limits.maximumCells) {
                return Failure(
                    CollisionAuthoringInventoryStatus::resourceLimit,
                    0u,
                    limits.maximumCells,
                    0u,
                    "collision authoring inventory exceeds the cell limit");
            }
            // Demand is derived once from the immutable physical index before
            // any CMSD work is measured or decoded. The byte vector is a
            // bounded temporary (at most the already-validated asset limit),
            // not retained inventory state.
            std::vector<std::uint8_t> localGeometryDemanded(
                collisionAssets.Assets().size(), 0u);
            std::size_t referenceCount = 0u;
            for (std::size_t cellIndex = 0u;
                 cellIndex < cellCount; ++cellIndex) {
                const auto cell = physicalReferences.CellAt(cellIndex);
                if (!cell) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        0u,
                        cellIndex,
                        0u,
                        "physical reference cell iteration is inconsistent");
                }
                std::size_t next{};
                if (!AddChecked(
                        referenceCount,
                        cell->directReferences.size(),
                        next)) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::resourceLimit,
                        0u,
                        cellIndex,
                        0u,
                        "physical reference count overflows inventory accounting");
                }
                referenceCount = next;
                for (const auto& row : cell->directReferences) {
                    const auto membership =
                        ClassifyMembership(row, cell->blockers);
                    if (membership !=
                            CollisionAuthoringMembershipStatus::
                                directCellCandidate &&
                        !(limits.demandNormalizedDirectSlices &&
                            IsNormalizedDirectSliceCandidate(
                                row, cell->blockers))) {
                        continue;
                    }
                    const auto binding = bindingByBase.find(row.base.value);
                    if (binding != bindingByBase.end()) {
                        localGeometryDemanded[binding->second] = 1u;
                    }
                }
            }
            if (referenceCount != physicalReferences.Counters().indexedDirectReferences ||
                cellCount != physicalReferences.Counters().cellBuckets) {
                return Failure(
                    CollisionAuthoringInventoryStatus::invalidInput,
                    0u,
                    0u,
                    0u,
                    "physical reference index count accounting is inconsistent");
            }
            if (referenceCount > limits.maximumReferences) {
                return Failure(
                    CollisionAuthoringInventoryStatus::resourceLimit,
                    0u,
                    0u,
                    limits.maximumReferences,
                    "collision authoring inventory exceeds the reference limit");
            }

            CollisionAuthoringInventory result;
            result.globalBlockers_ = physicalReferences.GlobalBlockers();
            Budget budget(limits.maximumRetainedBytes);
            result.assets_.reserve(collisionAssets.Assets().size());
            result.cells_.reserve(cellCount);
            result.references_.reserve(referenceCount);
            if (limits.retainPhysicalPlacementBits) {
                result.physicalPlacementBits_.reserve(referenceCount);
            }
            if (!AddCapacity(
                    budget, result.storage_.assetEntryBytes,
                    result.assets_.capacity(), sizeof(CollisionAuthoringAsset)) ||
                !AddCapacity(
                    budget, result.storage_.cellEntryBytes,
                    result.cells_.capacity(), sizeof(CollisionAuthoringCell)) ||
                !AddCapacity(
                    budget, result.storage_.referenceEntryBytes,
                    result.references_.capacity(),
                    sizeof(CollisionAuthoringReference))) {
                return Failure(
                    CollisionAuthoringInventoryStatus::resourceLimit,
                    0u,
                    0u,
                    0u,
                    "collision authoring inventory fixed capacity exceeds byte limit");
            }
            if (limits.retainPhysicalPlacementBits &&
                !AddCapacity(
                    budget,
                    result.storage_.placementBitsBytes,
                    result.physicalPlacementBits_.capacity(),
                    sizeof(std::array<std::uint32_t, 7>))) {
                return Failure(
                    CollisionAuthoringInventoryStatus::resourceLimit,
                    0u,
                    0u,
                    0u,
                    "collision authoring placement provenance exceeds byte limit");
            }
            result.counters_.assets = collisionAssets.Assets().size();
            result.counters_.cells = cellCount;
            result.counters_.references = referenceCount;

            for (std::size_t assetIndex = 0u;
                 assetIndex < collisionAssets.Assets().size(); ++assetIndex) {
                const auto& source = collisionAssets.Assets()[assetIndex];
                CollisionAuthoringAsset asset;
                asset.assetIndex = assetIndex;
                asset.normalizedModelPath = source.normalizedModelPath;
                asset.catalogStatus = source.status;
                asset.catalogError = source.error;
                asset.assetBytes = source.assetBytes;
                asset.assetSha256 = source.assetSha256;
                asset.primitiveSerializedStatus = PrimitiveStatusFor(source);
                asset.localGeometryDemanded =
                    localGeometryDemanded[assetIndex] != 0u;
                if (asset.localGeometryDemanded &&
                    !Increment(result.counters_.assetsGeometryDemanded)) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        assetIndex,
                        0u,
                        0u,
                        "collision authoring geometry demand counter overflows");
                }
                if (!AddStringCapacity(
                        budget, result.storage_,
                        asset.normalizedModelPath.capacity()) ||
                    !AddStringCapacity(
                        budget, result.storage_, asset.catalogError.capacity()) ||
                    !AddStringCapacity(
                        budget, result.storage_, asset.assetSha256.capacity())) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::resourceLimit,
                        assetIndex,
                        0u,
                        0u,
                        "collision authoring asset strings exceed byte limit");
                }

                asset.owners.reserve(source.collisionOwners.size());
                if (!AddCapacity(
                        budget, result.storage_.ownerEntryBytes,
                        asset.owners.capacity(),
                        sizeof(CollisionAuthoringOwner))) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::resourceLimit,
                        assetIndex,
                        0u,
                        0u,
                        "collision authoring owner storage exceeds byte limit");
                }
                for (const auto& sourceOwner : source.collisionOwners) {
                    CollisionAuthoringOwner owner;
                    owner.ownerBlockIndex = sourceOwner.ownerBlockIndex;
                    owner.chainStatus = sourceOwner.status;
                    owner.hasChain = sourceOwner.chain.has_value();
                    owner.error = sourceOwner.error;
                    owner.primitiveChainStatus = sourceOwner.primitiveStatus;
                    owner.primitiveSerializedStatus =
                        sourceOwner.primitiveStatus ==
                                NifCollisionChainStatus::serializedReady &&
                            sourceOwner.primitiveChain.has_value() ?
                        CollisionAuthoringPrimitiveStatus::serializedReady :
                        CollisionAuthoringPrimitiveStatus::ownerNotReady;
                    owner.hasPrimitiveChain =
                        sourceOwner.primitiveChain.has_value();
                    owner.primitiveError = sourceOwner.primitiveError;
                    if (sourceOwner.primitiveChain) {
                        owner.primitiveSemanticBlockers =
                            sourceOwner.primitiveChain->semanticBlockers;
                        owner.primitiveKind = std::visit(
                            [](const auto& shape) {
                                using Shape = std::decay_t<decltype(shape)>;
                                if constexpr (std::is_same_v<Shape, NifBoxShapeRecord>)
                                    return NifPrimitiveShapeKind::box;
                                else if constexpr (std::is_same_v<Shape, NifSphereShapeRecord>)
                                    return NifPrimitiveShapeKind::sphere;
                                else if constexpr (std::is_same_v<Shape, NifCapsuleShapeRecord>)
                                    return NifPrimitiveShapeKind::capsule;
                                else
                                    return NifPrimitiveShapeKind::convexVertices;
                            },
                            sourceOwner.primitiveChain->shape);
                    }
                    if (sourceOwner.chain) {
                        owner.semanticBlockers =
                            sourceOwner.chain->semanticBlockers;
                    }
                    const auto combined = Bits(asset.semanticBlockers) |
                        Bits(owner.semanticBlockers);
                    asset.semanticBlockers =
                        static_cast<NifCollisionSemanticBlocker>(combined);
                    const auto primitiveCombined =
                        static_cast<std::uint32_t>(
                            asset.primitiveSemanticBlockers) |
                        static_cast<std::uint32_t>(
                            owner.primitiveSemanticBlockers);
                    asset.primitiveSemanticBlockers =
                        static_cast<NifPrimitiveSemanticBlocker>(
                            primitiveCombined);
                    if (!AddStringCapacity(
                            budget, result.storage_, owner.error.capacity())) {
                        return Failure(
                            CollisionAuthoringInventoryStatus::resourceLimit,
                            assetIndex,
                            0u,
                            0u,
                            "collision authoring owner errors exceed byte limit");
                    }
                    if (!AddStringCapacity(
                            budget, result.storage_, owner.primitiveError.capacity())) {
                        return Failure(
                            CollisionAuthoringInventoryStatus::resourceLimit,
                            assetIndex,
                            0u,
                            0u,
                            "collision authoring primitive owner errors exceed byte limit");
                    }
                    asset.owners.push_back(std::move(owner));
                }

                if (!AddPrimitiveAssetCounter(
                        result.counters_, asset.primitiveSerializedStatus)) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        assetIndex,
                        0u,
                        0u,
                        "collision authoring primitive asset counter overflows");
                }
                if (source.collisionOwners.size() == 1u &&
                    asset.owners.front().primitiveKind) {
                    asset.soleOwnerPrimitiveKind =
                        asset.owners.front().primitiveKind;
                }
                if (!AddPrimitiveKindCounter(
                        result.counters_.assetsPrimitiveBox,
                        result.counters_.assetsPrimitiveSphere,
                        result.counters_.assetsPrimitiveCapsule,
                        result.counters_.assetsPrimitiveConvexVertices,
                        asset.soleOwnerPrimitiveKind)) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        assetIndex,
                        0u,
                        0u,
                        "collision authoring primitive asset kind counter overflows");
                }

                if (source.status != NifCollisionAssetStatus::decoded) {
                    asset.localGeometryStatus =
                        CollisionAuthoringLocalGeometryStatus::catalogUnavailable;
                    asset.decoderStatus =
                        NifCompressedMeshGeometryStatus::invalidInput;
                    asset.localGeometryError = source.error;
                    ++result.counters_.assetsCatalogUnavailable;
                } else if (source.collisionOwners.empty()) {
                    asset.localGeometryStatus =
                        CollisionAuthoringLocalGeometryStatus::zeroCollisionOwners;
                    asset.decoderStatus =
                        NifCompressedMeshGeometryStatus::invalidInput;
                    asset.localGeometryError =
                        "decoded collision asset has zero collision owners";
                    ++result.counters_.assetsZeroOwners;
                } else if (source.collisionOwners.size() != 1u) {
                    asset.localGeometryStatus =
                        CollisionAuthoringLocalGeometryStatus::multipleCollisionOwners;
                    asset.decoderStatus =
                        NifCompressedMeshGeometryStatus::invalidInput;
                    asset.localGeometryError =
                        "decoded collision asset has multiple collision owners";
                    ++result.counters_.assetsMultipleOwners;
                } else {
                    const auto& owner = source.collisionOwners.front();
                    asset.soleOwnerBlockIndex = owner.ownerBlockIndex;
                    asset.soleOwnerChainStatus = owner.status;
                    if (owner.status != NifCollisionChainStatus::serializedReady ||
                        !owner.chain) {
                        asset.localGeometryStatus =
                            CollisionAuthoringLocalGeometryStatus::ownerNotReady;
                        asset.decoderStatus =
                            NifCompressedMeshGeometryStatus::invalidInput;
                        asset.localGeometryError = owner.error.empty() ?
                            "sole collision owner lacks a serialized-ready chain" :
                            owner.error;
                        ++result.counters_.assetsOwnerNotReady;
                    } else if (!localGeometryDemanded[assetIndex]) {
                        asset.localGeometryStatus =
                            CollisionAuthoringLocalGeometryStatus::notDemanded;
                        if (!Increment(
                                result.counters_.assetsGeometryDecodeSkippedNotDemanded)) {
                            return Failure(
                                CollisionAuthoringInventoryStatus::invalidInput,
                                assetIndex,
                                0u,
                                0u,
                                "collision authoring skipped-geometry counter overflows");
                        }
                    } else {
                        if (!Increment(
                                result.counters_.assetsGeometryDecodeAttempted)) {
                            return Failure(
                                CollisionAuthoringInventoryStatus::invalidInput,
                                assetIndex,
                                0u,
                                0u,
                                "collision authoring geometry attempt counter overflows");
                        }
                        std::size_t inputElements{};
                        std::size_t inputBytes{};
                        if (!MeasureInputWork(
                                owner.chain->compressedMeshData,
                                inputElements,
                                inputBytes)) {
                            return Failure(
                                CollisionAuthoringInventoryStatus::resourceLimit,
                                assetIndex,
                                0u,
                                0u,
                                "CMSD input work accounting overflowed");
                        } else if (inputElements > limits.maximumInputElements ||
                                   inputBytes > limits.maximumInputBytes) {
                            return Failure(
                                CollisionAuthoringInventoryStatus::resourceLimit,
                                assetIndex,
                                0u,
                                0u,
                                "aggregate CMSD input work exceeds inventory limit");
                        } else {
                            std::size_t totalElements{};
                            std::size_t totalBytes{};
                            std::size_t requestedTotalElements{};
                            std::size_t requestedTotalBytes{};
                            if (!AddChecked(
                                    result.counters_.inputElements,
                                    inputElements,
                                    totalElements) ||
                                !AddChecked(
                                    result.counters_.inputBytes,
                                    inputBytes,
                                    totalBytes) ||
                                !AddChecked(
                                    result.counters_.requestedInputElements,
                                    inputElements,
                                    requestedTotalElements) ||
                                !AddChecked(
                                    result.counters_.requestedInputBytes,
                                    inputBytes,
                                    requestedTotalBytes) ||
                                totalElements > limits.maximumInputElements ||
                                totalBytes > limits.maximumInputBytes) {
                                return Failure(
                                    CollisionAuthoringInventoryStatus::resourceLimit,
                                    assetIndex,
                                    0u,
                                    0u,
                                    "aggregate CMSD input work exceeds inventory limit");
                            } else {
                                NifCompressedMeshGeometryLimits decoderLimits;
                                decoderLimits.maximumTriangles =
                                    std::min(
                                        limits.maximumTriangles -
                                            result.counters_.triangles,
                                        kMaximumNifCompressedMeshGeometryTriangles);
                                decoderLimits.maximumRetainedBytes =
                                    std::min(
                                        std::min(
                                            limits.maximumRetainedBytes,
                                            budget.Remaining()),
                                        kMaximumNifCompressedMeshGeometryBytes);
                                decoderLimits.maximumInputElements =
                                    limits.maximumInputElements -
                                        result.counters_.inputElements;
                                decoderLimits.maximumInputBytes =
                                    limits.maximumInputBytes -
                                        result.counters_.inputBytes;
                                auto decoded =
                                    DecodeNifCompressedMeshLocalGeometry(
                                        owner.chain->compressedMeshData,
                                        static_cast<std::uint64_t>(assetIndex) + 1u,
                                        decoderLimits);
                                // Account the measured input before examining
                                // the decoder result. The decoder limit above
                                // is the aggregate budget remaining before
                                // this asset, so the current asset cannot
                                // bypass the caller's narrowed input cap.
                                result.counters_.inputElements = totalElements;
                                result.counters_.inputBytes = totalBytes;
                                result.counters_.requestedInputElements =
                                    requestedTotalElements;
                                result.counters_.requestedInputBytes =
                                    requestedTotalBytes;
                                asset.decoderStatus = decoded.status;
                                asset.localGeometryStatus = MapStatus(decoded.status);
                                asset.localGeometryError = decoded.error;
                                if (decoded.status ==
                                    NifCompressedMeshGeometryStatus::resourceLimit) {
                                    return Failure(
                                        CollisionAuthoringInventoryStatus::resourceLimit,
                                        assetIndex,
                                        0u,
                                        0u,
                                        decoded.error.empty() ?
                                            "CMSD geometry exceeds inventory limit" :
                                            decoded.error);
                                }
                                if (decoded.status ==
                                    NifCompressedMeshGeometryStatus::allocationFailure) {
                                    return Failure(
                                        CollisionAuthoringInventoryStatus::allocationFailure,
                                        assetIndex,
                                        0u,
                                        0u,
                                        "CMSD geometry allocation failed");
                                }
                                if (decoded) {
                                    std::size_t triangleTotal{};
                                    if (!AddChecked(
                                            result.counters_.triangles,
                                            decoded.triangles.size(),
                                            triangleTotal) ||
                                        triangleTotal > limits.maximumTriangles) {
                                        asset.localGeometryStatus =
                                            CollisionAuthoringLocalGeometryStatus::resourceLimit;
                                        asset.decoderStatus =
                                            NifCompressedMeshGeometryStatus::resourceLimit;
                                        asset.localGeometryError =
                                            "aggregate CMSD triangle count exceeds inventory limit";
                                        return Failure(
                                            CollisionAuthoringInventoryStatus::resourceLimit,
                                            assetIndex,
                                            0u,
                                            0u,
                                            asset.localGeometryError);
                                    } else {
                                        result.counters_.triangles = triangleTotal;
                                        asset.triangles = std::move(decoded.triangles);
                                        if (!AddCapacity(
                                                budget,
                                                result.storage_.triangleBytes,
                                                asset.triangles.capacity(),
                                                sizeof(CollisionTriangle))) {
                                            return Failure(
                                                CollisionAuthoringInventoryStatus::resourceLimit,
                                                assetIndex,
                                                0u,
                                                0u,
                                                "collision authoring triangles exceed byte limit");
                                        }
                                        ++result.counters_.assetsReady;
                                    }
                                } else {
                                    ++result.counters_.assetsGeometryFailed;
                                    switch (decoded.status) {
                                    case NifCompressedMeshGeometryStatus::unsupportedTransform:
                                        ++result.counters_.assetsUnsupportedTransforms;
                                        break;
                                    case NifCompressedMeshGeometryStatus::unsupportedReference:
                                        ++result.counters_.assetsUnsupportedReferences;
                                        break;
                                    case NifCompressedMeshGeometryStatus::malformedInput:
                                        ++result.counters_.assetsMalformedGeometry;
                                        break;
                                    case NifCompressedMeshGeometryStatus::invalidIndex:
                                        ++result.counters_.assetsInvalidGeometryIndices;
                                        break;
                                    case NifCompressedMeshGeometryStatus::nonFiniteCoordinate:
                                        ++result.counters_.assetsNonFiniteGeometry;
                                        break;
                                    case NifCompressedMeshGeometryStatus::degenerateTriangle:
                                        ++result.counters_.assetsDegenerateGeometry;
                                        break;
                                    case NifCompressedMeshGeometryStatus::arithmeticOverflow:
                                        ++result.counters_.assetsGeometryArithmeticOverflows;
                                        break;
                                    default:
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                if (!AddStringCapacity(
                        budget, result.storage_,
                        asset.localGeometryError.capacity())) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::resourceLimit,
                        assetIndex,
                        0u,
                        0u,
                        "collision authoring local geometry errors exceed byte limit");
                }
                result.assets_.push_back(std::move(asset));
            }

            for (std::size_t cellIndex = 0u;
                 cellIndex < cellCount; ++cellIndex) {
                const auto sourceCell = physicalReferences.CellAt(cellIndex);
                if (!sourceCell) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::invalidInput,
                        0u,
                        cellIndex,
                        0u,
                        "physical reference cell changed during inventory build");
                }
                CollisionAuthoringCell cell;
                cell.cell = sourceCell->cell;
                cell.worldspace = sourceCell->worldspace;
                cell.coordinates = sourceCell->coordinates;
                cell.cellFlags = sourceCell->cellFlags;
                cell.rawBlockers = sourceCell->rawBlockers;
                cell.effectiveBlockers = sourceCell->blockers;
                if (result.references_.size() >
                    static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::resourceLimit,
                        0u,
                        cellIndex,
                        result.references_.size(),
                        "collision authoring reference offset exceeds compact capacity");
                }
                cell.firstReference = static_cast<std::uint32_t>(
                    result.references_.size());
                if (cell.effectiveBlockers != PhysicalReferenceBlocker::none) {
                    ++result.counters_.blockedCells;
                }
                for (std::size_t rowIndex = 0u;
                     rowIndex < sourceCell->directReferences.size(); ++rowIndex) {
                    const auto& row = sourceCell->directReferences[rowIndex];
                    CollisionAuthoringReference reference;
                    reference.reference = row.reference;
                    reference.base = row.base;
                    reference.kind = row.kind;
                    reference.childGroupType = row.childGroupType;
                    reference.hasEnableParent = row.hasEnableParent;
                    reference.initiallyDisabled = row.initiallyDisabled;
                    reference.rawBlockers = sourceCell->rawBlockers;
                    reference.effectiveBlockers = sourceCell->blockers;
                    reference.membership = ClassifyMembership(
                        row, sourceCell->blockers);
                    switch (reference.membership) {
                    case CollisionAuthoringMembershipStatus::directCellCandidate:
                        ++result.counters_.directCellCandidates;
                        break;
                    case CollisionAuthoringMembershipStatus::blockedCell:
                        break;
                    case CollisionAuthoringMembershipStatus::unsupportedActorCollision:
                        ++result.counters_.unsupportedActors;
                        break;
                    case CollisionAuthoringMembershipStatus::persistentAttachmentUnknown:
                        ++result.counters_.persistentAttachmentsUnknown;
                        break;
                    case CollisionAuthoringMembershipStatus::visibleDistantAttachmentUnknown:
                        ++result.counters_.visibleDistantAttachmentsUnknown;
                        break;
                    case CollisionAuthoringMembershipStatus::unsupportedGroup:
                        ++result.counters_.unsupportedGroups;
                        break;
                    }
                    const auto binding = bindingByBase.find(row.base.value);
                    if (binding == bindingByBase.end()) {
                        ++result.counters_.referencesMissingAssetBinding;
                        reference.localGeometryDemanded = false;
                        reference.localGeometryStatus =
                            CollisionAuthoringLocalGeometryStatus::catalogUnavailable;
                        reference.primitiveSerializedStatus =
                            CollisionAuthoringPrimitiveStatus::catalogUnavailable;
                        if (!Increment(
                                result.counters_.referencesPrimitiveMissingAssetBinding)) {
                            return Failure(
                                CollisionAuthoringInventoryStatus::invalidInput,
                                0u,
                                cellIndex,
                                rowIndex,
                                "collision authoring primitive missing-binding counter overflows");
                        }
                    } else {
                        reference.assetIndex = binding->second;
                        reference.localGeometryStatus =
                            result.assets_[binding->second].localGeometryStatus;
                        reference.localGeometryDemanded =
                            reference.membership ==
                                CollisionAuthoringMembershipStatus::directCellCandidate ||
                            (limits.demandNormalizedDirectSlices &&
                                IsNormalizedDirectSliceCandidate(
                                    row, sourceCell->blockers));
                        if (reference.localGeometryDemanded &&
                            (!result.assets_[binding->second].localGeometryDemanded ||
                             reference.localGeometryStatus ==
                                 CollisionAuthoringLocalGeometryStatus::notDemanded)) {
                            return Failure(
                                CollisionAuthoringInventoryStatus::invalidInput,
                                binding->second,
                                cellIndex,
                                rowIndex,
                                "direct geometry demand is bound to undemanded local geometry");
                        }
                        reference.primitiveSerializedStatus =
                            result.assets_[binding->second].primitiveSerializedStatus;
                        if (!AddPrimitiveReferenceCounter(
                                result.counters_,
                                reference.primitiveSerializedStatus)) {
                            return Failure(
                                CollisionAuthoringInventoryStatus::invalidInput,
                                binding->second,
                                cellIndex,
                                rowIndex,
                                "collision authoring primitive reference counter overflows");
                        }
                        if (!AddPrimitiveKindCounter(
                                result.counters_.referencesPrimitiveBox,
                                result.counters_.referencesPrimitiveSphere,
                                result.counters_.referencesPrimitiveCapsule,
                                result.counters_.referencesPrimitiveConvexVertices,
                                result.assets_[binding->second].soleOwnerPrimitiveKind)) {
                            return Failure(
                                CollisionAuthoringInventoryStatus::invalidInput,
                                binding->second,
                                cellIndex,
                                rowIndex,
                                "collision authoring primitive reference kind counter overflows");
                        }
                        if (IsUnavailable(reference.localGeometryStatus)) {
                            ++result.counters_.referencesUnavailableAsset;
                        } else if (IsAmbiguous(reference.localGeometryStatus)) {
                            ++result.counters_.referencesAmbiguousAsset;
                        }
                    }
                    result.references_.push_back(std::move(reference));
                    if (limits.retainPhysicalPlacementBits)
                        result.physicalPlacementBits_.push_back(PlacementBits(row));
                }
                const auto count = result.references_.size() -
                    static_cast<std::size_t>(cell.firstReference);
                if (count > (std::numeric_limits<std::uint32_t>::max)()) {
                    return Failure(
                        CollisionAuthoringInventoryStatus::resourceLimit,
                        0u,
                        cellIndex,
                        result.references_.size(),
                        "collision authoring cell reference count exceeds compact capacity");
                }
                cell.referenceCount = static_cast<std::uint32_t>(count);
                result.cells_.push_back(std::move(cell));
            }

            CollisionAuthoringInventoryStorage actualStorage;
            if (!MeasureActualStorage(
                    result.assets_, result.cells_, result.references_,
                    result.physicalPlacementBits_,
                    actualStorage) ||
                actualStorage.estimatedOwnedBytes > limits.maximumRetainedBytes) {
                return Failure(
                    CollisionAuthoringInventoryStatus::resourceLimit,
                    0u,
                    0u,
                    0u,
                    "collision authoring actual retained capacity exceeds byte limit");
            }
            result.storage_ = actualStorage;
            return CollisionAuthoringInventoryResult{
                CollisionAuthoringInventoryStatus::ready,
                std::move(result),
                0u,
                0u,
                0u,
                {},
            };
        } catch (const std::bad_alloc&) {
            return Failure(
                CollisionAuthoringInventoryStatus::allocationFailure,
                0u,
                0u,
                0u,
                "collision authoring inventory allocation failed");
        }
    }
}
