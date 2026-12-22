#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>

namespace ogc
{
    static_assert(
        std::numeric_limits<float>::is_iec559 &&
            std::numeric_limits<float>::radix == 2 &&
            std::numeric_limits<float>::digits == 24,
        "normalized collision geometry requires IEEE binary32 float");
    static_assert(
        std::numeric_limits<double>::is_iec559 &&
            std::numeric_limits<double>::radix == 2 &&
            std::numeric_limits<double>::digits == 53,
        "normalized collision geometry requires IEEE binary64 double");

    // Collision geometry in this file is an intentionally small normalized
    // representation. It is not a decoder for NIF/Havok/MOPP data. All
    // coordinates are IEEE-754 single-precision values supplied by the
    // caller, and all identities are caller-owned stable keys.
    using CollisionVec3 = std::array<float, 3>;

    struct CollisionAabb
    {
        CollisionVec3 minimum{};
        CollisionVec3 maximum{};

        [[nodiscard]] bool operator==(
            const CollisionAabb&) const noexcept = default;
    };

    struct CollisionTriangleKey
    {
        // Zero is a valid key. The pair must be unique within one geometry
        // set; it is deliberately independent of input position/address.
        std::uint64_t body{};
        std::uint64_t triangle{};

        [[nodiscard]] bool operator==(
            const CollisionTriangleKey&) const noexcept = default;

        [[nodiscard]] bool operator<(
            const CollisionTriangleKey& other) const noexcept
        {
            if (body != other.body) {
                return body < other.body;
            }
            return triangle < other.triangle;
        }
    };

    struct CollisionTriangle
    {
        CollisionTriangleKey key{};
        std::array<CollisionVec3, 3> vertices{};
        // The bound must be finite, ordered, and enclose all three vertices.
        // It may be wider than the exact vertex extrema when supplied by a
        // normalized asset adapter.
        CollisionAabb bounds{};
    };

    enum class CollisionGeometryStatus : std::uint8_t
    {
        ready,
        nonFiniteCoordinate,
        malformedBounds,
        degenerateTriangle,
        arithmeticOverflow,
        unsupportedRepresentation,
    };

    struct CollisionGeometryValidationResult
    {
        CollisionGeometryStatus status{
            CollisionGeometryStatus::unsupportedRepresentation };
        std::size_t coordinateIndex{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CollisionGeometryStatus::ready;
        }
    };

    // Area classification is exact for the supplied binary32 vertices;
    // interval uncertainty falls back to bounded integer predicates.
    [[nodiscard]] CollisionGeometryValidationResult ValidateCollisionTriangle(
        const CollisionTriangle& triangle);

    [[nodiscard]] CollisionGeometryValidationResult ValidateCollisionGeometry(
        std::span<const CollisionTriangle> triangles);
}
