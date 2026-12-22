#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>

namespace ogc::detail
{
    struct CollisionInterval
    {
        double lower{};
        double upper{};

        [[nodiscard]] bool IsZero() const noexcept
        {
            return lower == 0.0 && upper == 0.0;
        }
    };

    // Outward-rounded enclosures used only to certify easy overlap classes.
    // Every rounded operation is expanded by one adjacent binary64 value.
    // Non-finite/subnormal bounds invalidate the filter, forcing the exact
    // integer path. In particular, FTZ/DAZ cannot turn a tiny interval into
    // a conclusive answer. This is an arithmetic error enclosure, not a
    // geometric tolerance.
    class CollisionIntervalArithmetic
    {
    public:
        using Interval = CollisionInterval;

        [[nodiscard]] bool Valid() const noexcept { return valid_; }

        [[nodiscard]] Interval FromBinary32(float value) noexcept
        {
            const auto bits = std::bit_cast<std::uint32_t>(value);
            const auto exponent = (bits >> 23u) & 0xFFu;
            const auto fraction = bits & 0x7FFFFFu;
            const auto sign = static_cast<std::uint64_t>(bits & 0x80000000u) << 32u;
            if (exponent == 0xFFu) {
                valid_ = false;
                return {};
            }
            std::uint64_t wide = sign;
            if (exponent != 0u) {
                wide |= (static_cast<std::uint64_t>(exponent + 896u) << 52u) |
                    (static_cast<std::uint64_t>(fraction) << 29u);
            } else if (fraction != 0u) {
                const auto leading = 31u - static_cast<unsigned>(std::countl_zero(fraction));
                wide |= (static_cast<std::uint64_t>(874u + leading) << 52u) |
                    (static_cast<std::uint64_t>(fraction - (1u << leading)) << (52u - leading));
            }
            const double converted = std::bit_cast<double>(wide);
            return { converted, converted };
        }

        [[nodiscard]] static Interval Negate(const Interval& value) noexcept
        {
            return { -value.upper, -value.lower };
        }

        [[nodiscard]] static Interval Minimum(const Interval& a, const Interval& b) noexcept
        {
            return { (std::min)(a.lower, b.lower), (std::min)(a.upper, b.upper) };
        }

        [[nodiscard]] static Interval Maximum(const Interval& a, const Interval& b) noexcept
        {
            return { (std::max)(a.lower, b.lower), (std::max)(a.upper, b.upper) };
        }

        [[nodiscard]] Interval Add(const Interval& a, const Interval& b) noexcept
        {
            if (a.IsZero()) return b;
            if (b.IsZero()) return a;
            if (a.lower == a.upper && b.lower == b.upper && a.lower == -b.lower) {
                return {};
            }
            return Bounds(a.lower + b.lower, a.upper + b.upper);
        }

        [[nodiscard]] Interval Subtract(const Interval& a, const Interval& b) noexcept
        {
            return Add(a, Negate(b));
        }

        [[nodiscard]] Interval Multiply(const Interval& a, const Interval& b) noexcept
        {
            if (a.IsZero() || b.IsZero()) return {};
            const std::array products{
                a.lower * b.lower, a.lower * b.upper,
                a.upper * b.lower, a.upper * b.upper };
            return Bounds(*(std::min_element)(products.begin(), products.end()),
                *(std::max_element)(products.begin(), products.end()));
        }

        [[nodiscard]] Interval Divide(const Interval& a, const Interval& b) noexcept
        {
            if (b.lower <= 0.0 && b.upper >= 0.0) {
                valid_ = false;
                return {};
            }
            if (a.IsZero()) return {};
            const std::array quotients{ a.lower / b.lower, a.lower / b.upper,
                a.upper / b.lower, a.upper / b.upper };
            return Bounds(*(std::min_element)(quotients.begin(), quotients.end()),
                *(std::max_element)(quotients.begin(), quotients.end()));
        }

    private:
        bool valid_{ true };

        [[nodiscard]] static bool NormalOrZero(double value) noexcept
        {
            const auto bits = std::bit_cast<std::uint64_t>(value) & 0x7FFFFFFFFFFFFFFFULL;
            const auto exponent = (bits >> 52u) & 0x7FFu;
            return bits == 0u || (exponent != 0u && exponent != 0x7FFu);
        }

        [[nodiscard]] static double Up(double value) noexcept
        {
            auto bits = std::bit_cast<std::uint64_t>(value);
            if ((bits & 0x7FFFFFFFFFFFFFFFULL) == 0u) {
                return std::bit_cast<double>(std::uint64_t{ 1u });
            }
            bits = (bits >> 63u) != 0u ? bits - 1u : bits + 1u;
            return std::bit_cast<double>(bits);
        }

        [[nodiscard]] Interval Bounds(double lower, double upper) noexcept
        {
            if (!NormalOrZero(lower) || !NormalOrZero(upper)) {
                valid_ = false;
                return {};
            }
            const Interval result{ -Up(-lower), Up(upper) };
            if (!NormalOrZero(result.lower) || !NormalOrZero(result.upper)) {
                valid_ = false;
                return {};
            }
            return result;
        }
    };
}
