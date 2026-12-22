#include "ogc/grass/Half.h"

#include <bit>
#include <cstdint>

namespace ogc
{
    float DecodeBinary16(std::uint16_t value) noexcept
    {
        const auto sign = static_cast<std::uint32_t>(value & 0x8000u) << 16u;
        auto exponent = static_cast<std::uint32_t>((value >> 10u) & 0x1Fu);
        auto mantissa = static_cast<std::uint32_t>(value & 0x03FFu);
        std::uint32_t bits = sign;

        if (exponent == 0) {
            if (mantissa != 0) {
                exponent = 1;
                while ((mantissa & 0x0400u) == 0) {
                    mantissa <<= 1u;
                    --exponent;
                }
                mantissa &= 0x03FFu;
                bits |= (exponent + 112u) << 23u;
                bits |= mantissa << 13u;
            }
        } else if (exponent == 0x1Fu) {
            bits |= 0x7F800000u | (mantissa << 13u);
        } else {
            bits |= (exponent + 112u) << 23u;
            bits |= mantissa << 13u;
        }

        return std::bit_cast<float>(bits);
    }

    std::uint16_t EncodeBinary16(float value) noexcept
    {
        const auto input = std::bit_cast<std::uint32_t>(value);
        const auto sign = static_cast<std::uint16_t>((input >> 16u) & 0x8000u);
        auto magnitude = input & 0x7FFFFFFFu;

        if (magnitude > 0x477FE000u) {
            const bool isNaN =
                (magnitude & 0x007FFFFFu) != 0 &&
                (magnitude & 0x7F800000u) == 0x7F800000u;
            return static_cast<std::uint16_t>(
                sign | (isNaN ? 0x7FFFu : 0x7C00u));
        }
        if (magnitude == 0) {
            return sign;
        }

        if (magnitude < 0x38800000u) {
            const auto exponent = magnitude >> 23u;
            magnitude &= 0x007FFFFFu;
            magnitude |= 0x00800000u;
            const auto shift = (0x71u - exponent) & 0x1Fu;
            magnitude >>= shift;
        } else {
            magnitude += 0xC8000000u;
        }

        const auto tie = (magnitude >> 13u) & 1u;
        magnitude += 0x0FFFu;
        magnitude += tie;
        magnitude >>= 13u;
        return static_cast<std::uint16_t>(sign | (magnitude & 0x7FFFu));
    }
}
