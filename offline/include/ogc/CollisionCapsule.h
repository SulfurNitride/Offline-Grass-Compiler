#pragma once

#include "ogc/CollisionGeometry.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace ogc
{
    // This is an explicitly project-normalized static overlap convention. It
    // is not a Havok narrowphase or native NGIO equivalence claim. Tangency is
    // inclusive: the exact rational distanceSquared <= exact radiusSquared
    // for the supplied binary32 geometry, with no invented epsilon. Bounded
    // integer predicates determine the class. A classification-only filter
    // can certify separated/overlapping intervals before the integer path;
    // ambiguous bounds always fall back to exact predicates.
    inline constexpr std::string_view
        kNormalizedCapsuleTriangleOverlapPolicy =
            "project-normalized-exact-dyadic-segment-triangle-inclusive-tangent-v2";

    struct CollisionCapsule
    {
        CollisionVec3 start{};
        CollisionVec3 end{};
        float radius{};
    };

    enum class CollisionCapsuleOverlapStatus : std::uint8_t
    {
        overlap,
        noOverlap,
        invalidInput,
        arithmeticOverflow,
    };

    struct CollisionCapsuleOverlapResult
    {
        CollisionCapsuleOverlapStatus status{
            CollisionCapsuleOverlapStatus::invalidInput };
        // Binary64 approximation of the selected exact rational minimum.
        // This diagnostic does not determine the overlap class and is not a
        // contact point, normal, fraction, or native penetration depth.
        double minimumDistanceSquared{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CollisionCapsuleOverlapStatus::overlap;
        }
    };

    struct CollisionCapsuleClassificationResult
    {
        CollisionCapsuleOverlapStatus status{
            CollisionCapsuleOverlapStatus::invalidInput };
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CollisionCapsuleOverlapStatus::overlap;
        }
    };

    // Same exact geometric class as QueryNormalizedCapsuleTriangleOverlap,
    // without computing or publishing a minimum-distance diagnostic.
    [[nodiscard]] CollisionCapsuleClassificationResult
        ClassifyNormalizedCapsuleTriangleOverlap(
            const CollisionCapsule& capsule,
            const CollisionTriangle& triangle);

    [[nodiscard]] CollisionCapsuleOverlapResult
        QueryNormalizedCapsuleTriangleOverlap(
            const CollisionCapsule& capsule,
            const CollisionTriangle& triangle);
}
