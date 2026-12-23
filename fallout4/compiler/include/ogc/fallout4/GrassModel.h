// What a grass file needs to know of a grass model.
#pragma once

#include "ogc/records/GrassRecords.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace ogc::fallout4
{
    struct GrassModel
    {
        std::uint16_t triangles{}, vertices{};
        GrassObjectBounds bounds;
    };

    // Of the first child of the root, the only shape the game draws. Throws
    // std::runtime_error when it is not one that can be grass.
    [[nodiscard]] GrassModel ReadGrassModel(std::span<const std::byte> nif);
}
