#include <cstdlib>
#include <xmmintrin.h>
#include "ogc/NifCompressedMeshGeometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool CheckedAdd(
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

        [[nodiscard]] bool CheckedMultiply(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left != 0u && right >
                    std::numeric_limits<std::size_t>::max() / left) {
                return false;
            }
            result = left * right;
            return true;
        }

        [[nodiscard]] NifCompressedMeshGeometryResult Failure(
            NifCompressedMeshGeometryStatus status,
            const char* error);

        [[nodiscard]] NifCompressedMeshGeometryResult Success();

        struct InputBudget
        {
            std::size_t elements{};
            std::size_t bytes{};
        };

        [[nodiscard]] NifCompressedMeshGeometryResult AddInputBudget(
            InputBudget& budget,
            std::size_t elementCount,
            std::size_t elementSize,
            const NifCompressedMeshGeometryLimits& limits)
        {
            std::size_t updatedElements{};
            if (!CheckedAdd(budget.elements, elementCount, updatedElements)) {
                return Failure(
                    NifCompressedMeshGeometryStatus::arithmeticOverflow,
                    "CMSD input element count overflowed");
            }
            if (updatedElements >
                    kMaximumNifCompressedMeshGeometryInputElements ||
                updatedElements > limits.maximumInputElements) {
                return Failure(
                    NifCompressedMeshGeometryStatus::resourceLimit,
                    "CMSD aggregate input element cap exceeded");
            }

            std::size_t addedBytes{};
            if (!CheckedMultiply(elementCount, elementSize, addedBytes)) {
                return Failure(
                    NifCompressedMeshGeometryStatus::arithmeticOverflow,
                    "CMSD input byte count overflowed");
            }
            std::size_t updatedBytes{};
            if (!CheckedAdd(budget.bytes, addedBytes, updatedBytes)) {
                return Failure(
                    NifCompressedMeshGeometryStatus::arithmeticOverflow,
                    "CMSD aggregate input byte count overflowed");
            }
            if (updatedBytes > kMaximumNifCompressedMeshGeometryInputBytes ||
                updatedBytes > limits.maximumInputBytes) {
                return Failure(
                    NifCompressedMeshGeometryStatus::resourceLimit,
                    "CMSD aggregate input byte cap exceeded");
            }
            budget.elements = updatedElements;
            budget.bytes = updatedBytes;
            return Success();
        }

        [[nodiscard]] NifCompressedMeshGeometryResult ValidateInputBudget(
            const NifCompressedMeshDataRecord& data,
            const NifCompressedMeshGeometryLimits& limits)
        {
            InputBudget budget;
            auto status = AddInputBudget(
                budget,
                data.transforms.size(),
                sizeof(NifCompressedMeshTransform),
                limits);
            if (!status) {
                return status;
            }
            status = AddInputBudget(
                budget,
                data.bigVertices.size(),
                sizeof(NifCollisionVector4),
                limits);
            if (!status) {
                return status;
            }
            status = AddInputBudget(
                budget,
                data.bigTriangles.size(),
                sizeof(NifCompressedMeshBigTriangle),
                limits);
            if (!status) {
                return status;
            }
            status = AddInputBudget(
                budget,
                data.chunks.size(),
                sizeof(NifCompressedMeshChunk),
                limits);
            if (!status) {
                return status;
            }

            for (const auto& chunk : data.chunks) {
                if (chunk.vertices.size() > kMaximumNifCollisionChunkElements ||
                    chunk.indices.size() > kMaximumNifCollisionChunkElements ||
                    chunk.strips.size() > kMaximumNifCollisionChunkElements ||
                    chunk.weldingInformation.size() >
                        kMaximumNifCollisionChunkElements) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::resourceLimit,
                        "CMSD chunk input vector exceeds its bounded cap");
                }
                status = AddInputBudget(
                    budget,
                    chunk.vertices.size(),
                    sizeof(std::uint16_t),
                    limits);
                if (!status) {
                    return status;
                }
                status = AddInputBudget(
                    budget,
                    chunk.indices.size(),
                    sizeof(std::uint16_t),
                    limits);
                if (!status) {
                    return status;
                }
                status = AddInputBudget(
                    budget,
                    chunk.strips.size(),
                    sizeof(std::uint16_t),
                    limits);
                if (!status) {
                    return status;
                }
                status = AddInputBudget(
                    budget,
                    chunk.weldingInformation.size(),
                    sizeof(std::uint16_t),
                    limits);
                if (!status) {
                    return status;
                }
            }
            return Success();
        }

        [[nodiscard]] CollisionTriangle MakeTriangle(
            std::uint64_t body,
            std::size_t ordinal,
            const CollisionVec3& first,
            const CollisionVec3& second,
            const CollisionVec3& third)
        {
            CollisionTriangle result{};
            result.key = { body, static_cast<std::uint64_t>(ordinal) };
            result.vertices = { first, second, third };
            result.bounds.minimum = first;
            result.bounds.maximum = first;
            for (const auto& vertex : result.vertices) {
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    result.bounds.minimum[axis] = std::min(
                        result.bounds.minimum[axis], vertex[axis]);
                    result.bounds.maximum[axis] = std::max(
                        result.bounds.maximum[axis], vertex[axis]);
                }
            }
            return result;
        }

        [[nodiscard]] NifCompressedMeshGeometryResult Failure(
            NifCompressedMeshGeometryStatus status,
            const char* error)
        {
            NifCompressedMeshGeometryResult result{};
            result.status = status;
            result.error = error;
            return result;
        }

        [[nodiscard]] NifCompressedMeshGeometryResult Success()
        {
            NifCompressedMeshGeometryResult result{};
            result.status = NifCompressedMeshGeometryStatus::ready;
            return result;
        }

        [[nodiscard]] NifCompressedMeshGeometryResult StatusOnly(
            NifCompressedMeshGeometryStatus status) noexcept
        {
            NifCompressedMeshGeometryResult result{};
            result.status = status;
            return result;
        }

        [[nodiscard]] NifCompressedMeshGeometryResult AllocationFailure() noexcept
        {
            return StatusOnly(NifCompressedMeshGeometryStatus::allocationFailure);
        }

        [[nodiscard]] NifCompressedMeshGeometryResult MapValidation(
            const CollisionGeometryValidationResult& validation)
        {
            switch (validation.status) {
            case CollisionGeometryStatus::ready:
                return Success();
            case CollisionGeometryStatus::nonFiniteCoordinate:
                return Failure(
                    NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
                    "CMSD geometry contains a non-finite coordinate");
            case CollisionGeometryStatus::malformedBounds:
                return Failure(
                    NifCompressedMeshGeometryStatus::malformedInput,
                    "CMSD geometry produced malformed bounds");
            case CollisionGeometryStatus::degenerateTriangle:
                return Failure(
                    NifCompressedMeshGeometryStatus::degenerateTriangle,
                    "CMSD geometry contains a degenerate triangle");
            case CollisionGeometryStatus::arithmeticOverflow:
                return Failure(
                    NifCompressedMeshGeometryStatus::arithmeticOverflow,
                    "CMSD geometry validation overflowed");
            case CollisionGeometryStatus::unsupportedRepresentation:
                return Failure(
                    NifCompressedMeshGeometryStatus::malformedInput,
                    "CMSD geometry validation is unsupported");
            }
            return Failure(
                NifCompressedMeshGeometryStatus::malformedInput,
                "CMSD geometry validation returned an unknown status");
        }

        [[nodiscard]] NifCompressedMeshGeometryResult ValidateTriangle(
            const CollisionTriangle& triangle)
        {
            const auto validation = ValidateCollisionTriangle(triangle);
            if (validation) {
                return Success();
            }
            return MapValidation(validation);
        }

        [[nodiscard]] NifCompressedMeshGeometryResult ValidateLimits(
            const NifCompressedMeshGeometryLimits& limits)
        {
            if (limits.maximumTriangles >
                    kMaximumNifCompressedMeshGeometryTriangles ||
                limits.maximumRetainedBytes > kMaximumNifCompressedMeshGeometryBytes ||
                limits.maximumInputElements >
                    kMaximumNifCompressedMeshGeometryInputElements ||
                limits.maximumInputBytes >
                    kMaximumNifCompressedMeshGeometryInputBytes) {
                return Failure(
                    NifCompressedMeshGeometryStatus::invalidInput,
                    "CMSD geometry limits exceed the hard policy");
            }
            return Success();
        }

        [[nodiscard]] NifCompressedMeshGeometryResult AddTriangleCount(
            std::size_t& count,
            std::size_t amount,
            const NifCompressedMeshGeometryLimits& limits)
        {
            std::size_t updated{};
            if (!CheckedAdd(count, amount, updated)) {
                return Failure(
                    NifCompressedMeshGeometryStatus::arithmeticOverflow,
                    "CMSD triangle count overflowed");
            }
            if (updated > kMaximumNifCompressedMeshGeometryTriangles ||
                updated > limits.maximumTriangles) {
                return Failure(
                    NifCompressedMeshGeometryStatus::resourceLimit,
                    "CMSD triangle output exceeds its bounded cap");
            }
            count = updated;
            return Success();
        }

        struct NormalizedChunkTransform
        {
            bool active{};
            std::array<double, 9> rotation{
                1.0, 0.0, 0.0,
                0.0, 1.0, 0.0,
                0.0, 0.0, 1.0 };
            std::array<double, 3> translation{};
            // The serialized quaternion (x, y, z, w) and translation, for
            // the Havok float path.
            std::array<float, 4> quaternion{ 0.0F, 0.0F, 0.0F, 1.0F };
            std::array<float, 3> floatTranslation{};
        };

        // Research: OGC_CMS_HAVOK decodes chunk vertices as hkpCompressedMeshShape
        // does, in float: quantized * error + offset, then the chunk transform
        // applied with hkVector4::setRotatedDir(hkQuaternion) (Hypothesis).
        const bool kHavokFloat = [] {
            const char* t = std::getenv("OGC_CMS_HAVOK");
            return !t || t[0] != '0';
        }();
        // OGC_CMS_HAVOK=m: rotate with the hkRotation built from the quaternion.
        const bool kHavokMatrix = [] {
            const char* t = std::getenv("OGC_CMS_HAVOK");
            return t && t[0] == 'm';
        }();
        thread_local float tError = 0.001F;

        [[nodiscard]] NifCompressedMeshGeometryResult ResolveChunkTransform(
            const NifCompressedMeshDataRecord& data,
            const NifCompressedMeshChunk& chunk,
            NormalizedChunkTransform& result)
        {
            result = {};
            if (chunk.transformIndex == kNifCompressedMeshNoTransform)
                return Success();
            if (static_cast<std::size_t>(chunk.transformIndex) >=
                data.transforms.size()) {
                return Failure(
                    NifCompressedMeshGeometryStatus::invalidIndex,
                    "CMSD chunk transformIndex exceeds the transform table");
            }
            const auto& transform = data.transforms[chunk.transformIndex];
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                if (!std::isfinite(transform.translation[axis])) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
                        "CMSD selected transform translation is non-finite");
                }
                result.translation[axis] =
                    static_cast<double>(transform.translation[axis]);
            }
            const double x = static_cast<double>(transform.rotation[0]);
            const double y = static_cast<double>(transform.rotation[1]);
            const double z = static_cast<double>(transform.rotation[2]);
            const double w = static_cast<double>(transform.rotation[3]);
            if (!std::isfinite(x) || !std::isfinite(y) ||
                !std::isfinite(z) || !std::isfinite(w)) {
                return Failure(
                    NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
                    "CMSD selected transform quaternion is non-finite");
            }
            result.quaternion = { transform.rotation[0], transform.rotation[1], transform.rotation[2], transform.rotation[3] };
            result.floatTranslation = { transform.translation[0], transform.translation[1], transform.translation[2] };
            const double xx = x * x;
            const double yy = y * y;
            const double zz = z * z;
            const double ww = w * w;
            const double normSquared = ((xx + yy) + zz) + ww;
            if (!std::isfinite(normSquared) || normSquared == 0.0) {
                return Failure(
                    NifCompressedMeshGeometryStatus::unsupportedTransform,
                    "CMSD selected transform quaternion cannot be normalized");
            }
            const double twiceOverNorm = 2.0 / normSquared;
            result.rotation = {
                1.0 - twiceOverNorm * (yy + zz),
                twiceOverNorm * (x * y - z * w),
                twiceOverNorm * (x * z + y * w),
                twiceOverNorm * (x * y + z * w),
                1.0 - twiceOverNorm * (xx + zz),
                twiceOverNorm * (y * z - x * w),
                twiceOverNorm * (x * z - y * w),
                twiceOverNorm * (y * z + x * w),
                1.0 - twiceOverNorm * (xx + yy) };
            for (const double value : result.rotation) {
                if (!std::isfinite(value)) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::unsupportedTransform,
                        "CMSD normalized transform rotation is non-finite");
                }
            }
            result.active = true;
            return Success();
        }

        [[nodiscard]] NifCompressedMeshGeometryResult ValidateChunkShape(
            const NifCompressedMeshDataRecord& data,
            const NifCompressedMeshChunk& chunk,
            std::size_t& triangleCount,
            const NifCompressedMeshGeometryLimits& limits)
        {
            if (chunk.reference != kNifCompressedMeshNoReference) {
                return Failure(
                    NifCompressedMeshGeometryStatus::unsupportedReference,
                    "CMSD chunk reference linkage is unsupported");
            }
            NormalizedChunkTransform transform;
            auto transformStatus = ResolveChunkTransform(data, chunk, transform);
            if (!transformStatus) return transformStatus;
            if (chunk.vertices.size() % 3u != 0u ||
                chunk.vertices.size() > kMaximumNifCollisionChunkElements ||
                chunk.indices.size() > kMaximumNifCollisionChunkElements ||
                chunk.strips.size() > kMaximumNifCollisionChunkElements ||
                chunk.weldingInformation.size() >
                    kMaximumNifCollisionChunkElements) {
                return Failure(
                    NifCompressedMeshGeometryStatus::malformedInput,
                    "CMSD chunk vertex or index vectors are malformed");
            }
            if (!std::isfinite(chunk.translation[0]) ||
                !std::isfinite(chunk.translation[1]) ||
                !std::isfinite(chunk.translation[2])) {
                return Failure(
                    NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
                    "CMSD chunk translation is non-finite");
            }

            const std::size_t vertexCount = chunk.vertices.size() / 3u;
            for (const auto index : chunk.indices) {
                if (static_cast<std::size_t>(index) >= vertexCount) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::invalidIndex,
                        "CMSD chunk index exceeds its vertex triplets");
                }
            }

            std::size_t consumed = 0u;
            for (const auto stripLength : chunk.strips) {
                std::size_t updatedConsumed{};
                if (!CheckedAdd(
                        consumed,
                        static_cast<std::size_t>(stripLength),
                        updatedConsumed) ||
                    updatedConsumed > chunk.indices.size()) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::malformedInput,
                        "CMSD strip lengths exceed the index vector");
                }
                consumed = updatedConsumed;
                if (stripLength >= 3u) {
                    const auto stripTriangles =
                        static_cast<std::size_t>(stripLength) - 2u;
                    auto status = AddTriangleCount(
                        triangleCount, stripTriangles, limits);
                    if (!status) {
                        return status;
                    }
                }
            }
            if (consumed > chunk.indices.size()) {
                return Failure(
                    NifCompressedMeshGeometryStatus::malformedInput,
                    "CMSD strip accounting exceeded the index vector");
            }
            const auto remaining = chunk.indices.size() - consumed;
            if (remaining % 3u != 0u) {
                return Failure(
                    NifCompressedMeshGeometryStatus::malformedInput,
                    "CMSD flat remainder is not a triangle sequence");
            }
            return AddTriangleCount(triangleCount, remaining / 3u, limits);
        }

        [[nodiscard]] CollisionVec3 BigVertex(
            const NifCompressedMeshDataRecord& data,
            std::size_t index) noexcept
        {
            return {
                data.bigVertices[index][0],
                data.bigVertices[index][1],
                data.bigVertices[index][2] };
        }

        [[nodiscard]] CollisionVec3 RawChunkVertex(
            const NifCompressedMeshChunk& chunk,
            std::size_t index) noexcept
        {
            const std::size_t offset = index * 3u;
            if (kHavokFloat) {
                return {
                    static_cast<float>(chunk.vertices[offset]) * tError + chunk.translation[0],
                    static_cast<float>(chunk.vertices[offset + 1u]) * tError + chunk.translation[1],
                    static_cast<float>(chunk.vertices[offset + 2u]) * tError + chunk.translation[2] };
            }
            return {
                static_cast<float>(chunk.vertices[offset]) / 1000.0F +
                    chunk.translation[0],
                static_cast<float>(chunk.vertices[offset + 1u]) / 1000.0F +
                    chunk.translation[1],
                static_cast<float>(chunk.vertices[offset + 2u]) / 1000.0F +
                chunk.translation[2] };
        }

        [[nodiscard]] NifCompressedMeshGeometryResult ChunkVertex(
            const NifCompressedMeshChunk& chunk,
            std::size_t index,
            const NormalizedChunkTransform& transform,
            CollisionVec3& result)
        {
            const auto raw = RawChunkVertex(chunk, index);
            for (const float value : raw) {
                if (!std::isfinite(value)) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
                        "CMSD chunk vertex is non-finite");
                }
            }
            if (!transform.active) {
                result = raw;
                return Success();
            }
            if (kHavokMatrix) {
                const auto& q = transform.quaternion;
                const float x2 = q[0] + q[0], y2 = q[1] + q[1], z2 = q[2] + q[2];
                const float xx = q[0] * x2, xy = q[0] * y2, xz = q[0] * z2;
                const float yy = q[1] * y2, yz = q[1] * z2, zz = q[2] * z2;
                const float wx = q[3] * x2, wy = q[3] * y2, wz = q[3] * z2;
                const float c0[3] = { 1.0F - (yy + zz), xy + wz, xz - wy };
                const float c1[3] = { xy - wz, 1.0F - (xx + zz), yz + wx };
                const float c2[3] = { xz + wy, yz - wx, 1.0F - (xx + yy) };
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    result[axis] = ((c0[axis] * raw[0] + c1[axis] * raw[1]) + c2[axis] * raw[2]) +
                        transform.floatTranslation[axis];
                }
                return Success();
            }
            const auto& tq = transform.quaternion;
            const float unit = ((tq[0] * tq[0] + tq[1] * tq[1]) + tq[2] * tq[2]) + tq[3] * tq[3];
            // Havok's formula assumes a unit quaternion; a clearly non-unit
            // one keeps the normalizing double path.
            if (kHavokFloat && std::abs(unit - 1.0F) < 1e-3F) {
                // OGC_CMS_QNORM: s = normalize the quaternion with sqrt,
                // r = with rsqrtss and one Newton step.
                static const char qnorm = [] {
                    const char* t = std::getenv("OGC_CMS_QNORM");
                    return t ? t[0] : '\0';
                }();
                auto q = transform.quaternion;
                if (qnorm) {
                    const float l2 = ((q[0] * q[0] + q[1] * q[1]) + q[2] * q[2]) + q[3] * q[3];
                    float inv;
                    if (qnorm == 's') {
                        inv = 1.0F / std::sqrt(l2);
                    } else {
                        const float e = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(l2)));
                        inv = (0.5F * e) * (3.0F - (l2 * e) * e);
                    }
                    for (auto& c : q) c = c * inv;
                }
                const float w = q[3];
                const float q2minus1 = w * w - 0.5F;
                const float dot = q[0] * raw[0] + q[1] * raw[1] + q[2] * raw[2];
                const float cross[3] = {
                    q[1] * raw[2] - q[2] * raw[1],
                    q[2] * raw[0] - q[0] * raw[2],
                    q[0] * raw[1] - q[1] * raw[0],
                };
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    float r = raw[axis] * q2minus1;
                    r = r + q[axis] * dot;
                    r = r + cross[axis] * w;
                    r = r + r;
                    result[axis] = r + transform.floatTranslation[axis];
                }
                return Success();
            }
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                double output = transform.translation[axis];
                for (std::size_t input = 0u; input < 3u; ++input) {
                    output += transform.rotation[axis * 3u + input] *
                        static_cast<double>(raw[input]);
                }
                if (!std::isfinite(output) ||
                    std::abs(output) > static_cast<double>(
                        std::numeric_limits<float>::max())) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
                        "CMSD normalized transform output is outside binary32");
                }
                result[axis] = static_cast<float>(output);
                if (!std::isfinite(result[axis])) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
                        "CMSD normalized transform output is non-finite");
                }
            }
            return Success();
        }

        [[nodiscard]] NifCompressedMeshGeometryResult ValidateGlobalVertexIndex(
            std::size_t vertexBase,
            std::uint16_t localIndex,
            std::size_t totalVertices,
            std::size_t& globalIndex)
        {
            if (!CheckedAdd(
                    vertexBase,
                    static_cast<std::size_t>(localIndex),
                    globalIndex)) {
                return Failure(
                    NifCompressedMeshGeometryStatus::arithmeticOverflow,
                    "CMSD global vertex index overflowed");
            }
            if (globalIndex >= totalVertices) {
                return Failure(
                    NifCompressedMeshGeometryStatus::invalidIndex,
                    "CMSD global chunk vertex index exceeds the vertex table");
            }
            return Success();
        }

        [[nodiscard]] NifCompressedMeshGeometryResult ValidateAndReserveSize(
            std::size_t triangleCount,
            const NifCompressedMeshGeometryLimits& limits)
        {
            std::size_t bytes{};
            if (!CheckedMultiply(
                    triangleCount, sizeof(CollisionTriangle), bytes)) {
                return Failure(
                    NifCompressedMeshGeometryStatus::arithmeticOverflow,
                    "CMSD triangle storage size overflowed");
            }
            if (bytes > kMaximumNifCompressedMeshGeometryBytes ||
                bytes > limits.maximumRetainedBytes) {
                return Failure(
                    NifCompressedMeshGeometryStatus::resourceLimit,
                    "CMSD triangle storage exceeds its bounded cap");
            }
            return Success();
        }
    }

    NifCompressedMeshGeometryResult DecodeNifCompressedMeshLocalGeometry(
        const NifCompressedMeshDataRecord& data,
        std::uint64_t stableBodyIdentity,
        NifCompressedMeshGeometryLimits limits)
    {
        try {
            tError = data.error != 0.0F ? data.error : 0.001F;
            if (stableBodyIdentity == 0u) {
                return Failure(
                    NifCompressedMeshGeometryStatus::invalidInput,
                    "CMSD geometry requires a nonzero stable body identity");
            }
            auto status = ValidateLimits(limits);
            if (!status) {
                return status;
            }
            if (data.transforms.size() > kMaximumNifCollisionArrayElements ||
                data.bigVertices.size() > kMaximumNifCollisionArrayElements ||
                data.bigTriangles.size() > kMaximumNifCollisionArrayElements ||
                data.chunks.size() > kMaximumNifCollisionArrayElements) {
                return Failure(
                    NifCompressedMeshGeometryStatus::resourceLimit,
                    "CMSD top-level geometry arrays exceed their bounded cap");
            }
            status = ValidateInputBudget(data, limits);
            if (!status) {
                return status;
            }

            std::size_t totalVertices = data.bigVertices.size();
            if (totalVertices > kMaximumNifCompressedMeshGeometryVertices) {
                return Failure(
                    NifCompressedMeshGeometryStatus::resourceLimit,
                    "CMSD vertex count exceeds its bounded cap");
            }
            for (const auto& chunk : data.chunks) {
                if (chunk.vertices.size() % 3u != 0u ||
                    chunk.vertices.size() > kMaximumNifCollisionChunkElements) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::malformedInput,
                        "CMSD chunk vertex vector is malformed");
                }
                std::size_t updatedVertices{};
                if (!CheckedAdd(
                        totalVertices,
                        chunk.vertices.size() / 3u,
                        updatedVertices)) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::arithmeticOverflow,
                        "CMSD global vertex count overflowed");
                }
                if (updatedVertices >
                    kMaximumNifCompressedMeshGeometryVertices) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::resourceLimit,
                        "CMSD global vertex count exceeds its bounded cap");
                }
                totalVertices = updatedVertices;
            }

            for (const auto& vertex : data.bigVertices) {
                if (!std::isfinite(vertex[0]) || !std::isfinite(vertex[1]) ||
                    !std::isfinite(vertex[2])) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::nonFiniteCoordinate,
                        "CMSD big vertex is non-finite");
                }
            }
            for (const auto& triangle : data.bigTriangles) {
                for (const auto index : triangle.vertices) {
                    if (static_cast<std::size_t>(index) >=
                        data.bigVertices.size()) {
                        return Failure(
                            NifCompressedMeshGeometryStatus::invalidIndex,
                            "CMSD big triangle index exceeds big vertices");
                    }
                }
            }

            std::size_t triangleCount = data.bigTriangles.size();
            if (triangleCount > kMaximumNifCompressedMeshGeometryTriangles ||
                triangleCount > limits.maximumTriangles) {
                return Failure(
                    NifCompressedMeshGeometryStatus::resourceLimit,
                    "CMSD triangle output exceeds its bounded cap");
            }
            for (const auto& chunk : data.chunks) {
                status = ValidateChunkShape(
                    data, chunk, triangleCount, limits);
                if (!status) {
                    return status;
                }
            }
            status = ValidateAndReserveSize(triangleCount, limits);
            if (!status) {
                return status;
            }

            std::size_t ordinal = 0u;
            for (const auto& triangle : data.bigTriangles) {
                const auto candidate = MakeTriangle(
                    stableBodyIdentity,
                    ordinal,
                    BigVertex(data, triangle.vertices[0]),
                    BigVertex(data, triangle.vertices[1]),
                    BigVertex(data, triangle.vertices[2]));
                status = ValidateTriangle(candidate);
                if (!status) {
                    return status;
                }
                ++ordinal;
            }

            std::size_t vertexBase = data.bigVertices.size();
            for (const auto& chunk : data.chunks) {
                NormalizedChunkTransform transform;
                status = ResolveChunkTransform(data, chunk, transform);
                if (!status) return status;
                const auto vertexCount = chunk.vertices.size() / 3u;
                std::size_t consumed = 0u;
                for (const auto stripLength : chunk.strips) {
                    for (std::size_t step = 0u;
                         step + 2u < static_cast<std::size_t>(stripLength);
                         ++step) {
                        const auto first = chunk.indices[consumed + step];
                        const auto second = chunk.indices[consumed + step + 1u];
                        const auto third = chunk.indices[consumed + step + 2u];
                        std::size_t globalIndex{};
                        status = ValidateGlobalVertexIndex(
                            vertexBase,
                            first,
                            totalVertices,
                            globalIndex);
                        if (!status) {
                            return status;
                        }
                        status = ValidateGlobalVertexIndex(
                            vertexBase,
                            second,
                            totalVertices,
                            globalIndex);
                        if (!status) {
                            return status;
                        }
                        status = ValidateGlobalVertexIndex(
                            vertexBase,
                            third,
                            totalVertices,
                            globalIndex);
                        if (!status) {
                            return status;
                        }
                        CollisionVec3 firstVertex{};
                        CollisionVec3 secondVertex{};
                        CollisionVec3 thirdVertex{};
                        status = ChunkVertex(
                            chunk, first, transform, firstVertex);
                        if (!status) return status;
                        status = ChunkVertex(
                            chunk,
                            (step % 2u == 0u) ? second : third,
                            transform,
                            secondVertex);
                        if (!status) return status;
                        status = ChunkVertex(
                            chunk,
                            (step % 2u == 0u) ? third : second,
                            transform,
                            thirdVertex);
                        if (!status) return status;
                        const auto candidate = MakeTriangle(
                            stableBodyIdentity,
                            ordinal,
                            firstVertex,
                            secondVertex,
                            thirdVertex);
                        status = ValidateTriangle(candidate);
                        if (!status) {
                            return status;
                        }
                        ++ordinal;
                    }
                    consumed += static_cast<std::size_t>(stripLength);
                }
                const auto remaining = chunk.indices.size() - consumed;
                for (std::size_t index = 0u; index < remaining; index += 3u) {
                    const auto first = chunk.indices[consumed + index];
                    const auto second = chunk.indices[consumed + index + 1u];
                    const auto third = chunk.indices[consumed + index + 2u];
                    std::size_t globalIndex{};
                    for (const auto localIndex : { first, second, third }) {
                        status = ValidateGlobalVertexIndex(
                            vertexBase,
                            localIndex,
                            totalVertices,
                            globalIndex);
                        if (!status) {
                            return status;
                        }
                    }
                    CollisionVec3 firstVertex{};
                    CollisionVec3 secondVertex{};
                    CollisionVec3 thirdVertex{};
                    status = ChunkVertex(
                        chunk, first, transform, firstVertex);
                    if (!status) return status;
                    status = ChunkVertex(
                        chunk, second, transform, secondVertex);
                    if (!status) return status;
                    status = ChunkVertex(
                        chunk, third, transform, thirdVertex);
                    if (!status) return status;
                    const auto candidate = MakeTriangle(
                        stableBodyIdentity,
                        ordinal,
                        firstVertex,
                        secondVertex,
                        thirdVertex);
                    status = ValidateTriangle(candidate);
                    if (!status) {
                        return status;
                    }
                    ++ordinal;
                }
                std::size_t updatedBase{};
                if (!CheckedAdd(vertexBase, vertexCount, updatedBase) ||
                    updatedBase > totalVertices) {
                    return Failure(
                        NifCompressedMeshGeometryStatus::arithmeticOverflow,
                        "CMSD global chunk vertex base overflowed");
                }
                vertexBase = updatedBase;
            }

            if (ordinal != triangleCount) {
                return Failure(
                    NifCompressedMeshGeometryStatus::malformedInput,
                    "CMSD triangle preflight and decode counts disagree");
            }

            std::vector<CollisionTriangle> triangles;
            triangles.reserve(triangleCount);
            std::size_t retainedBytes{};
            if (!CheckedMultiply(
                    triangles.capacity(), sizeof(CollisionTriangle),
                    retainedBytes) ||
                retainedBytes > kMaximumNifCompressedMeshGeometryBytes ||
                retainedBytes > limits.maximumRetainedBytes) {
                return Failure(
                    NifCompressedMeshGeometryStatus::resourceLimit,
                    "CMSD retained triangle capacity exceeds its bounded cap");
            }
            ordinal = 0u;
            for (const auto& source : data.bigTriangles) {
                triangles.push_back(MakeTriangle(
                    stableBodyIdentity,
                    ordinal++,
                    BigVertex(data, source.vertices[0]),
                    BigVertex(data, source.vertices[1]),
                    BigVertex(data, source.vertices[2])));
            }
            for (const auto& chunk : data.chunks) {
                NormalizedChunkTransform transform;
                status = ResolveChunkTransform(data, chunk, transform);
                if (!status) return status;
                std::size_t consumed = 0u;
                for (const auto stripLength : chunk.strips) {
                    for (std::size_t step = 0u;
                         step + 2u < static_cast<std::size_t>(stripLength);
                         ++step) {
                        const auto first = chunk.indices[consumed + step];
                        const auto second = chunk.indices[consumed + step + 1u];
                        const auto third = chunk.indices[consumed + step + 2u];
                        CollisionVec3 firstVertex{};
                        CollisionVec3 secondVertex{};
                        CollisionVec3 thirdVertex{};
                        status = ChunkVertex(
                            chunk, first, transform, firstVertex);
                        if (!status) return status;
                        status = ChunkVertex(
                            chunk,
                            (step % 2u == 0u) ? second : third,
                            transform,
                            secondVertex);
                        if (!status) return status;
                        status = ChunkVertex(
                            chunk,
                            (step % 2u == 0u) ? third : second,
                            transform,
                            thirdVertex);
                        if (!status) return status;
                        triangles.push_back(MakeTriangle(
                            stableBodyIdentity,
                            ordinal++,
                            firstVertex,
                            secondVertex,
                            thirdVertex));
                    }
                    consumed += static_cast<std::size_t>(stripLength);
                }
                const auto remaining = chunk.indices.size() - consumed;
                for (std::size_t index = 0u; index < remaining; index += 3u) {
                    CollisionVec3 firstVertex{};
                    CollisionVec3 secondVertex{};
                    CollisionVec3 thirdVertex{};
                    status = ChunkVertex(
                        chunk,
                        chunk.indices[consumed + index],
                        transform,
                        firstVertex);
                    if (!status) return status;
                    status = ChunkVertex(
                        chunk,
                        chunk.indices[consumed + index + 1u],
                        transform,
                        secondVertex);
                    if (!status) return status;
                    status = ChunkVertex(
                        chunk,
                        chunk.indices[consumed + index + 2u],
                        transform,
                        thirdVertex);
                    if (!status) return status;
                    triangles.push_back(MakeTriangle(
                        stableBodyIdentity,
                        ordinal++,
                        firstVertex,
                        secondVertex,
                        thirdVertex));
                }
            }

            NifCompressedMeshGeometryResult result{};
            result.status = NifCompressedMeshGeometryStatus::ready;
            result.triangles = std::move(triangles);
            return result;
        } catch (const std::bad_alloc&) {
            // Do not construct an error string here: the exception may have
            // been raised by the result's own string/vector allocation.
            return AllocationFailure();
        } catch (const std::length_error&) {
            // A bounded reserve can still exceed an implementation's vector
            // max_size. Keep this exceptional status allocation-free too.
            return StatusOnly(NifCompressedMeshGeometryStatus::resourceLimit);
        }
    }
}
