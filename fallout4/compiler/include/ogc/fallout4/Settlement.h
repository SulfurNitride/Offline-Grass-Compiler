// The shapes of what players can build, for the plugin: it hides the grass that
// would stand in them. fallout4/plugin/src/Settlement.h reads this file.
//
// All little-endian: "OGCS", version 1, the number of grass types, of items.
//   Grass type: FormID, height and half width of its largest plant (float).
//   Item: FormID, first block x y z (int16), blocks x y z (uint16), one bit for
//   each block, x fastest: whether the item touches it. A block is 16 units.
#pragma once

#include "ogc/collision/NgioCollisionWorld.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace ogc::fallout4
{
    inline constexpr const char* kSettlementFile = "Settlement.ogcgrass";
    inline constexpr float kBlock = 16;

    struct ItemShape
    {
        std::uint32_t formId{};
        std::array<std::int16_t, 3> first{};
        std::array<std::uint16_t, 3> size{};
        std::vector<std::uint8_t> blocks;  // empty: nothing that stops grass

        [[nodiscard]] bool Touches(int x, int y, int z) const;
    };

    [[nodiscard]] ItemShape BuildItemShape(NgioModelCollision model);

    [[nodiscard]] std::vector<std::byte> EncodeSettlement(
        const std::map<std::uint32_t, GrassObjectBounds>& grasses, const std::vector<ItemShape>& items);
}
