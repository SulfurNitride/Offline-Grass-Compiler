#pragma once

#include "ogc/nif/CollisionGeometry.h"
#include "ogc/nif/NifCompressedMeshData.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    // The pinned PyNifly writer uses 0xFFFF for an untransformed chunk. This is
    // a tool convention, not proof of native loader semantics.
    inline constexpr std::uint16_t kNifCompressedMeshNoTransform = 0xFFFFu;

    // Project-owned normalized diagnostic convention. A valid non-sentinel
    // transform selects serialized XYZW quaternion/translation data. This does
    // not claim native loader arithmetic, scale, or Havok equivalence.
    inline constexpr std::string_view kNormalizedNifCompressedMeshTransform =
        "normalized-cmsd-chunk-transform-v1-xyzw";

    // NifXML and the pinned writer use 0xFFFF as the unlinked chunk-reference
    // convention. A non-sentinel reference is not followed or interpreted.
    inline constexpr std::uint16_t kNifCompressedMeshNoReference = 0xFFFFu;

    // Defensive geometry-adapter policies, not claims about NIF limits.
    inline constexpr std::size_t kMaximumNifCompressedMeshGeometryTriangles =
        1024u * 1024u;
    inline constexpr std::size_t kMaximumNifCompressedMeshGeometryVertices =
        4u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumNifCompressedMeshGeometryBytes =
        64u * 1024u * 1024u;
    inline constexpr std::size_t
        kMaximumNifCompressedMeshGeometryInputElements = 8u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumNifCompressedMeshGeometryInputBytes =
        64u * 1024u * 1024u;

    struct NifCompressedMeshGeometryLimits
    {
        std::size_t maximumTriangles{
            kMaximumNifCompressedMeshGeometryTriangles };
        std::size_t maximumRetainedBytes{
            kMaximumNifCompressedMeshGeometryBytes };
        // Aggregate caller-owned geometry input work, checked before deep
        // index/strip scans. These are policies, not NIF format limits.
        std::size_t maximumInputElements{
            kMaximumNifCompressedMeshGeometryInputElements };
        std::size_t maximumInputBytes{
            kMaximumNifCompressedMeshGeometryInputBytes };
    };

    enum class NifCompressedMeshGeometryStatus : std::uint8_t
    {
        ready,                 // CMSD-local normalized triangles are complete.
        invalidInput,          // Caller identity or policy is invalid.
        malformedInput,        // Array shape or strip accounting is invalid.
        invalidIndex,           // A triangle index is outside its vertex table.
        unsupportedTransform,   // A selected transform cannot be normalized.
        unsupportedReference,   // A chunk-link reference was supplied.
        nonFiniteCoordinate,    // Input or decoded XYZ is not finite.
        degenerateTriangle,     // A decoded triangle has zero exact area.
        arithmeticOverflow,     // Checked count or index arithmetic failed.
        resourceLimit,          // Hard or caller-supplied input/output cap hit.
        allocationFailure,      // An owned result allocation failed.
    };

    struct NifCompressedMeshGeometryResult
    {
        NifCompressedMeshGeometryStatus status{
            NifCompressedMeshGeometryStatus::invalidInput };
        std::vector<CollisionTriangle> triangles;
        std::string error;

        // True means CMSD-local normalized triangles were fully decoded. It
        // does not imply native Havok, MOPP, world-space, or query readiness.
        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifCompressedMeshGeometryStatus::ready;
        }
    };

    [[nodiscard]] NifCompressedMeshGeometryResult
        DecodeNifCompressedMeshLocalGeometry(
            const NifCompressedMeshDataRecord& data,
            std::uint64_t stableBodyIdentity,
            NifCompressedMeshGeometryLimits limits = {});
}
