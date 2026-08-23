#include "ogc/NativeCapsuleRay.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kQuietNanBits = 0x7FC00000u;
        constexpr std::uint32_t kAxisLengthSquaredThresholdBits = 0x34000000u;
        constexpr std::uint32_t kParallelRelativeThresholdBits = 0x35800000u;

        [[nodiscard]] float Float(std::uint32_t bits) noexcept
        {
            return std::bit_cast<float>(bits);
        }

        [[nodiscard]] bool IsFinite(const std::array<float, 3>& value) noexcept
        {
            return std::ranges::all_of(value, [](float component) {
                return std::isfinite(component);
            });
        }

#if defined(__x86_64__) || defined(_M_X64)
        [[nodiscard]] __m128 Vector(const std::array<float, 3>& value) noexcept
        {
            return _mm_set_ps(0.0F, value[2], value[1], value[0]);
        }

        [[nodiscard]] float Scalar(__m128 value) noexcept
        {
            return _mm_cvtss_f32(value);
        }

        [[nodiscard]] __m128 Broadcast(float value) noexcept
        {
            return _mm_shuffle_ps(_mm_set_ss(value), _mm_set_ss(value), 0x00);
        }

        [[nodiscard]] float Dot3(__m128 left, __m128 right) noexcept
        {
            const __m128 products = _mm_mul_ps(left, right);
            const __m128 y = _mm_shuffle_ps(products, products, 0x55);
            __m128 sum = _mm_add_ss(products, y);
            const __m128 z = _mm_shuffle_ps(products, products, 0xAA);
            sum = _mm_add_ss(z, sum);
            return Scalar(sum);
        }

        [[nodiscard]] float Divide(float left, float right) noexcept
        {
            return Scalar(_mm_div_ss(_mm_set_ss(left), _mm_set_ss(right)));
        }

        [[nodiscard]] float SquareRoot(float value) noexcept
        {
            return Scalar(_mm_sqrt_ss(_mm_set_ss(value)));
        }

        [[nodiscard]] float Add(float left, float right) noexcept
        {
            return Scalar(_mm_add_ss(_mm_set_ss(left), _mm_set_ss(right)));
        }

        [[nodiscard]] float Subtract(float left, float right) noexcept
        {
            return Scalar(_mm_sub_ss(_mm_set_ss(left), _mm_set_ss(right)));
        }

        [[nodiscard]] float Multiply(float left, float right) noexcept
        {
            return Scalar(_mm_mul_ss(_mm_set_ss(left), _mm_set_ss(right)));
        }

        struct ApproximateNormalization
        {
            __m128 vector{};
            float length{};
            bool usedHardware{};
        };

        [[nodiscard]] ApproximateNormalization NormalizeApproximate(
            __m128 value,
            bool zeroBelowThreshold) noexcept
        {
            const float squaredLength = Dot3(value, value);
            if (zeroBelowThreshold &&
                !(squaredLength > Float(kAxisLengthSquaredThresholdBits))) {
                return { _mm_setzero_ps(), 0.0F, false };
            }
            const __m128 squared = _mm_set_ss(squaredLength);
            const __m128 estimate = _mm_rsqrt_ss(squared);
            const __m128 first = _mm_mul_ss(squared, estimate);
            const __m128 estimateSquaredProduct = _mm_mul_ss(first, estimate);
            const __m128 correction = _mm_sub_ss(
                _mm_set_ss(3.0F), estimateSquaredProduct);
            const __m128 halfEstimate = _mm_mul_ss(
                _mm_set_ss(0.5F), estimate);
            const float reciprocalLength = Scalar(
                _mm_mul_ss(halfEstimate, correction));
            const __m128 normalized = _mm_mul_ps(
                value, Broadcast(reciprocalLength));
            return {
                normalized,
                Multiply(squaredLength, reciprocalLength),
                true,
            };
        }

        [[nodiscard]] __m128 Interpolate(
            __m128 first,
            __m128 second,
            float fraction) noexcept
        {
            const __m128 t = Broadcast(fraction);
            const __m128 oneMinus = _mm_sub_ps(_mm_set1_ps(1.0F), t);
            return _mm_add_ps(
                _mm_mul_ps(oneMinus, first),
                _mm_mul_ps(second, t));
        }

        [[nodiscard]] __m128 ClosestSegmentPoint(
            __m128 point,
            __m128 vertexA,
            __m128 vertexB) noexcept
        {
            const __m128 axis = _mm_sub_ps(vertexB, vertexA);
            const __m128 fromA = _mm_sub_ps(vertexA, point);
            const float negativeProjection = Dot3(fromA, axis);
            const float projection = std::bit_cast<float>(
                std::bit_cast<std::uint32_t>(negativeProjection) ^
                0x80000000u);
            const float axisSquared = Dot3(axis, axis);
            if (!(projection > 0.0F))
                return vertexA;
            if (!(projection < axisSquared))
                return vertexB;
            return _mm_add_ps(
                vertexA,
                _mm_mul_ps(axis, Broadcast(Divide(projection, axisSquared))));
        }

        struct ClosestLines
        {
            float distanceSquared{};
            float rayFraction{};
            float capsuleFraction{};
        };

        [[nodiscard]] ClosestLines ClosestInfiniteLines(
            __m128 rayFrom,
            __m128 rayDirection,
            __m128 capsuleA,
            __m128 capsuleDirection) noexcept
        {
            const __m128 separation = _mm_sub_ps(capsuleA, rayFrom);
            const float cross = Dot3(capsuleDirection, rayDirection);
            const float raySeparation = Dot3(rayDirection, separation);
            const float capsuleSeparation = Dot3(
                capsuleDirection, separation);
            const float raySquared = Dot3(rayDirection, rayDirection);
            const float capsuleSquared = Dot3(
                capsuleDirection, capsuleDirection);
            const float crossSquared = Multiply(cross, cross);
            const float product = Multiply(capsuleSquared, raySquared);
            const float denominator = Subtract(product, crossSquared);
            const float scale = Multiply(
                Add(std::fabs(product), crossSquared),
                Float(kParallelRelativeThresholdBits));
            float rayFraction = 0.0F;
            if (std::fabs(denominator) > scale) {
                rayFraction = Divide(
                    Subtract(
                        Multiply(capsuleSquared, raySeparation),
                        Multiply(capsuleSeparation, cross)),
                    denominator);
            }
            const float capsuleFraction = Divide(
                Subtract(Multiply(cross, rayFraction), capsuleSeparation),
                capsuleSquared);
            const __m128 rayPoint = _mm_add_ps(
                rayFrom,
                _mm_mul_ps(rayDirection, Broadcast(rayFraction)));
            const __m128 capsulePoint = _mm_add_ps(
                capsuleA,
                _mm_mul_ps(capsuleDirection, Broadcast(capsuleFraction)));
            const __m128 delta = _mm_sub_ps(rayPoint, capsulePoint);
            return { Dot3(delta, delta), rayFraction, capsuleFraction };
        }

        [[nodiscard]] bool SphereRay(
            __m128 from,
            __m128 to,
            float radius,
            float maximumFraction,
            float& fraction,
            __m128& normal) noexcept
        {
            const __m128 direction = _mm_sub_ps(to, from);
            const float projection = Dot3(from, direction);
            if (projection >= 0.0F)
                return false;
            const float radiusSquared = Multiply(radius, radius);
            const float directionSquared = Dot3(direction, direction);
            const float projectionSquared = Multiply(projection, projection);
            const float threshold = Multiply(
                Multiply(directionSquared, radiusSquared), 100.0F);
            float workProjection = projection;
            float baseNumerator = 0.0F;
            __m128 closest = from;
            if (projectionSquared > threshold) {
                if (directionSquared < radiusSquared)
                    return false;
                const float negativeProjection = std::bit_cast<float>(
                    std::bit_cast<std::uint32_t>(projection) ^ 0x80000000u);
                baseNumerator = negativeProjection;
                closest = Interpolate(
                    from,
                    to,
                    Divide(negativeProjection, directionSquared));
                workProjection = 0.0F;
            }
            const float discriminant = Subtract(
                Multiply(workProjection, workProjection),
                Multiply(
                    Subtract(Dot3(closest, closest), radiusSquared),
                    directionSquared));
            if (!(discriminant > 0.0F))
                return false;
            const float negativeWork = std::bit_cast<float>(
                std::bit_cast<std::uint32_t>(workProjection) ^ 0x80000000u);
            const float numerator = Add(
                Subtract(negativeWork, SquareRoot(discriminant)),
                baseNumerator);
            if (numerator >= Multiply(directionSquared, maximumFraction) ||
                numerator < 0.0F) {
                return false;
            }
            fraction = Divide(numerator, directionSquared);
            const __m128 point = Interpolate(from, to, fraction);
            normal = _mm_mul_ps(point, Broadcast(Divide(1.0F, radius)));
            return true;
        }

        void StoreNormal(__m128 value, std::array<float, 3>& output) noexcept
        {
            alignas(16) std::array<float, 4> lanes{};
            _mm_store_ps(lanes.data(), value);
            std::copy_n(lanes.begin(), 3u, output.begin());
        }
