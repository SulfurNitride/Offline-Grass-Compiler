#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ogc
{
    inline constexpr std::size_t kPackedInstanceWordCount = 16;
    inline constexpr std::uint64_t kPackedWordsFnv1a64Offset =
        14695981039346656037ull;

    struct PackedInstance
    {
        std::array<std::uint16_t, kPackedInstanceWordCount> words{};
    };

    struct DecodedInstance
    {
        std::array<float, 3> blockCoordinates{};
        float lighting{};
        std::array<float, 9> orientation{};
        float heightVariation{};
        std::array<std::uint16_t, 2> reserved{};
    };

    [[nodiscard]] DecodedInstance DecodeInstance(
        const PackedInstance& packed) noexcept;
    [[nodiscard]] PackedInstance EncodeInstance(
        const DecodedInstance& decoded) noexcept;
    [[nodiscard]] std::uint64_t UpdatePackedWordsFnv1a64(
        std::uint64_t digest,
        std::span<const std::uint16_t> words) noexcept;
}
