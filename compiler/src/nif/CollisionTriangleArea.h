#pragma once

#include "CollisionExactArithmetic.h"
#include "CollisionIntervalArithmetic.h"
#include "ogc/nif/CollisionGeometry.h"

#include <algorithm>
#include <array>

namespace ogc::detail
{
    enum class CollisionTriangleArea
    {
        nonzero,
        zero,
        overflow,
    };

    template <class Number, class Arithmetic>
    [[nodiscard]] std::array<Number, 3> TriangleAreaNormal(
        Arithmetic& arithmetic, const std::array<std::array<Number, 3>, 3>& vertices)
    {
        std::array<Number, 3> first, second;
        for (std::size_t axis = 0u; axis < 3u; ++axis) {
            first[axis] = arithmetic.Subtract(vertices[1][axis], vertices[0][axis]);
            second[axis] = arithmetic.Subtract(vertices[2][axis], vertices[0][axis]);
        }
        return {
            arithmetic.Subtract(arithmetic.Multiply(first[1], second[2]), arithmetic.Multiply(first[2], second[1])),
            arithmetic.Subtract(arithmetic.Multiply(first[2], second[0]), arithmetic.Multiply(first[0], second[2])),
            arithmetic.Subtract(arithmetic.Multiply(first[0], second[1]), arithmetic.Multiply(first[1], second[0])) };
    }

    [[nodiscard]] inline CollisionTriangleArea ClassifyCollisionTriangleArea(const CollisionTriangle& triangle)
    {
        CollisionIntervalArithmetic intervals;
        std::array<std::array<CollisionInterval, 3>, 3> enclosedVertices;
        for (std::size_t vertex = 0u; vertex < 3u; ++vertex) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                enclosedVertices[vertex][axis] = intervals.FromBinary32(triangle.vertices[vertex][axis]);
            }
        }
        const auto enclosedNormal = TriangleAreaNormal(intervals, enclosedVertices);
        if (intervals.Valid()) {
            bool allZero = true;
            for (const auto& component : enclosedNormal) {
                if (component.lower > 0.0 || component.upper < 0.0) return CollisionTriangleArea::nonzero;
                allZero = allZero && component.IsZero();
            }
            if (allZero) return CollisionTriangleArea::zero;
        }

        // Ambiguous/invalid enclosures are resolved by exact binary32
        // significands. A zero computed binary64 normal is not a refusal.
        CollisionExactArithmetic arithmetic;
        int exponent = 128;
        for (const auto& vertex : triangle.vertices) {
            for (const float coordinate : vertex) {
                exponent = (std::min)(exponent, CollisionExactArithmetic::Binary32Exponent(coordinate));
            }
        }
        std::array<std::array<CollisionExactInteger, 3>, 3> exactVertices;
        for (std::size_t vertex = 0u; vertex < 3u; ++vertex) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                exactVertices[vertex][axis] = arithmetic.FromBinary32(triangle.vertices[vertex][axis], exponent);
            }
        }
        const auto normal = TriangleAreaNormal(arithmetic, exactVertices);
        if (!arithmetic.Valid()) return CollisionTriangleArea::overflow;
        for (const auto& component : normal) {
            if (component.Sign() != 0) return CollisionTriangleArea::nonzero;
        }
        return CollisionTriangleArea::zero;
    }
}
