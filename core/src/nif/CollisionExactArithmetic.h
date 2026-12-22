#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace ogc::detail
{
    // Internal, allocation-free arithmetic for binary32 geometry predicates.
    // All coordinates share a power-of-two scale. A finite binary32 value
    // then needs at most 277 bits, and a difference at most 278. The largest
    // capsule expression has degree ten with fewer than 32 coefficient bits:
    // 10 * 278 + 32 < 3072. Overflow remains checked independently of this
    // bound; it never becomes a geometric answer.
    class CollisionExactArithmetic;

    class CollisionExactInteger
    {
    public:
        static constexpr std::size_t kWords = 96u;
        static_assert(10u * 278u + 32u < kWords * 32u);

        [[nodiscard]] int Sign() const noexcept { return sign_; }

        [[nodiscard]] static int Compare(
            const CollisionExactInteger& left,
            const CollisionExactInteger& right) noexcept
        {
            if (left.sign_ != right.sign_) {
                return left.sign_ < right.sign_ ? -1 : 1;
            }
            return left.sign_ * CompareMagnitude(left, right);
        }

        // A scaled binary64 approximation for diagnostic output only. The
        // predicates and rational comparisons never consume this conversion.
        [[nodiscard]] std::pair<double, int> ApproximateMagnitude() const noexcept
        {
            if (used_ == 0u) {
                return { 0.0, 0 };
            }
            // Three limbs retain at least 65 significant bits even when
            // the top limb contains only one bit. Two limbs could retain
            // just 33 bits and unnecessarily degrade the diagnostic.
            const auto count = (std::min)(used_, std::size_t{ 3u });
            double prefix = 0.0;
            for (std::size_t offset = 0u; offset < count; ++offset) {
                prefix = prefix * 4294967296.0 +
                    static_cast<double>(words_[used_ - 1u - offset]);
            }
            return { prefix, static_cast<int>((used_ - count) * 32u) };
        }

    private:
        friend class CollisionExactArithmetic;
        std::array<std::uint32_t, kWords> words_{};
        std::size_t used_{};
        int sign_{};

        void Normalize() noexcept
        {
            while (used_ != 0u && words_[used_ - 1u] == 0u) {
                --used_;
            }
            if (used_ == 0u) {
                sign_ = 0;
            }
        }

        [[nodiscard]] static int CompareMagnitude(
            const CollisionExactInteger& left,
            const CollisionExactInteger& right) noexcept
        {
            if (left.used_ != right.used_) {
                return left.used_ < right.used_ ? -1 : 1;
            }
            for (std::size_t index = left.used_; index != 0u; --index) {
                if (left.words_[index - 1u] != right.words_[index - 1u]) {
                    return left.words_[index - 1u] < right.words_[index - 1u] ? -1 : 1;
                }
            }
            return 0;
        }
    };

    class CollisionExactArithmetic
    {
    public:
        using Integer = CollisionExactInteger;

        [[nodiscard]] bool Valid() const noexcept { return valid_; }

        [[nodiscard]] static int Binary32Exponent(float value) noexcept
        {
            const auto bits = std::bit_cast<std::uint32_t>(value);
            const auto exponent = (bits >> 23u) & 0xFFu;
            const auto significand = (bits & 0x7FFFFFu) |
                (exponent != 0u ? 0x800000u : 0u);
            return significand == 0u ? 128 :
                (exponent == 0u ? -149 : static_cast<int>(exponent) - 150) +
                    static_cast<int>(std::countr_zero(significand));
        }

        [[nodiscard]] Integer FromBinary32(float value, int commonExponent) noexcept
        {
            const auto bits = std::bit_cast<std::uint32_t>(value);
            const auto exponent = (bits >> 23u) & 0xFFu;
            auto significand = (bits & 0x7FFFFFu) |
                (exponent != 0u ? 0x800000u : 0u);
            Integer result;
            if (exponent == 0xFFu) {
                valid_ = false;
                return result;
            }
            if (significand == 0u) {
                return result;
            }
            const auto trailing = static_cast<int>(std::countr_zero(significand));
            significand >>= trailing;
            const int shift = (exponent == 0u ? -149 :
                static_cast<int>(exponent) - 150) + trailing - commonExponent;
            if (shift < 0 || shift > 276) {
                valid_ = false;
                return result;
            }
            const auto index = static_cast<std::size_t>(shift / 32);
            const auto payload = static_cast<std::uint64_t>(significand) << (shift % 32);
            result.words_[index] = static_cast<std::uint32_t>(payload);
            result.words_[index + 1u] = static_cast<std::uint32_t>(payload >> 32u);
            result.used_ = index + 2u;
            result.sign_ = (bits & 0x80000000u) != 0u ? -1 : 1;
            result.Normalize();
            return result;
        }

        [[nodiscard]] static Integer One() noexcept
        {
            Integer result;
            result.words_[0] = 1u;
            result.used_ = 1u;
            result.sign_ = 1;
            return result;
        }

        [[nodiscard]] static Integer Negate(Integer value) noexcept
        {
            value.sign_ = -value.sign_;
            return value;
        }

        [[nodiscard]] Integer Add(const Integer& left, const Integer& right) noexcept
        {
            if (left.sign_ == 0) {
                return right;
            }
            if (right.sign_ == 0) {
                return left;
            }
            if (left.sign_ != right.sign_) {
                if (Integer::CompareMagnitude(left, right) >= 0) {
                    return SubtractMagnitude(left, right);
                }
                return SubtractMagnitude(right, left);
            }
            Integer result;
            result.sign_ = left.sign_;
            result.used_ = (std::max)(left.used_, right.used_);
            std::uint64_t carry = 0u;
            for (std::size_t index = 0u; index < result.used_; ++index) {
                const auto sum = static_cast<std::uint64_t>(left.words_[index]) +
                    right.words_[index] + carry;
                result.words_[index] = static_cast<std::uint32_t>(sum);
                carry = sum >> 32u;
            }
            if (carry != 0u) {
                if (result.used_ == Integer::kWords) {
                    valid_ = false;
                    return {};
                }
                result.words_[result.used_++] = static_cast<std::uint32_t>(carry);
            }
            return result;
        }

        [[nodiscard]] Integer Subtract(const Integer& left, const Integer& right) noexcept
        {
            return Add(left, Negate(right));
        }

        [[nodiscard]] Integer Multiply(const Integer& left, const Integer& right) noexcept
        {
            if (left.sign_ == 0 || right.sign_ == 0) {
                return {};
            }
            if (left.used_ + right.used_ > Integer::kWords + 1u) {
                valid_ = false;
                return {};
            }
            Integer result;
            result.sign_ = left.sign_ * right.sign_;
            result.used_ = (std::min)(Integer::kWords, left.used_ + right.used_);
            for (std::size_t leftIndex = 0u; leftIndex < left.used_; ++leftIndex) {
                std::uint64_t carry = 0u;
                for (std::size_t rightIndex = 0u; rightIndex < right.used_; ++rightIndex) {
                    const auto index = leftIndex + rightIndex;
                    // The product, existing limb, and carry sum to at most
                    // UINT64_MAX, including the all-ones carry boundary.
                    const auto product = static_cast<std::uint64_t>(left.words_[leftIndex]) *
                        right.words_[rightIndex] + result.words_[index] + carry;
                    result.words_[index] = static_cast<std::uint32_t>(product);
                    carry = product >> 32u;
                }
                const auto index = leftIndex + right.used_;
                if (index == Integer::kWords) {
                    if (carry != 0u) {
                        valid_ = false;
                        return {};
                    }
                } else {
                    result.words_[index] = static_cast<std::uint32_t>(carry);
                }
            }
            result.Normalize();
            return result;
        }

    private:
        bool valid_{ true };

        [[nodiscard]] static Integer SubtractMagnitude(
            const Integer& greater, const Integer& lesser) noexcept
        {
            Integer result;
            result.sign_ = greater.sign_;
            result.used_ = greater.used_;
            std::uint64_t borrow = 0u;
            for (std::size_t index = 0u; index < result.used_; ++index) {
                const auto subtrahend = static_cast<std::uint64_t>(lesser.words_[index]) + borrow;
                const auto minuend = static_cast<std::uint64_t>(greater.words_[index]);
                result.words_[index] = static_cast<std::uint32_t>(minuend - subtrahend);
                borrow = minuend < subtrahend ? 1u : 0u;
            }
            result.Normalize();
            return result;
        }
    };
}
