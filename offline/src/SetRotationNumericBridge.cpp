#include "ogc/SetRotationNumericBridge.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kSignMask = 0x80000000u;
        constexpr std::uint32_t kFractionMask = 0x007FFFFFu;
        constexpr std::uint32_t kOne = 0x3F800000u;
        constexpr unsigned kWideLimbBits = 64u;
        constexpr unsigned kWideBits = 256u;
        using Vector = std::array<std::uint32_t, 4>;
        using WideLimbs = std::array<std::uint64_t, 4>;

        struct Wide
        {
            WideLimbs limbs{};
        };

        struct Decoded
        {
            int sign{};
            std::uint32_t mantissa{};
            int exponent{};
        };

        [[nodiscard]] bool IsZero(const Wide& value) noexcept
        {
            for (const std::uint64_t limb : value.limbs) {
                if (limb != 0u) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] Wide FromWord(const std::uint64_t value) noexcept
        {
            Wide result;
            result.limbs[0] = value;
            return result;
        }

        [[nodiscard]] unsigned BitLength(const Wide& value) noexcept
        {
            for (std::size_t index = value.limbs.size(); index-- > 0u;) {
                const std::uint64_t limb = value.limbs[index];
                if (limb == 0u) {
                    continue;
                }
                unsigned bits = 0u;
                std::uint64_t remaining = limb;
                while (remaining != 0u) {
                    ++bits;
                    remaining >>= 1u;
                }
                return static_cast<unsigned>(index * kWideLimbBits) + bits;
            }
            return 0u;
        }

        [[nodiscard]] int Compare(const Wide& left, const Wide& right) noexcept
        {
            for (std::size_t index = left.limbs.size(); index-- > 0u;) {
                if (left.limbs[index] < right.limbs[index]) {
                    return -1;
                }
                if (left.limbs[index] > right.limbs[index]) {
                    return 1;
                }
            }
            return 0;
        }

        [[nodiscard]] bool AddWide(
            const Wide& left, const Wide& right, Wide& output) noexcept
        {
            std::uint64_t carry = 0u;
            for (std::size_t index = 0u; index < left.limbs.size(); ++index) {
                const std::uint64_t leftValue = left.limbs[index];
                const std::uint64_t rightValue = right.limbs[index];
                const std::uint64_t first = leftValue + rightValue;
                const std::uint64_t firstCarry = first < leftValue ? 1u : 0u;
                const std::uint64_t second = first + carry;
                const std::uint64_t secondCarry = second < first ? 1u : 0u;
                output.limbs[index] = second;
                carry = firstCarry | secondCarry;
            }
            return carry == 0u;
        }

        [[nodiscard]] Wide SubtractWide(
            const Wide& larger, const Wide& smaller) noexcept
        {
            Wide output;
            std::uint64_t borrow = 0u;
            for (std::size_t index = 0u; index < larger.limbs.size(); ++index) {
                const std::uint64_t left = larger.limbs[index];
                const std::uint64_t right = smaller.limbs[index];
                const std::uint64_t first = left - right;
                const std::uint64_t firstBorrow = left < right ? 1u : 0u;
                const std::uint64_t second = first - borrow;
                const std::uint64_t secondBorrow = first < borrow ? 1u : 0u;
                output.limbs[index] = second;
                borrow = firstBorrow | secondBorrow;
            }
            return output;
        }

        [[nodiscard]] bool BitAt(const Wide& value, const unsigned bit) noexcept
        {
            if (bit >= kWideBits) {
                return false;
            }
            return ((value.limbs[bit / kWideLimbBits] >>
                     (bit % kWideLimbBits)) & 1u) != 0u;
        }

        [[nodiscard]] bool AnyBelow(const Wide& value, const unsigned bit) noexcept
        {
            if (bit == 0u) {
                return false;
            }
            const unsigned capped = bit > kWideBits ? kWideBits : bit;
            const unsigned wholeLimbs = capped / kWideLimbBits;
            const unsigned remaining = capped % kWideLimbBits;
            for (unsigned index = 0u; index < wholeLimbs; ++index) {
                if (value.limbs[index] != 0u) {
                    return true;
                }
            }
            if (remaining != 0u) {
                const std::uint64_t mask =
                    remaining == kWideLimbBits
                        ? ~std::uint64_t{0}
                        : ((std::uint64_t{1} << remaining) - 1u);
                if ((value.limbs[wholeLimbs] & mask) != 0u) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] Wide ShiftLeft(
            const Wide& value, const unsigned shift, bool& overflow) noexcept
        {
            Wide output;
            overflow = shift >= kWideBits && !IsZero(value);
            if (overflow) {
                return output;
            }
            const unsigned whole = shift / kWideLimbBits;
            const unsigned bits = shift % kWideLimbBits;
            for (std::size_t index = 0u; index < value.limbs.size(); ++index) {
                if (value.limbs[index] == 0u) {
                    continue;
                }
                if (index + whole >= value.limbs.size()) {
                    overflow = true;
                    continue;
                }
                output.limbs[index + whole] |= value.limbs[index] << bits;
                if (bits != 0u && index + whole + 1u < value.limbs.size()) {
                    output.limbs[index + whole + 1u] |=
                        value.limbs[index] >> (kWideLimbBits - bits);
                } else if (bits != 0u &&
                           index + whole + 1u >= value.limbs.size() &&
                           (value.limbs[index] >> (kWideLimbBits - bits)) != 0u) {
                    overflow = true;
                }
            }
            return output;
        }

        [[nodiscard]] Wide ShiftRight(const Wide& value, const unsigned shift) noexcept
        {
            Wide output;
            if (shift >= kWideBits) {
                return output;
            }
            const unsigned whole = shift / kWideLimbBits;
            const unsigned bits = shift % kWideLimbBits;
            for (std::size_t index = whole; index < value.limbs.size(); ++index) {
                const std::size_t target = index - whole;
                output.limbs[target] |= value.limbs[index] >> bits;
                if (bits != 0u && index > whole) {
                    output.limbs[target - 1u] |=
                        value.limbs[index] << (kWideLimbBits - bits);
                }
            }
            return output;
        }

        [[nodiscard]] Wide RoundRight(
            const Wide& value, const unsigned shift, bool& overflow) noexcept
        {
            Wide quotient = ShiftRight(value, shift);
            const bool roundBit = shift != 0u && BitAt(value, shift - 1u);
            const bool sticky = shift > 1u && AnyBelow(value, shift - 1u);
            if (roundBit && (sticky || ((quotient.limbs[0] & 1u) != 0u))) {
                const Wide one = FromWord(1u);
                overflow = !AddWide(quotient, one, quotient);
                if (overflow) {
                    return {};
                }
            }
            return quotient;
        }

        [[nodiscard]] SetRotationNumericBridgeStatus Decode(
            const std::uint32_t bits,
            Decoded& output,
            const bool inputPhase) noexcept
        {
            const std::uint32_t exponentBits = (bits >> 23u) & 0xFFu;
            const std::uint32_t fraction = bits & kFractionMask;
            output.sign = (bits & kSignMask) == 0u ? 1 : -1;
            if (exponentBits == 0xFFu) {
                return inputPhase
                    ? SetRotationNumericBridgeStatus::inputNonFinite
                    : SetRotationNumericBridgeStatus::intermediateNonFinite;
            }
            if (exponentBits == 0u) {
                if (fraction != 0u) {
                    return inputPhase
                        ? SetRotationNumericBridgeStatus::inputNonzeroSubnormal
                        : SetRotationNumericBridgeStatus::intermediateNonzeroSubnormal;
                }
                output.mantissa = 0u;
                output.exponent = -149;
                return SetRotationNumericBridgeStatus::numericReady;
            }
            output.mantissa = (1u << 23u) | fraction;
            output.exponent = static_cast<int>(exponentBits) - 150;
            return SetRotationNumericBridgeStatus::numericReady;
        }

        [[nodiscard]] SetRotationNumericBridgeStatus RoundBinary32(
            const Wide& magnitude,
            const int exponent,
            const int sign,
            std::uint32_t& output) noexcept
        {
            if (IsZero(magnitude)) {
                output = sign < 0 ? kSignMask : 0u;
                return SetRotationNumericBridgeStatus::numericReady;
            }
            const unsigned bitCount = BitLength(magnitude);
            int unbiased = static_cast<int>(bitCount) - 1 + exponent;
            Wide quotient;
            bool roundingOverflow = false;
            if (unbiased >= -126) {
                const int shift = static_cast<int>(bitCount) - 24;
                if (shift >= 0) {
                    quotient = RoundRight(
                        magnitude, static_cast<unsigned>(shift), roundingOverflow);
                    if (roundingOverflow) {
                        return SetRotationNumericBridgeStatus::arithmeticOverflow;
                    }
                } else {
                    bool shiftOverflow = false;
                    quotient = ShiftLeft(
                        magnitude, static_cast<unsigned>(-shift), shiftOverflow);
                    if (shiftOverflow) {
                        return SetRotationNumericBridgeStatus::arithmeticOverflow;
                    }
                }
                if (BitLength(quotient) > 24u) {
                    quotient = ShiftRight(quotient, 1u);
                    ++unbiased;
                }
                if (unbiased > 127) {
                    return SetRotationNumericBridgeStatus::arithmeticOverflow;
                }
                if (BitLength(quotient) != 24u) {
                    return SetRotationNumericBridgeStatus::internalInvariantFailure;
                }
                output = (sign < 0 ? kSignMask : 0u) |
                    (static_cast<std::uint32_t>(unbiased + 127) << 23u) |
                    static_cast<std::uint32_t>(quotient.limbs[0] - (1u << 23u));
                return SetRotationNumericBridgeStatus::numericReady;
            }

            const int subnormalShift = exponent + 149;
            if (subnormalShift >= 0) {
                bool shiftOverflow = false;
                quotient = ShiftLeft(
                    magnitude, static_cast<unsigned>(subnormalShift), shiftOverflow);
                if (shiftOverflow) {
                    return SetRotationNumericBridgeStatus::arithmeticOverflow;
                }
            } else {
                quotient = RoundRight(
                    magnitude, static_cast<unsigned>(-subnormalShift), roundingOverflow);
                if (roundingOverflow) {
                    return SetRotationNumericBridgeStatus::arithmeticOverflow;
                }
            }
            if (IsZero(quotient)) {
                output = sign < 0 ? kSignMask : 0u;
                return SetRotationNumericBridgeStatus::numericReady;
            }
            if (quotient.limbs[0] < (1u << 23u) ||
                quotient.limbs[1] != 0u || quotient.limbs[2] != 0u ||
                quotient.limbs[3] != 0u) {
                return SetRotationNumericBridgeStatus::intermediateNonzeroSubnormal;
            }
            output = (sign < 0 ? kSignMask : 0u) | (1u << 23u);
            return SetRotationNumericBridgeStatus::numericReady;
        }

        [[nodiscard]] SetRotationNumericBridgeStatus AddSub(
            const std::uint32_t left,
            const std::uint32_t right,
            const bool subtract,
            std::uint32_t& output) noexcept
        {
            Decoded leftDecoded;
            Decoded rightDecoded;
            auto status = Decode(left, leftDecoded, false);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            status = Decode(right, rightDecoded, false);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            const int rightSign = subtract ? -rightDecoded.sign : rightDecoded.sign;
            if (leftDecoded.mantissa == 0u && rightDecoded.mantissa == 0u) {
                const int zeroSign =
                    leftDecoded.sign == rightSign && leftDecoded.sign < 0 ? -1 : 1;
                output = zeroSign < 0 ? kSignMask : 0u;
                return SetRotationNumericBridgeStatus::numericReady;
            }
            const int exponent = leftDecoded.exponent < rightDecoded.exponent
                ? leftDecoded.exponent
                : rightDecoded.exponent;
            bool leftShiftOverflow = false;
            bool rightShiftOverflow = false;
            const Wide leftMagnitude = ShiftLeft(
                FromWord(leftDecoded.mantissa),
                static_cast<unsigned>(leftDecoded.exponent - exponent),
                leftShiftOverflow);
            const Wide rightMagnitude = ShiftLeft(
                FromWord(rightDecoded.mantissa),
                static_cast<unsigned>(rightDecoded.exponent - exponent),
                rightShiftOverflow);
            if (leftShiftOverflow || rightShiftOverflow) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            Wide magnitude;
            int sign = 1;
            if (leftDecoded.sign == rightSign) {
                if (!AddWide(leftMagnitude, rightMagnitude, magnitude)) {
                    return SetRotationNumericBridgeStatus::arithmeticOverflow;
                }
                sign = leftDecoded.sign;
            } else {
                const int comparison = Compare(leftMagnitude, rightMagnitude);
                if (comparison == 0) {
                    output = 0u;
                    return SetRotationNumericBridgeStatus::numericReady;
                }
                if (comparison > 0) {
                    magnitude = SubtractWide(leftMagnitude, rightMagnitude);
                    sign = leftDecoded.sign;
                } else {
                    magnitude = SubtractWide(rightMagnitude, leftMagnitude);
                    sign = rightSign;
                }
            }
            return RoundBinary32(magnitude, exponent, sign, output);
        }

        [[nodiscard]] SetRotationNumericBridgeStatus Multiply(
            const std::uint32_t left,
            const std::uint32_t right,
            std::uint32_t& output) noexcept
        {
            Decoded leftDecoded;
            Decoded rightDecoded;
            auto status = Decode(left, leftDecoded, false);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            status = Decode(right, rightDecoded, false);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            const Wide product = FromWord(
                static_cast<std::uint64_t>(leftDecoded.mantissa) *
                static_cast<std::uint64_t>(rightDecoded.mantissa));
            return RoundBinary32(
                product,
                leftDecoded.exponent + rightDecoded.exponent,
                leftDecoded.sign * rightDecoded.sign,
                output);
        }

        [[nodiscard]] bool DivideWideByWord(
            const Wide& numerator,
            const std::uint32_t denominator,
            Wide& quotient,
            std::uint32_t& remainder) noexcept
        {
            if (denominator == 0u) {
                return false;
            }
            std::uint64_t partial = 0u;
            const unsigned bitCount = BitLength(numerator);
            for (unsigned bit = bitCount; bit-- > 0u;) {
                partial = (partial << 1u) | (BitAt(numerator, bit) ? 1u : 0u);
                if (partial >= denominator) {
                    partial -= denominator;
                    quotient.limbs[bit / kWideLimbBits] |=
                        std::uint64_t{1} << (bit % kWideLimbBits);
                }
            }
            remainder = static_cast<std::uint32_t>(partial);
            return true;
        }

        [[nodiscard]] bool RoundQuotient(
            Wide& quotient,
            const std::uint32_t remainder,
            const std::uint32_t denominator) noexcept
        {
            const std::uint64_t doubled =
                static_cast<std::uint64_t>(remainder) * 2u;
            if (doubled > denominator ||
                (doubled == denominator && (quotient.limbs[0] & 1u) != 0u)) {
                Wide incremented;
                if (!AddWide(quotient, FromWord(1u), incremented)) {
                    return false;
                }
                quotient = incremented;
            }
            return true;
        }

        [[nodiscard]] std::uint64_t IntegerSqrt(
            const std::uint64_t value) noexcept
        {
            std::uint64_t remainder = value;
            std::uint64_t root = 0u;
            std::uint64_t bit = std::uint64_t{1} << 62u;
            while (bit > remainder) {
                bit >>= 2u;
            }
            while (bit != 0u) {
                if (remainder >= root + bit) {
                    remainder -= root + bit;
                    root = (root >> 1u) + bit;
                } else {
                    root >>= 1u;
                }
                bit >>= 2u;
            }
            return root;
        }

        [[nodiscard]] int FloorDivideByTwo(const int value) noexcept
        {
            if (value >= 0) {
                return value / 2;
            }
            return -((-value + 1) / 2);
        }

        [[nodiscard]] SetRotationNumericBridgeStatus Divide(
            const std::uint32_t left,
            const std::uint32_t right,
            std::uint32_t& output) noexcept
        {
            Decoded leftDecoded;
            Decoded rightDecoded;
            auto status = Decode(left, leftDecoded, false);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            status = Decode(right, rightDecoded, false);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            if (rightDecoded.mantissa == 0u) {
                return SetRotationNumericBridgeStatus::intermediateNonFinite;
            }
            const int sign = leftDecoded.sign * rightDecoded.sign;
            if (leftDecoded.mantissa == 0u) {
                output = sign < 0 ? kSignMask : 0u;
                return SetRotationNumericBridgeStatus::numericReady;
            }

            const bool ratioLessThanOne =
                leftDecoded.mantissa < rightDecoded.mantissa;
            int unbiased = leftDecoded.exponent - rightDecoded.exponent;
            const unsigned precisionShift = ratioLessThanOne ? 24u : 23u;
            if (ratioLessThanOne) {
                --unbiased;
            }
            bool shiftOverflow = false;
            const Wide numerator = ShiftLeft(
                FromWord(leftDecoded.mantissa), precisionShift, shiftOverflow);
            if (shiftOverflow) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            Wide quotient;
            std::uint32_t remainder = 0u;
            if (!DivideWideByWord(
                    numerator, rightDecoded.mantissa, quotient, remainder) ||
                !RoundQuotient(quotient, remainder, rightDecoded.mantissa)) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            if (BitLength(quotient) > 24u) {
                quotient = ShiftRight(quotient, 1u);
                ++unbiased;
            }
            if (unbiased >= -126) {
                if (unbiased > 127 || BitLength(quotient) != 24u) {
                    return SetRotationNumericBridgeStatus::arithmeticOverflow;
                }
                output = (sign < 0 ? kSignMask : 0u) |
                    (static_cast<std::uint32_t>(unbiased + 127) << 23u) |
                    static_cast<std::uint32_t>(quotient.limbs[0] - (1u << 23u));
                return SetRotationNumericBridgeStatus::numericReady;
            }

            // An underflowing quotient is rounded in units of 2^-149.  The
            // underflow predicate bounds this shift to the fixed-width exact
            // integer path; a nonzero subnormal remains refused by contract.
            const int subnormalShift =
                leftDecoded.exponent - rightDecoded.exponent + 149;
            if (subnormalShift < 0 || subnormalShift >= static_cast<int>(kWideBits)) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            const Wide subnormalNumerator = ShiftLeft(
                FromWord(leftDecoded.mantissa),
                static_cast<unsigned>(subnormalShift),
                shiftOverflow);
            if (shiftOverflow) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            Wide subnormalQuotient;
            if (!DivideWideByWord(
                    subnormalNumerator, rightDecoded.mantissa,
                    subnormalQuotient, remainder) ||
                !RoundQuotient(
                    subnormalQuotient, remainder, rightDecoded.mantissa)) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            if (IsZero(subnormalQuotient)) {
                output = sign < 0 ? kSignMask : 0u;
                return SetRotationNumericBridgeStatus::numericReady;
            }
            if (subnormalQuotient.limbs[1] != 0u ||
                subnormalQuotient.limbs[2] != 0u ||
                subnormalQuotient.limbs[3] != 0u) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            if (subnormalQuotient.limbs[0] < (1u << 23u)) {
                return SetRotationNumericBridgeStatus::intermediateNonzeroSubnormal;
            }
            if (subnormalQuotient.limbs[0] > (1u << 23u)) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            output = (sign < 0 ? kSignMask : 0u) | (1u << 23u);
            return SetRotationNumericBridgeStatus::numericReady;
        }

        [[nodiscard]] SetRotationNumericBridgeStatus SquareRoot(
            const std::uint32_t input,
            std::uint32_t& output) noexcept
        {
            Decoded decoded;
            const auto status = Decode(input, decoded, false);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            if (decoded.sign < 0 && decoded.mantissa != 0u) {
                return SetRotationNumericBridgeStatus::intermediateNonFinite;
            }
            if (decoded.mantissa == 0u) {
                output = decoded.sign < 0 ? kSignMask : 0u;
                return SetRotationNumericBridgeStatus::numericReady;
            }
            const int inputUnbiased = decoded.exponent + 23;
            int unbiased = FloorDivideByTwo(inputUnbiased);
            const int shift = decoded.exponent - 2 * unbiased + 46;
            if (shift < 0 || shift >= 64) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            const std::uint64_t radicand =
                static_cast<std::uint64_t>(decoded.mantissa) << shift;
            std::uint64_t quotient = IntegerSqrt(radicand);
            const std::uint64_t lowerSquare = quotient * quotient;
            const std::uint64_t remainder = radicand - lowerSquare;
            // The exact midpoint between q and q+1 has square
            // q^2 + q + 1/4.  Compare four times the residual against the
            // integral part of that square; this is the exact nearest-even
            // predicate and avoids a host floating-point sqrt.
            const std::uint64_t midpointNumerator = quotient * 4u + 1u;
            const std::uint64_t residualNumerator = remainder * 4u;
            if (residualNumerator > midpointNumerator ||
                (residualNumerator == midpointNumerator &&
                 (quotient & 1u) != 0u)) {
                ++quotient;
            }
            if (quotient >= (std::uint64_t{1} << 24u)) {
                quotient >>= 1u;
                ++unbiased;
            }
            if (unbiased > 127 || quotient < (std::uint64_t{1} << 23u) ||
                quotient >= (std::uint64_t{1} << 24u)) {
                return SetRotationNumericBridgeStatus::arithmeticOverflow;
            }
            output = (static_cast<std::uint32_t>(unbiased + 127) << 23u) |
                static_cast<std::uint32_t>(quotient - (std::uint64_t{1} << 23u));
            return SetRotationNumericBridgeStatus::numericReady;
        }

        [[nodiscard]] SetRotationNumericBridgeStatus AddVector(
            const Vector& left,
            const Vector& right,
            const bool subtract,
            Vector& output) noexcept
        {
            for (std::size_t index = 0u; index < output.size(); ++index) {
                const auto status = AddSub(
                    left[index], right[index], subtract, output[index]);
                if (status != SetRotationNumericBridgeStatus::numericReady) {
                    return status;
                }
            }
            return SetRotationNumericBridgeStatus::numericReady;
        }

        [[nodiscard]] SetRotationNumericBridgeStatus MultiplyVector(
            const Vector& left, const Vector& right, Vector& output) noexcept
        {
            for (std::size_t index = 0u; index < output.size(); ++index) {
                const auto status = Multiply(left[index], right[index], output[index]);
                if (status != SetRotationNumericBridgeStatus::numericReady) {
                    return status;
                }
            }
            return SetRotationNumericBridgeStatus::numericReady;
        }

        [[nodiscard]] Vector XorVector(
            const Vector& left, const Vector& right) noexcept
        {
            Vector output;
            for (std::size_t index = 0u; index < output.size(); ++index) {
                output[index] = left[index] ^ right[index];
            }
            return output;
        }

        [[nodiscard]] Vector Shuffle(
            const Vector& destination,
            const Vector& source,
            const unsigned immediate) noexcept
        {
            return {
                destination[immediate & 3u],
                destination[(immediate >> 2u) & 3u],
                source[(immediate >> 4u) & 3u],
                source[(immediate >> 6u) & 3u],
            };
        }

        [[nodiscard]] bool AbsAtMostSeventeen(const std::uint32_t bits) noexcept
        {
            const std::uint32_t exponent = (bits >> 23u) & 0xFFu;
            const std::uint32_t fraction = bits & kFractionMask;
            if (exponent == 0u) {
                return fraction == 0u;
            }
            const int unbiased = static_cast<int>(exponent) - 127;
            if (unbiased < 4) {
                return true;
            }
            if (unbiased > 4) {
                return false;
            }
            return ((1u << 23u) | fraction) <= 17u * (1u << 19u);
        }

        [[nodiscard]] SetRotationNumericBridgeStatus ValidateInput(
            const Vector& words) noexcept
        {
            for (const std::uint32_t word : words) {
                const std::uint32_t exponent = (word >> 23u) & 0xFFu;
                const std::uint32_t fraction = word & kFractionMask;
                if (exponent == 0xFFu) {
                    return SetRotationNumericBridgeStatus::inputNonFinite;
                }
                if (exponent == 0u && fraction != 0u) {
                    return SetRotationNumericBridgeStatus::inputNonzeroSubnormal;
                }
                // The v2 domain admits exactly abs(component) <= 2.0.  The
                // next representable value on either side is refused.
                if (exponent > 128u ||
                    (exponent == 128u && fraction != 0u)) {
                    return SetRotationNumericBridgeStatus::inputComponentOutOfSupportedDomain;
                }
            }
            return SetRotationNumericBridgeStatus::numericReady;
        }

        [[nodiscard]] SetRotationNumericBridgeStatus EvaluateOwned(
            const Vector& input,
            std::array<std::uint32_t, 12>& output) noexcept
        {
            const auto inputStatus = ValidateInput(input);
            if (inputStatus != SetRotationNumericBridgeStatus::numericReady) {
                return inputStatus;
            }
            constexpr Vector slot0{0u, kSignMask, kSignMask, kSignMask};
            constexpr Vector slot1{kOne, 0u, 0u, 0u};
            constexpr Vector slot2{kSignMask, 0u, kSignMask, kSignMask};
            Vector xmm2 = slot0;
            Vector xmm0 = slot1;
            Vector xmm7 = input;
            Vector xmm1 = xmm7;
            Vector xmm0a = xmm7;
            Vector temporary;
            auto status = AddVector(xmm1, xmm7, false, temporary);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            xmm1 = temporary;
            xmm0a = Shuffle(xmm0a, xmm7, 0x41u);
            Vector xmm4 = xmm7;
            xmm7 = Shuffle(xmm7, xmm7, 0xFEu);
            status = Multiply(xmm4[0], xmm1[0], xmm4[0]);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            Vector xmm6 = Shuffle(xmm1, xmm1, 0xA5u);
            xmm1 = Shuffle(xmm1, xmm1, 0x1Au);
            status = MultiplyVector(xmm1, xmm7, temporary);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            xmm7 = temporary;
            status = MultiplyVector(xmm0a, xmm6, temporary);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            xmm6 = temporary;
            xmm7 = XorVector(xmm7, slot2);
            status = AddSub(xmm7[0], xmm0[0], false, xmm7[0]);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            Vector xmm3 = xmm6;
            Vector xmm5 = xmm0;
            status = AddSub(xmm5[0], xmm4[0], true, xmm5[0]);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            xmm3 = XorVector(xmm3, xmm2);
            xmm1 = xmm7;
            xmm7 = XorVector(xmm7, xmm2);
            status = AddVector(xmm1, xmm3, true, temporary);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            xmm1 = temporary;
            xmm3[0] = xmm4[0];
            status = AddVector(xmm7, xmm3, true, temporary);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            xmm7 = temporary;
            status = AddSub(xmm5[0], xmm6[0], true, xmm5[0]);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                return status;
            }
            const Vector first = xmm1;
            xmm7 = Shuffle(xmm7, xmm7, 0xB1u);
            xmm1 = {xmm7[2], xmm7[3], xmm1[2], xmm1[3]};
            xmm1 = Shuffle(xmm1, xmm5, 0x8Du);
            for (std::size_t index = 0u; index < 4u; ++index) {
                output[index] = first[index];
                output[index + 4u] = xmm7[index];
                output[index + 8u] = xmm1[index];
            }
            for (const std::uint32_t word : output) {
                const std::uint32_t exponent = (word >> 23u) & 0xFFu;
                const std::uint32_t fraction = word & kFractionMask;
                if (exponent == 0xFFu) {
                    return SetRotationNumericBridgeStatus::intermediateNonFinite;
                }
                if (exponent == 0u && fraction != 0u) {
                    return SetRotationNumericBridgeStatus::intermediateNonzeroSubnormal;
                }
                if (!AbsAtMostSeventeen(word)) {
                    return SetRotationNumericBridgeStatus::outputEnvelopeExceeded;
                }
            }
            return SetRotationNumericBridgeStatus::numericReady;
        }
    }

    SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Add(
        const std::uint32_t left,
        const std::uint32_t right,
        std::uint32_t& output) noexcept
    {
        output = 0u;
        return AddSub(left, right, false, output);
    }

    SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Sub(
        const std::uint32_t left,
        const std::uint32_t right,
        std::uint32_t& output) noexcept
    {
        output = 0u;
        return AddSub(left, right, true, output);
    }

    SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Mul(
        const std::uint32_t left,
        const std::uint32_t right,
        std::uint32_t& output) noexcept
    {
        output = 0u;
        return Multiply(left, right, output);
    }

    SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Div(
        const std::uint32_t left,
        const std::uint32_t right,
        std::uint32_t& output) noexcept
    {
        output = 0u;
        return Divide(left, right, output);
    }

    SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Sqrt(
        const std::uint32_t input,
        std::uint32_t& output) noexcept
    {
        output = 0u;
        return SquareRoot(input, output);
    }

    SetRotationNumericBridgeResult EvaluateSetRotationNumericBridge(
        SetRotationNumericBridgeInput input) noexcept
    {
        // These are separate automatic objects.  The input copy remains alive
        // until evaluation finishes; no output address or pointer escapes.
        const Vector ownedInput = input.words;
        std::array<std::uint32_t, 12> ownedOutput{};
        const auto status = EvaluateOwned(ownedInput, ownedOutput);
        SetRotationNumericBridgeResult result;
        result.status = status;
        if (status == SetRotationNumericBridgeStatus::numericReady) {
            result.outputWords = ownedOutput;
        }
        return result;
    }
}
