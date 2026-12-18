#pragma once

#include "CollisionIntervalArithmetic.h"
#include "ogc/CollisionCapsule.h"

#include <array>
#include <optional>

namespace ogc::detail
{
    // This filter returns a class only when outward-rounded bounds prove it.
    // An ambiguous sign, tangent boundary, or invalid enclosure returns no
    // answer, so the caller must run the exact integer kernel.
    class CollisionCapsuleFilter
    {
    public:
        using Interval = CollisionInterval;
        using Vector = std::array<Interval, 3>;

        CollisionCapsuleFilter(const CollisionCapsule& capsule,
            const CollisionTriangle& triangle)
        {
            start_ = Convert(capsule.start);
            end_ = Convert(capsule.end);
            radius_ = arithmetic_.FromBinary32(capsule.radius);
            for (std::size_t index = 0u; index < 3u; ++index) {
                triangle_[index] = Convert(triangle.vertices[index]);
            }
        }

        [[nodiscard]] std::optional<CollisionCapsuleOverlapStatus> Evaluate()
        {
            const auto normal = Cross(Subtract(triangle_[1], triangle_[0]),
                Subtract(triangle_[2], triangle_[0]));
            const auto normalSquared = Dot(normal, normal);
            // Prove a nonzero normal inside this filter's own enclosures
            // before consuming their signs. Ambiguity uses the integer path.
            if (!arithmetic_.Valid() || normalSquared.lower <= 0.0) {
                return std::nullopt;
            }
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                const auto triangleMinimum = CollisionIntervalArithmetic::Minimum(
                    triangle_[0][axis], CollisionIntervalArithmetic::Minimum(
                        triangle_[1][axis], triangle_[2][axis]));
                const auto triangleMaximum = CollisionIntervalArithmetic::Maximum(
                    triangle_[0][axis], CollisionIntervalArithmetic::Maximum(
                        triangle_[1][axis], triangle_[2][axis]));
                const auto firstGap = arithmetic_.Subtract(
                    CollisionIntervalArithmetic::Minimum(start_[axis], end_[axis]),
                    triangleMaximum);
                const auto secondGap = arithmetic_.Subtract(triangleMinimum,
                    CollisionIntervalArithmetic::Maximum(start_[axis], end_[axis]));
                if (arithmetic_.Valid() &&
                    (firstGap.lower > radius_.upper || secondGap.lower > radius_.upper)) {
                    return CollisionCapsuleOverlapStatus::noOverlap;
                }
            }

            const auto firstHeight = Dot(Subtract(start_, triangle_[0]), normal);
            const auto secondHeight = Dot(Subtract(end_, triangle_[0]), normal);
            const auto threshold = arithmetic_.Multiply(
                arithmetic_.Multiply(radius_, radius_), normalSquared);
            if (firstHeight.lower > 0.0 && secondHeight.lower > 0.0) {
                const auto minimumHeight = CollisionIntervalArithmetic::Minimum(firstHeight, secondHeight);
                const auto heightSquared = arithmetic_.Multiply(minimumHeight, minimumHeight);
                if (arithmetic_.Valid() && heightSquared.lower > threshold.upper) {
                    return CollisionCapsuleOverlapStatus::noOverlap;
                }
            } else if (firstHeight.upper < 0.0 && secondHeight.upper < 0.0) {
                const auto minimumHeight = CollisionIntervalArithmetic::Minimum(
                    CollisionIntervalArithmetic::Negate(firstHeight),
                    CollisionIntervalArithmetic::Negate(secondHeight));
                const auto heightSquared = arithmetic_.Multiply(minimumHeight, minimumHeight);
                if (arithmetic_.Valid() && heightSquared.lower > threshold.upper) {
                    return CollisionCapsuleOverlapStatus::noOverlap;
                }
            }

            std::array<Interval, 3> firstSigns;
            std::array<Interval, 3> secondSigns;
            bool firstInside = true;
            bool secondInside = true;
            for (std::size_t edge = 0u; edge < 3u; ++edge) {
                const auto direction = Subtract(triangle_[(edge + 1u) % 3u], triangle_[edge]);
                firstSigns[edge] = Dot(normal, Cross(direction, Subtract(start_, triangle_[edge])));
                secondSigns[edge] = Dot(normal, Cross(direction, Subtract(end_, triangle_[edge])));
                firstInside = firstInside && firstSigns[edge].lower >= 0.0;
                secondInside = secondInside && secondSigns[edge].lower >= 0.0;
            }
            const auto firstDistance = arithmetic_.Multiply(firstHeight, firstHeight);
            const auto secondDistance = arithmetic_.Multiply(secondHeight, secondHeight);
            if (arithmetic_.Valid() &&
                ((firstInside && firstDistance.upper <= threshold.lower) ||
                    (secondInside && secondDistance.upper <= threshold.lower))) {
                return CollisionCapsuleOverlapStatus::overlap;
            }

            auto numerator = firstHeight;
            auto denominator = arithmetic_.Subtract(firstHeight, secondHeight);
            if (denominator.upper < 0.0) {
                numerator = CollisionIntervalArithmetic::Negate(numerator);
                denominator = CollisionIntervalArithmetic::Negate(denominator);
            }
            const auto remaining = arithmetic_.Subtract(denominator, numerator);
            if (denominator.lower > 0.0 && numerator.lower >= 0.0 && remaining.lower >= 0.0) {
                bool inside = true;
                for (std::size_t edge = 0u; edge < 3u; ++edge) {
                    const auto sign = arithmetic_.Add(
                        arithmetic_.Multiply(firstSigns[edge], denominator),
                        arithmetic_.Multiply(arithmetic_.Subtract(secondSigns[edge], firstSigns[edge]), numerator));
                    inside = inside && sign.lower >= 0.0;
                }
                if (arithmetic_.Valid() && inside) {
                    return CollisionCapsuleOverlapStatus::overlap;
                }
            }
            return std::nullopt;
        }

    private:
        CollisionIntervalArithmetic arithmetic_;
        Vector start_;
        Vector end_;
        Interval radius_;
        std::array<Vector, 3> triangle_;

        [[nodiscard]] Vector Convert(const CollisionVec3& value)
        {
            return { arithmetic_.FromBinary32(value[0]), arithmetic_.FromBinary32(value[1]),
                arithmetic_.FromBinary32(value[2]) };
        }

        [[nodiscard]] Vector Subtract(const Vector& a, const Vector& b)
        {
            return { arithmetic_.Subtract(a[0], b[0]), arithmetic_.Subtract(a[1], b[1]),
                arithmetic_.Subtract(a[2], b[2]) };
        }

        [[nodiscard]] Interval Dot(const Vector& a, const Vector& b)
        {
            return arithmetic_.Add(arithmetic_.Add(arithmetic_.Multiply(a[0], b[0]),
                arithmetic_.Multiply(a[1], b[1])), arithmetic_.Multiply(a[2], b[2]));
        }

        [[nodiscard]] Vector Cross(const Vector& a, const Vector& b)
        {
            return {
                arithmetic_.Subtract(arithmetic_.Multiply(a[1], b[2]), arithmetic_.Multiply(a[2], b[1])),
                arithmetic_.Subtract(arithmetic_.Multiply(a[2], b[0]), arithmetic_.Multiply(a[0], b[2])),
                arithmetic_.Subtract(arithmetic_.Multiply(a[0], b[1]), arithmetic_.Multiply(a[1], b[0])) };
        }
    };
}
