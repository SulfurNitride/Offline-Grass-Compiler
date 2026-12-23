#include "ogc/fallout4/Settlement.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ogc::fallout4
{
    namespace
    {
        // As for placed objects, and what those leave out because it can move: an item
        // stays where the player puts it. 3 transparent, 4 clutter, 10 props, 29 large
        // clutter.
        constexpr std::uint64_t kLayers = 1ull << 1 | 1ull << 2 | 1ull << 3 | 1ull << 4 | 1ull << 9 | 1ull << 10 |
            1ull << 13 | 1ull << 17 | 1ull << 29;
        constexpr int kMost = 512;  // blocks along an axis: 8192 units

        std::size_t Bit(const ItemShape& shape, int x, int y, int z)
        {
            return (std::size_t(z) * shape.size[1] + std::size_t(y)) * shape.size[0] + std::size_t(x);
        }
    }

    bool ItemShape::Touches(int x, int y, int z) const
    {
        x -= first[0];
        y -= first[1];
        z -= first[2];
        if (blocks.empty() || x < 0 || y < 0 || z < 0 || x >= size[0] || y >= size[1] || z >= size[2]) return false;
        const auto bit = Bit(*this, x, y, z);
        return (blocks[bit / 8] >> (bit % 8) & 1) != 0;
    }

    ItemShape BuildItemShape(NgioModelCollision model)
    {
        ItemShape shape;
        NgioCollisionWorld world;
        NgioInstance instance;
        instance.model = world.AddModel(std::move(model));
        const auto& bounds = world.Model(instance.model).bounds;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const float low = std::floor(bounds.minimum[axis] / kBlock), high = std::floor(bounds.maximum[axis] / kBlock);
            if (!(low >= -float(kMost) && high < float(kMost) && high >= low)) return shape;
            shape.first[axis] = std::int16_t(low);
            shape.size[axis] = std::uint16_t(high - low + 1);
        }
        instance.toWorld.rotation = { { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };
        instance.toWorld.scale = 1;
        world.AddInstance(0, std::move(instance));
        const auto all = [](const auto&) { return true; };
        const auto hit = [&](float x, float y, float low, float high) {
            return world.QueryCapsule(0, { x, y, low }, { x, y, high }, kBlock / 2, kLayers, all, all).has_value();
        };
        shape.blocks.resize((std::size_t(shape.size[0]) * shape.size[1] * shape.size[2] + 7) / 8);
        bool any = false;
        for (int y = 0; y < shape.size[1]; ++y) {
            for (int x = 0; x < shape.size[0]; ++x) {
                const float px = (float(shape.first[0] + x) + 0.5f) * kBlock, py = (float(shape.first[1] + y) + 0.5f) * kBlock;
                const float bottom = float(shape.first[2]) * kBlock;
                if (!hit(px, py, bottom, bottom + float(shape.size[2]) * kBlock)) continue;
                for (int z = 0; z < shape.size[2]; ++z) {
                    const float centre = bottom + (float(z) + 0.5f) * kBlock;
                    if (!hit(px, py, centre, centre)) continue;
                    const auto bit = Bit(shape, x, y, z);
                    shape.blocks[bit / 8] = std::uint8_t(shape.blocks[bit / 8] | 1u << (bit % 8));
                    any = true;
                }
            }
        }
        if (!any) shape.blocks.clear();
        return shape;
    }

    std::vector<std::byte> EncodeSettlement(
        const std::map<std::uint32_t, GrassObjectBounds>& grasses, const std::vector<ItemShape>& items)
    {
        std::vector<std::byte> bytes;
        const auto append = [&](const void* data, std::size_t size) {
            const auto at = bytes.size();
            bytes.resize(at + size);
            std::memcpy(bytes.data() + at, data, size);
        };
        const auto put = [&](const auto& value) {
            append(&value, sizeof value);
        };
        put(std::array<char, 4>{ 'O', 'G', 'C', 'S' });
        put(std::uint32_t(1));
        put(std::uint32_t(grasses.size()));
        put(std::uint32_t(items.size()));
        for (const auto& [id, bounds] : grasses) {
            put(id);
            put(float(std::max<std::int16_t>(bounds.maximum[2], 0)));
            put(float(std::max({ -bounds.minimum[0], -bounds.minimum[1], +bounds.maximum[0], +bounds.maximum[1], 0 })));
        }
        for (const auto& item : items) {
            put(item.formId);
            put(item.first);
            put(item.size);
            append(item.blocks.data(), item.blocks.size());
        }
        return bytes;
    }
}
