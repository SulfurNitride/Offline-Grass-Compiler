#include "ogc/fallout4/GrassModel.h"

#include "ogc/grass/Half.h"
#include "ogc/nif/NifBlockDirectory.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>

namespace ogc::fallout4
{
    namespace
    {
        template <class T>
        T At(std::span<const std::byte> bytes, std::size_t offset)
        {
            if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
                throw std::runtime_error("the grass model is cut off");
            }
            T value;
            std::memcpy(&value, bytes.data() + offset, sizeof value);
            return value;
        }

        // Behind what every object of the scene has: name, extra data, controller,
        // flags, place, collision.
        std::size_t OwnFields(std::span<const std::byte> bytes)
        {
            const auto extra = At<std::uint32_t>(bytes, 4);
            if (extra > 4096) {
                throw std::runtime_error("the grass model is damaged");
            }
            return 8 + 4 * std::size_t(extra) + 4 + 4 + 52 + 4;
        }
    }

    GrassModel ReadGrassModel(std::span<const std::byte> nif)
    {
        const auto directory = DecodeFallout4NifBlockDirectory(nif);
        if (!directory) {
            throw std::runtime_error(directory.error);
        }
        const auto& blocks = directory.directory;
        const auto root = blocks.RootIndices().empty() ? std::nullopt : blocks.Block(blocks.RootIndices()[0]);
        if (!root) {
            throw std::runtime_error("the grass model has no root");
        }
        const auto children = OwnFields(root->bytes);
        if (At<std::uint32_t>(root->bytes, children) == 0) {
            throw std::runtime_error("the grass model is empty");
        }
        const auto shape = blocks.Block(At<std::uint32_t>(root->bytes, children + 4));
        // The game does not check (0x33DB55). The other two begin like the first.
        if (!shape || (shape->type != "BSTriShape" && shape->type != "BSMeshLODTriShape" &&
                shape->type != "BSSubIndexTriShape")) {
            throw std::runtime_error("the first part of the grass model is no mesh but a " +
                std::string(shape ? shape->type : "missing block"));
        }
        // Sphere, skin, shader, alpha, vertex layout, counts, size of the data, the vertices.
        const auto bytes = shape->bytes;
        const auto own = OwnFields(bytes);
        const auto layout = At<std::uint64_t>(bytes, own + 28);
        const auto triangles = At<std::uint32_t>(bytes, own + 36);
        const auto vertices = At<std::uint16_t>(bytes, own + 40);
        const std::size_t first = own + 46, stride = (layout & 15) * 4;
        const bool fullPrecision = (layout >> 54 & 1) != 0;
        if (triangles == 0 || triangles > std::numeric_limits<std::uint16_t>::max() || vertices == 0 ||
            At<std::uint32_t>(bytes, own + 42) == 0 || stride < (fullPrecision ? 12u : 6u)) {
            throw std::runtime_error("the grass model has no triangles, or too many");
        }
        GrassModel model;
        model.triangles = static_cast<std::uint16_t>(triangles);
        model.vertices = vertices;
        std::array<float, 3> low, high;
        low.fill(std::numeric_limits<float>::max());
        high.fill(-std::numeric_limits<float>::max());
        for (std::size_t i = 0; i < vertices; ++i) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                const std::size_t at = first + i * stride;
                const float value = fullPrecision ? At<float>(bytes, at + 4 * axis) :
                                                    DecodeBinary16(At<std::uint16_t>(bytes, at + 2 * axis));
                if (!std::isfinite(value)) {
                    throw std::runtime_error("the grass model has a vertex that is no number");
                }
                low[axis] = std::min(low[axis], value);
                high[axis] = std::max(high[axis], value);
            }
        }
        for (std::size_t axis = 0; axis < 3; ++axis) {
            model.bounds.minimum[axis] = static_cast<std::int16_t>(std::clamp(std::floor(low[axis]), -32768.0F, 32767.0F));
            model.bounds.maximum[axis] = static_cast<std::int16_t>(std::clamp(std::ceil(high[axis]), -32768.0F, 32767.0F));
        }
        return model;
    }
}
