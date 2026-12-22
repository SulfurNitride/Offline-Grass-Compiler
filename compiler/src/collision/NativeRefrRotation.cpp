#include "ogc/collision/NativeRefrRotation.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kSignMask = 0x80000000u;
        constexpr std::uint32_t kExponentMask = 0x7F800000u;
        constexpr std::uint32_t kTinyThresholdBits = 0x39000000u;
        constexpr std::uint32_t kPiOver2Bits = 0x3FC90FDBu;
        constexpr std::uint32_t kInvPiBits = 0x3EA2F983u;
        constexpr std::array<std::uint32_t, 4> kPiSplitBits{
            0x40490000u, 0x3A7DA000u, 0x34222000u, 0x2CB4611Au };
        constexpr std::array<std::uint32_t, 4> kSinPolynomialBits{
            0x362F0519u, 0xB94FBAF1u, 0x3C088773u, 0xBE2AAAA5u };
        constexpr std::uint32_t kOneBits = 0x3F800000u;
        constexpr std::uint32_t kZeroBits = 0x00000000u;
        constexpr float kMaximumArgument = 10000.0F;

        [[nodiscard]] float Float(std::uint32_t bits) noexcept
        {
            return std::bit_cast<float>(bits);
        }

        [[nodiscard]] std::uint32_t Bits(float value) noexcept
        {
            return std::bit_cast<std::uint32_t>(value);
        }

        // Volatile stores are deliberate binary32 rounding barriers. The core
        // target also disables FP contraction (or uses /fp:strict on MSVC).
        [[nodiscard]] float AddF32(float left, float right) noexcept
        {
            volatile float roundedLeft = left;
            volatile float roundedRight = right;
            volatile float result = roundedLeft + roundedRight;
            return result;
        }

        [[nodiscard]] float SubtractF32(float left, float right) noexcept
        {
            volatile float roundedLeft = left;
            volatile float roundedRight = right;
            volatile float result = roundedLeft - roundedRight;
            return result;
        }

        [[nodiscard]] float MultiplyF32(float left, float right) noexcept
        {
            volatile float roundedLeft = left;
            volatile float roundedRight = right;
            volatile float result = roundedLeft * roundedRight;
            return result;
        }

        [[nodiscard]] bool IsFiniteBits(std::uint32_t bits) noexcept
        {
            return (bits & kExponentMask) != kExponentMask;
        }

        [[nodiscard]] std::int32_t RoundNearestEven(float value) noexcept
        {
            // The caller's bounded reduction guarantees |value| < 4096, so
            // truncation is defined and the integer converts back exactly.
            const auto truncated = static_cast<std::int32_t>(value);
            const float fraction = SubtractF32(
                value, static_cast<float>(truncated));
            if (fraction > 0.5F ||
                (fraction == 0.5F && truncated % 2 != 0))
                return truncated + 1;
            if (fraction < -0.5F ||
                (fraction == -0.5F && truncated % 2 != 0))
                return truncated - 1;
            return truncated;
        }

        [[nodiscard]] std::uint32_t ReduceSinBits(float value) noexcept
        {
            const float t = MultiplyF32(value, Float(kInvPiBits));
            const std::int32_t n = RoundNearestEven(t);
            const float nf = static_cast<float>(n);
            const float p0 = MultiplyF32(nf, Float(kPiSplitBits[0]));
            const float p1 = MultiplyF32(nf, Float(kPiSplitBits[1]));
            const float p2 = MultiplyF32(nf, Float(kPiSplitBits[2]));
            const float p3 = MultiplyF32(nf, Float(kPiSplitBits[3]));
            const float r0 = SubtractF32(
                SubtractF32(SubtractF32(value, p0), p1), p2);
            const float r1 = SubtractF32(r0, p3);
            const float z = MultiplyF32(r0, r0);
            float polynomial = Float(kSinPolynomialBits[0]);
            polynomial = MultiplyF32(polynomial, z);
            polynomial = AddF32(polynomial, Float(kSinPolynomialBits[1]));
            polynomial = MultiplyF32(polynomial, z);
            polynomial = AddF32(polynomial, Float(kSinPolynomialBits[2]));
            polynomial = MultiplyF32(polynomial, z);
            polynomial = AddF32(polynomial, Float(kSinPolynomialBits[3]));
            polynomial = MultiplyF32(polynomial, z);
            polynomial = MultiplyF32(polynomial, r1);
            const float output = AddF32(polynomial, r1);
            return Bits(output) ^
                ((static_cast<std::uint32_t>(n) & 1u) << 31u);
        }

        using Matrix = std::array<float, 9>;

        [[nodiscard]] Matrix MultiplyMatrix(
            const Matrix& left,
            const Matrix& right) noexcept
        {
            Matrix result{};
            for (std::size_t row = 0u; row < 3u; ++row) {
                for (std::size_t column = 0u; column < 3u; ++column) {
                    const float first = MultiplyF32(
                        left[row * 3u], right[column]);
                    const float second = MultiplyF32(
                        left[row * 3u + 1u], right[3u + column]);
                    const float third = MultiplyF32(
                        left[row * 3u + 2u], right[6u + column]);
                    result[row * 3u + column] = AddF32(
                        AddF32(first, second), third);
                }
            }
            return result;
        }

        [[nodiscard]] Matrix AxisMatrix(
            std::size_t axis,
            const NativeRefrTrigResult& trig) noexcept
        {
            const float sine = Float(trig.sinBits);
            const float cosine = Float(trig.cosBits);
            const float negativeSine = Float(trig.sinBits ^ kSignMask);
            const float zero = Float(kZeroBits);
            const float one = Float(kOneBits);
            if (axis == 0u) {
                return {
                    one, zero, zero,
                    zero, cosine, negativeSine,
                    zero, sine, cosine };
            }
            if (axis == 1u) {
                return {
                    cosine, zero, sine,
                    zero, one, zero,
                    negativeSine, zero, cosine };
            }
            return {
                cosine, negativeSine, zero,
                sine, cosine, zero,
                zero, zero, one };
        }
    }

    NativeRefrTrigResult EvaluateNativeRefrSinCos(
        std::uint32_t angleBits) noexcept
    {
        NativeRefrTrigResult result;
        if (!IsFiniteBits(angleBits)) {
            result.status = NativeRefrRotationStatus::nonFiniteInput;
            return result;
        }
        const std::uint32_t absoluteBits = angleBits & ~kSignMask;
        const float value = Float(angleBits);
        const float absoluteValue = Float(absoluteBits);
        if (absoluteValue < Float(kTinyThresholdBits)) {
            const float squared = MultiplyF32(value, value);
            const float halfSquared = MultiplyF32(0.5F, squared);
            result.sinBits = angleBits;
            result.cosBits = Bits(SubtractF32(1.0F, halfSquared));
            result.status = NativeRefrRotationStatus::ready;
            return result;
        }
        const float cosineLane = AddF32(
            absoluteValue, Float(kPiOver2Bits));
        if (!std::isfinite(cosineLane) ||
            absoluteValue >= kMaximumArgument ||
            std::abs(cosineLane) >= kMaximumArgument) {
            result.status =
                NativeRefrRotationStatus::argumentOutOfSupportedDomain;
            return result;
        }
        result.sinBits = ReduceSinBits(value);
        result.cosBits = ReduceSinBits(cosineLane);
        result.status = NativeRefrRotationStatus::ready;
        return result;
    }

    NativeRefrRotationResult BuildNativeRefrRotation(
        const std::array<std::uint32_t, 3>& angleBits) noexcept
    {
        NativeRefrRotationResult result;
        std::array<Matrix, 3> axes{};
        for (std::size_t axis = 0u; axis < axes.size(); ++axis) {
            const auto trig = EvaluateNativeRefrSinCos(
                angleBits[axis] ^ kSignMask);
            if (!trig) {
                result.status = trig.status;
                return result;
            }
            axes[axis] = AxisMatrix(axis, trig);
        }
        const Matrix tail = MultiplyMatrix(axes[1], axes[2]);
        const Matrix matrix = MultiplyMatrix(axes[0], tail);
        for (std::size_t index = 0u; index < matrix.size(); ++index)
            result.matrixBits[index] = Bits(matrix[index]);
        result.status = NativeRefrRotationStatus::ready;
        return result;
    }
}
