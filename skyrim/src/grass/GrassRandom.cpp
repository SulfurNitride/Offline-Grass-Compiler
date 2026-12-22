#include "ogc/grass/GrassRandom.h"

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kSeedMultiplier = 0x6C078965u;
        constexpr std::uint32_t kTwistConstant = 0x9908B0DFu;
        constexpr std::uint32_t kTemperMask7 = 0xFF3A58ADu;
        constexpr std::uint32_t kTemperMask15 = 0xFFFFDF8Cu;
    }

    GrassRandom::GrassRandom(std::uint32_t seed) noexcept
    {
        Seed(seed);
    }

    void GrassRandom::Seed(std::uint32_t seed) noexcept
    {
        state_[0] = seed;
        for (std::uint32_t position = 1; position < kStateSize; ++position) {
            const auto previous = state_[position - 1];
            state_[position] =
                kSeedMultiplier *
                (previous ^ ((previous >> 30u) + position));
        }
        index_ = 623;
    }

    void GrassRandom::Twist() noexcept
    {
        for (std::uint32_t position = 0; position < kStateSize; ++position) {
            const auto next = position + 1 < kStateSize ?
                state_[position + 1] : 0u;
            const auto mixed =
                next % kStateSize + (state_[position] & 1u);
            const auto source = (position + 397u) % kStateSize;
            auto value = state_[source] ^ (mixed * 2u);
            if ((mixed & 1u) != 0) {
                value ^= kTwistConstant;
            }
            state_[position] = value;
        }
        index_ = 0;
    }

    std::uint32_t GrassRandom::Draw(std::uint32_t bound) noexcept
    {
        if (bound == 0) {
            return 0;
        }
        if (index_ == 0) {
            Twist();
        }

        auto value = state_[index_];
        index_ = (index_ + 1u) % kStateSize;
        value ^= value >> 11u;
        value ^= (value & kTemperMask7) << 7u;
        value ^= (value & kTemperMask15) << 15u;
        value ^= value >> 18u;

        if (((bound + 1u) & 0xFFFF7FFFu) == 0) {
            return value & bound;
        }
        return value % bound;
    }
}
