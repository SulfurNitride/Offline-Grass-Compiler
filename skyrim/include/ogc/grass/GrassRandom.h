#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ogc
{
    class GrassRandom
    {
    public:
        explicit GrassRandom(std::uint32_t seed) noexcept;

        void Seed(std::uint32_t seed) noexcept;
        [[nodiscard]] std::uint32_t Draw(std::uint32_t bound) noexcept;

    private:
        static constexpr std::size_t kStateSize = 624;

        void Twist() noexcept;

        std::array<std::uint32_t, kStateSize> state_{};
        std::uint32_t index_{ 625 };
    };
}
