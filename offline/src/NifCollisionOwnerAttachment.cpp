#include "ogc/NifCollisionOwnerAttachment.h"

#include "ogc/GrassSettings.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <bit>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kNoIndex =
            (std::numeric_limits<std::size_t>::max)();

        [[nodiscard]] bool AddChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (right > (std::numeric_limits<std::size_t>::max)() - left)
                return false;
            result = left + right;
            return true;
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

        [[nodiscard]] bool ValidLimits(
            const NifCollisionOwnerAttachmentLimits& limits) noexcept
        {
            return limits.maximumPathElements != 0u &&
                limits.maximumAssets != 0u &&
                limits.maximumAssets <=
                    kMaximumNifCollisionOwnerAttachmentAssets &&
                limits.maximumPathElements <=
                    kMaximumNifCollisionOwnerAttachmentPathElements &&
                limits.maximumTriangles <=
                    kMaximumNifCollisionOwnerAttachmentTriangles &&
                limits.maximumRetainedBytes <=
                    kMaximumNifCollisionOwnerAttachmentRetainedBytes;
        }

        void Fail(
            NifCollisionOwnerAttachmentResult& result,
            NifCollisionOwnerAttachmentStatus status,
            const char* error)
        {
            result.status = status;
            std::vector<NifCollisionOwnerPathElement>{}.swap(
                result.rootToOwnerPath);
            std::vector<CollisionTriangle>{}.swap(result.triangles);
            std::string{}.swap(result.geometryDigest);
            result.storage = {};
            result.error = error;
            result.storage.stringBytes = result.error.capacity();
            result.storage.estimatedOwnedBytes = result.storage.stringBytes;
        }

        struct DTransform
        {
            std::array<double, 3> translation{};
            std::array<double, 9> rotation{
                1.0, 0.0, 0.0,
                0.0, 1.0, 0.0,
                0.0, 0.0, 1.0 };
            double scale{ 1.0 };
        };

        [[nodiscard]] bool FiniteTransform(
            const NifSceneTransform& transform) noexcept
        {
            if (!std::isfinite(transform.scale) || transform.scale == 0.0F)
                return false;
            for (const auto value : transform.translation) {
                if (!std::isfinite(value)) return false;
            }
            for (const auto value : transform.rotation) {
                if (!std::isfinite(value)) return false;
            }
            return true;
        }

        [[nodiscard]] bool FiniteTransform(const DTransform& transform) noexcept
        {
            if (!std::isfinite(transform.scale)) return false;
            for (const auto value : transform.translation) {
                if (!std::isfinite(value)) return false;
            }
            for (const auto value : transform.rotation) {
                if (!std::isfinite(value)) return false;
            }
            return true;
        }

        [[nodiscard]] DTransform Compose(
            const DTransform& parent,
            const NifSceneTransform& local) noexcept
        {
            DTransform result;
            result.scale = parent.scale * static_cast<double>(local.scale);
            for (std::size_t row = 0u; row < 3u; ++row) {
                double translated = parent.translation[row];
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    translated += parent.scale *
                        parent.rotation[row * 3u + axis] *
                        static_cast<double>(local.translation[axis]);
                }
                result.translation[row] = translated;
                for (std::size_t column = 0u; column < 3u; ++column) {
                    double value = 0.0;
                    for (std::size_t axis = 0u; axis < 3u; ++axis) {
                        value += parent.rotation[row * 3u + axis] *
                            static_cast<double>(local.rotation[axis * 3u + column]);
                    }
                    result.rotation[row * 3u + column] = value;
                }
            }
            return result;
        }

        enum class EvaluationStatus : std::uint8_t
        {
            ready,
            nonFinite,
            floatRange,
        };

        [[nodiscard]] EvaluationStatus Evaluate(
            const DTransform& transform,
            const CollisionVec3& source,
            CollisionVec3& destination,
            std::size_t& coordinateIndex) noexcept
        {
            constexpr double floatMaximum =
                static_cast<double>((std::numeric_limits<float>::max)());
            for (std::size_t row = 0u; row < 3u; ++row) {
                double value = transform.translation[row];
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    value += transform.scale *
                        transform.rotation[row * 3u + axis] *
                        static_cast<double>(source[axis]);
                }
                coordinateIndex = row;
                if (!std::isfinite(value)) return EvaluationStatus::nonFinite;
                if (value > floatMaximum || value < -floatMaximum) {
                    return EvaluationStatus::floatRange;
                }
                const auto converted = static_cast<float>(value);
                if (!std::isfinite(converted))
                    return EvaluationStatus::floatRange;
                destination[row] = converted;
            }
            return EvaluationStatus::ready;
        }

        [[nodiscard]] CollisionAabb Bounds(
            const std::array<CollisionVec3, 3>& vertices) noexcept
        {
            CollisionAabb result;
            result.minimum = vertices[0];
            result.maximum = vertices[0];
            for (std::size_t vertex = 1u; vertex < vertices.size(); ++vertex) {
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    result.minimum[axis] = std::min(
                        result.minimum[axis], vertices[vertex][axis]);
                    result.maximum[axis] = std::max(
                        result.maximum[axis], vertices[vertex][axis]);
                }
            }
            return result;
        }

        [[nodiscard]] NifCollisionOwnerAttachmentStatus MapGeometryStatus(
            CollisionGeometryStatus status) noexcept
        {
            switch (status) {
            case CollisionGeometryStatus::nonFiniteCoordinate:
                return NifCollisionOwnerAttachmentStatus::nonFiniteInput;
            case CollisionGeometryStatus::degenerateTriangle:
                return NifCollisionOwnerAttachmentStatus::degenerateAfterFloatConversion;
            case CollisionGeometryStatus::arithmeticOverflow:
                return NifCollisionOwnerAttachmentStatus::arithmeticOverflow;
            case CollisionGeometryStatus::malformedBounds:
                return NifCollisionOwnerAttachmentStatus::invalidInput;
            case CollisionGeometryStatus::ready:
            case CollisionGeometryStatus::unsupportedRepresentation:
                return NifCollisionOwnerAttachmentStatus::invalidInput;
            }
            return NifCollisionOwnerAttachmentStatus::invalidInput;
        }

        [[nodiscard]] bool AddStorage(
            NifCollisionOwnerAttachmentStorage& storage,
            std::size_t pathBytes,
            std::size_t triangleBytes,
            std::size_t stringBytes) noexcept
        {
            std::size_t total{};
            if (!AddChecked(pathBytes, triangleBytes, total) ||
                !AddChecked(total, stringBytes, total)) return false;
            storage.pathBytes = pathBytes;
            storage.triangleBytes = triangleBytes;
            storage.stringBytes = stringBytes;
            storage.estimatedOwnedBytes = total;
            return true;
        }

    }

    NifCollisionOwnerAttachmentResult AttachNifCollisionOwnerSpace(
        const NifCollisionAssetEntry& asset,
        std::span<const CollisionTriangle> localTriangles,
        const NifCollisionOwnerAttachmentLimits& limits)
    {
        NifCollisionOwnerAttachmentResult result;
        try {
            if (!ValidLimits(limits)) {
                Fail(result, NifCollisionOwnerAttachmentStatus::resourceLimit,
                    "owner attachment limit is zero or exceeds hard policy");
                return result;
            }
            if (asset.status != NifCollisionAssetStatus::decoded) {
                Fail(result,
                    NifCollisionOwnerAttachmentStatus::catalogUnavailable,
                    "collision asset is not catalog-decoded");
                return result;
            }
            std::uint32_t ownerBlockers = 0u;
            for (const auto& candidate : asset.collisionOwners) {
                if (candidate.chain) {
                    ownerBlockers |= static_cast<std::uint32_t>(
                        candidate.chain->semanticBlockers);
                }
            }
            result.semanticBlockers = static_cast<NifCollisionSemanticBlocker>(
                ownerBlockers);
            if (asset.collisionOwners.empty()) {
                Fail(result,
                    NifCollisionOwnerAttachmentStatus::zeroCollisionOwners,
                    "decoded collision asset has zero collision owners");
                return result;
            }
            if (asset.collisionOwners.size() != 1u) {
                Fail(result,
                    NifCollisionOwnerAttachmentStatus::multipleCollisionOwners,
                    "decoded collision asset has multiple collision owners");
                return result;
            }
            const auto& owner = asset.collisionOwners.front();
            result.ownerBlockIndex = owner.ownerBlockIndex;
            result.chainStatus = owner.status;
            result.pathStatus = owner.pathStatus;
            if (owner.chain) {
                result.semanticBlockers = owner.chain->semanticBlockers;
            }
            if (owner.status != NifCollisionChainStatus::serializedReady ||
                !owner.chain) {
                Fail(result, NifCollisionOwnerAttachmentStatus::ownerNotReady,
                    "sole owner lacks a serialized-ready collision chain");
                return result;
            }
            result.serializedCollisionLayer =
                owner.chain->rigidBody.collisionFilter.layer;
            if (owner.chain->ownerBlockIndex != owner.ownerBlockIndex) {
                Fail(result, NifCollisionOwnerAttachmentStatus::ownerMismatch,
                    "serialized chain owner identity does not match catalog owner");
                return result;
            }
            if (owner.pathStatus != NifCollisionOwnerPathStatus::complete ||
                owner.rootToOwnerPath.empty() ||
                owner.rootToOwnerPath.back().blockIndex != owner.ownerBlockIndex) {
                Fail(result, NifCollisionOwnerAttachmentStatus::malformedPath,
                    owner.pathError.empty() ?
                        "catalog owner path is not complete" :
                        owner.pathError.c_str());
                return result;
            }
            if (owner.rootToOwnerPath.size() > limits.maximumPathElements) {
                Fail(result, NifCollisionOwnerAttachmentStatus::resourceLimit,
                    "owner path exceeds the configured element limit");
                return result;
            }
            for (std::size_t index = 0u;
                 index < owner.rootToOwnerPath.size(); ++index) {
                const auto& element = owner.rootToOwnerPath[index];
                if (index == 0u) {
                    if (element.parentBlockIndex != kNifNoReference) {
                        result.failingPathElement = index;
                        Fail(result,
                            NifCollisionOwnerAttachmentStatus::malformedPath,
                            "owner path root has a parent");
                        return result;
                    }
                } else if (element.parentBlockIndex !=
                           owner.rootToOwnerPath[index - 1u].blockIndex) {
                    result.failingPathElement = index;
                    Fail(result,
                        NifCollisionOwnerAttachmentStatus::malformedPath,
                        "owner path parent relation is not contiguous");
                    return result;
                }
                for (std::size_t prior = 0u; prior < index; ++prior) {
                    if (owner.rootToOwnerPath[prior].blockIndex ==
                        element.blockIndex) {
                        result.failingPathElement = index;
                        Fail(result,
                            NifCollisionOwnerAttachmentStatus::malformedPath,
                            "owner path repeats a block");
                        return result;
                    }
                }
            }
            for (std::size_t index = 0u;
                 index < owner.rootToOwnerPath.size(); ++index) {
                if (!FiniteTransform(owner.rootToOwnerPath[index].transform)) {
                    result.failingPathElement = index;
                    Fail(result, NifCollisionOwnerAttachmentStatus::malformedPath,
                        "catalog owner path contains a non-finite or zero-scale transform");
                    return result;
                }
            }
            if (localTriangles.empty()) {
                Fail(result, NifCollisionOwnerAttachmentStatus::emptyGeometry,
                    "owner collision geometry is empty");
                return result;
            }
            if (localTriangles.size() > limits.maximumTriangles) {
                Fail(result, NifCollisionOwnerAttachmentStatus::resourceLimit,
                    "owner collision geometry exceeds the triangle limit");
                return result;
            }
            std::size_t pathBytes{};
            std::size_t triangleBytes{};
            if (!MultiplyChecked(
                    owner.rootToOwnerPath.size(),
                    sizeof(NifCollisionOwnerPathElement), pathBytes) ||
                !MultiplyChecked(
                    localTriangles.size(), sizeof(CollisionTriangle),
                    triangleBytes)) {
                Fail(result, NifCollisionOwnerAttachmentStatus::arithmeticOverflow,
                    "owner attachment storage arithmetic overflowed");
                return result;
            }
            std::size_t requestedBytes{};
            if (!AddChecked(pathBytes, triangleBytes, requestedBytes) ||
                requestedBytes > limits.maximumRetainedBytes) {
                Fail(result, NifCollisionOwnerAttachmentStatus::resourceLimit,
                    "owner attachment exceeds the retained-byte limit");
                return result;
            }
            DTransform composed;
            for (const auto& element : owner.rootToOwnerPath) {
                composed = Compose(composed, element.transform);
                if (!FiniteTransform(composed)) {
                    Fail(result,
                        NifCollisionOwnerAttachmentStatus::nonFiniteOutput,
                        "owner transform composition is non-finite");
                    return result;
                }
            }
            result.composedTransform.translation = composed.translation;
            result.composedTransform.rotation = composed.rotation;
            result.composedTransform.scale = composed.scale;
            result.rootToOwnerPath.reserve(owner.rootToOwnerPath.size());
            result.rootToOwnerPath = owner.rootToOwnerPath;
            result.triangles.reserve(localTriangles.size());
            if (!MultiplyChecked(
                    result.rootToOwnerPath.capacity(),
                    sizeof(NifCollisionOwnerPathElement), pathBytes) ||
                !MultiplyChecked(
                    result.triangles.capacity(), sizeof(CollisionTriangle),
                    triangleBytes) ||
                !AddStorage(
                    result.storage, pathBytes, triangleBytes,
                    result.geometryDigest.capacity()) ||
                result.storage.estimatedOwnedBytes > limits.maximumRetainedBytes) {
                Fail(result, NifCollisionOwnerAttachmentStatus::resourceLimit,
                    "owner attachment retained capacity exceeds the byte limit");
                return result;
            }
            for (std::size_t triangleIndex = 0u;
                 triangleIndex < localTriangles.size(); ++triangleIndex) {
                const auto& source = localTriangles[triangleIndex];
                const auto sourceValidation = ValidateCollisionTriangle(source);
                if (!sourceValidation) {
                    result.failingTriangle = triangleIndex;
                    result.failingCoordinate = sourceValidation.coordinateIndex;
                    Fail(result, MapGeometryStatus(sourceValidation.status),
                        sourceValidation.error.empty() ?
                            "local collision triangle is invalid" :
                            sourceValidation.error.c_str());
                    return result;
                }
                CollisionTriangle transformed;
                transformed.key = source.key;
                for (std::size_t vertex = 0u; vertex < 3u; ++vertex) {
                    std::size_t coordinate{};
                    const auto evaluation = Evaluate(
                            composed, source.vertices[vertex],
                            transformed.vertices[vertex], coordinate);
                    if (evaluation != EvaluationStatus::ready) {
                        result.failingTriangle = triangleIndex;
                        result.failingCoordinate = vertex * 3u + coordinate;
                        Fail(result,
                            evaluation == EvaluationStatus::nonFinite ?
                                NifCollisionOwnerAttachmentStatus::nonFiniteOutput :
                                NifCollisionOwnerAttachmentStatus::floatRangeOverflow,
                            "owner-space coordinate cannot be represented as finite binary32");
                        return result;
                    }
                }
                transformed.bounds = Bounds(transformed.vertices);
                const auto validation = ValidateCollisionTriangle(transformed);
                if (!validation) {
                    result.failingTriangle = triangleIndex;
                    result.failingCoordinate = validation.coordinateIndex;
                    Fail(result, MapGeometryStatus(validation.status),
                        "owner-space triangle is invalid after binary32 conversion");
                    return result;
                }
                result.triangles.push_back(std::move(transformed));
            }
            result.geometryDigest = ComputeNifCollisionOwnerGeometryDigest(
                result.triangles);
            if (result.geometryDigest.empty()) {
                Fail(result, NifCollisionOwnerAttachmentStatus::allocationFailure,
                    "owner-space geometry digest allocation failed");
                return result;
            }
            std::size_t digestBytes{};
            if (!AddChecked(
                    result.storage.stringBytes,
                    result.geometryDigest.capacity(), digestBytes) ||
                !AddChecked(
                    result.storage.estimatedOwnedBytes,
                    result.geometryDigest.capacity(),
                    result.storage.estimatedOwnedBytes) ||
                result.storage.estimatedOwnedBytes > limits.maximumRetainedBytes) {
                Fail(result, NifCollisionOwnerAttachmentStatus::resourceLimit,
                    "owner-space geometry digest exceeds the retained-byte limit");
                return result;
            }
            result.storage.stringBytes = digestBytes;
            result.status =
                NifCollisionOwnerAttachmentStatus::normalizedOwnerSpaceReady;
            return result;
        } catch (const std::bad_alloc&) {
            NifCollisionOwnerAttachmentResult failure;
            failure.status = NifCollisionOwnerAttachmentStatus::allocationFailure;
            return failure;
        } catch (const std::length_error&) {
            NifCollisionOwnerAttachmentResult failure;
            failure.status = NifCollisionOwnerAttachmentStatus::allocationFailure;
            return failure;
        }
    }

    std::string ComputeNifCollisionOwnerGeometryDigest(
        std::span<const CollisionTriangle> triangles,
        std::size_t maximumBytes)
    {
        try {
            // Two uint64 keys (four uint32 fields) plus nine vertex fields.
            constexpr std::size_t fieldsPerTriangle = 13u;
            std::size_t fieldCount{};
            if (!MultiplyChecked(
                    triangles.size(), fieldsPerTriangle, fieldCount)) {
                return {};
            }
            std::size_t byteCount{};
            if (!MultiplyChecked(fieldCount, sizeof(std::uint32_t), byteCount)) {
                return {};
            }
            if (byteCount > kMaximumNifCollisionOwnerAttachmentRetainedBytes ||
                byteCount > maximumBytes) {
                return {};
            }
            std::vector<std::byte> bytes;
            bytes.reserve(byteCount);
            auto append32 = [&bytes](std::uint32_t value) {
                for (std::size_t index = 0u; index < sizeof(value); ++index) {
                    bytes.push_back(static_cast<std::byte>(
                        (value >> (index * 8u)) & 0xFFu));
                }
            };
            auto append64 = [&append32](std::uint64_t value) {
                append32(static_cast<std::uint32_t>(value & 0xFFFFFFFFu));
                append32(static_cast<std::uint32_t>(value >> 32u));
            };
            for (const auto& triangle : triangles) {
                append64(triangle.key.body);
                append64(triangle.key.triangle);
                for (const auto& vertex : triangle.vertices) {
                    for (const auto coordinate : vertex) {
                        append32(std::bit_cast<std::uint32_t>(coordinate));
                    }
                }
            }
            return ComputeSha256(bytes);
        } catch (const std::bad_alloc&) {
            return {};
        } catch (const std::length_error&) {
            return {};
        }
    }

    std::span<const NifCollisionOwnerAttachmentEntry>
        NifCollisionOwnerAttachmentIndex::Entries() const noexcept
    {
        return entries_;
    }

    const NifCollisionOwnerAttachmentEntry*
        NifCollisionOwnerAttachmentIndex::Entry(std::size_t index) const noexcept
    {
        return index < entries_.size() ? &entries_[index] : nullptr;
    }

    const NifCollisionOwnerAttachmentProvenance*
        NifCollisionOwnerAttachmentIndex::Provenance(
            std::size_t index) const noexcept
    {
        return index < provenances_.size() ? &provenances_[index] : nullptr;
    }

    std::span<const NifCollisionOwnerAttachmentProvenance>
        NifCollisionOwnerAttachmentIndex::Provenances() const noexcept
    {
        return provenances_;
    }

    const NifCollisionOwnerAttachmentCounters&
        NifCollisionOwnerAttachmentIndex::Counters() const noexcept
    {
        return counters_;
    }

    const NifCollisionOwnerAttachmentIndexStorage&
        NifCollisionOwnerAttachmentIndex::Storage() const noexcept
    {
        return storage_;
    }

    NifCollisionOwnerAttachmentIndexResult
        BuildNifCollisionOwnerAttachmentIndex(
            const CollisionAuthoringInventory& inventory,
            const NifCollisionAssetCatalog& catalog,
            const NifCollisionOwnerAttachmentLimits& limits)
    {
        try {
            NifCollisionOwnerAttachmentIndexResult result;
            if (!ValidLimits(limits)) {
                result.status = NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                result.error = "owner attachment limit is zero or exceeds hard policy";
                return result;
            }
            if (inventory.Assets().size() != catalog.Assets().size()) {
                result.status = NifCollisionOwnerAttachmentIndexStatus::invalidInput;
                result.error = "local inventory and catalog asset counts differ";
                return result;
            }
            if (catalog.Assets().size() > limits.maximumAssets) {
                result.status = NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                result.error = "owner attachment asset count exceeds policy";
                return result;
            }
            std::size_t requestedEntryBytes{};
            if (!MultiplyChecked(
                    catalog.Assets().size(),
                    sizeof(NifCollisionOwnerAttachmentEntry),
                    requestedEntryBytes) ||
                requestedEntryBytes > limits.maximumRetainedBytes) {
                result.status = NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                result.error = "owner attachment entry storage exceeds policy";
                return result;
            }
            NifCollisionOwnerAttachmentIndex index;
            index.entries_.reserve(catalog.Assets().size());
            std::size_t entryBytes{};
            if (!MultiplyChecked(
                    index.entries_.capacity(),
                    sizeof(NifCollisionOwnerAttachmentEntry), entryBytes) ||
                entryBytes > limits.maximumRetainedBytes) {
                result.status = NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                result.error = "owner attachment entry storage exceeds policy";
                return result;
            }
            index.storage_.entryBytes = entryBytes;
            std::size_t used = entryBytes;
            if (limits.retainAssetContentProvenance) {
                index.provenances_.reserve(catalog.Assets().size());
                if (!MultiplyChecked(
                        index.provenances_.capacity(),
                        sizeof(NifCollisionOwnerAttachmentProvenance),
                        index.storage_.provenanceBytes) ||
                    !AddChecked(
                        used, index.storage_.provenanceBytes, used) ||
                    used > limits.maximumRetainedBytes) {
                    result.status =
                        NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                    result.error =
                        "owner attachment provenance storage exceeds policy";
                    return result;
                }
            }
            std::size_t triangleTotal = 0u;
            for (std::size_t assetIndex = 0u;
                 assetIndex < catalog.Assets().size(); ++assetIndex) {
                const auto* inventoryAsset = inventory.Asset(assetIndex);
                const auto* catalogAsset = catalog.Asset(assetIndex);
                if (inventoryAsset == nullptr || catalogAsset == nullptr ||
                    inventoryAsset->assetIndex != assetIndex) {
                    result.status = NifCollisionOwnerAttachmentIndexStatus::invalidInput;
                    result.assetIndex = assetIndex;
                    result.error = "owner attachment asset relation is inconsistent";
                    return result;
                }
                if (inventoryAsset->normalizedModelPath !=
                        catalogAsset->normalizedModelPath ||
                    inventoryAsset->catalogStatus != catalogAsset->status ||
                    inventoryAsset->assetBytes != catalogAsset->assetBytes ||
                    inventoryAsset->assetSha256 != catalogAsset->assetSha256) {
                    result.status = NifCollisionOwnerAttachmentIndexStatus::invalidInput;
                    result.assetIndex = assetIndex;
                    result.error = "owner attachment asset identity differs from catalog";
                    return result;
                }
                NifCollisionOwnerAttachmentEntry entry;
                entry.assetIndex = assetIndex;
                NifCollisionOwnerAttachmentProvenance provenance;
                entry.localGeometryStatus = inventoryAsset->localGeometryStatus;
                if (limits.retainAssetContentProvenance) {
                    provenance.assetBytes = inventoryAsset->assetBytes;
                    provenance.catalogStatus = inventoryAsset->catalogStatus;
                    provenance.hasAssetSha256 = ParseSha256(
                        inventoryAsset->assetSha256, provenance.assetSha256);
                    if (!inventoryAsset->assetSha256.empty() &&
                        !provenance.hasAssetSha256) {
                        result.status =
                            NifCollisionOwnerAttachmentIndexStatus::invalidInput;
                        result.assetIndex = assetIndex;
                        result.error = "asset SHA-256 provenance is malformed";
                        return result;
                    }
                    provenance.localGeometryStatus =
                        inventoryAsset->localGeometryStatus;
                }
                entry.attachment.semanticBlockers = inventoryAsset->semanticBlockers;
                if (inventoryAsset->localGeometryStatus ==
                    CollisionAuthoringLocalGeometryStatus::ready) {
                    std::size_t remaining = limits.maximumRetainedBytes > used ?
                        limits.maximumRetainedBytes - used : 0u;
                    auto attachmentLimits = limits;
                    attachmentLimits.maximumTriangles =
                        limits.maximumTriangles > triangleTotal ?
                        limits.maximumTriangles - triangleTotal : 0u;
                    attachmentLimits.maximumRetainedBytes = remaining;
                    entry.attachment = AttachNifCollisionOwnerSpace(
                        *catalogAsset, inventoryAsset->triangles,
                        attachmentLimits);
                    if (entry.attachment.status ==
                            NifCollisionOwnerAttachmentStatus::resourceLimit ||
                        entry.attachment.status ==
                            NifCollisionOwnerAttachmentStatus::allocationFailure) {
                        result.status = entry.attachment.status ==
                                NifCollisionOwnerAttachmentStatus::allocationFailure ?
                            NifCollisionOwnerAttachmentIndexStatus::allocationFailure :
                            NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                        result.assetIndex = assetIndex;
                        result.error = entry.attachment.error;
                        return result;
                    }
                } else {
                    entry.attachment.status =
                        NifCollisionOwnerAttachmentStatus::localGeometryUnavailable;
                    entry.attachment.error = inventoryAsset->localGeometryError;
                    if (catalogAsset->collisionOwners.size() == 1u) {
                        const auto& owner = catalogAsset->collisionOwners.front();
                        entry.attachment.ownerBlockIndex = owner.ownerBlockIndex;
                        entry.attachment.chainStatus = owner.status;
                        entry.attachment.pathStatus = owner.pathStatus;
                        entry.attachment.semanticBlockers = owner.chain ?
                            owner.chain->semanticBlockers :
                            NifCollisionSemanticBlocker::none;
                        if (owner.chain) {
                            entry.attachment.serializedCollisionLayer =
                                owner.chain->rigidBody.collisionFilter.layer;
                        }
                    }
                }
                const auto& attachment = entry.attachment;
                std::size_t rowPathBytes{};
                std::size_t rowTriangleBytes{};
                std::size_t rowStringBytes{};
                if (!AddChecked(
                        attachment.error.capacity(),
                        attachment.geometryDigest.capacity(),
                        rowStringBytes)) {
                    result.status = NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                    result.assetIndex = assetIndex;
                    result.error = "owner attachment string accounting overflowed";
                    return result;
                }
                if (!MultiplyChecked(
                        attachment.rootToOwnerPath.capacity(),
                        sizeof(NifCollisionOwnerPathElement), rowPathBytes) ||
                    !MultiplyChecked(
                        attachment.triangles.capacity(),
                        sizeof(CollisionTriangle), rowTriangleBytes) ||
                    !AddChecked(used, rowPathBytes, used) ||
                    !AddChecked(used, rowTriangleBytes, used) ||
                    !AddChecked(used, rowStringBytes, used) ||
                    used > limits.maximumRetainedBytes) {
                    result.status = NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                    result.assetIndex = assetIndex;
                    result.error = "owner attachment retained capacity exceeds policy";
                    return result;
                }
                if (!AddChecked(triangleTotal, attachment.triangles.size(),
                        triangleTotal) ||
                    triangleTotal > limits.maximumTriangles) {
                    result.status = NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                    result.assetIndex = assetIndex;
                    result.error = "owner attachment triangle count exceeds policy";
                    return result;
                }
                if (!AddChecked(
                        index.storage_.pathBytes, rowPathBytes,
                        index.storage_.pathBytes) ||
                    !AddChecked(
                        index.storage_.triangleBytes, rowTriangleBytes,
                        index.storage_.triangleBytes) ||
                    !AddChecked(
                        index.storage_.stringBytes, rowStringBytes,
                        index.storage_.stringBytes)) {
                    result.status = NifCollisionOwnerAttachmentIndexStatus::resourceLimit;
                    result.assetIndex = assetIndex;
                    result.error = "owner attachment storage accounting overflowed";
                    return result;
                }
                ++index.counters_.assets;
                ++index.counters_.evaluated;
                if (attachment.status ==
                    NifCollisionOwnerAttachmentStatus::normalizedOwnerSpaceReady) {
                    ++index.counters_.normalizedOwnerSpaceReady;
                } else if (attachment.status ==
                    NifCollisionOwnerAttachmentStatus::localGeometryUnavailable) {
                    ++index.counters_.localGeometryUnavailable;
                } else {
                    ++index.counters_.failed;
                }
                if (attachment.status ==
                    NifCollisionOwnerAttachmentStatus::emptyGeometry) {
                    ++index.counters_.emptyGeometry;
                }
                if (attachment.status ==
                    NifCollisionOwnerAttachmentStatus::malformedPath) {
                    ++index.counters_.malformedPaths;
                }
                const auto blockerBits =
                    static_cast<std::uint32_t>(attachment.semanticBlockers);
                if (blockerBits != 0u) {
                    ++index.counters_.rowsWithSemanticBlockers;
                    index.counters_.combinedSemanticBlockerMask |= blockerBits;
                }
                index.counters_.triangles = triangleTotal;
                index.entries_.push_back(std::move(entry));
                if (limits.retainAssetContentProvenance)
                    index.provenances_.push_back(std::move(provenance));
            }
            index.storage_.estimatedOwnedBytes = used;
            result.status = NifCollisionOwnerAttachmentIndexStatus::ready;
            result.index = std::move(index);
            return result;
        } catch (const std::bad_alloc&) {
            NifCollisionOwnerAttachmentIndexResult result;
            result.status = NifCollisionOwnerAttachmentIndexStatus::allocationFailure;
            return result;
        } catch (const std::length_error&) {
            NifCollisionOwnerAttachmentIndexResult result;
            result.status = NifCollisionOwnerAttachmentIndexStatus::allocationFailure;
            return result;
        }
    }
}
