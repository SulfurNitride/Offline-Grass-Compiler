#include "ogc/CollisionCapsule.h"

#include "CollisionExactArithmetic.h"
#include "CollisionCapsuleFilter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace ogc
{
    namespace
    {
        using Arithmetic = detail::CollisionExactArithmetic;
        using Integer = detail::CollisionExactInteger;
        using Vector = std::array<Integer, 3>;

        struct SquaredDistance
        {
            Integer numerator;
            Integer denominator{ Arithmetic::One() };
        };

        // Every finite binary32 input is a dyadic rational. Align its
        // significand to one common power of two, then perform the complete
        // feature selection and radius comparison with bounded integers.
        // No rounded division or epsilon participates in the overlap class.
        class ExactCapsuleTriangle
        {
        public:
            ExactCapsuleTriangle(const CollisionCapsule& capsule,
                const CollisionTriangle& triangle)
            {
                commonExponent_ = Arithmetic::Binary32Exponent(capsule.radius);
                const auto include = [this](const CollisionVec3& point) {
                    for (const float coordinate : point) {
                        commonExponent_ = (std::min)(commonExponent_,
                            Arithmetic::Binary32Exponent(coordinate));
                    }
                };
                include(capsule.start);
                include(capsule.end);
                for (const auto& vertex : triangle.vertices) {
                    include(vertex);
                }
                start_ = Convert(capsule.start);
                end_ = Convert(capsule.end);
                radius_ = arithmetic_.FromBinary32(capsule.radius, commonExponent_);
                for (std::size_t index = 0u; index < 3u; ++index) {
                    triangle_[index] = Convert(triangle.vertices[index]);
                }
                normal_ = Cross(Subtract(triangle_[1], triangle_[0]),
                    Subtract(triangle_[2], triangle_[0]));
                normalSquared_ = Dot(normal_, normal_);
            }

            [[nodiscard]] CollisionCapsuleOverlapResult Evaluate()
            {
                if (!arithmetic_.Valid()) {
                    return { CollisionCapsuleOverlapStatus::arithmeticOverflow, 0.0,
                        "capsule-triangle exact arithmetic exceeded its bounded domain" };
                }
                if (normalSquared_.Sign() <= 0) {
                    return { CollisionCapsuleOverlapStatus::invalidInput, 0.0,
                        "capsule overlap triangle has exact zero area" };
                }
                SquaredDistance minimum;
                if (!SegmentIntersectsFace()) {
                    minimum = PointTriangleDistance(start_);
                    minimum = Minimum(minimum, PointTriangleDistance(end_));
                    for (std::size_t edge = 0u; edge < 3u; ++edge) {
                        minimum = Minimum(minimum, SegmentSegmentDistance(
                            start_, end_, triangle_[edge], triangle_[(edge + 1u) % 3u]));
                    }
                }
                const auto radiusSquared = arithmetic_.Multiply(radius_, radius_);
                const auto threshold = arithmetic_.Multiply(radiusSquared, minimum.denominator);
                const bool overlap = Integer::Compare(minimum.numerator, threshold) <= 0;
                if (!arithmetic_.Valid() || minimum.numerator.Sign() < 0 ||
                    minimum.denominator.Sign() <= 0) {
                    return { CollisionCapsuleOverlapStatus::arithmeticOverflow, 0.0,
                        "capsule-triangle exact arithmetic exceeded its bounded domain" };
                }
                // Approximate the already-selected exact rational minimum
                // only for the diagnostic field. Classification above is
                // independent of binary64 rounding and this conversion.
                const auto [numerator, numeratorExponent] =
                    minimum.numerator.ApproximateMagnitude();
                const auto [denominator, denominatorExponent] =
                    minimum.denominator.ApproximateMagnitude();
                const double diagnostic = std::ldexp(numerator / denominator,
                    numeratorExponent - denominatorExponent + 2 * commonExponent_);
                if (!std::isfinite(diagnostic)) {
                    return { CollisionCapsuleOverlapStatus::arithmeticOverflow, 0.0,
                        "capsule-triangle diagnostic distance is not finite" };
                }
                return { overlap ? CollisionCapsuleOverlapStatus::overlap :
                    CollisionCapsuleOverlapStatus::noOverlap, diagnostic, {} };
            }

            [[nodiscard]] CollisionCapsuleClassificationResult Classify()
            {
                if (!arithmetic_.Valid()) {
                    return { CollisionCapsuleOverlapStatus::arithmeticOverflow,
                        "capsule-triangle exact arithmetic exceeded its bounded domain" };
                }
                if (normalSquared_.Sign() <= 0) {
                    return { CollisionCapsuleOverlapStatus::invalidInput,
                        "capsule overlap triangle has exact zero area" };
                }
                const auto radiusSquared = arithmetic_.Multiply(radius_, radius_);
                const auto withinRadius = [&](const SquaredDistance& distance) {
                    return Integer::Compare(distance.numerator,
                        arithmetic_.Multiply(radiusSquared, distance.denominator)) <= 0;
                };
                // One feasible feature within the radius proves overlap.
                // No global minimum or diagnostic conversion is needed for
                // body-pair classification. A miss still checks every feature.
                bool overlap = SegmentIntersectsFace();
                if (!overlap) overlap = withinRadius(PointTriangleDistance(start_));
                if (!overlap) overlap = withinRadius(PointTriangleDistance(end_));
                for (std::size_t edge = 0u; edge < 3u && !overlap; ++edge) {
                    overlap = withinRadius(SegmentSegmentDistance(
                        start_, end_, triangle_[edge], triangle_[(edge + 1u) % 3u]));
                }
                if (!arithmetic_.Valid()) {
                    return { CollisionCapsuleOverlapStatus::arithmeticOverflow,
                        "capsule-triangle exact arithmetic exceeded its bounded domain" };
                }
                return { overlap ? CollisionCapsuleOverlapStatus::overlap :
                    CollisionCapsuleOverlapStatus::noOverlap, {} };
            }

        private:
            Arithmetic arithmetic_;
            int commonExponent_{};
            Vector start_;
            Vector end_;
            Integer radius_;
            std::array<Vector, 3> triangle_;
            Vector normal_;
            Integer normalSquared_;

            [[nodiscard]] Vector Convert(const CollisionVec3& value)
            {
                return { arithmetic_.FromBinary32(value[0], commonExponent_),
                    arithmetic_.FromBinary32(value[1], commonExponent_),
                    arithmetic_.FromBinary32(value[2], commonExponent_) };
            }

            [[nodiscard]] Vector Subtract(const Vector& left, const Vector& right)
            {
                return { arithmetic_.Subtract(left[0], right[0]),
                    arithmetic_.Subtract(left[1], right[1]),
                    arithmetic_.Subtract(left[2], right[2]) };
            }

            [[nodiscard]] Integer Dot(const Vector& left, const Vector& right)
            {
                return arithmetic_.Add(arithmetic_.Add(
                    arithmetic_.Multiply(left[0], right[0]),
                    arithmetic_.Multiply(left[1], right[1])),
                    arithmetic_.Multiply(left[2], right[2]));
            }

            [[nodiscard]] Vector Cross(const Vector& left, const Vector& right)
            {
                return {
                    arithmetic_.Subtract(arithmetic_.Multiply(left[1], right[2]),
                        arithmetic_.Multiply(left[2], right[1])),
                    arithmetic_.Subtract(arithmetic_.Multiply(left[2], right[0]),
                        arithmetic_.Multiply(left[0], right[2])),
                    arithmetic_.Subtract(arithmetic_.Multiply(left[0], right[1]),
                        arithmetic_.Multiply(left[1], right[0])) };
            }

            [[nodiscard]] SquaredDistance Minimum(
                const SquaredDistance& left, const SquaredDistance& right)
            {
                const auto leftScaled = arithmetic_.Multiply(left.numerator, right.denominator);
                const auto rightScaled = arithmetic_.Multiply(right.numerator, left.denominator);
                return Integer::Compare(leftScaled, rightScaled) <= 0 ? left : right;
            }

            [[nodiscard]] SquaredDistance PointSegmentDistance(
                const Vector& point, const Vector& start, const Vector& end)
            {
                const auto direction = Subtract(end, start);
                const auto offset = Subtract(point, start);
                const auto lengthSquared = Dot(direction, direction);
                const auto projection = Dot(offset, direction);
                if (projection.Sign() <= 0 || lengthSquared.Sign() == 0) {
                    return { Dot(offset, offset) };
                }
                if (Integer::Compare(projection, lengthSquared) >= 0) {
                    const auto difference = Subtract(point, end);
                    return { Dot(difference, difference) };
                }
                const auto perpendicular = Cross(offset, direction);
                return { Dot(perpendicular, perpendicular), lengthSquared };
            }

            [[nodiscard]] SquaredDistance PointTriangleDistance(const Vector& point)
            {
                bool inside = true;
                for (std::size_t edge = 0u; edge < 3u; ++edge) {
                    // Projection along the face normal does not change any
                    // of these oriented edge half-space signs.
                    const auto sign = Dot(normal_, Cross(
                        Subtract(triangle_[(edge + 1u) % 3u], triangle_[edge]),
                        Subtract(point, triangle_[edge])));
                    inside = inside && sign.Sign() >= 0;
                }
                if (inside) {
                    const auto height = Dot(Subtract(point, triangle_[0]), normal_);
                    return { arithmetic_.Multiply(height, height), normalSquared_ };
                }
                auto minimum = PointSegmentDistance(point, triangle_[0], triangle_[1]);
                for (std::size_t edge = 1u; edge < 3u; ++edge) {
                    minimum = Minimum(minimum, PointSegmentDistance(point,
                        triangle_[edge], triangle_[(edge + 1u) % 3u]));
                }
                return minimum;
            }

            [[nodiscard]] SquaredDistance SegmentSegmentDistance(
                const Vector& firstStart, const Vector& firstEnd,
                const Vector& secondStart, const Vector& secondEnd)
            {
                const auto first = Subtract(firstEnd, firstStart);
                const auto second = Subtract(secondEnd, secondStart);
                const auto between = Subtract(firstStart, secondStart);
                const auto normal = Cross(first, second);
                const auto denominator = Dot(normal, normal);
                if (denominator.Sign() > 0) {
                    const auto firstNumerator = Dot(Cross(second, between), normal);
                    const auto secondNumerator = Dot(Cross(first, between), normal);
                    if (firstNumerator.Sign() >= 0 && secondNumerator.Sign() >= 0 &&
                        Integer::Compare(firstNumerator, denominator) <= 0 &&
                        Integer::Compare(secondNumerator, denominator) <= 0) {
                        const auto height = Dot(between, normal);
                        return { arithmetic_.Multiply(height, height), denominator };
                    }
                }
                // The remaining constrained minimum lies on one of the
                // four endpoint-to-segment boundaries (also for parallel
                // segments). Each candidate is a feasible geometric point.
                auto minimum = PointSegmentDistance(firstStart, secondStart, secondEnd);
                minimum = Minimum(minimum, PointSegmentDistance(firstEnd, secondStart, secondEnd));
                minimum = Minimum(minimum, PointSegmentDistance(secondStart, firstStart, firstEnd));
                return Minimum(minimum, PointSegmentDistance(secondEnd, firstStart, firstEnd));
            }

            [[nodiscard]] bool SegmentIntersectsFace()
            {
                const auto direction = Subtract(end_, start_);
                auto denominator = Dot(normal_, direction);
                if (denominator.Sign() == 0) {
                    return false;
                }
                auto numerator = Dot(normal_, Subtract(triangle_[0], start_));
                if (denominator.Sign() < 0) {
                    denominator = Arithmetic::Negate(denominator);
                    numerator = Arithmetic::Negate(numerator);
                }
                if (numerator.Sign() < 0 || Integer::Compare(numerator, denominator) > 0) {
                    return false;
                }
                for (std::size_t edge = 0u; edge < 3u; ++edge) {
                    const auto edgeDirection = Subtract(triangle_[(edge + 1u) % 3u], triangle_[edge]);
                    const auto initial = Dot(normal_, Cross(edgeDirection, Subtract(start_, triangle_[edge])));
                    const auto change = Dot(normal_, Cross(edgeDirection, direction));
                    const auto sign = arithmetic_.Add(
                        arithmetic_.Multiply(initial, denominator),
                        arithmetic_.Multiply(change, numerator));
                    if (sign.Sign() < 0) {
                        return false;
                    }
                }
                return true;
            }
        };

        [[nodiscard]] bool Finite(const CollisionVec3& value) noexcept
        {
            return std::isfinite(value[0]) && std::isfinite(value[1]) &&
                std::isfinite(value[2]);
        }

        [[nodiscard]] std::string ValidateInputs(const CollisionCapsule& capsule,
            const CollisionTriangle& triangle)
        {
            const auto validation = ValidateCollisionTriangle(triangle);
            if (!validation) {
                return validation.error.empty() ? "capsule overlap triangle is invalid" : validation.error;
            }
            if (!Finite(capsule.start) || !Finite(capsule.end) ||
                !std::isfinite(capsule.radius) || capsule.radius <= 0.0F ||
                capsule.start == capsule.end) {
                return "capsule overlap requires finite distinct endpoints and a positive radius";
            }
            return {};
        }
    }

    CollisionCapsuleOverlapResult QueryNormalizedCapsuleTriangleOverlap(
        const CollisionCapsule& capsule,
        const CollisionTriangle& triangle)
    {
        const auto error = ValidateInputs(capsule, triangle);
        if (!error.empty()) {
            return { CollisionCapsuleOverlapStatus::invalidInput, 0.0, error };
        }
        return ExactCapsuleTriangle(capsule, triangle).Evaluate();
    }

    CollisionCapsuleClassificationResult ClassifyNormalizedCapsuleTriangleOverlap(
        const CollisionCapsule& capsule,
        const CollisionTriangle& triangle)
    {
        const auto error = ValidateInputs(capsule, triangle);
        if (!error.empty()) {
            return { CollisionCapsuleOverlapStatus::invalidInput, error };
        }
        if (const auto filtered = detail::CollisionCapsuleFilter(capsule, triangle).Evaluate()) {
            return { *filtered, {} };
        }
        return ExactCapsuleTriangle(capsule, triangle).Classify();
    }
}
