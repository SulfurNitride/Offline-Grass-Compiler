#pragma once

#include "ogc/collision/NgioCollisionWorld.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>

// Vector and box helpers shared by the collision sources. The order of the
// float operations is part of the result: do not reorder them.
namespace ogc
{
    using Vec3 = std::array<float, 3>;

    [[nodiscard]] inline Vec3 Sub(const Vec3& a, const Vec3& b) noexcept
    {
        return { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
    }
    [[nodiscard]] inline Vec3 Add(const Vec3& a, const Vec3& b) noexcept
    {
        return { a[0] + b[0], a[1] + b[1], a[2] + b[2] };
    }
    [[nodiscard]] inline Vec3 Mul(const Vec3& a, float s) noexcept
    {
        return { a[0] * s, a[1] * s, a[2] * s };
    }
    [[nodiscard]] inline float Dot(const Vec3& a, const Vec3& b) noexcept
    {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    }
    [[nodiscard]] inline Vec3 Cross(const Vec3& a, const Vec3& b) noexcept
    {
        return {
            a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0],
        };
    }

    inline void Grow(CollisionAabb& box, const Vec3& point, float radius) noexcept
    {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            box.minimum[axis] = std::min(box.minimum[axis], point[axis] - radius);
            box.maximum[axis] = std::max(box.maximum[axis], point[axis] + radius);
        }
    }

    [[nodiscard]] inline CollisionAabb EmptyBox() noexcept
    {
        constexpr float big = std::numeric_limits<float>::max();
        return { { big, big, big }, { -big, -big, -big } };
    }

    inline void Merge(CollisionAabb& box, const CollisionAabb& other) noexcept
    {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            box.minimum[axis] = std::min(box.minimum[axis], other.minimum[axis]);
            box.maximum[axis] = std::max(box.maximum[axis], other.maximum[axis]);
        }
    }

    [[nodiscard]] float SegmentSegmentDistanceSquared(
        const Vec3& p1,
        const Vec3& q1,
        const Vec3& p2,
        const Vec3& q2) noexcept;

    // Fills in the model's bounding-box tree.
    void BuildBvh(NgioModelCollision& model);
}
