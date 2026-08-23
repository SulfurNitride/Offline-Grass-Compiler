#include "ogc/NifCollisionReferencePlacement.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <new>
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

        [[nodiscard]] bool ValidPlacementLimits(
            const NifCollisionReferencePlacementLimits& limits) noexcept
        {
            return limits.maximumTriangles != 0u &&
                limits.maximumTriangles <=
                    kMaximumNifCollisionReferencePlacementTriangles &&
                limits.maximumWork != 0u &&
                limits.maximumWork <= kMaximumNifCollisionReferencePlacementWork &&
                limits.maximumRetainedBytes != 0u &&
                limits.maximumRetainedBytes <=
                    kMaximumNifCollisionReferencePlacementRetainedBytes;
        }

        [[nodiscard]] bool ValidIndexLimits(
            const NifCollisionReferencePlacementIndexLimits& limits) noexcept
        {
            return limits.maximumReferences != 0u &&
                limits.maximumReferences <=
                    kMaximumNifCollisionReferencePlacementReferences &&
                limits.maximumTrianglesPerReference != 0u &&
                limits.maximumTrianglesPerReference <=
                    kMaximumNifCollisionReferencePlacementTriangles &&
                limits.maximumTriangles != 0u &&
                limits.maximumTriangles <=
                    kMaximumNifCollisionReferencePlacementTriangles &&
                limits.maximumWork != 0u &&
                limits.maximumWork <= kMaximumNifCollisionReferencePlacementWork &&
                limits.maximumStrings != 0u &&
                limits.maximumStrings <=
                    kMaximumNifCollisionReferencePlacementStrings &&
                limits.maximumRetainedBytes != 0u &&
                limits.maximumRetainedBytes <=
                    kMaximumNifCollisionReferencePlacementRetainedBytes;
        }

        void FailPlacementImpl(
            NifCollisionReferencePlacementResult& result,
            NifCollisionReferencePlacementStatus status,
            const char* error,
            std::size_t maximumRetainedBytes)
        {
            result.status = status;
            std::vector<CollisionTriangle>{}.swap(result.triangles);
            result.bounds.reset();
            std::string{}.swap(result.geometryDigest);
            result.error.clear();
            if (error != nullptr) {
                const std::string_view message(error);
                if (message.size() <= maximumRetainedBytes) {
                    result.error.assign(message.data(), message.size());
                }
            }
            if (result.error.capacity() > maximumRetainedBytes)
                std::string{}.swap(result.error);
            result.triangleBytes = 0u;
            result.digestBytes = 0u;
            result.stringBytes = result.error.capacity() <= maximumRetainedBytes ?
                result.error.capacity() : 0u;
            result.retainedBytes = result.stringBytes;
        }

        [[nodiscard]] bool SafeAdd(
            double left,
            double right,
            double& result) noexcept
        {
            result = left + right;
            return std::isfinite(result);
        }

        [[nodiscard]] bool SafeMultiply(
            double left,
            double right,
            double& result) noexcept
        {
            result = left * right;
            return std::isfinite(result);
        }

        [[nodiscard]] std::array<std::uint32_t, 7> PlacementBits(
            const PhysicalReferenceRow& reference) noexcept
        {
            std::array<std::uint32_t, 7> result{};
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                result[axis] = std::bit_cast<std::uint32_t>(
                    reference.position[axis]);
                result[axis + 3u] = std::bit_cast<std::uint32_t>(
                    reference.rotationRadians[axis]);
            }
            result[6u] = std::bit_cast<std::uint32_t>(reference.scale);
            return result;
        }

        [[nodiscard]] NifCollisionReferencePlacementStatus MapGeometryStatus(
            CollisionGeometryStatus status) noexcept
        {
            switch (status) {
            case CollisionGeometryStatus::nonFiniteCoordinate:
                return NifCollisionReferencePlacementStatus::nonFiniteInput;
            case CollisionGeometryStatus::degenerateTriangle:
                return NifCollisionReferencePlacementStatus::
                    degenerateAfterFloatConversion;
            case CollisionGeometryStatus::arithmeticOverflow:
                return NifCollisionReferencePlacementStatus::arithmeticOverflow;
            case CollisionGeometryStatus::malformedBounds:
            case CollisionGeometryStatus::unsupportedRepresentation:
            case CollisionGeometryStatus::ready:
                return NifCollisionReferencePlacementStatus::invalidInput;
            }
            return NifCollisionReferencePlacementStatus::invalidInput;
        }

        [[nodiscard]] bool SameOptional(
            const std::optional<WinningRecordId>& left,
            const std::optional<WinningRecordId>& right) noexcept
        {
            return left == right;
        }

        NifCollisionReferencePlacementIndexResult IndexFailure(
            NifCollisionReferencePlacementIndexStatus status,
            std::size_t cell,
            std::size_t reference,
            std::size_t asset,
            const char* error)
        {
            NifCollisionReferencePlacementIndexResult result;
            result.status = status;
            result.cellIndex = cell;
            result.referenceIndex = reference;
            result.assetIndex = asset;
            result.error = error;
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

        [[nodiscard]] std::optional<
            NifCollisionReferencePlacementSummaryError>
            SummaryErrorFromMessage(std::string_view message) noexcept
        {
            using Error = NifCollisionReferencePlacementSummaryError;
            for (std::uint8_t value =
                     static_cast<std::uint8_t>(Error::membershipPhysicallyBlocked);
                 value <= static_cast<std::uint8_t>(Error::collisionZeroArea);
                 ++value) {
                const auto candidate = static_cast<Error>(value);
                if (NifCollisionReferencePlacementSummaryErrorMessage(candidate) ==
                    message) {
                    return candidate;
                }
            }
            return std::nullopt;
        }

    }

    std::string_view NifCollisionReferencePlacementSummaryErrorMessage(
        NifCollisionReferencePlacementSummaryError error) noexcept
    {
        using Error = NifCollisionReferencePlacementSummaryError;
        switch (error) {
        case Error::none: return "";
        case Error::membershipPhysicallyBlocked:
            return "reference membership is physically blocked";
        case Error::membershipNotDirectCellCandidate:
            return "reference membership is not a direct CELL candidate";
        case Error::effectivePhysicalBlockers:
            return "reference has effective physical blockers";
        case Error::noCollisionAssetOrdinal:
            return "reference has no collision asset ordinal";
        case Error::ownerAttachmentNotNormalizedReady:
            return "reference owner attachment is not normalized-ready";
        case Error::dataPositionNonFinite:
            return "reference DATA position contains a non-finite float";
        case Error::dataRotationNonFinite:
            return "reference DATA rotation contains a non-finite float";
        case Error::scaleNonFinite:
            return "reference XSCL contains a non-finite float";
        case Error::zeroScale: return "reference XSCL is exactly zero";
        case Error::rotationOutsideBoundedDomain:
            return "reference DATA rotation leaves the bounded native helper domain";
        case Error::ownerAttachmentNoTriangles:
            return "normalized owner attachment has no triangles";
        case Error::ownerTriangleInvalid: return "owner triangle is invalid";
        case Error::rotationArithmeticOverflow:
            return "reference rotation arithmetic overflowed";
        case Error::placementArithmeticOverflow:
            return "reference placement arithmetic overflowed";
        case Error::nonFiniteOutput:
            return "reference placement output is non-finite";
        case Error::floatRangeOverflow:
            return "reference placement output exceeds binary32 range";
        case Error::floatConversionFailure:
            return "reference placement output cannot be represented as binary32";
        case Error::triangleInvalidAfterFloatConversion:
            return "reference triangle is invalid after binary32 conversion";
        case Error::collisionVertexNonFinite:
            return "collision triangle contains a non-finite vertex";
        case Error::collisionBoundsNonFinite:
            return "collision triangle bounds are non-finite";
        case Error::collisionBoundsInverted:
            return "collision triangle bounds have an inverted axis";
        case Error::collisionBoundsDoNotEncloseVertices:
            return "collision triangle bounds do not enclose its vertices";
        case Error::collisionNormalOverflow:
            return "collision triangle normal calculation overflowed";
        case Error::collisionZeroArea:
            return "collision triangle has zero area";
        }
        return "";
    }

    NifCollisionReferencePlacementResult PlaceNifCollisionReference(
        const PhysicalReferenceRow& reference,
        const NifCollisionOwnerAttachmentResult& owner,
        const NifCollisionReferencePlacementLimits& limits)
    {
        NifCollisionReferencePlacementResult result;
        result.rawPlacementBits = PlacementBits(reference);
        result.stableReferenceBodyIdentity =
            StableNifCollisionReferenceBodyIdentity(reference.reference);
        result.serializedCollisionLayer = owner.serializedCollisionLayer;
        result.ownerSemanticBlockers = owner.semanticBlockers;
        try {
            const auto FailPlacement =
                [&limits](
                    NifCollisionReferencePlacementResult& failedResult,
                    NifCollisionReferencePlacementStatus status,
                    const char* error) {
                    FailPlacementImpl(
                        failedResult, status, error,
                        limits.maximumRetainedBytes);
                };
            if (!ValidPlacementLimits(limits)) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::resourceLimit,
                    "reference placement limit is zero or exceeds hard policy");
                return result;
            }
            for (const float value : reference.position) {
                if (!std::isfinite(value)) {
                    FailPlacement(
                        result,
                        NifCollisionReferencePlacementStatus::nonFiniteInput,
                        "reference DATA position contains a non-finite float");
                    return result;
                }
            }
            for (const float value : reference.rotationRadians) {
                if (!std::isfinite(value)) {
                    FailPlacement(
                        result,
                        NifCollisionReferencePlacementStatus::nonFiniteInput,
                        "reference DATA rotation contains a non-finite float");
                    return result;
                }
            }
            if (!std::isfinite(reference.scale)) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::nonFiniteInput,
                    "reference XSCL contains a non-finite float");
                return result;
            }
            if (reference.scale == 0.0F) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::zeroScale,
                    "reference XSCL is exactly zero");
                return result;
            }
            std::array<std::uint32_t, 3> angleBits{};
            for (std::size_t axis = 0u; axis < angleBits.size(); ++axis) {
                angleBits[axis] = std::bit_cast<std::uint32_t>(
                    reference.rotationRadians[axis]);
            }
            const auto nativeRotation = BuildNativeRefrRotation(angleBits);
            if (!nativeRotation) {
                FailPlacement(
                    result,
                    nativeRotation.status ==
                            NativeRefrRotationStatus::nonFiniteInput ?
                        NifCollisionReferencePlacementStatus::nonFiniteInput :
                        NifCollisionReferencePlacementStatus::
                            unsupportedRotationDomain,
                    nativeRotation.status ==
                            NativeRefrRotationStatus::nonFiniteInput ?
                        "reference DATA rotation contains a non-finite float" :
                        "reference DATA rotation leaves the bounded native helper domain");
                return result;
            }
            result.nativeRotationBits = nativeRotation.matrixBits;
            if (owner.status !=
                NifCollisionOwnerAttachmentStatus::normalizedOwnerSpaceReady) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::ownerUnavailable,
                    "owner attachment is not normalized-ready");
                return result;
            }
            if (owner.triangles.empty()) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::ownerUnavailable,
                    "normalized owner attachment has no triangles");
                return result;
            }
            if (owner.triangles.size() > limits.maximumTriangles ||
                owner.triangles.size() > limits.maximumWork) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::resourceLimit,
                    "reference placement geometry exceeds its work limit");
                return result;
            }
            std::size_t triangleBytes{};
            if (!MultiplyChecked(
                    owner.triangles.size(), sizeof(CollisionTriangle),
                    triangleBytes) ||
                triangleBytes > limits.maximumRetainedBytes) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::resourceLimit,
                    "reference placement geometry exceeds its retained-byte limit");
                return result;
            }

            result.triangles.reserve(owner.triangles.size());
            if (!MultiplyChecked(
                    result.triangles.capacity(), sizeof(CollisionTriangle),
                    triangleBytes) ||
                triangleBytes > limits.maximumRetainedBytes) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::resourceLimit,
                    "reference placement retained capacity exceeds its limit");
                return result;
            }

            for (std::size_t triangleIndex = 0u;
                 triangleIndex < owner.triangles.size(); ++triangleIndex) {
                const auto& source = owner.triangles[triangleIndex];
                const auto sourceValidation = ValidateCollisionTriangle(source);
                if (!sourceValidation) {
                    result.failingTriangle = triangleIndex;
                    result.failingCoordinate = sourceValidation.coordinateIndex;
                    FailPlacement(
                        result,
                        MapGeometryStatus(sourceValidation.status),
                        sourceValidation.error.empty() ?
                            "owner triangle is invalid" :
                            sourceValidation.error.c_str());
                    return result;
                }
                CollisionTriangle placed;
                placed.key = {
                    result.stableReferenceBodyIdentity,
                    source.key.triangle };
                for (std::size_t vertex = 0u; vertex < 3u; ++vertex) {
                    const auto& input = source.vertices[vertex];
                    std::array<double, 3> rotated{};
                    for (std::size_t axis = 0u; axis < 3u; ++axis) {
                        double sum = 0.0;
                        for (std::size_t k = 0u; k < 3u; ++k) {
                            double term{};
                            if (!SafeMultiply(
                                    static_cast<double>(std::bit_cast<float>(
                                        nativeRotation.matrixBits[
                                            k * 3u + axis])),
                                    static_cast<double>(input[k]), term) ||
                                !SafeAdd(sum, term, sum)) {
                                result.failingTriangle = triangleIndex;
                                result.failingCoordinate = vertex * 3u + axis;
                                FailPlacement(
                                    result,
                                    NifCollisionReferencePlacementStatus::
                                        arithmeticOverflow,
                                    "reference rotation arithmetic overflowed");
                                return result;
                            }
                        }
                        rotated[axis] = sum;
                    }
                    for (std::size_t axis = 0u; axis < 3u; ++axis) {
                        double scaled{};
                        double output{};
                        if (!SafeMultiply(
                                static_cast<double>(reference.scale),
                                rotated[axis], scaled) ||
                            !SafeAdd(
                                static_cast<double>(reference.position[axis]),
                                scaled, output)) {
                            result.failingTriangle = triangleIndex;
                            result.failingCoordinate = vertex * 3u + axis;
                            FailPlacement(
                                result,
                                NifCollisionReferencePlacementStatus::
                                    arithmeticOverflow,
                                "reference placement arithmetic overflowed");
                            return result;
                        }
                        if (!std::isfinite(output)) {
                            result.failingTriangle = triangleIndex;
                            result.failingCoordinate = vertex * 3u + axis;
                            FailPlacement(
                                result,
                                NifCollisionReferencePlacementStatus::
                                    nonFiniteOutput,
                                "reference placement output is non-finite");
                            return result;
                        }
                        if (std::abs(output) >
                            static_cast<double>((std::numeric_limits<float>::max)())) {
                            result.failingTriangle = triangleIndex;
                            result.failingCoordinate = vertex * 3u + axis;
                            FailPlacement(
                                result,
                                NifCollisionReferencePlacementStatus::
                                    floatRangeOverflow,
                                "reference placement output exceeds binary32 range");
                            return result;
                        }
                        const float converted = static_cast<float>(output);
                        if (!std::isfinite(converted)) {
                            result.failingTriangle = triangleIndex;
                            result.failingCoordinate = vertex * 3u + axis;
                            FailPlacement(
                                result,
                                NifCollisionReferencePlacementStatus::
                                    floatRangeOverflow,
                                "reference placement output cannot be represented as binary32");
                            return result;
                        }
                        placed.vertices[vertex][axis] = converted;
                    }
                }
                placed.bounds.minimum = placed.vertices[0];
                placed.bounds.maximum = placed.vertices[0];
                for (std::size_t vertex = 1u; vertex < 3u; ++vertex) {
                    for (std::size_t axis = 0u; axis < 3u; ++axis) {
                        placed.bounds.minimum[axis] = (std::min)(
                            placed.bounds.minimum[axis],
                            placed.vertices[vertex][axis]);
                        placed.bounds.maximum[axis] = (std::max)(
                            placed.bounds.maximum[axis],
                            placed.vertices[vertex][axis]);
                    }
                }
                const auto validation = ValidateCollisionTriangle(placed);
                if (!validation) {
                    result.failingTriangle = triangleIndex;
                    result.failingCoordinate = validation.coordinateIndex;
                    FailPlacement(
                        result,
                        MapGeometryStatus(validation.status),
                        "reference triangle is invalid after binary32 conversion");
                    return result;
                }
                result.triangles.push_back(std::move(placed));
            }

            CollisionAabb allBounds = result.triangles.front().bounds;
            for (std::size_t index = 1u; index < result.triangles.size(); ++index) {
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    allBounds.minimum[axis] = (std::min)(
                        allBounds.minimum[axis],
                        result.triangles[index].bounds.minimum[axis]);
                    allBounds.maximum[axis] = (std::max)(
                        allBounds.maximum[axis],
                        result.triangles[index].bounds.maximum[axis]);
                }
            }
            result.bounds = allBounds;
            result.geometryDigest = ComputeNifCollisionOwnerGeometryDigest(
                result.triangles, limits.maximumRetainedBytes);
            if (result.geometryDigest.empty()) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::allocationFailure,
                    "reference placement geometry digest could not be created");
                return result;
            }
            std::size_t retained{};
            result.triangleBytes = triangleBytes;
            result.digestBytes = result.geometryDigest.capacity();
            result.stringBytes = result.error.capacity();
            if (!AddChecked(
                    result.triangleBytes, result.digestBytes, retained) ||
                !AddChecked(retained, result.stringBytes, retained) ||
                retained > limits.maximumRetainedBytes) {
                FailPlacement(
                    result,
                    NifCollisionReferencePlacementStatus::resourceLimit,
                    "reference placement digest exceeds its retained-byte limit");
                return result;
            }
            result.retainedBytes = retained;
            result.work = result.triangles.size();
            result.status =
                NifCollisionReferencePlacementStatus::
                    normalizedReferenceSpaceReady;
            return result;
        } catch (const std::bad_alloc&) {
            NifCollisionReferencePlacementResult failure;
            failure.status =
                NifCollisionReferencePlacementStatus::allocationFailure;
            failure.rawPlacementBits = result.rawPlacementBits;
            failure.nativeRotationBits = result.nativeRotationBits;
            failure.stableReferenceBodyIdentity =
                result.stableReferenceBodyIdentity;
            failure.serializedCollisionLayer = result.serializedCollisionLayer;
            failure.ownerSemanticBlockers = result.ownerSemanticBlockers;
            return failure;
        } catch (const std::length_error&) {
            NifCollisionReferencePlacementResult failure;
            failure.status =
                NifCollisionReferencePlacementStatus::allocationFailure;
            failure.rawPlacementBits = result.rawPlacementBits;
            failure.nativeRotationBits = result.nativeRotationBits;
            failure.stableReferenceBodyIdentity =
                result.stableReferenceBodyIdentity;
            failure.serializedCollisionLayer = result.serializedCollisionLayer;
            failure.ownerSemanticBlockers = result.ownerSemanticBlockers;
            return failure;
        }
    }

    std::span<const NifCollisionReferencePlacementSummaryRow>
    NifCollisionReferencePlacementIndex::Rows() const noexcept
    {
        return rows_;
    }

    const NifCollisionReferencePlacementSummaryRow*
    NifCollisionReferencePlacementIndex::Row(std::size_t index) const noexcept
    {
        return index < rows_.size() ? &rows_[index] : nullptr;
    }

    const NifCollisionReferencePlacementIndexCounters&
    NifCollisionReferencePlacementIndex::Counters() const noexcept
    {
        return counters_;
    }

    const NifCollisionReferencePlacementIndexStorage&
    NifCollisionReferencePlacementIndex::Storage() const noexcept
    {
        return storage_;
    }

    NifCollisionReferencePlacementIndexResult
    BuildNifCollisionReferencePlacementIndex(
        const PhysicalReferenceIndex& physicalReferences,
        const CollisionAuthoringInventory& authoring,
        const NifCollisionOwnerAttachmentIndex& ownerAttachments,
        const NifCollisionReferencePlacementIndexLimits& limits)
    {
        try {
            if (!ValidIndexLimits(limits))
                return IndexFailure(
                    NifCollisionReferencePlacementIndexStatus::resourceLimit,
                    0u, 0u, 0u,
                    "reference placement index limit is zero or exceeds hard policy");
            const auto physicalCells = physicalReferences.CellCount();
            if (physicalCells != authoring.Cells().size() ||
                ownerAttachments.Entries().size() != authoring.Assets().size() ||
                ownerAttachments.Provenances().size() !=
                    authoring.Assets().size()) {
                return IndexFailure(
                    NifCollisionReferencePlacementIndexStatus::invalidInput,
                    0u, 0u, 0u,
                    "placement inputs have inconsistent cell or asset counts");
            }
            for (std::size_t assetIndex = 0u;
                 assetIndex < authoring.Assets().size(); ++assetIndex) {
                const auto* asset = authoring.Asset(assetIndex);
                const auto* attachment = ownerAttachments.Entry(assetIndex);
                const auto* provenance = ownerAttachments.Provenance(assetIndex);
                std::array<std::uint8_t, 32> digest{};
                const bool hasDigest = asset != nullptr &&
                    ParseSha256(asset->assetSha256, digest);
                if (asset == nullptr || attachment == nullptr ||
                    provenance == nullptr ||
                    attachment->assetIndex != assetIndex ||
                    provenance->assetBytes != asset->assetBytes ||
                    provenance->catalogStatus != asset->catalogStatus ||
                    provenance->localGeometryStatus !=
                        asset->localGeometryStatus ||
                    provenance->hasAssetSha256 != hasDigest ||
                    (hasDigest && provenance->assetSha256 != digest) ||
                    (!asset->assetSha256.empty() && !hasDigest)) {
                    return IndexFailure(
                        NifCollisionReferencePlacementIndexStatus::invalidInput,
                        0u, 0u, assetIndex,
                        "placement owner attachment content provenance differs");
                }
            }
            std::size_t referenceCount{};
            for (const auto& cell : authoring.Cells()) {
                if (!AddChecked(referenceCount, cell.referenceCount, referenceCount))
                    return IndexFailure(
                        NifCollisionReferencePlacementIndexStatus::invalidInput,
                        0u, 0u, 0u,
                        "placement reference count arithmetic overflowed");
            }
            if (referenceCount > limits.maximumReferences) {
                return IndexFailure(
                    NifCollisionReferencePlacementIndexStatus::resourceLimit,
                    0u, 0u, 0u,
                    "placement reference count exceeds policy");
            }
            std::size_t rowBytes{};
            if (!MultiplyChecked(
                    referenceCount,
                    sizeof(NifCollisionReferencePlacementSummaryRow),
                    rowBytes) || rowBytes > limits.maximumRetainedBytes) {
                return IndexFailure(
                    NifCollisionReferencePlacementIndexStatus::resourceLimit,
                    0u, 0u, 0u,
                    "placement summary row storage exceeds policy");
            }

            NifCollisionReferencePlacementIndex index;
            index.rows_.reserve(referenceCount);
            if (!MultiplyChecked(
                    index.rows_.capacity(),
                    sizeof(NifCollisionReferencePlacementSummaryRow),
                    index.storage_.rowBytes) ||
                index.storage_.rowBytes > limits.maximumRetainedBytes) {
                return IndexFailure(
                    NifCollisionReferencePlacementIndexStatus::resourceLimit,
                    0u, 0u, 0u,
                    "placement actual summary row capacity exceeds policy");
            }
            index.storage_.estimatedOwnedBytes = index.storage_.rowBytes;
            std::size_t aggregateTriangles{};
            std::size_t aggregateWork{};
            std::size_t successfulTriangles{};
            for (std::size_t cellIndex = 0u;
                 cellIndex < authoring.Cells().size(); ++cellIndex) {
                const auto& authoringCell = authoring.Cells()[cellIndex];
                const auto physicalCell = physicalReferences.CellAt(cellIndex);
                const auto placementBits =
                    authoring.PhysicalPlacementBitsForCell(cellIndex);
                if (!physicalCell || physicalCell->cell != authoringCell.cell ||
                    !SameOptional(
                        physicalCell->worldspace, authoringCell.worldspace) ||
                    physicalCell->coordinates != authoringCell.coordinates ||
                    physicalCell->cellFlags != authoringCell.cellFlags ||
                    physicalCell->rawBlockers != authoringCell.rawBlockers ||
                    physicalCell->blockers != authoringCell.effectiveBlockers ||
                    physicalCell->directReferences.size() !=
                        authoringCell.referenceCount ||
                    placementBits.size() != physicalCell->directReferences.size()) {
                    return IndexFailure(
                        NifCollisionReferencePlacementIndexStatus::invalidInput,
                        cellIndex, 0u, 0u,
                        "placement CELL identity or reference relation differs");
                }
                const auto authoringReferences =
                    authoring.ReferencesForCell(cellIndex);
                if (authoringReferences.size() !=
                    physicalCell->directReferences.size()) {
                    return IndexFailure(
                        NifCollisionReferencePlacementIndexStatus::invalidInput,
                        cellIndex, 0u, 0u,
                        "placement CELL reference span sizes differ");
                }
                for (std::size_t refIndex = 0u;
                     refIndex < authoringReferences.size(); ++refIndex) {
                    const auto& authoringReference = authoringReferences[refIndex];
                    const auto& physicalReference =
                        physicalCell->directReferences[refIndex];
                    if (placementBits[refIndex] !=
                        PlacementBits(physicalReference)) {
                        return IndexFailure(
                            NifCollisionReferencePlacementIndexStatus::invalidInput,
                            cellIndex, refIndex, 0u,
                            "placement raw DATA/XSCL provenance differs");
                    }
                    if (!StructuralReferenceMatch(
                            physicalReference, authoringReference)) {
                        return IndexFailure(
                            NifCollisionReferencePlacementIndexStatus::invalidInput,
                            cellIndex, refIndex, 0u,
                            "placement reference identity or order differs");
                    }
                    if (authoringReference.assetIndex &&
                        *authoringReference.assetIndex >=
                            ownerAttachments.Entries().size()) {
                        return IndexFailure(
                            NifCollisionReferencePlacementIndexStatus::invalidInput,
                            cellIndex, refIndex,
                            *authoringReference.assetIndex,
                            "placement reference asset ordinal is out of range");
                    }
                    NifCollisionReferencePlacementSummaryRow row;
                    row.cell = authoringCell.cell;
                    row.worldspace = authoringCell.worldspace;
                    row.coordinates = authoringCell.coordinates;
                    row.cellFlags = authoringCell.cellFlags;
                    row.reference = authoringReference.reference;
                    row.base = authoringReference.base;
                    row.assetIndex = authoringReference.assetIndex;
                    row.membership = authoringReference.membership;
                    row.rawPhysicalBlockers = authoringReference.rawBlockers;
                    row.effectivePhysicalBlockers =
                        authoringReference.effectiveBlockers;
                    row.rawPlacementBits = PlacementBits(physicalReference);
                    row.ownerStatus =
                        NifCollisionOwnerAttachmentStatus::invalidInput;
                    const NifCollisionOwnerAttachmentEntry* ownerAttachment =
                        nullptr;
                    if (authoringReference.assetIndex) {
                        const auto assetIndex = *authoringReference.assetIndex;
                        ownerAttachment = ownerAttachments.Entry(assetIndex);
                        if (ownerAttachment == nullptr ||
                            ownerAttachment->assetIndex != assetIndex) {
                            return IndexFailure(
                                NifCollisionReferencePlacementIndexStatus::invalidInput,
                                cellIndex, refIndex, assetIndex,
                                "placement owner attachment ordinal relation differs");
                        }
                        row.ownerStatus = ownerAttachment->attachment.status;
                        row.ownerSemanticBlockers =
                            ownerAttachment->attachment.semanticBlockers;
                    }

                    const auto setSemanticFailure =
                        [&index, &row](
                            NifCollisionReferencePlacementStatus status,
                            NifCollisionReferencePlacementSummaryError error) {
                            row.status = status;
                            row.error = error;
                            ++index.counters_.semanticFailures;
                            switch (status) {
                            case NifCollisionReferencePlacementStatus::
                                unsupportedMembership:
                                ++index.counters_.unsupportedMembership;
                                break;
                            case NifCollisionReferencePlacementStatus::
                                physicalBlocked:
                                ++index.counters_.physicalBlocked;
                                break;
                            case NifCollisionReferencePlacementStatus::
                                assetUnavailable:
                                ++index.counters_.assetUnavailable;
                                break;
                            case NifCollisionReferencePlacementStatus::
                                ownerUnavailable:
                                ++index.counters_.ownerUnavailable;
                                break;
                            default:
                                break;
                            }
                        };

                    if (authoringReference.membership !=
                        CollisionAuthoringMembershipStatus::directCellCandidate) {
                        setSemanticFailure(
                            authoringReference.membership ==
                                    CollisionAuthoringMembershipStatus::blockedCell ?
                                NifCollisionReferencePlacementStatus::physicalBlocked :
                                NifCollisionReferencePlacementStatus::unsupportedMembership,
                            authoringReference.membership ==
                                    CollisionAuthoringMembershipStatus::blockedCell ?
                                NifCollisionReferencePlacementSummaryError::
                                    membershipPhysicallyBlocked :
                                NifCollisionReferencePlacementSummaryError::
                                    membershipNotDirectCellCandidate);
                    } else if (authoringReference.effectiveBlockers !=
                               PhysicalReferenceBlocker::none) {
                        setSemanticFailure(
                            NifCollisionReferencePlacementStatus::physicalBlocked,
                            NifCollisionReferencePlacementSummaryError::
                                effectivePhysicalBlockers);
                    } else if (!authoringReference.assetIndex) {
                        setSemanticFailure(
                            NifCollisionReferencePlacementStatus::assetUnavailable,
                            NifCollisionReferencePlacementSummaryError::
                                noCollisionAssetOrdinal);
                    } else {
                        const auto assetIndex = *authoringReference.assetIndex;
                        if (ownerAttachment->attachment.status !=
                            NifCollisionOwnerAttachmentStatus::
                                normalizedOwnerSpaceReady) {
                            setSemanticFailure(
                                NifCollisionReferencePlacementStatus::ownerUnavailable,
                                NifCollisionReferencePlacementSummaryError::
                                    ownerAttachmentNotNormalizedReady);
                        } else {
                            std::size_t nextTriangles{};
                            std::size_t nextWork{};
                            if (ownerAttachment->attachment.triangles.size() >
                                limits.maximumTrianglesPerReference ||
                                !AddChecked(
                                    aggregateTriangles,
                                    ownerAttachment->attachment.triangles.size(),
                                    nextTriangles) ||
                                !AddChecked(
                                    aggregateWork,
                                    ownerAttachment->attachment.triangles.size(),
                                    nextWork) ||
                                    nextTriangles > limits.maximumTriangles ||
                                nextWork > limits.maximumWork) {
                                return IndexFailure(
                                    NifCollisionReferencePlacementIndexStatus::resourceLimit,
                                    cellIndex, refIndex, assetIndex,
                                    "placement transformed work exceeds policy");
                            }
                            NifCollisionReferencePlacementLimits placementLimits;
                            placementLimits.maximumTriangles =
                                (std::min)(
                                    limits.maximumTrianglesPerReference,
                                    limits.maximumTriangles - aggregateTriangles);
                            placementLimits.maximumWork =
                                (std::min)(
                                    limits.maximumWork - aggregateWork,
                                    kMaximumNifCollisionReferencePlacementWork);
                            placementLimits.maximumRetainedBytes =
                                limits.maximumRetainedBytes;
                            const auto placed = PlaceNifCollisionReference(
                                physicalReference,
                                ownerAttachment->attachment,
                                placementLimits);
                            row.nativeRotationBits = placed.nativeRotationBits;
                            if (placed.status ==
                                    NifCollisionReferencePlacementStatus::resourceLimit ||
                                placed.status ==
                                    NifCollisionReferencePlacementStatus::allocationFailure) {
                                return IndexFailure(
                                    placed.status ==
                                            NifCollisionReferencePlacementStatus::allocationFailure ?
                                        NifCollisionReferencePlacementIndexStatus::allocationFailure :
                                        NifCollisionReferencePlacementIndexStatus::resourceLimit,
                                    cellIndex, refIndex, assetIndex,
                                    placed.error.empty() ?
                                        "reference placement resource failure" :
                                        placed.error.c_str());
                            }
                            if (!placed) {
                                row.status = placed.status;
                                const auto summaryError =
                                    SummaryErrorFromMessage(placed.error);
                                if (!summaryError) {
                                    return IndexFailure(
                                        NifCollisionReferencePlacementIndexStatus::invalidInput,
                                        cellIndex, refIndex, assetIndex,
                                        "placement produced an unknown summary diagnostic");
                                }
                                row.error = *summaryError;
                                ++index.counters_.semanticFailures;
                                if (placed.status ==
                                    NifCollisionReferencePlacementStatus::
                                        ownerUnavailable)
                                    ++index.counters_.ownerUnavailable;
                            } else {
                                row.status = placed.status;
                                row.triangleCount = placed.triangles.size();
                                row.bounds = placed.bounds;
                                std::array<std::uint8_t, 32> digest{};
                                if (!ParseSha256(placed.geometryDigest, digest)) {
                                    return IndexFailure(
                                        NifCollisionReferencePlacementIndexStatus::invalidInput,
                                        cellIndex, refIndex, assetIndex,
                                        "placement produced a malformed geometry digest");
                                }
                                row.geometryDigest = digest;
                                ++index.counters_.normalizedReferenceSpaceReady;
                                if (!AddChecked(
                                        successfulTriangles,
                                        placed.triangles.size(),
                                        successfulTriangles)) {
                                    return IndexFailure(
                                        NifCollisionReferencePlacementIndexStatus::invalidInput,
                                        cellIndex, refIndex, assetIndex,
                                        "placement successful-triangle accounting overflowed");
                                }
                                index.counters_.transformedTriangles =
                                    successfulTriangles;
                            }
                            // Work is charged before evaluation. Even a
                            // numeric per-row failure has consumed the bounded
                            // attempt and must not be retried for free.
                            aggregateTriangles = nextTriangles;
                            aggregateWork = nextWork;
                            index.counters_.work = aggregateWork;
                        }
                    }
                    index.rows_.push_back(std::move(row));
                    ++index.counters_.references;
                }
            }
            if (index.storage_.estimatedOwnedBytes > limits.maximumRetainedBytes) {
                return IndexFailure(
                    NifCollisionReferencePlacementIndexStatus::resourceLimit,
                    0u, 0u, 0u,
                    "placement summary retained storage exceeds policy");
            }
            NifCollisionReferencePlacementIndexResult result;
            result.status = NifCollisionReferencePlacementIndexStatus::ready;
            result.index = std::move(index);
            return result;
        } catch (const std::bad_alloc&) {
            NifCollisionReferencePlacementIndexResult result;
            result.status =
                NifCollisionReferencePlacementIndexStatus::allocationFailure;
            return result;
        } catch (const std::length_error&) {
            NifCollisionReferencePlacementIndexResult result;
            result.status =
                NifCollisionReferencePlacementIndexStatus::allocationFailure;
            return result;
        }
    }
}
