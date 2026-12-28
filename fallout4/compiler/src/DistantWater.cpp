#include "NifFile.h"

#include "ogc/collision/NgioCollisionWorld.h"
#include "ogc/fallout4/DistantWater.h"
#include "ogc/grass/Half.h"
#include "ogc/nif/NifBlockDirectory.h"

#include <cmath>
#include <optional>
#include <stdexcept>

namespace ogc::fallout4
{
    using namespace nif_file;

    namespace
    {
        using Vec = std::array<float, 3>;
        constexpr float kCell = 4096;

        // Half the side of the square, or the radius of the circle, that a model of water is.
        std::optional<std::pair<float, bool>> SizeOf(const std::string& model)
        {
            for (const bool round : { true, false }) {
                const std::string start = round ? "water\\watercircle" : "water\\water", end = ".nif";
                if (!model.starts_with(start) || !model.ends_with(end)) continue;
                const auto number = model.substr(start.size(), model.size() - start.size() - end.size());
                if (number.empty() || number.size() > 5 || number.find_first_not_of("0123456789") != std::string::npos) continue;
                return std::pair(float(std::stoi(number)) / 2, round);
            }
            return std::nullopt;
        }

        // What of it is on this side of a line across `axis`.
        PlacedWater Cut(const PlacedWater& shape, std::size_t axis, float line, bool above)
        {
            PlacedWater out;
            const auto inside = [&](const Vec& p) { return above ? p[axis] >= line : p[axis] <= line; };
            for (std::size_t i = 0; i < shape.size(); ++i) {
                const auto &a = shape[i], &b = shape[(i + 1) % shape.size()];
                if (inside(a)) out.push_back(a);
                if (inside(a) == inside(b)) continue;
                const float part = (line - a[axis]) / (b[axis] - a[axis]);
                Vec point;
                for (std::size_t c = 0; c < 3; ++c) point[c] = a[c] + (b[c] - a[c]) * part;
                point[axis] = line;
                out.push_back(point);
            }
            return out;
        }

