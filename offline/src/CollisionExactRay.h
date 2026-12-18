#pragma once

#include "CollisionExactArithmetic.h"
#include "ogc/CollisionBvh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace ogc::detail
{
    struct CollisionExactRayResult
    {
        bool hit{};
        bool overflow{};
        bool unrepresentableEndpoint{};
        float fraction{};
        CollisionVec3 position{};
        CollisionVec3 normal{};
    };

    // Exact predicates for the project's noncoplanar segment/triangle rule.
    // Position/normal are approximate diagnostics. Fraction rounding and
    // endpoint/edge decisions are certified with exact integer comparisons.
    class CollisionExactRay
    {
    public:
        using Arithmetic = CollisionExactArithmetic;
        using Integer = CollisionExactInteger;
        using Vector = std::array<Integer, 3>;

        CollisionExactRay(const CollisionRay& ray, const CollisionTriangle& triangle) : source_(ray)
        {
            exponent_ = 128;
            const auto include = [this](const CollisionVec3& point) {
                for (const float value : point) {
                    exponent_ = (std::min)(exponent_, Arithmetic::Binary32Exponent(value));
                }
            };
            include(ray.start);
            include(ray.end);
            for (const auto& vertex : triangle.vertices) include(vertex);
            start_ = Convert(ray.start);
            direction_ = Subtract(Convert(ray.end), start_);
            for (std::size_t index = 0u; index < 3u; ++index) {
                triangle_[index] = Convert(triangle.vertices[index]);
            }
        }

        [[nodiscard]] CollisionExactRayResult Evaluate(const CollisionRayQueryOptions& options)
        {
            CollisionExactRayResult result;
            const auto normal = Cross(Subtract(triangle_[1], triangle_[0]),
                Subtract(triangle_[2], triangle_[0]));
            if (!arithmetic_.Valid() || Dot(normal, normal).Sign() <= 0) {
                result.overflow = true;
                return result;
            }
            auto denominator = Dot(normal, direction_);
            if (!arithmetic_.Valid()) {
                result.overflow = true;
                return result;
            }
            if (denominator.Sign() == 0 ||
                (options.backfacePolicy == CollisionBackfacePolicy::frontFaceOnly &&
                    denominator.Sign() > 0)) {
                // Parallel/coplanar remains an explicit project no-hit rule.
                return result;
            }
            auto numerator = Dot(normal, Subtract(triangle_[0], start_));
            if (denominator.Sign() < 0) {
                denominator = Arithmetic::Negate(denominator);
                numerator = Arithmetic::Negate(numerator);
            }
            const int endComparison = Integer::Compare(numerator, denominator);
            const bool excludesStart = options.endpointPolicy == CollisionEndpointPolicy::excludeStart ||
                options.endpointPolicy == CollisionEndpointPolicy::exclusive;
            const bool excludesEnd = options.endpointPolicy == CollisionEndpointPolicy::excludeEnd ||
                options.endpointPolicy == CollisionEndpointPolicy::exclusive;
            if (!arithmetic_.Valid()) {
                result.overflow = true;
                return result;
            }
            if (numerator.Sign() < 0 || endComparison > 0 ||
                (excludesStart && numerator.Sign() == 0) || (excludesEnd && endComparison == 0)) {
                return result;
            }
            for (std::size_t edge = 0u; edge < 3u; ++edge) {
                const auto edgeDirection = Subtract(triangle_[(edge + 1u) % 3u], triangle_[edge]);
                const auto initial = Dot(normal, Cross(edgeDirection, Subtract(start_, triangle_[edge])));
                const auto change = Dot(normal, Cross(edgeDirection, direction_));
                const auto sign = arithmetic_.Add(arithmetic_.Multiply(initial, denominator),
                    arithmetic_.Multiply(change, numerator));
                if (!arithmetic_.Valid()) {
                    result.overflow = true;
                    return result;
                }
                if (sign.Sign() < 0) return result;
            }

            const auto fractionBits = RoundedFractionBits(numerator, denominator);
            if (!fractionBits) {
                result.overflow = true;
                return result;
            }
            result.fraction = std::bit_cast<float>(*fractionBits);
            if ((excludesStart && *fractionBits == 0u) ||
                (excludesEnd && *fractionBits == 0x3F800000u)) {
                // The exact interior hit cannot be represented by the public
                // fraction without violating the requested endpoint contract.
                result.unrepresentableEndpoint = true;
                return result;
            }
            std::array<double, 3> normalWide{};
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                const auto positionNumerator = arithmetic_.Add(
                    arithmetic_.Multiply(start_[axis], denominator),
                    arithmetic_.Multiply(direction_[axis], numerator));
                if (numerator.Sign() == 0) {
                    result.position[axis] = source_.start[axis];
                } else if (endComparison == 0) {
                    result.position[axis] = source_.end[axis];
                } else {
                    // An accepted exact parameter lies inside this segment.
                    // Bound the diagnostic before binary32 conversion so an
                    // approximation just beyond FLT_MAX cannot turn a valid
                    // hit into infinity under directed host rounding.
                    const auto lower = static_cast<double>((std::min)(source_.start[axis], source_.end[axis]));
                    const auto upper = static_cast<double>((std::max)(source_.start[axis], source_.end[axis]));
                    result.position[axis] = static_cast<float>(std::clamp(
                        Ratio(positionNumerator, denominator, exponent_), lower, upper));
                }
                normalWide[axis] = Scaled(normal[axis], 2 * exponent_);
            }
            const double normalLength = std::sqrt(normalWide[0] * normalWide[0] +
                normalWide[1] * normalWide[1] + normalWide[2] * normalWide[2]);
            if (!arithmetic_.Valid() || !std::isfinite(normalLength) || normalLength <= 0.0) {
                result.overflow = true;
                return result;
            }
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                result.normal[axis] = static_cast<float>(normalWide[axis] / normalLength);
                if (!std::isfinite(result.position[axis]) || !std::isfinite(result.normal[axis])) {
                    result.overflow = true;
                    return result;
                }
            }
            result.hit = true;
            return result;
        }

    private:
        Arithmetic arithmetic_;
        int exponent_{};
        CollisionRay source_;
        Vector start_;
        Vector direction_;
        std::array<Vector, 3> triangle_;

        [[nodiscard]] Vector Convert(const CollisionVec3& point)
        {
            return { arithmetic_.FromBinary32(point[0], exponent_),
                arithmetic_.FromBinary32(point[1], exponent_), arithmetic_.FromBinary32(point[2], exponent_) };
        }

        [[nodiscard]] Vector Subtract(const Vector& a, const Vector& b)
        {
            return { arithmetic_.Subtract(a[0], b[0]), arithmetic_.Subtract(a[1], b[1]),
                arithmetic_.Subtract(a[2], b[2]) };
        }

        [[nodiscard]] Integer Dot(const Vector& a, const Vector& b)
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

        [[nodiscard]] static double Scaled(const Integer& value, int exponent)
        {
            const auto [magnitude, power] = value.ApproximateMagnitude();
            return std::ldexp(value.Sign() * magnitude, power + exponent);
        }

        [[nodiscard]] static double Ratio(const Integer& numerator, const Integer& denominator, int exponent)
        {
            const auto [magnitude, power] = numerator.ApproximateMagnitude();
            const auto [divisor, divisorPower] = denominator.ApproximateMagnitude();
            return std::ldexp(numerator.Sign() * magnitude / divisor, power - divisorPower + exponent);
        }

        [[nodiscard]] std::optional<std::uint32_t> RoundedFractionBits(
            const Integer& numerator, const Integer& denominator)
        {
            // Use an approximate ratio only to propose a binary32 candidate.
            // Exact midpoint comparisons certify round-to-nearest/ties-even.
            // Scaling by 2^150 represents every midpoint down to half the
            // smallest subnormal without a floating-point operation.
            auto bits = std::bit_cast<std::uint32_t>(
                static_cast<float>(std::clamp(Ratio(numerator, denominator, 0), 0.0, 1.0)));
            const auto doubledScaledNumerator = arithmetic_.Multiply(numerator,
                arithmetic_.FromBinary32(1.0F, -150));
            for (unsigned attempt = 0u; attempt < 4u && arithmetic_.Valid(); ++attempt) {
                const auto current = arithmetic_.FromBinary32(std::bit_cast<float>(bits), -149);
                if (bits != 0u) {
                    const auto previous = arithmetic_.FromBinary32(std::bit_cast<float>(bits - 1u), -149);
                    const auto midpoint = arithmetic_.Multiply(arithmetic_.Add(current, previous), denominator);
                    const int comparison = Integer::Compare(doubledScaledNumerator, midpoint);
                    if (!arithmetic_.Valid()) return std::nullopt;
                    if (comparison < 0 || (comparison == 0 && (bits & 1u) != 0u)) {
                        --bits;
                        continue;
                    }
                }
                if (bits != 0x3F800000u) {
                    const auto next = arithmetic_.FromBinary32(std::bit_cast<float>(bits + 1u), -149);
                    const auto midpoint = arithmetic_.Multiply(arithmetic_.Add(current, next), denominator);
                    const int comparison = Integer::Compare(doubledScaledNumerator, midpoint);
                    if (!arithmetic_.Valid()) return std::nullopt;
                    if (comparison > 0 || (comparison == 0 && (bits & 1u) != 0u)) {
                        ++bits;
                        continue;
                    }
                }
                return bits;
            }
            return std::nullopt;
        }
    };
}
