#pragma once

#include <cstdint>

namespace ogc
{
    [[nodiscard]] float DecodeBinary16(std::uint16_t value) noexcept;
    [[nodiscard]] std::uint16_t EncodeBinary16(float value) noexcept;
}
