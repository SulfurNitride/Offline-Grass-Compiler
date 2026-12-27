#include "ogc/fallout4/ObjectLod.h"

#include "ogc/grass/Half.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace ogc::fallout4
{
    namespace
    {
        constexpr std::uint32_t kNone = 0xFFFFFFFF;
        constexpr std::uint32_t kSeen = 14;  // the flags all of the game's have

        template <class T>
        void Put(std::string& bytes, T value)
        {
            char raw[sizeof value];
            std::memcpy(raw, &value, sizeof value);
            bytes.append(raw, sizeof value);
        }

        void PutText(std::string& bytes, const std::string& text)
        {
            Put(bytes, std::uint32_t(text.size()));
            bytes += text;
        }

        // Name, extra data, no controller, flags, place, no turn, scale, no collision.
        std::string Placed(std::uint32_t name, const std::vector<std::uint32_t>& extra, const std::array<float, 3>& place, float scale)
        {
            std::string out;
            Put(out, name);
            Put(out, std::uint32_t(extra.size()));
            for (const auto one : extra) Put(out, one);
            Put(out, kNone);
            Put(out, kSeen);
            for (const float value : place) Put(out, value);
            for (int i = 0; i < 9; ++i) Put(out, i % 4 == 0 ? 1.0f : 0.0f);
            Put(out, scale);
            Put(out, kNone);
            return out;
        }

        std::uint8_t Small(float value) { return std::uint8_t(std::clamp((value + 1) * 127.5f + 0.5f, 0.0f, 255.0f)); }

        class File
        {
        public:
            std::uint32_t Text(const std::string& text)
            {
                const auto found = std::find(texts_.begin(), texts_.end(), text);
                if (found != texts_.end()) return std::uint32_t(found - texts_.begin());
                texts_.push_back(text);
                return std::uint32_t(texts_.size() - 1);
            }

            std::uint32_t Next() const { return std::uint32_t(blocks_.size()); }

            void Add(const char* type, std::string bytes)
            {
                auto found = std::find(types_.begin(), types_.end(), type);
                if (found == types_.end()) found = types_.insert(found, type);
                blocks_.push_back({ std::uint16_t(found - types_.begin()), std::move(bytes) });
            }

            std::string Bytes() const
            {
                std::string out = "Gamebryo File Format, Version 20.2.0.7\n";
                Put(out, 0x14020007u);
                out += '\1';
                Put(out, 12u);
                Put(out, std::uint32_t(blocks_.size()));
                Put(out, 130u);
                for (int i = 0; i < 4; ++i) out.append("\1\0", 2);  // author and the like: empty
                Put(out, std::uint16_t(types_.size()));
                for (const auto& type : types_) PutText(out, type);
                for (const auto& [type, bytes] : blocks_) Put(out, type);
                for (const auto& [type, bytes] : blocks_) Put(out, std::uint32_t(bytes.size()));
                std::size_t longest = 0;
                for (const auto& text : texts_) longest = std::max(longest, text.size());
                Put(out, std::uint32_t(texts_.size()));
                Put(out, std::uint32_t(longest));
                for (const auto& text : texts_) PutText(out, text);
                Put(out, 0u);  // groups
                for (const auto& [type, bytes] : blocks_) out += bytes;
                Put(out, 1u);
                Put(out, 0u);
                return out;
            }

        private:
            std::vector<std::string> types_, texts_;
            std::vector<std::pair<std::uint16_t, std::string>> blocks_;
        };
    }

    std::string TileNif(const std::vector<TileShape>& shapes, int level, const std::array<float, 2>& corner)
    {
        File file;
        const auto object = file.Text("obj"), nothing = file.Text("");
        const auto shapeBlocks = [](const TileShape& shape) { return 6u + shape.holes + (shape.toggle != 0); };

        auto root = Placed(object, {}, {}, 1);
        Put(root, std::uint32_t(shapes.size()));
        std::uint32_t next = 1;
        for (const auto& shape : shapes) {
            Put(root, next);
            next += shapeBlocks(shape);
        }
        file.Add("NiNode", std::move(root));

        // The points are half floats: exact near 0. So a shape is around the middle of its tile.
        const float size = float(level), middle = 2048 * size;
        for (const auto& shape : shapes) {
            if (shape.vertices.size() > 0xFFFF || shape.triangles.empty()) throw std::runtime_error("bad shape of a tile");
            std::array<float, 3> low{ 1e30f, 1e30f, 1e30f }, high{ -1e30f, -1e30f, -1e30f };
            for (const auto& vertex : shape.vertices) {
                for (std::size_t i = 0; i < 3; ++i) {
                    low[i] = std::min(low[i], vertex.position[i]);
                    high[i] = std::max(high[i], vertex.position[i]);
                }
            }
            const std::array<float, 3> origin{ corner[0] + middle, corner[1] + middle, 0 };
            const auto node = file.Next();
            const auto mesh = node + 1, shader = mesh + 1, textures = shader + 1;
            const auto alpha = shape.holes ? textures + 1 : kNone;
            const auto toggle = textures + 1 + shape.holes, bound = toggle + (shape.toggle != 0);

            auto holder = Placed(nothing, {}, {}, 1);
            Put(holder, 1u);
            Put(holder, mesh);
            Put(holder, bound);
            Put(holder, 1u);
            file.Add("BSMultiBoundNode", std::move(holder));

            const auto name = shape.holes ? file.Text("obj-at") : object;
            auto body = Placed(name, shape.toggle ? std::vector<std::uint32_t>{ toggle } : std::vector<std::uint32_t>{}, origin, size);
            float radius = 0;
            std::array<float, 3> center{};
            for (std::size_t i = 0; i < 3; ++i) center[i] = (low[i] + high[i]) / 2 - (i < 2 ? middle : 0);
            for (const auto& vertex : shape.vertices) {
                float square = 0;
                for (std::size_t i = 0; i < 3; ++i) {
                    const float way = vertex.position[i] - (i < 2 ? middle : 0) - center[i];
                    square += way * way;
                }
                radius = std::max(radius, std::sqrt(square));
            }
            for (const float value : center) Put(body, value / size);
            Put(body, radius / size);
            Put(body, kNone);  // skin
            Put(body, shader);
            Put(body, alpha);
            const std::uint32_t stride = shape.colored ? 24 : 20;
            const std::uint64_t layout = std::uint64_t(shape.colored ? 0x3b : 0x1b) << 44 | std::uint64_t(shape.colored ? 5 : 0) << 24 |
                std::uint64_t(0x430200) | stride / 4;
            Put(body, layout);
            Put(body, std::uint32_t(shape.triangles.size()));
            Put(body, std::uint16_t(shape.vertices.size()));
            Put(body, std::uint32_t(shape.vertices.size() * stride + shape.triangles.size() * 6));
            for (const auto& vertex : shape.vertices) {
                const auto across = [&](std::size_t i) { return vertex.bitangent[i]; };
                for (std::size_t i = 0; i < 3; ++i) Put(body, EncodeBinary16((vertex.position[i] - (i < 2 ? middle : 0)) / size));
                Put(body, EncodeBinary16(across(0)));
                for (const float value : vertex.uv) Put(body, EncodeBinary16(value));
                for (const float value : vertex.normal) Put(body, Small(value));
                Put(body, Small(across(1)));
                for (const float value : vertex.tangent) Put(body, Small(value));
                Put(body, Small(across(2)));
                if (!shape.colored) continue;
                for (const float value : vertex.color) Put(body, std::uint8_t(std::clamp(value + 0.5f, 0.0f, 255.0f)));
                Put(body, std::uint8_t(255));
            }
            for (const auto& triangle : shape.triangles) for (const auto point : triangle) Put(body, point);
            const auto parts = level == 4 ? 16u : 1u;
            Put(body, std::uint32_t(shape.triangles.size()));
            Put(body, parts);
            Put(body, parts);
            for (std::size_t part = 0; part < parts; ++part) {
                const auto first = parts == 1 ? 0 : shape.cells[part];
                const auto last = parts == 1 ? std::uint32_t(shape.triangles.size()) : shape.cells[part + 1];
                Put(body, last > first ? first * 3 : 0u);
                Put(body, last - first);
                Put(body, kNone);
                Put(body, 0u);
            }
            file.Add("BSSubIndexTriShape", std::move(body));

            std::string look;
            Put(look, 0u);  // a plain surface
            Put(look, nothing);
            Put(look, 0u);
            Put(look, kNone);
            Put(look, 0x80400001u);
            Put(look, 0x5u | (shape.bothSides ? 0x10u : 0u) | (shape.colored ? 0x20u : 0u));
            for (const float value : { 0.0f, 0.0f, 1.0f, 1.0f }) Put(look, value);
            Put(look, textures);
            for (const float value : shape.light) Put(look, value);
            Put(look, 1.0f);
            Put(look, nothing);  // its material
            Put(look, 3u);  // the texture repeats both ways
            for (const float value : { 1.0f, 0.0f }) Put(look, value);
            for (int i = 0; i < 5; ++i) Put(look, 1.0f);
            Put(look, 0.0f);
            Put(look, 0x7F7FFFFFu);
            Put(look, 0.0f);
            Put(look, 1.0f);
            Put(look, 5.0f);
            while (look.size() < 140) Put(look, -1.0f);
            file.Add("BSLightingShaderProperty", std::move(look));

            std::string list;
            Put(list, 10u);
            for (int i = 0; i < 10; ++i) PutText(list, i == 0 ? shape.textures[0] : i == 1 ? shape.textures[1] : i == 7 ? shape.textures[2] : "");
            file.Add("BSShaderTextureSet", std::move(list));

            if (shape.holes) {
                std::string see;
                Put(see, nothing);
                Put(see, 0u);
                Put(see, kNone);
                Put(see, std::uint16_t(0x12EC));
                Put(see, std::uint8_t(128));
                file.Add("NiAlphaProperty", std::move(see));
            }
            if (shape.toggle) {
                std::string number;
                Put(number, file.Text("ToggleRefID"));
                Put(number, shape.toggle);
                file.Add("NiIntegerExtraData", std::move(number));
            }
            std::string box;
            Put(box, bound + 1);
            file.Add("BSMultiBound", std::move(box));
            box.clear();
            for (std::size_t i = 0; i < 3; ++i) Put(box, (low[i] + high[i]) / 2 + (i < 2 ? corner[i] : 0));
            for (std::size_t i = 0; i < 3; ++i) Put(box, (high[i] - low[i]) / 2);
            file.Add("BSMultiBoundAABB", std::move(box));
        }
        return file.Bytes();
    }
}
