#include "ogc/nif/NifCompressedMeshGeometry.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>
#include <utility>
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

    ogc::NifCompressedMeshBigTriangle BigTriangle(
        std::uint16_t first,
        std::uint16_t second,
        std::uint16_t third)
    {
        ogc::NifCompressedMeshBigTriangle result{};
        result.vertices = { first, second, third };
        return result;
    }

    ogc::NifCompressedMeshChunk ChunkWithFlatTriangle(
        std::uint16_t offset,
        std::uint16_t transform = ogc::kNifCompressedMeshNoTransform)
    {
        ogc::NifCompressedMeshChunk chunk{};
        chunk.translation = {
            static_cast<float>(offset),
            0.0F,
            0.0F,
            0.0F };
        chunk.reference = ogc::kNifCompressedMeshNoReference;
        chunk.transformIndex = transform;
        chunk.vertices = {
            0u, 0u, 0u,
            1000u, 0u, 0u,
            0u, 1000u, 0u };
        chunk.indices = { 0u, 1u, 2u };
        return chunk;
    }

    ogc::NifCompressedMeshTransform Transform(
        ogc::NifCollisionVector4 translation,
        ogc::NifCollisionVector4 rotation)
    {
        ogc::NifCompressedMeshTransform result{};
        result.translation = translation;
        result.rotation = rotation;
        return result;
    }

    void RequireVertex(
        const ogc::CollisionVec3& actual,
        ogc::CollisionVec3 expected,
        const char* message)
    {
        Require(actual == expected, message);
    }

    void RequireSameTriangles(
        const std::vector<ogc::CollisionTriangle>& left,
        const std::vector<ogc::CollisionTriangle>& right)
    {
        Require(left.size() == right.size(), "repeated triangle sizes agree");
        for (std::size_t index = 0u; index < left.size(); ++index) {
            Require(left[index].key == right[index].key,
                "repeated triangle keys agree");
            Require(left[index].vertices == right[index].vertices,
                "repeated triangle vertices agree");
            Require(left[index].bounds == right[index].bounds,
                "repeated triangle bounds agree");
        }
    }

    void TestEmptyAndDirectBigTriangles()
    {
        ogc::NifCompressedMeshDataRecord empty;
        const auto emptyResult =
            ogc::DecodeNifCompressedMeshLocalGeometry(empty, 7u);
        Require(emptyResult.status ==
                    ogc::NifCompressedMeshGeometryStatus::ready,
            "empty CMSD is ready with no triangles");
        Require(emptyResult.triangles.empty(), "empty CMSD has no output");

        ogc::NifCompressedMeshDataRecord data;
        data.bigVertices = {
            { 0.0F, 0.0F, 0.0F, 0.0F },
            { 1.0F, 0.0F, 0.0F, 0.0F },
            { 0.0F, 1.0F, 0.0F, 0.0F },
            { 1.0F, 1.0F, 0.0F, 0.0F } };
        data.bigTriangles = {
            BigTriangle(0u, 1u, 2u),
            BigTriangle(1u, 3u, 2u) };
        const auto result =
            ogc::DecodeNifCompressedMeshLocalGeometry(data, 0x1234u);
        Require(static_cast<bool>(result), "big triangles decode");
        Require(result.triangles.size() == 2u, "big triangle count");
        Require(
            result.triangles.capacity() * sizeof(ogc::CollisionTriangle) <=
                ogc::kMaximumNifCompressedMeshGeometryBytes,
            "successful geometry retains capacity within byte policy");
        Require(static_cast<bool>(ogc::ValidateCollisionGeometry(result.triangles)),
            "decoded big geometry passes normalized geometry validation");
        Require(result.triangles[0].key == (ogc::CollisionTriangleKey{ 0x1234u, 0u }),
            "first big triangle key");
        Require(result.triangles[1].key == (ogc::CollisionTriangleKey{ 0x1234u, 1u }),
            "second big triangle key");
        RequireVertex(
            result.triangles[1].vertices[1],
            { 1.0F, 1.0F, 0.0F },
            "big triangle preserves xyz");
    }

    void TestChunkQuantizationStripsAndRemainder()
    {
        ogc::NifCompressedMeshDataRecord data;
        ogc::NifCompressedMeshChunk chunk{};
        chunk.translation = { 10.0F, 20.0F, 30.0F, 0.0F };
        chunk.reference = ogc::kNifCompressedMeshNoReference;
        chunk.transformIndex = ogc::kNifCompressedMeshNoTransform;
        chunk.vertices = {
            0u, 0u, 0u,
            1000u, 0u, 0u,
            0u, 1000u, 0u,
            1000u, 1000u, 0u,
            2000u, 0u, 0u,
            2000u, 1000u, 0u,
            3000u, 0u, 0u };
        chunk.indices = { 0u, 1u, 2u, 3u, 4u, 5u, 6u };
        chunk.strips = { 4u };
        data.chunks.push_back(chunk);

        const auto result =
            ogc::DecodeNifCompressedMeshLocalGeometry(data, 3u);
        Require(static_cast<bool>(result), "chunk geometry decodes");
        Require(result.triangles.size() == 3u, "strip and remainder count");
        RequireVertex(
            result.triangles[0].vertices[0],
            { 10.0F, 20.0F, 30.0F },
            "chunk translation is added");
        RequireVertex(
            result.triangles[0].vertices[1],
            { 11.0F, 20.0F, 30.0F },
            "chunk quantization uses one-thousandth");
        RequireVertex(
            result.triangles[1].vertices[1],
            { 11.0F, 21.0F, 30.0F },
            "odd strip step swaps second and third");
        RequireVertex(
            result.triangles[1].vertices[2],
            { 10.0F, 21.0F, 30.0F },
            "odd strip winding is alternating");
        RequireVertex(
            result.triangles[2].vertices[0],
            { 12.0F, 20.0F, 30.0F },
            "flat remainder begins after all strips");
        Require(result.triangles[2].key == (ogc::CollisionTriangleKey{ 3u, 2u }),
            "chunk output has stable ordinal key");
    }

    void TestChunkOrderAndRepeatability()
    {
        ogc::NifCompressedMeshDataRecord data;
        data.bigVertices = {
            { 0.0F, 0.0F, 0.0F, 0.0F },
            { 1.0F, 0.0F, 0.0F, 0.0F },
            { 0.0F, 1.0F, 0.0F, 0.0F } };
        data.bigTriangles = { BigTriangle(0u, 1u, 2u) };
        data.chunks.push_back(ChunkWithFlatTriangle(10u));
        data.chunks.push_back(ChunkWithFlatTriangle(20u));

        const auto first =
            ogc::DecodeNifCompressedMeshLocalGeometry(data, 9u);
        const auto second =
            ogc::DecodeNifCompressedMeshLocalGeometry(data, 9u);
        Require(static_cast<bool>(first) && static_cast<bool>(second),
            "repeated CMSD decode succeeds");
        RequireSameTriangles(first.triangles, second.triangles);
        Require(first.triangles.size() == 3u, "multi-chunk count");
        Require(first.triangles[0].key == (ogc::CollisionTriangleKey{ 9u, 0u }),
            "big triangles precede chunks");
        Require(first.triangles[1].key == (ogc::CollisionTriangleKey{ 9u, 1u }),
            "first chunk follows big triangles");
        Require(first.triangles[2].key == (ogc::CollisionTriangleKey{ 9u, 2u }),
            "second chunk follows first chunk");
        RequireVertex(
            first.triangles[2].vertices[0],
            { 20.0F, 0.0F, 0.0F },
            "chunk order is source order");
    }

    void TestNormalizedChunkTransforms()
    {
        Require(
            ogc::kNormalizedNifCompressedMeshTransform ==
                "normalized-cmsd-chunk-transform-v1-xyzw",
            "public CMSD transform convention identifier is stable");

        ogc::NifCompressedMeshDataRecord identity;
        identity.transforms.push_back(Transform(
            { 10.0F, 20.0F, 30.0F, 0.0F },
            { 0.0F, 0.0F, 0.0F, 1.0F }));
        identity.chunks.push_back(ChunkWithFlatTriangle(2u, 0u));
        const auto identityResult =
            ogc::DecodeNifCompressedMeshLocalGeometry(identity, 13u);
        Require(identityResult && identityResult.triangles.size() == 1u,
            "identity indexed chunk transform decodes");
        RequireVertex(
            identityResult.triangles[0].vertices[0],
            { 12.0F, 20.0F, 30.0F },
            "transform translation follows chunk-local translation");
        RequireVertex(
            identityResult.triangles[0].vertices[1],
            { 13.0F, 20.0F, 30.0F },
            "identity quaternion preserves normalized chunk coordinates");

        ogc::NifCompressedMeshDataRecord rotated;
        // The deliberately non-unit XYZW quaternion is normalized by the
        // project convention and represents an exact +90-degree Z rotation.
        rotated.transforms.push_back(Transform(
            { 10.0F, 0.0F, 0.0F, 0.0F },
            { 0.0F, 0.0F, 1.0F, 1.0F }));
        rotated.chunks.push_back(ChunkWithFlatTriangle(0u, 0u));
        const auto rotatedResult =
            ogc::DecodeNifCompressedMeshLocalGeometry(rotated, 14u);
        const auto rotatedAgain =
            ogc::DecodeNifCompressedMeshLocalGeometry(rotated, 14u);
        Require(rotatedResult && rotatedAgain,
            "normalized non-unit quaternion transform decodes");
        RequireSameTriangles(rotatedResult.triangles, rotatedAgain.triangles);
        RequireVertex(
            rotatedResult.triangles[0].vertices[0],
            { 10.0F, 0.0F, 0.0F },
            "quaternion transform preserves its translation origin");
        RequireVertex(
            rotatedResult.triangles[0].vertices[1],
            { 10.0F, 1.0F, 0.0F },
            "normalized XYZW quaternion rotates X to positive Y");
        RequireVertex(
            rotatedResult.triangles[0].vertices[2],
            { 9.0F, 0.0F, 0.0F },
            "normalized XYZW quaternion rotates Y to negative X");
    }

    void TestMultipleStrips()
    {
        ogc::NifCompressedMeshDataRecord data;
        auto chunk = ChunkWithFlatTriangle(0u);
        chunk.vertices = {
            0u, 0u, 0u,
            1000u, 0u, 0u,
            0u, 1000u, 0u,
            2000u, 0u, 0u,
            3000u, 0u, 0u,
            2000u, 1000u, 0u };
        chunk.indices = { 0u, 1u, 2u, 3u, 4u, 5u };
        chunk.strips = { 3u, 3u };
        data.chunks.push_back(std::move(chunk));

        const auto result =
            ogc::DecodeNifCompressedMeshLocalGeometry(data, 11u);
        Require(static_cast<bool>(result), "multiple strips decode");
        Require(result.triangles.size() == 2u, "multiple strip count");
        RequireVertex(
            result.triangles[1].vertices[0],
            { 2.0F, 0.0F, 0.0F },
            "second strip starts after first strip");
        Require(result.triangles[1].key == (ogc::CollisionTriangleKey{ 11u, 1u }),
            "multiple strip ordinal is stable");
    }

    void TestMalformedAndUnsupportedInputs()
    {
        ogc::NifCompressedMeshDataRecord valid;
        valid.bigVertices = {
            { 0.0F, 0.0F, 0.0F, 0.0F },
            { 1.0F, 0.0F, 0.0F, 0.0F },
            { 0.0F, 1.0F, 0.0F, 0.0F } };
        valid.bigTriangles = { BigTriangle(0u, 1u, 2u) };

        const auto zeroBody =
            ogc::DecodeNifCompressedMeshLocalGeometry(valid, 0u);
        Require(zeroBody.status ==
                    ogc::NifCompressedMeshGeometryStatus::invalidInput,
            "zero body identity is rejected");

        auto badIndex = valid;
        badIndex.bigTriangles[0] = BigTriangle(0u, 1u, 3u);
        auto result =
            ogc::DecodeNifCompressedMeshLocalGeometry(badIndex, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::invalidIndex,
            "big index is rejected");
        Require(result.triangles.empty(), "invalid big index has no partial output");

        auto degenerate = valid;
        degenerate.bigTriangles[0] = BigTriangle(0u, 0u, 1u);
        result = ogc::DecodeNifCompressedMeshLocalGeometry(degenerate, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::degenerateTriangle,
            "degenerate triangle is rejected");
        Require(result.triangles.empty(), "degenerate input has no partial output");

        auto nonFinite = valid;
        nonFinite.bigVertices[0][0] = std::numeric_limits<float>::quiet_NaN();
        result = ogc::DecodeNifCompressedMeshLocalGeometry(nonFinite, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
            "non-finite big vertex is rejected");

        auto transformed = ogc::NifCompressedMeshDataRecord{};
        transformed.chunks.push_back(ChunkWithFlatTriangle(0u, 2u));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(transformed, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::invalidIndex,
            "out-of-range chunk transform is rejected");

        auto zeroQuaternion = ogc::NifCompressedMeshDataRecord{};
        zeroQuaternion.transforms.push_back(Transform({}, {}));
        zeroQuaternion.chunks.push_back(ChunkWithFlatTriangle(0u, 0u));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            zeroQuaternion, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::unsupportedTransform,
            "zero selected quaternion is explicitly unsupported");

        auto nonFiniteTransform = ogc::NifCompressedMeshDataRecord{};
        nonFiniteTransform.transforms.push_back(Transform(
            { std::numeric_limits<float>::infinity(), 0.0F, 0.0F, 0.0F },
            { 0.0F, 0.0F, 0.0F, 1.0F }));
        nonFiniteTransform.chunks.push_back(ChunkWithFlatTriangle(0u, 0u));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            nonFiniteTransform, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
            "non-finite selected transform is rejected");

        auto linked = ogc::NifCompressedMeshDataRecord{};
        auto linkedChunk = ChunkWithFlatTriangle(0u);
        linkedChunk.reference = 3u;
        linked.chunks.push_back(std::move(linkedChunk));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(linked, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::unsupportedReference,
            "non-sentinel chunk reference is unsupported");

        auto malformedVertices = ogc::NifCompressedMeshDataRecord{};
        auto malformedChunk = ChunkWithFlatTriangle(0u);
        malformedChunk.vertices.push_back(0u);
        malformedVertices.chunks.push_back(std::move(malformedChunk));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(malformedVertices, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::malformedInput,
            "non-triplet chunk vertices are rejected");

        auto malformedStrips = ogc::NifCompressedMeshDataRecord{};
        auto stripChunk = ChunkWithFlatTriangle(0u);
        stripChunk.strips = { 4u };
        malformedStrips.chunks.push_back(std::move(stripChunk));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(malformedStrips, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::malformedInput,
            "strip lengths beyond indices are rejected");

        auto malformedRemainder = ogc::NifCompressedMeshDataRecord{};
        auto remainderChunk = ChunkWithFlatTriangle(0u);
        remainderChunk.strips = { 1u };
        malformedRemainder.chunks.push_back(std::move(remainderChunk));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(malformedRemainder, 1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::malformedInput,
            "non-triplet flat remainder is rejected");

        auto nonFiniteTranslation = ogc::NifCompressedMeshDataRecord{};
        auto translatedChunk = ChunkWithFlatTriangle(0u);
        translatedChunk.translation[1] =
            std::numeric_limits<float>::infinity();
        nonFiniteTranslation.chunks.push_back(std::move(translatedChunk));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            nonFiniteTranslation,
            1u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
            "non-finite chunk translation is rejected");
    }

    void TestLimitsAndAllOrNothing()
    {
        ogc::NifCompressedMeshDataRecord data;
        data.bigVertices = {
            { 0.0F, 0.0F, 0.0F, 0.0F },
            { 1.0F, 0.0F, 0.0F, 0.0F },
            { 0.0F, 1.0F, 0.0F, 0.0F },
            { 0.0F, 0.0F, 1.0F, 0.0F } };
        data.bigTriangles = {
            BigTriangle(0u, 1u, 2u),
            BigTriangle(0u, 3u, 1u) };

        ogc::NifCompressedMeshGeometryLimits oneTriangle;
        oneTriangle.maximumTriangles = 1u;
        auto result = ogc::DecodeNifCompressedMeshLocalGeometry(
            data,
            4u,
            oneTriangle);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::resourceLimit,
            "triangle limit is enforced before output allocation");
        Require(result.triangles.empty(), "triangle limit has no partial output");

        ogc::NifCompressedMeshGeometryLimits noStorage;
        noStorage.maximumRetainedBytes = sizeof(ogc::CollisionTriangle) - 1u;
        result = ogc::DecodeNifCompressedMeshLocalGeometry(data, 4u, noStorage);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::resourceLimit,
            "retained byte limit is enforced");
        Require(result.triangles.empty(), "byte limit has no partial output");

        ogc::NifCompressedMeshGeometryLimits tinyInput;
        tinyInput.maximumInputElements = 20u;
        auto shortStripInput = ogc::NifCompressedMeshDataRecord{};
        for (std::size_t index = 0u; index < 8u; ++index) {
            auto chunk = ChunkWithFlatTriangle(0u);
            chunk.vertices.clear();
            chunk.indices.clear();
            chunk.strips = { 0u, 1u, 2u };
            shortStripInput.chunks.push_back(std::move(chunk));
        }
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            shortStripInput,
            4u,
            tinyInput);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::resourceLimit,
            "aggregate input element limit rejects short-strip amplification");
        Require(result.triangles.empty(),
            "aggregate input element limit has no partial output");

        ogc::NifCompressedMeshGeometryLimits tinyBytes;
        tinyBytes.maximumInputBytes = sizeof(ogc::NifCompressedMeshChunk) - 1u;
        auto oneChunk = ogc::NifCompressedMeshDataRecord{};
        oneChunk.chunks.push_back(ChunkWithFlatTriangle(0u));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            oneChunk,
            4u,
            tinyBytes);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::resourceLimit,
            "aggregate input byte limit rejects before deep scans");

        auto transformInput = ogc::NifCompressedMeshDataRecord{};
        transformInput.transforms.push_back(Transform(
            {}, { 0.0F, 0.0F, 0.0F, 1.0F }));
        auto transformInputLimits = ogc::NifCompressedMeshGeometryLimits{};
        transformInputLimits.maximumInputElements = 0u;
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            transformInput,
            4u,
            transformInputLimits);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::resourceLimit,
            "transform records are charged to the input-element budget");

        auto firstValidSecondInvalid = data;
        auto invalidChunk = ChunkWithFlatTriangle(3u);
        invalidChunk.indices[2] = 9u;
        firstValidSecondInvalid.chunks.push_back(std::move(invalidChunk));
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            firstValidSecondInvalid,
            4u);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::invalidIndex,
            "later invalid chunk fails whole decode");
        Require(result.triangles.empty(), "later failure has no partial output");

        ogc::NifCompressedMeshGeometryLimits invalidLimits;
        invalidLimits.maximumTriangles =
            ogc::kMaximumNifCompressedMeshGeometryTriangles + 1u;
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            data,
            4u,
            invalidLimits);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::invalidInput,
            "limits above hard policy are rejected");

        invalidLimits.maximumInputElements =
            ogc::kMaximumNifCompressedMeshGeometryInputElements + 1u;
        result = ogc::DecodeNifCompressedMeshLocalGeometry(
            data,
            4u,
            invalidLimits);
        Require(result.status ==
                    ogc::NifCompressedMeshGeometryStatus::invalidInput,
            "input limits above hard policy are rejected");
    }
}

int main()
{
    TestEmptyAndDirectBigTriangles();
    TestChunkQuantizationStripsAndRemainder();
    TestChunkOrderAndRepeatability();
    TestNormalizedChunkTransforms();
    TestMultipleStrips();
    TestMalformedAndUnsupportedInputs();
    TestLimitsAndAllOrNothing();
    return EXIT_SUCCESS;
}