        // Its height there, if it is there.
        std::optional<float> HeightAt(const PlacedWater& shape, float x, float y)
        {
            for (std::size_t i = 0; i < shape.size(); ++i) {
                const auto &a = shape[i], &b = shape[(i + 1) % shape.size()];
                if ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]) < 0) return std::nullopt;
            }
            const auto &a = shape[0], &b = shape[1], &c = shape[2];
            const Vec e{ b[0] - a[0], b[1] - a[1], b[2] - a[2] }, f{ c[0] - a[0], c[1] - a[1], c[2] - a[2] };
            const float up = e[0] * f[1] - e[1] * f[0];
            return a[2] - ((e[1] * f[2] - e[2] * f[1]) * (x - a[0]) + (e[2] * f[0] - e[0] * f[2]) * (y - a[1])) / up;
        }
    }

    std::vector<PlacedWater> WaterOf(const gamebryo::World& world)
    {
        std::vector<PlacedWater> out;
        if (!world.distant) return out;
        for (const auto& object : world.objects) {
            const auto base = world.distant->bases.find(object.base);
            const auto size = base == world.distant->bases.end() ? std::nullopt : SizeOf(base->second.model);
            if (!size) continue;
            const auto turn = NgioReferenceRotation(object.angles);
            if (!(turn[2][2] > 0.5f)) continue;  // it hangs on a wall, or upside down
            const auto land = world.lands.find({ int(std::floor(object.position[1] / kCell)), int(std::floor(object.position[0] / kCell)) });
            constexpr float kLevel = 8;
            if (land != world.lands.end() && std::abs(land->second.water - object.position[2]) < kLevel) continue;
            const float half = size->first * object.scale, across = half * 0.70710678f;
            const std::vector<std::array<float, 2>> corners = size->second ?
                std::vector<std::array<float, 2>>{ { half, 0 }, { across, across }, { 0, half }, { -across, across }, { -half, 0 }, { -across, -across }, { 0, -half }, { across, -across } } :
                std::vector<std::array<float, 2>>{ { -half, -half }, { half, -half }, { half, half }, { -half, half } };
            auto& shape = out.emplace_back();
            for (const auto& corner : corners) {
                Vec point;
                for (std::size_t r = 0; r < 3; ++r) point[r] = turn[r][0] * corner[0] + turn[r][1] * corner[1] + object.position[r];
                shape.push_back(point);
            }
        }
        return out;
    }

    void SinkUnder(const std::vector<PlacedWater>& water, gamebryo::LodLand& land, int x, int y)
    {
        constexpr float kDown = 128;
        const int last = land.cells * 32;
        const float west = float(x) * kCell, south = float(y) * kCell;
        std::vector<char> under(land.heights.size());
        for (const auto& shape : water) {
            Vec low = shape[0], high = shape[0];
            for (const auto& p : shape) for (std::size_t c = 0; c < 3; ++c) low[c] = std::min(low[c], p[c]), high[c] = std::max(high[c], p[c]);
            const auto first = [&](float at) { return int(std::ceil(std::clamp(at / gamebryo::kLodSpacing, -1.0f, float(last + 1)))); };
            const auto end = [&](float at) { return int(std::floor(std::clamp(at / gamebryo::kLodSpacing, -1.0f, float(last + 1)))); };
            for (int j = std::max(first(low[1] - south), 0); j <= std::min(end(high[1] - south), last); ++j) {
                for (int i = std::max(first(low[0] - west), 0); i <= std::min(end(high[0] - west), last); ++i) {
                    const auto at = std::size_t(j) * std::size_t(last + 1) + std::size_t(i);
                    const auto height = HeightAt(shape, west + float(i) * gamebryo::kLodSpacing, south + float(j) * gamebryo::kLodSpacing);
                    if (height && land.heights[at] < *height) under[at] = 1;
                }
            }
        }
        for (std::size_t i = 0; i < under.size(); ++i) if (under[i]) land.heights[i] -= kDown;
    }

    std::string AddWater(std::string btr, const std::vector<PlacedWater>& water, int x, int y, int cells)
    {
        // The parts of each cell: the game hides those of cells that are loaded.
        std::vector<Vec> points;
        std::vector<std::array<std::uint16_t, 3>> triangles;
        std::vector<std::uint32_t> starts;
        const float west = float(x) * kCell, south = float(y) * kCell, side = float(cells) * kCell;
        const int parts = cells == 4 ? 4 : 1;
        for (int column = 0; column < parts; ++column) {
            for (int row = 0; row < parts; ++row) {
                starts.push_back(std::uint32_t(triangles.size()));
                const float part = side / float(parts), left = west + float(column) * part, below = south + float(row) * part;
                for (const auto& shape : water) {
                    auto cut = Cut(shape, 0, left, true);
                    cut = Cut(cut, 0, left + part, false);
                    cut = Cut(cut, 1, below, true);
                    cut = Cut(cut, 1, below + part, false);
                    if (cut.size() < 3 || points.size() + cut.size() > 0xFFFF) continue;
                    const auto first = std::uint16_t(points.size());
                    for (const auto& p : cut) points.push_back({ p[0] - west, p[1] - south, p[2] });
                    for (std::size_t i = 1; i + 1 < cut.size(); ++i) triangles.push_back({ first, std::uint16_t(first + i), std::uint16_t(first + i + 1) });
                }
            }
        }
        starts.push_back(std::uint32_t(triangles.size()));
        if (triangles.empty()) return btr;

        const auto read = DecodeFallout4NifBlockDirectory(std::as_bytes(std::span(btr)));
        if (!read) throw std::runtime_error(read.error);
        const auto& directory = read.directory;
        const auto bytes = [&](std::size_t i) {
            const auto block = directory.Block(i);
            return std::string(reinterpret_cast<const char*>(block->bytes.data()), block->bytes.size());
        };
        const auto number = [](const std::string& from, std::size_t at) {
            if (at > from.size() || from.size() - at < 4) throw std::runtime_error("not a file of distant land");
            std::uint32_t value;
            std::memcpy(&value, from.data() + at, sizeof value);
            return value;
        };
        const auto set = [](std::string& to, std::size_t at, auto value) { std::memcpy(to.data() + at, &value, sizeof value); };

        NifFile file;
        for (const auto& text : directory.Strings()) file.Keep(text);
        const auto name = file.Text("WATER"), nothing = file.Text("");
        const auto count = std::uint32_t(directory.Blocks().size());
        std::vector<std::string> blocks;
        for (std::size_t i = 0; i < count; ++i) blocks.push_back(bytes(i));
        // Only one node of a tile is water for the game, and any other is white: all water is in it.
        std::uint32_t node = 0;
        for (std::uint32_t i = 1; i < count && node == 0; ++i) {
            if (directory.Block(i)->type == "BSMultiBoundNode" && number(blocks[i], 0) == name) node = i;
        }
        const bool wet = node != 0;
        const auto shape = wet ? count : count + 1;
        // Its last child, before its box.
        const auto adopt = [&](std::string& parent, std::uint32_t child) {
            const auto children = 4 + 4 + 4 * std::size_t(number(parent, 4)) + 4 + 4 + 52 + 4;
            const auto had = number(parent, children);
            if (parent.size() != children + 4 + 4 * std::size_t(had) + 8) throw std::runtime_error("not a file of distant land");
            set(parent, children, had + 1);
            std::string link;
            Put(link, child);
            parent.insert(children + 4 + 4 * std::size_t(had), link);
        };
        if (directory.Block(0)->type != "BSMultiBoundNode") throw std::runtime_error("not a file of distant land");
        adopt(blocks[node], wet ? shape : count);

        Vec low = points[0], high = low;
        for (const auto& p : points) for (std::size_t c = 0; c < 3; ++c) low[c] = std::min(low[c], p[c]), high[c] = std::max(high[c], p[c]);
        // The boxes around it all grow.
        const auto grow = [&](const std::string& parent) {
            const auto bound = number(parent, parent.size() - 8);
            const auto box = bound < count ? number(blocks[bound], 0) : count;
            if (box >= count || blocks[box].size() != 24) throw std::runtime_error("not a file of distant land");
            for (std::size_t c = 0; c < 3; ++c) {
                float middle, half;
                std::memcpy(&middle, blocks[box].data() + c * 4, 4);
                std::memcpy(&half, blocks[box].data() + 12 + c * 4, 4);
                const float bottom = std::min(middle - half, low[c]), top = std::max(middle + half, high[c]);
                set(blocks[box], c * 4, (bottom + top) / 2);
                set(blocks[box], 12 + c * 4, (top - bottom) / 2);
            }
        };
        grow(blocks[0]);
        if (wet) grow(blocks[node]);
        for (std::size_t i = 0; i < count; ++i) file.Add(std::string(directory.Block(i)->type).c_str(), std::move(blocks[i]));
        if (!wet) {
            auto holder = Placed(name, {}, {}, 1);
            for (const std::uint32_t value : { 1u, shape, shape + 2, 1u }) Put(holder, value);
            file.Add("BSMultiBoundNode", std::move(holder));
        }

        const float scale = float(cells);
        auto body = Placed(nothing, {}, {}, scale);
        float radius = 0;
        for (const auto& p : points) {
            float square = 0;
            for (std::size_t c = 0; c < 3; ++c) square += (p[c] - (low[c] + high[c]) / 2) * (p[c] - (low[c] + high[c]) / 2);
            radius = std::max(radius, std::sqrt(square));
        }
        for (std::size_t c = 0; c < 3; ++c) Put(body, (low[c] + high[c]) / 2 / scale);
        Put(body, radius / scale);
        for (const std::uint32_t value : { kNone, shape + 1, kNone }) Put(body, value);
        Put(body, std::uint64_t(0x100000000002));  // places as half floats, and nothing else
        Put(body, std::uint32_t(triangles.size()));
        Put(body, std::uint16_t(points.size()));
        Put(body, std::uint32_t(points.size() * 8 + triangles.size() * 6));
        for (const auto& p : points) {
            for (const float value : p) Put(body, EncodeBinary16(value / scale));
            Put(body, std::uint16_t(0));
        }
        for (const auto& triangle : triangles) for (const auto point : triangle) Put(body, point);
        if (cells == 4) {
            for (const std::uint32_t value : { std::uint32_t(triangles.size()), 16u, 16u }) Put(body, value);
            for (std::size_t part = 0; part < 16; ++part) {
                const auto size = starts[part + 1] - starts[part];
                for (const std::uint32_t value : { size > 0 ? starts[part] * 3 : 0u, size, kNone, 0u }) Put(body, value);
            }
        }
        file.Add(cells == 4 ? "BSSubIndexTriShape" : "BSTriShape", std::move(body));

        // As in all of the game's 2,172 files with water.
        std::string look;
        for (const std::uint32_t value : { nothing, 0u, kNone, 0x80000000u, 1u }) Put(look, value);
        for (const float value : { 0.0f, 0.0f, 1.0f, 1.0f }) Put(look, value);
        for (const std::uint32_t value : { 0u, 0xFF03u, 0u, 0u, 0u, 0u }) Put(look, value);
        for (const float value : { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 100.0f }) Put(look, value);
        for (int i = 0; i < 4; ++i) Put(look, 0u);
        Put(look, 1.0f);
        file.Add("BSEffectShaderProperty", std::move(look));

        if (wet) return file.Bytes();
        std::string bound;
        Put(bound, shape + 3);
        file.Add("BSMultiBound", std::move(bound));
        bound.clear();
        for (std::size_t c = 0; c < 3; ++c) Put(bound, (low[c] + high[c]) / 2);
        for (std::size_t c = 0; c < 3; ++c) Put(bound, (high[c] - low[c]) / 2);
        file.Add("BSMultiBoundAABB", std::move(bound));
        return file.Bytes();
    }
}
