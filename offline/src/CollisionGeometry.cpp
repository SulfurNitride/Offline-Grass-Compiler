#include "ogc/CollisionGeometry.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool IsFinite(const CollisionVec3& value) noexcept
        {
            return std::isfinite(value[0]) && std::isfinite(value[1]) &&
                std::isfinite(value[2]);
        }

        [[nodiscard]] double Difference(
            float left,
            float right) noexcept
        {
            return static_cast<double>(left) - static_cast<double>(right);
        }

        [[nodiscard]] bool IsFinite(double value) noexcept
        {
            return std::isfinite(value);
        }
    }

    CollisionGeometryValidationResult ValidateCollisionTriangle(
        const CollisionTriangle& triangle)
    {
        CollisionGeometryValidationResult result{};
        result.status = CollisionGeometryStatus::ready;

        std::size_t coordinateIndex = 0u;
        for (const auto& vertex : triangle.vertices) {
            if (!IsFinite(vertex)) {
                result.status = CollisionGeometryStatus::nonFiniteCoordinate;
                result.coordinateIndex = coordinateIndex;
                result.error =
                    "collision triangle contains a non-finite vertex";
                return result;
            }
            coordinateIndex += 3u;
        }
        if (!IsFinite(triangle.bounds.minimum) ||
            !IsFinite(triangle.bounds.maximum)) {
            result.status = CollisionGeometryStatus::nonFiniteCoordinate;
            result.coordinateIndex = 9u;
            result.error = "collision triangle bounds are non-finite";
            return result;
        }
        for (std::size_t axis = 0u; axis < 3u; ++axis) {
            if (triangle.bounds.minimum[axis] >
                triangle.bounds.maximum[axis]) {
                result.status = CollisionGeometryStatus::malformedBounds;
                result.coordinateIndex = axis;
                result.error =
                    "collision triangle bounds have an inverted axis";
                return result;
            }
        }

        CollisionVec3 exactMinimum = triangle.vertices[0];
        CollisionVec3 exactMaximum = triangle.vertices[0];
        for (std::size_t vertexIndex = 1u; vertexIndex < 3u; ++vertexIndex) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                exactMinimum[axis] = std::min(
                    exactMinimum[axis], triangle.vertices[vertexIndex][axis]);
                exactMaximum[axis] = std::max(
                    exactMaximum[axis], triangle.vertices[vertexIndex][axis]);
            }
        }
        for (std::size_t axis = 0u; axis < 3u; ++axis) {
            if (triangle.bounds.minimum[axis] > exactMinimum[axis] ||
                triangle.bounds.maximum[axis] < exactMaximum[axis]) {
                result.status = CollisionGeometryStatus::malformedBounds;
                result.coordinateIndex = axis;
                result.error =
                    "collision triangle bounds do not enclose its vertices";
                return result;
            }
        }

        const auto edgeOne = std::array<double, 3>{
            Difference(triangle.vertices[1][0], triangle.vertices[0][0]),
            Difference(triangle.vertices[1][1], triangle.vertices[0][1]),
            Difference(triangle.vertices[1][2], triangle.vertices[0][2]) };
        const auto edgeTwo = std::array<double, 3>{
            Difference(triangle.vertices[2][0], triangle.vertices[0][0]),
            Difference(triangle.vertices[2][1], triangle.vertices[0][1]),
            Difference(triangle.vertices[2][2], triangle.vertices[0][2]) };
        const auto normal = std::array<double, 3>{
            edgeOne[1] * edgeTwo[2] - edgeOne[2] * edgeTwo[1],
            edgeOne[2] * edgeTwo[0] - edgeOne[0] * edgeTwo[2],
            edgeOne[0] * edgeTwo[1] - edgeOne[1] * edgeTwo[0] };
        const double normalSquared =
            normal[0] * normal[0] + normal[1] * normal[1] +
            normal[2] * normal[2];
        if (!IsFinite(normalSquared)) {
            result.status = CollisionGeometryStatus::arithmeticOverflow;
            result.error =
                "collision triangle normal calculation overflowed";
            return result;
        }
        // No tolerance is used. The source evidence does not establish an
        // engine epsilon, so only an exactly zero-area triangle is rejected.
        if (normalSquared == 0.0) {
            result.status = CollisionGeometryStatus::degenerateTriangle;
            result.error = "collision triangle has zero area";
            return result;
        }
        return result;
    }

    CollisionGeometryValidationResult ValidateCollisionGeometry(
        std::span<const CollisionTriangle> triangles)
    {
        CollisionGeometryValidationResult result{};
        result.status = CollisionGeometryStatus::ready;
        for (std::size_t index = 0u; index < triangles.size(); ++index) {
            result = ValidateCollisionTriangle(triangles[index]);
            if (!result) {
                result.coordinateIndex = index;
                return result;
            }
        }
        return result;
    }
}