#endif
    }

    NativeCapsuleRayResult EvaluateNativeCapsuleRayCandidate(
        const NativeCapsuleRayInput& input) noexcept
    {
        NativeCapsuleRayResult result;
        result.normal.fill(Float(kQuietNanBits));
        result.fraction = input.maximumFraction;
        if (!IsFinite(input.vertexA) || !IsFinite(input.vertexB) ||
            !IsFinite(input.from) || !IsFinite(input.to) ||
            !std::isfinite(input.radius) ||
            !std::isfinite(input.maximumFraction)) {
            result.status = NativeCapsuleRayStatus::nonFiniteInput;
            return result;
        }
        if (!(input.radius > 0.0F)) {
            result.status = NativeCapsuleRayStatus::invalidRadius;
            return result;
        }
        if (!(input.maximumFraction > 0.0F) ||
            input.maximumFraction > 1.0F) {
            result.status = NativeCapsuleRayStatus::invalidFraction;
            return result;
        }
#if !defined(__x86_64__) && !defined(_M_X64)
        result.status = NativeCapsuleRayStatus::unsupportedArchitecture;
        return result;
#else
        const __m128 vertexA = Vector(input.vertexA);
        const __m128 vertexB = Vector(input.vertexB);
        const __m128 rayFrom = Vector(input.from);
        const __m128 rayTo = Vector(input.to);
        const __m128 closestStart = ClosestSegmentPoint(
            rayFrom, vertexA, vertexB);
        const __m128 startDelta = _mm_sub_ps(rayFrom, closestStart);
        const float radiusSquared = Multiply(input.radius, input.radius);
        if (Dot3(startDelta, startDelta) < radiusSquared) {
            result.status = NativeCapsuleRayStatus::ready;
            return result;
        }

        const __m128 rayDirection = _mm_sub_ps(rayTo, rayFrom);
        const __m128 capsuleDirection = _mm_sub_ps(vertexB, vertexA);
        const auto closest = ClosestInfiniteLines(
            rayFrom, rayDirection, vertexA, capsuleDirection);
        if (closest.distanceSquared > radiusSquared) {
            result.status = NativeCapsuleRayStatus::ready;
            return result;
        }

        const auto axis = NormalizeApproximate(capsuleDirection, true);
        result.hardwareReciprocalSquareRootUsed = axis.usedHardware;
        const float axialDirection = Dot3(axis.vector, rayDirection);
        const __m128 perpendicular = _mm_add_ps(
            rayDirection,
            _mm_mul_ps(axis.vector, Broadcast(Subtract(0.0F, axialDirection))));
        const float perpendicularSquared = Dot3(perpendicular, perpendicular);
        float candidateFraction = -1.0F;
        if (perpendicularSquared != 0.0F) {
            candidateFraction = Subtract(
                closest.rayFraction,
                SquareRoot(Divide(
                    Subtract(radiusSquared, closest.distanceSquared),
                    perpendicularSquared)));
        }
        if (candidateFraction >= input.maximumFraction) {
            result.status = NativeCapsuleRayStatus::ready;
            return result;
        }

        const __m128 rayPoint = Interpolate(
            rayFrom, rayTo, candidateFraction);
        const float capsuleAProjection = Dot3(vertexA, axis.vector);
        const float hitProjection = Subtract(
            Dot3(rayPoint, axis.vector), capsuleAProjection);
        if (candidateFraction >= 0.0F && hitProjection > 0.0F &&
            hitProjection < axis.length) {
            const float capsuleFraction = Divide(hitProjection, axis.length);
            const __m128 capsulePoint = Interpolate(
                vertexA, vertexB, capsuleFraction);
            const auto hitNormal = NormalizeApproximate(
                _mm_sub_ps(rayPoint, capsulePoint), false);
            result.hardwareReciprocalSquareRootUsed =
                result.hardwareReciprocalSquareRootUsed ||
                hitNormal.usedHardware;
            StoreNormal(hitNormal.vector, result.normal);
            result.fraction = candidateFraction;
            result.hit = true;
            result.hitType = NativeCapsuleRayHitType::body;
            result.status = NativeCapsuleRayStatus::ready;
            return result;
        }

        const float projectedStart = Subtract(
            Dot3(rayFrom, axis.vector), capsuleAProjection);
        const float projectedFraction = Divide(projectedStart, axis.length);
        const __m128 projectedPoint = Interpolate(
            vertexA, vertexB, projectedFraction);
        if (candidateFraction < 0.0F) {
            const __m128 projectedDelta = _mm_sub_ps(
                rayFrom, projectedPoint);
            if (Dot3(projectedDelta, projectedDelta) > radiusSquared) {
                result.status = NativeCapsuleRayStatus::ready;
                return result;
            }
        }
        const bool useCapB = hitProjection > 0.0F;
        const __m128 cap = useCapB ? vertexB : vertexA;
        __m128 normal{};
        float fraction = input.maximumFraction;
        if (!SphereRay(
                _mm_sub_ps(rayFrom, cap),
                _mm_sub_ps(rayTo, cap),
                input.radius,
                input.maximumFraction,
                fraction,
                normal)) {
            result.status = NativeCapsuleRayStatus::ready;
            return result;
        }
        StoreNormal(normal, result.normal);
        result.fraction = fraction;
        result.hit = true;
        result.hitType = useCapB ?
            NativeCapsuleRayHitType::capB : NativeCapsuleRayHitType::capA;
        result.status = NativeCapsuleRayStatus::ready;
        return result;
#endif
    }
}
