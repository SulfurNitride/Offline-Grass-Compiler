#include "ogc/NifCollisionOwnerAttachment.h"
#include "ogc/NifNormalizedOwnerTransformComposition.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    ogc::NifSceneTransform Transform(
        std::array<float, 3> translation = {},
        std::array<float, 9> rotation = {
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F },
        float scale = 1.0F)
    {
        ogc::NifSceneTransform result;
        result.translation = translation;
        result.rotation = rotation;
        result.scale = scale;
        return result;
    }

    ogc::CollisionTriangle Triangle(
        std::uint64_t id = 1u,
        std::array<float, 3> first = { 0.0F, 0.0F, 0.0F },
        std::array<float, 3> second = { 1.0F, 0.0F, 0.0F },
        std::array<float, 3> third = { 0.0F, 1.0F, 0.0F })
    {
        ogc::CollisionTriangle result;
        result.key = { 99u, id };
        result.vertices = { first, second, third };
        result.bounds.minimum = first;
        result.bounds.maximum = first;
        for (const auto& vertex : result.vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                result.bounds.minimum[axis] =
                    (std::min)(result.bounds.minimum[axis], vertex[axis]);
                result.bounds.maximum[axis] =
                    (std::max)(result.bounds.maximum[axis], vertex[axis]);
            }
        }
        return result;
    }

    ogc::NifCollisionAssetEntry Asset(
        std::vector<ogc::NifCollisionOwnerPathElement> path,
        ogc::NifCollisionSemanticBlocker blockers =
            ogc::NifCollisionSemanticBlocker::worldTransformCompositionUnknown |
            ogc::NifCollisionSemanticBlocker::targetBodyAssociationUnknown,
        std::uint8_t serializedCollisionLayer = 42u)
    {
        ogc::NifCollisionAssetEntry result;
        result.status = ogc::NifCollisionAssetStatus::decoded;
        ogc::NifCollisionOwnerResult owner;
        owner.ownerBlockIndex = path.back().blockIndex;
        owner.status = ogc::NifCollisionChainStatus::serializedReady;
        ogc::NifSerializedCollisionChain chain;
        chain.ownerBlockIndex = owner.ownerBlockIndex;
        chain.semanticBlockers = blockers;
        chain.rigidBody.collisionFilter.layer = serializedCollisionLayer;
        owner.chain = std::move(chain);
        owner.pathStatus = ogc::NifCollisionOwnerPathStatus::complete;
        owner.rootToOwnerPath = std::move(path);
        result.collisionOwners.push_back(std::move(owner));
        return result;
    }

    std::vector<ogc::NifCollisionOwnerPathElement> IdentityPath()
    {
        return {
            { 0u, ogc::kNifNoReference, Transform() },
            { 2u, 0u, Transform() },
        };
    }

    void TestIdentityTranslationAndDigest()
    {
        const auto asset = Asset(IdentityPath());
        const std::vector triangles{ Triangle(3u) };
        const auto result = ogc::AttachNifCollisionOwnerSpace(asset, triangles);
        Require(
            result && result.triangles.size() == 1u &&
                result.triangles[0].key == triangles[0].key &&
                result.triangles[0].vertices == triangles[0].vertices &&
                result.pathStatus == ogc::NifCollisionOwnerPathStatus::complete &&
                result.serializedCollisionLayer == 42u &&
                result.rootToOwnerPath.size() == 2u &&
                result.storage.triangleBytes ==
                    result.triangles.capacity() * sizeof(ogc::CollisionTriangle) &&
                result.storage.pathBytes ==
                    result.rootToOwnerPath.capacity() *
                        sizeof(ogc::NifCollisionOwnerPathElement),
            "identity attachment preserves ordered keys/path and capacity accounting");
        Require(
            result.semanticBlockers ==
                (ogc::NifCollisionSemanticBlocker::worldTransformCompositionUnknown |
                 ogc::NifCollisionSemanticBlocker::targetBodyAssociationUnknown),
            "normalized readiness does not clear semantic blockers");
        Require(
            result.triangles[0].bounds.minimum ==
                    ogc::CollisionVec3{ 0.0F, 0.0F, 0.0F } &&
                result.triangles[0].bounds.maximum ==
                    ogc::CollisionVec3{ 1.0F, 1.0F, 0.0F },
            "owner-space AABB is recomputed from exact output extrema");
        const auto digest = ogc::ComputeNifCollisionOwnerGeometryDigest(
            result.triangles);
        Require(digest ==
                "54869063634164c32aff4865f7653bd0518cf2b149c7a882b6916fc1b6566d6d" &&
                digest ==
                ogc::ComputeNifCollisionOwnerGeometryDigest(result.triangles),
            "geometry digest uses fixed canonical field order and is deterministic");
        Require(
            ogc::ComputeNifCollisionOwnerGeometryDigest(result.triangles, 1u)
                .empty(),
            "digest work is caller-bounded and fails before allocation");

        auto translatedPath = IdentityPath();
        translatedPath[1].transform.translation = { 4.0F, -2.0F, 3.0F };
        const auto translated = ogc::AttachNifCollisionOwnerSpace(
            Asset(std::move(translatedPath)), triangles);
        Require(
            translated && translated.triangles[0].vertices[0] ==
                ogc::CollisionVec3{ 4.0F, -2.0F, 3.0F },
            "translation is applied in normalized owner-space");
    }

    void TestNonCommutingCompositionAndNegativeScale()
    {
        constexpr std::array parentRotation{
            0.0F, -1.0F, 0.0F,
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array localRotation{
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, -1.0F,
            0.0F, 1.0F, 0.0F };
        std::vector path{
            ogc::NifCollisionOwnerPathElement{
                0u, ogc::kNifNoReference,
                Transform({ 10.0F, 0.0F, 0.0F }, parentRotation, 2.0F) },
            ogc::NifCollisionOwnerPathElement{
                2u, 0u,
                Transform({ 0.0F, 3.0F, 0.0F }, localRotation, 3.0F) },
        };
        const auto triangles = std::vector{ Triangle(
            5u, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F },
            { 1.0F, 0.0F, 1.0F }) };
        const auto result = ogc::AttachNifCollisionOwnerSpace(
            Asset(path), triangles);
        Require(static_cast<bool>(result), "nested noncommuting composition is ready");
        Require(
            std::abs(result.composedTransform.translation[0] - 4.0) < 1e-12 &&
                std::abs(result.composedTransform.translation[1]) < 1e-12 &&
                result.composedTransform.scale == 6.0 &&
                result.triangles[0].vertices[0] ==
                    ogc::CollisionVec3{ 4.0F, 6.0F, 0.0F },
            "parent times local composition uses binary64 and preserves order");
        const auto shared = ogc::ComposeNifNormalizedOwnerTransform(path);
        Require(
            shared && shared.transform.translation ==
                    result.composedTransform.translation &&
                shared.transform.rotation == result.composedTransform.rotation &&
                shared.transform.scale == result.composedTransform.scale,
            "owner attachment uses the shared normalized composition seam");

        auto negative = IdentityPath();
        negative[1].transform.scale = -2.0F;
        const auto negativeResult = ogc::AttachNifCollisionOwnerSpace(
            Asset(std::move(negative)), triangles);
        Require(
            negativeResult && negativeResult.triangles[0].vertices[1][0] ==
                -2.0F,
            "nonzero negative scale is preserved");
    }

    void TestValidationAndTransactionalFailure()
    {
        auto malformed = IdentityPath();
        malformed[1].parentBlockIndex = 99u;
        const auto malformedResult = ogc::AttachNifCollisionOwnerSpace(
            Asset(std::move(malformed)), std::vector{ Triangle() });
        Require(
            malformedResult.status ==
                ogc::NifCollisionOwnerAttachmentStatus::malformedPath,
            "non-adjacent path is rejected independently of producer status");

        auto mismatch = IdentityPath();
        auto mismatchAsset = Asset(std::move(mismatch));
        mismatchAsset.collisionOwners[0].chain->ownerBlockIndex = 7u;
        const auto mismatchResult = ogc::AttachNifCollisionOwnerSpace(
            mismatchAsset, std::vector{ Triangle() });
        Require(
            mismatchResult.status ==
                ogc::NifCollisionOwnerAttachmentStatus::ownerMismatch,
            "chain and owner identities must agree");

        const auto empty = ogc::AttachNifCollisionOwnerSpace(
            Asset(IdentityPath()), std::span<const ogc::CollisionTriangle>{});
        Require(
            empty.status == ogc::NifCollisionOwnerAttachmentStatus::emptyGeometry,
            "empty geometry has an explicit status");
        auto emptyLimits = ogc::NifCollisionOwnerAttachmentLimits{};
        emptyLimits.maximumTriangles = 0u;
        emptyLimits.maximumRetainedBytes = 0u;
        const auto emptyAtZeroBudget = ogc::AttachNifCollisionOwnerSpace(
            Asset(IdentityPath()), std::span<const ogc::CollisionTriangle>{},
            emptyLimits);
        Require(
            emptyAtZeroBudget.status ==
                ogc::NifCollisionOwnerAttachmentStatus::emptyGeometry,
            "empty geometry remains explicit when narrowed aggregate budgets are zero");

        auto triangles = std::vector{ Triangle(1u), Triangle(2u) };
        triangles[1].vertices[0][0] =
            std::numeric_limits<float>::quiet_NaN();
        const auto failed = ogc::AttachNifCollisionOwnerSpace(
            Asset(IdentityPath()), triangles);
        Require(
            failed.status == ogc::NifCollisionOwnerAttachmentStatus::nonFiniteInput &&
                failed.triangles.empty() && failed.rootToOwnerPath.empty() &&
                failed.storage.triangleBytes == 0u &&
                failed.storage.pathBytes == 0u &&
                failed.storage.estimatedOwnedBytes == failed.storage.stringBytes &&
                failed.triangles.capacity() == 0u &&
                failed.rootToOwnerPath.capacity() == 0u,
            "post-reserve failure releases all retained output transactionally");

        auto rangePath = IdentityPath();
        rangePath[1].transform.translation[0] = 3.4e38F;
        const auto range = ogc::AttachNifCollisionOwnerSpace(
            Asset(std::move(rangePath)), std::vector{ Triangle(
                4u, { 3.0e38F, 0.0F, 0.0F },
                { 3.0e38F, 1.0F, 0.0F }, { 3.0e38F, 0.0F, 1.0F }) });
        Require(
            range.status ==
                ogc::NifCollisionOwnerAttachmentStatus::floatRangeOverflow,
            "finite output outside binary32 range is classified explicitly");

        std::vector<ogc::NifCollisionOwnerPathElement> overflowPath;
        for (std::uint32_t index = 0u; index < 10u; ++index) {
            overflowPath.push_back({
                index,
                index == 0u ? ogc::kNifNoReference : index - 1u,
                Transform({}, {}, 3.4e38F) });
        }
        const auto overflow = ogc::AttachNifCollisionOwnerSpace(
            Asset(std::move(overflowPath)), std::vector{ Triangle() });
        Require(
            overflow.status ==
                ogc::NifCollisionOwnerAttachmentStatus::nonFiniteOutput &&
                overflow.failingPathElement ==
                    (std::numeric_limits<std::size_t>::max)() &&
                overflow.error == "owner transform composition is non-finite",
            "double composition overflow preserves the legacy status, sentinel, and error");

        auto nonFinitePath = IdentityPath();
        nonFinitePath[1].transform.translation[1] =
            std::numeric_limits<float>::quiet_NaN();
        const auto nonFinite = ogc::AttachNifCollisionOwnerSpace(
            Asset(std::move(nonFinitePath)), std::vector{ Triangle() });
        Require(
            nonFinite.status ==
                    ogc::NifCollisionOwnerAttachmentStatus::malformedPath &&
                nonFinite.failingPathElement == 1u &&
                nonFinite.error ==
                    "catalog owner path contains a non-finite or zero-scale transform",
            "non-finite path input preserves the legacy malformed status, index, and error");

        auto zeroScalePath = IdentityPath();
        zeroScalePath[1].transform.scale = 0.0F;
        const auto zeroScale = ogc::AttachNifCollisionOwnerSpace(
            Asset(std::move(zeroScalePath)), std::vector{ Triangle() });
        Require(
            zeroScale.status ==
                    ogc::NifCollisionOwnerAttachmentStatus::malformedPath &&
                zeroScale.failingPathElement == 1u &&
                zeroScale.error == nonFinite.error,
            "zero-scale path input uses the same legacy malformed diagnostic");

        auto degeneratePath = IdentityPath();
        degeneratePath[1].transform.translation[0] = 1.0e8F;
        const auto degenerate = ogc::AttachNifCollisionOwnerSpace(
            Asset(std::move(degeneratePath)), std::vector{ Triangle() });
        Require(
            degenerate.status == ogc::NifCollisionOwnerAttachmentStatus::
                degenerateAfterFloatConversion,
            "exact post-conversion degeneracy is rejected without epsilon");

        auto limited = ogc::NifCollisionOwnerAttachmentLimits{};
        limited.maximumPathElements = 1u;
        const auto limitedResult = ogc::AttachNifCollisionOwnerSpace(
            Asset(IdentityPath()), std::vector{ Triangle() }, limited);
        Require(
            limitedResult.status ==
                ogc::NifCollisionOwnerAttachmentStatus::resourceLimit,
            "caller path limit is enforced");

        auto multipleOwners = Asset(
            IdentityPath(),
            ogc::NifCollisionSemanticBlocker::worldTransformCompositionUnknown);
        ogc::NifCollisionOwnerResult secondOwner;
        secondOwner.ownerBlockIndex = 7u;
        secondOwner.status = ogc::NifCollisionChainStatus::serializedReady;
        ogc::NifSerializedCollisionChain secondChain;
        secondChain.ownerBlockIndex = 7u;
        secondChain.semanticBlockers =
            ogc::NifCollisionSemanticBlocker::targetBodyAssociationUnknown;
        secondOwner.chain = std::move(secondChain);
        secondOwner.pathStatus = ogc::NifCollisionOwnerPathStatus::complete;
        multipleOwners.collisionOwners.push_back(std::move(secondOwner));
        const auto multipleResult = ogc::AttachNifCollisionOwnerSpace(
            multipleOwners, std::vector{ Triangle() });
        Require(
            multipleResult.status ==
                    ogc::NifCollisionOwnerAttachmentStatus::multipleCollisionOwners &&
                multipleResult.semanticBlockers ==
                    (ogc::NifCollisionSemanticBlocker::worldTransformCompositionUnknown |
                     ogc::NifCollisionSemanticBlocker::targetBodyAssociationUnknown),
            "ambiguous owner failure preserves blockers from every chain");
    }
}

int main()
{
    TestIdentityTranslationAndDigest();
    TestNonCommutingCompositionAndNegativeScale();
    TestValidationAndTransactionalFailure();
    std::cout << "NifCollisionOwnerAttachmentTests: all tests passed\n";
}
