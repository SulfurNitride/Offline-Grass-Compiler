// What players build, and the grass it hides. The file of shapes is described in
// fallout4/compiler/include/ogc/fallout4/Settlement.h.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace settlement
{
    constexpr float kBlock = 16;
    // Grass goes under what is lower than this above it: nobody can stand there, and a
    // floor on uneven ground hangs above some of it.
    constexpr float kUnder = 128;

    struct Plant
    {
        float height = 0, halfWidth = 0;
    };

    struct Shape
    {
        std::array<std::int16_t, 3> first{};
        std::array<std::uint16_t, 3> size{};
        std::vector<std::uint8_t> blocks;
        float reach = 0;  // of its farthest corner from its origin

        bool Touches(int x, int y, int z) const
        {
            x -= first[0];
            y -= first[1];
            z -= first[2];
            if (x < 0 || y < 0 || z < 0 || x >= size[0] || y >= size[1] || z >= size[2]) {
                return false;
            }
            const auto bit = (std::size_t(z) * size[1] + std::size_t(y)) * size[0] + std::size_t(x);
            return (blocks[bit / 8] >> (bit % 8) & 1) != 0;
        }
    };

    struct Shapes
    {
        std::map<std::uint32_t, Plant> plants;
        std::map<std::uint32_t, Shape> items;
    };

    // Nothing if the file is damaged or of another version.
    inline std::optional<Shapes> Read(std::span<const std::uint8_t> file)
    {
        bool good = true;
        const auto take = [&]<class T>(T& value) {
            if (file.size() < sizeof value) {
                good = false;
                return;
            }
            std::memcpy(&value, file.data(), sizeof value);
            file = file.subspan(sizeof value);
        };
        std::uint32_t head[4]{};
        take(head);
        if (!good || head[0] != 0x5343474F || head[1] != 1) {
            return std::nullopt;
        }
        Shapes shapes;
        for (std::uint32_t i = 0; good && i < head[2]; ++i) {
            std::uint32_t id = 0;
            Plant plant;
            take(id);
            take(plant);
            shapes.plants[id] = plant;
        }
        for (std::uint32_t i = 0; good && i < head[3]; ++i) {
            std::uint32_t id = 0;
            Shape shape;
            take(id);
            take(shape.first);
            take(shape.size);
            const auto bytes = (std::uint64_t(shape.size[0]) * shape.size[1] * shape.size[2] + 7) / 8;
            if (!good || bytes > file.size()) {
                return std::nullopt;
            }
            shape.blocks.assign(file.begin(), file.begin() + std::ptrdiff_t(bytes));
            file = file.subspan(std::size_t(bytes));
            for (std::size_t axis = 0; axis < 3; ++axis) {
                const float far1 = std::fabs(float(shape.first[axis])), far2 = std::fabs(float(shape.first[axis] + shape.size[axis]));
                const float most = (far1 > far2 ? far1 : far2) * kBlock;
                shape.reach += most * most;
            }
            shape.reach = std::sqrt(shape.reach);
            shapes.items[id] = std::move(shape);
        }
        return good ? std::optional(std::move(shapes)) : std::nullopt;
    }

    // An item where the player put it.
    struct Item
    {
        std::uint32_t id = 0;  // of the reference
        const Shape* shape = nullptr;
        std::array<float, 3> position{}, angles{};
        float scale = 1;

        bool operator==(const Item&) const = default;
    };

    class Placed
    {
    public:
        explicit Placed(const Item& item) : item_(item)
        {
            // As the game turns references: around x, y, z, clockwise.
            const float sx = std::sin(item.angles[0]), cx = std::cos(item.angles[0]);
            const float sy = std::sin(item.angles[1]), cy = std::cos(item.angles[1]);
            const float sz = std::sin(item.angles[2]), cz = std::cos(item.angles[2]);
            turn_ = { { { cy * cz, cy * sz, -sy },
                { sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy },
                { cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy } } };
        }

        // Whether a plant standing there touches the item: its stem, and four points
        // half as far out as its leaves go, as for objects in the compiler. Or whether
        // the item is right above its foot.
        bool Hides(const std::array<float, 3>& foot, const Plant& plant) const
        {
            const float x = foot[0] - item_.position[0], y = foot[1] - item_.position[1];
            const float reach = item_.shape->reach * item_.scale + plant.halfWidth + plant.height;
            if (x * x + y * y > reach * reach) {
                return false;
            }
            const float out = plant.halfWidth / 2;
            const float points[5][2]{ { 0, 0 }, { out, 0 }, { -out, 0 }, { 0, out }, { 0, -out } };
            const float step = kBlock / 2;
            for (const auto& point : points) {
                const bool stem = &point == points;
                const float top = stem && plant.height < kUnder ? kUnder : plant.height;
                for (float up = step;; up += step) {
                    const float height = up < top ? up : top;
                    if (Touches({ x + point[0], y + point[1], foot[2] - item_.position[2] + height })) {
                        return true;
                    }
                    if (up >= top) {
                        break;
                    }
                }
            }
            return false;
        }

    private:
        bool Touches(const std::array<float, 3>& from) const
        {
            int block[3];
            for (std::size_t axis = 0; axis < 3; ++axis) {
                // Back into the item's own frame: the turned axes are the columns.
                const float along = turn_[0][axis] * from[0] + turn_[1][axis] * from[1] + turn_[2][axis] * from[2];
                block[axis] = int(std::floor(along / (item_.scale * kBlock)));
            }
            return item_.shape->Touches(block[0], block[1], block[2]);
        }

        Item item_;
        std::array<std::array<float, 3>, 3> turn_{};
    };
}
