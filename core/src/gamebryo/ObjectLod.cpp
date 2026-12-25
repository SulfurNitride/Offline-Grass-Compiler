#include "ogc/gamebryo/ObjectLod.h"

#include "ogc/collision/NgioCollisionWorld.h"
#include "ogc/gamebryo/Objects.h"
#include "ogc/nif/NifBlockDirectory.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <numeric>
#include <optional>
#include <set>
#include <stdexcept>
#include <tuple>
#include <unordered_set>

namespace ogc::gamebryo
{
    namespace
    {
        constexpr float kCell = 4096.0f;
        constexpr float kSmallest = 1000.0f;   // units across; smaller objects are left out
        constexpr float kCitySmallest = 300.0f;  // the same inside cities: pavements
        constexpr float kOwnMesh = 4000.0f;    // from here on an object keeps its textures
        constexpr float kError = 14.0f;        // units off the real shape. The nearest is 10,000 away
        constexpr float kGrain = 1024.0f;      // units along the grain's texture
        constexpr int kGrainSide = 256;
        constexpr float kParts = 67.0f;        // or this part of the object, if more
        constexpr float kFineError = 7.0f;     // the same for what is not a rock: roofs and
        constexpr float kFineParts = 160.0f;   // towers lose their shape sooner
        constexpr float kCityError = 5.0f, kCityParts = 320.0f;
        constexpr float kLift = 24.0f;  // for pavements: from afar they flicker with the land
        constexpr float kBuried = 32.0f;       // so far below the land nothing shows
        constexpr float kTreeSize = 400.0f;    // the game leaves out shrubs, up to 350
        constexpr char kMark[] = "Offline Grass Compiler";
        constexpr char kPlain[] = "textures\\landscapelod\\objects.dds";

        constexpr std::uint32_t Tag(const char (&text)[5])
        {
            return std::uint32_t(std::uint8_t(text[0])) | std::uint32_t(std::uint8_t(text[1])) << 8 |
                std::uint32_t(std::uint8_t(text[2])) << 16 | std::uint32_t(std::uint8_t(text[3])) << 24;
        }

        // The fields of one block. The directory has measured it already.
        class Reader
        {
        public:
            Reader(const ogc::NifBlockView& block, std::uint32_t version) :
                bytes_(block.bytes), version_(version) {}

            bool Old() const { return version_ < 0x0A010000u; }
            std::uint32_t Version() const { return version_; }

            void Skip(std::size_t size)
            {
                if (size > bytes_.size() - at_) throw std::runtime_error("a block is too short");
                at_ += size;
            }
            template <class T>
            T Read()
            {
                T value;
                const auto from = at_;
                Skip(sizeof value);
                std::memcpy(&value, bytes_.data() + from, sizeof value);
                return value;
            }
            std::string Text()
            {
                const std::size_t size = Read<std::uint32_t>(), from = at_;
                Skip(size);
                return std::string(reinterpret_cast<const char*>(bytes_.data() + from), size);
            }
            std::vector<std::uint32_t> References()
            {
                const std::size_t count = Read<std::uint32_t>();
                if (count > bytes_.size() / 4) throw std::runtime_error("a block is too short");
                std::vector<std::uint32_t> list(count);
                for (auto& item : list) item = Read<std::uint32_t>();
                return list;
            }
            // Since 20.1 names are in the header, and Fallout's flags have 32 bits.
            bool Fallout() const { return version_ >= 0x14010003u; }
            void Named()
            {
                if (Fallout()) Skip(4);
                else Text();
                References();
                Skip(4);
            }

        private:
            std::span<const std::byte> bytes_;
            std::size_t at_{};
            std::uint32_t version_;
        };

        struct Transform
        {
            std::array<std::array<float, 3>, 3> rotation{ { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };
            std::array<float, 3> translation{};
            float scale{ 1 };

            std::array<float, 3> operator()(const std::array<float, 3>& point) const
            {
                std::array<float, 3> out{};
                for (std::size_t i = 0; i < 3; ++i) {
                    out[i] = (rotation[i][0] * point[0] + rotation[i][1] * point[1] + rotation[i][2] * point[2]) *
                        scale + translation[i];
                }
                return out;
            }
            Transform operator*(const Transform& child) const
            {
                Transform out;
                for (std::size_t i = 0; i < 3; ++i) {
                    for (std::size_t j = 0; j < 3; ++j) {
                        out.rotation[i][j] = rotation[i][0] * child.rotation[0][j] +
                            rotation[i][1] * child.rotation[1][j] + rotation[i][2] * child.rotation[2][j];
                    }
                }
                out.translation = (*this)(child.translation);
                out.scale = scale * child.scale;
                return out;
            }
        };

        class ShapeReader
        {
        public:
            ShapeReader(const ogc::NifBlockDirectory& directory, bool asPlaced) : directory_(directory), asPlaced_(asPlaced) {}

            std::vector<ModelShape> Read()
            {
                for (const auto root : directory_.RootIndices()) Object(root, {}, {}, 0);
                return std::move(shapes_);
            }

        private:
            void Object(std::uint32_t index, const Transform& parent, std::vector<std::uint32_t> properties, int depth)
            {
                const auto block = directory_.Block(index);
                if (!block || depth > 32) return;
                const bool node = block->type.ends_with("Node");
                if (!node && block->type != "NiTriShape" && block->type != "NiTriStrips" &&
                    block->type != "BSSegmentedTriShape") return;
                Reader in(*block, directory_.FileVersion());
                in.Named();
                if (in.Read<std::uint16_t>() & 1) return;  // hidden
                if (in.Fallout()) in.Skip(2);
                Transform own;
                for (auto& value : own.translation) value = in.Read<float>();
                for (auto& row : own.rotation) {
                    for (auto& value : row) value = in.Read<float>();
                }
                own.scale = in.Read<float>();
                if (depth == 0 && asPlaced_) own = {};
                // The nearest property of a kind counts: later ones win.
                for (const auto property : in.References()) properties.push_back(property);
                in.Skip(4);
                const auto place = parent * own;
                if (node) {
                    const auto children = in.References();
                    for (const auto child : children) {
                        Object(child, place, properties, depth + 1);
                        if (block->type == "NiSwitchNode" || block->type == "NiLODNode") break;
                    }
                    return;
                }
                const auto data = directory_.Block(in.Read<std::uint32_t>());
                if (!data) return;
                ModelShape shape;
                Geometry(*data, shape);
                auto turn = place;
                turn.translation = {};
                turn.scale = 1;
                for (auto& vertex : shape.vertices) {
                    vertex.position = place(vertex.position);
                    vertex.normal = turn(vertex.normal);
                    vertex.tangent = turn(vertex.tangent);
                    vertex.bitangent = turn(vertex.bitangent);
                }
                for (const auto property : properties) Property(property, shape);
                if (!shape.triangles.empty()) shapes_.push_back(std::move(shape));
            }

            void Property(std::uint32_t index, ModelShape& shape) const
            {
                const auto block = directory_.Block(index);
                if (!block) return;
                Reader in(*block, directory_.FileVersion());
                if (block->type == "NiAlphaProperty") {
                    in.Named();
                    const auto flags = in.Read<std::uint16_t>();
                    shape.alpha = true;
                    shape.blended = (flags & 1) != 0;
                    shape.tested = (flags & 0x200) != 0;
                } else if (block->type == "NiStencilProperty" && in.Fallout()) {
                    in.Named();
                    const auto draw = in.Read<std::uint16_t>() >> 10 & 3;
                    shape.bothSides = draw == 0 || draw == 3;
                } else if (block->type == "BSShaderPPLightingProperty") {
                    in.Named();
                    in.Skip(2 + 4);
                    const auto shader = in.Read<std::uint32_t>();
                    shape.decal = (shader & 0x0C000000u) != 0;
                    shape.shiny = (shader & 1u) != 0;
                    in.Skip(4 + 4 + 4);
                    const auto set = directory_.Block(in.Read<std::uint32_t>());
                    if (!set || set->type != "BSShaderTextureSet") return;
                    Reader textures(*set, directory_.FileVersion());
                    const auto count = textures.Read<std::uint32_t>();
                    // Some begin with Data, which is not part of the path.
                    const auto path = [&] {
                        auto text = textures.Text();
                        constexpr std::string_view data = "data\\";
                        const bool there = text.size() > data.size() && std::equal(data.begin(), data.end(), text.begin(),
                            [](char want, char c) { return want == (c == '/' ? '\\' : c >= 'A' && c <= 'Z' ? char(c + 32) : c); });
                        return there ? text.substr(data.size()) : text;
                    };
                    if (count > 0) shape.texture = path();
                    if (count > 1) shape.normals = path();
                    if (count > 2) shape.glow = path();
                } else if (block->type == "NiMaterialProperty" && in.Fallout()) {
                    in.Named();
                    in.Skip(12);
                    for (auto& value : shape.glows) value = in.Read<float>();
                    in.Skip(8);
                    const float times = in.Read<float>();
                    for (auto& value : shape.glows) value = std::isfinite(value * times) ? std::max(value * times, 0.0f) : 0.0f;
                } else if (block->type == "NiTexturingProperty") {
                    in.Named();
                    in.Skip(in.Old() ? 6 : 4);
                    if (in.Read<std::uint32_t>() == 0 || in.Read<std::uint8_t>() == 0) return;
                    const auto source = directory_.Block(in.Read<std::uint32_t>());
                    if (!source || source->type != "NiSourceTexture") return;
                    Reader texture(*source, directory_.FileVersion());
                    texture.Named();
                    const bool external = texture.Read<std::uint8_t>() != 0;
                    if (external) shape.texture = texture.Text();
                }
            }

            void Geometry(const ogc::NifBlockView& block, ModelShape& shape) const
            {
                const bool strips = block.type == "NiTriStripsData";
                if (!strips && block.type != "NiTriShapeData") return;
                Reader in(block, directory_.FileVersion());
                if (in.Version() >= 0x0A010072u) in.Skip(4);
                const std::size_t count = in.Read<std::uint16_t>();
                if (!in.Old()) in.Skip(2);
                shape.vertices.resize(count);
                if (in.Read<std::uint8_t>() == 0) return;
                for (auto& vertex : shape.vertices) {
                    for (auto& value : vertex.position) value = in.Read<float>();
                }
                const auto flags = in.Read<std::uint16_t>();
                if (in.Read<std::uint8_t>()) {
                    const auto read = [&](auto field) {
                        for (auto& vertex : shape.vertices) {
                            for (auto& value : vertex.*field) value = in.Read<float>();
                        }
                    };
                    read(&ShapeVertex::normal);
                    if (!in.Old() && (flags & 0x1000u)) {
                        read(&ShapeVertex::tangent);
                        read(&ShapeVertex::bitangent);
                    }
                }
                in.Skip(16);
                if (in.Read<std::uint8_t>()) {
                    for (auto& vertex : shape.vertices) {
                        for (auto& value : vertex.color) value = std::clamp(in.Read<float>(), 0.0f, 1.0f) * 255;
                        in.Skip(4);
                    }
                }
                for (unsigned set = 0; set < (flags & (in.Fallout() ? 1u : 63u)); ++set) {
                    for (auto& vertex : shape.vertices) {
                        const std::array<float, 2> uv{ in.Read<float>(), in.Read<float>() };
                        if (set == 0) vertex.uv = uv;
                    }
                }
                in.Skip(2);
                if (in.Version() >= 0x14000004u) in.Skip(4);
                const auto add = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
                    if (a >= count || b >= count || c >= count) throw std::runtime_error("a triangle has no vertex");
                    if (a != b && b != c && a != c) shape.triangles.push_back({ a, b, c });
                };
                const std::size_t triangles = in.Read<std::uint16_t>();
                if (strips) {
                    std::vector<std::uint16_t> lengths(in.Read<std::uint16_t>());
                    for (auto& length : lengths) length = in.Read<std::uint16_t>();
                    if (!in.Old() && in.Read<std::uint8_t>() == 0) return;
                    for (const auto length : lengths) {
                        std::uint32_t a = 0, b = 0;
                        for (int i = 0; i < length; ++i) {
                            const std::uint32_t c = in.Read<std::uint16_t>();
                            if (i >= 2) i % 2 == 0 ? add(a, b, c) : add(b, a, c);
                            a = b;
                            b = c;
                        }
                    }
                } else {
                    in.Skip(4);
                    if (!in.Old() && in.Read<std::uint8_t>() == 0) return;
                    for (std::size_t i = 0; i < triangles; ++i) {
                        const std::uint32_t a = in.Read<std::uint16_t>(), b = in.Read<std::uint16_t>();
                        add(a, b, in.Read<std::uint16_t>());
                    }
                }
            }

            const ogc::NifBlockDirectory& directory_;
            bool asPlaced_;
            std::vector<ModelShape> shapes_;
        };

        // A texture as a few big pixels, each without its transparent parts.
        struct SmallPicture
        {
            static constexpr int kSide = 16;
            std::array<Color, kSide * kSide> pixels{};
            float solid{};
        };

        SmallPicture Shrink(const Picture& picture)
        {
            SmallPicture small;
            constexpr auto side = SmallPicture::kSide;
            std::array<std::array<double, 4>, side * side> sums{};
            std::array<double, 4> all{};
            for (int y = 0; y < picture.height; ++y) {
                for (int x = 0; x < picture.width; ++x) {
                    const auto* pixel = &picture.pixels[(std::size_t(y) * std::size_t(picture.width) + std::size_t(x)) * 4];
                    auto& sum = sums[std::size_t(y * side / picture.height * side + x * side / picture.width)];
                    for (std::size_t c = 0; c < 3; ++c) {
                        sum[c] += double(pixel[c]) * pixel[3];
                        all[c] += double(pixel[c]) * pixel[3];
                    }
                    sum[3] += pixel[3];
                    all[3] += pixel[3];
                }
            }
            for (std::size_t i = 0; i < sums.size(); ++i) {
                const auto& sum = sums[i][3] > 0 ? sums[i] : all;
                for (std::size_t c = 0; c < 3; ++c) small.pixels[i][c] = sum[3] > 0 ? float(sum[c] / sum[3]) : 128.0f;
            }
            small.solid = float(all[3] / (255.0 * picture.width * picture.height));
            return small;
        }

        void Paint(ModelShape& shape, const SmallPicture& picture)
        {
            constexpr auto side = SmallPicture::kSide;
            const auto pixel = [](float value) {
                if (!std::isfinite(value)) return 0;
                return std::min(int((value - std::floor(value)) * float(side)), side - 1);
            };
            for (auto& vertex : shape.vertices) {
                const auto& color = picture.pixels[std::size_t(pixel(vertex.uv[1]) * side + pixel(vertex.uv[0]))];
                for (std::size_t c = 0; c < 3; ++c) vertex.color[c] *= color[c] / 255;
            }
        }

        std::array<float, 3> Cross(const std::array<float, 3>& a, const std::array<float, 3>& b, const std::array<float, 3>& c)
        {
            const std::array<float, 3> u{ b[0] - a[0], b[1] - a[1], b[2] - a[2] }, v{ c[0] - a[0], c[1] - a[1], c[2] - a[2] };
            return { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
        }

        std::string FarPath(const std::string& model)
        {
            return model.substr(0, model.rfind('.')) + "_far.nif";
        }

        void Write(const std::filesystem::path& path, const void* bytes, std::size_t size)
        {
            std::ofstream out(path, std::ios::binary);
            out.write(static_cast<const char*>(bytes), std::streamsize(size));
            if (!out.flush()) throw std::runtime_error("cannot write " + path.string());
        }

        std::filesystem::path MeshFile(const std::filesystem::path& data, std::string model)
        {
            std::replace(model.begin(), model.end(), '\\', '/');
            while (model.starts_with('/')) model.erase(0, 1);
            const auto file = data / "Meshes" / model;
            std::filesystem::create_directories(file.parent_path());
            return file;
        }

        struct Bytes
        {
            std::string data;

            template <class T>
            void Add(T value)
            {
                data.append(reinterpret_cast<const char*>(&value), sizeof value);
            }
            void Text(std::string_view text)
            {
                Add(std::uint32_t(text.size()));
                data += text;
            }
        };

        // An entry of a list, with the parts of a unit the game's own lists have.
        struct Entry
        {
            std::array<float, 3> position{}, angles{};
            float scale{};
        };
        using CellList = std::map<std::uint32_t, std::vector<Entry>>;

        // Of a city: not triggers, effects or what only the editor shows.
        bool IsOfCity(const Object& object)
        {
            const auto& model = object.model;
            return (object.baseType == Tag("STAT") || object.baseType == Tag("DOOR") || object.baseType == Tag("ACTI") ||
                       object.baseType == Tag("SCOL")) &&
                model.ends_with(".nif") && !model.starts_with("effects\\") && model.find("\\triggers\\") == model.npos &&
                model.find("marker") == model.npos;
        }

        // The boxes of kBox units that surfaces go through.
        class Boxes
        {
        public:
            template <class Use>
            static void Each(const std::vector<ModelShape>& shapes, const Object& object, const Use& use)
            {
                const Transform place{ ogc::NgioReferenceRotation(object.angles), object.position, object.scale };
                for (const auto& shape : shapes) {
                    std::vector<std::array<float, 3>> points;
                    for (const auto& vertex : shape.vertices) {
                        auto& point = points.emplace_back(place(vertex.position));
                        for (std::size_t i = 0; i < 3; ++i) {
                            if (object.squeeze[i] != 1) point[i] = object.position[i] + (point[i] - object.position[i]) * object.squeeze[i];
                        }
                    }
                    for (const auto& t : shape.triangles) {
                        const auto &a = points[t[0]], &b = points[t[1]], &c = points[t[2]];
                        float longest = 0;
                        for (std::size_t i = 0; i < 3; ++i) {
                            longest = std::max({ longest, std::abs(b[i] - a[i]), std::abs(c[i] - a[i]), std::abs(c[i] - b[i]) });
                        }
                        const int steps = std::clamp(int(std::ceil(longest / (kBox / 2))), 1, 256);
                        for (int u = 0; u <= steps; ++u) {
                            for (int v = 0; v <= steps - u; ++v) {
                                std::array<int, 3> box{};
                                for (std::size_t i = 0; i < 3; ++i) {
                                    box[i] = int(std::floor((a[i] + (b[i] - a[i]) * float(u) / float(steps) +
                                        (c[i] - a[i]) * float(v) / float(steps)) / kBox));
                                }
                                use(box);
                            }
                        }
                    }
                }
            }
            void Add(const std::vector<ModelShape>& shapes, const Object& object)
            {
                Each(shapes, object, [&](const std::array<int, 3>& box) { boxes_.insert(box); });
            }
            // Whether other surfaces are at, or right beside, most of its own. `above`: beside
            // counts only above and below, for pavements that lie next to each other.
            [[nodiscard]] bool Cover(const std::vector<ModelShape>& shapes, const Object& object, bool above = false) const
            {
                std::unordered_set<std::array<int, 3>, Hash> own;
                Each(shapes, object, [&](const std::array<int, 3>& box) { own.insert(box); });
                std::size_t covered = 0;
                for (const auto& box : own) {
                    bool near = false;
                    for (int i = above ? 4 : 0; i < 27 && !near; i += above ? 9 : 1) {
                        near = boxes_.contains({ box[0] + i % 3 - 1, box[1] + i / 3 % 3 - 1, box[2] + i / 9 - 1 });
                    }
                    covered += near;
                }
                return covered * 10 >= own.size() * 7;
            }

        private:
            static constexpr float kBox = 64;
            struct Hash
            {
                std::size_t operator()(const std::array<int, 3>& box) const
                {
                    return std::size_t(std::uint32_t(box[0]) * 73856093u ^ std::uint32_t(box[1]) * 19349663u ^ std::uint32_t(box[2]) * 83492791u);
                }
            };
            std::unordered_set<std::array<int, 3>, Hash> boxes_;
        };

        // What to show from afar: the objects of a worldspace and those of its
        // cities (true), without what would be there twice. `sizeOf` is 0 for what is
        // not shown.
        template <class Shapes, class Shown, class Smallest>
        std::vector<std::pair<const Object*, bool>> WithCities(const World& world, const Shapes& shapesOf, const Shown& sizeOf,
            const Smallest& smallest, bool cityWins)
        {
            const auto tree = [](const Object& object) { return object.baseType == Tag("TREE"); };
            // Several versions of a city, for a quest: the first.
            using Place = std::tuple<std::string, int, int, int>;
            std::vector<std::set<Place>> seen;
            std::vector<const Object*> city;
            std::set<std::string> cityModels;
            for (const auto& [id, objects] : world.cities) {
                std::set<Place> places;
                std::vector<const Object*> own;
                for (const auto& object : objects) {
                    if (!tree(object) && !IsOfCity(object)) continue;
                    own.push_back(&object);
                    const auto* shapes = shapesOf(object);
                    if (!shapes || SizeOf(*shapes) * object.scale < smallest(object)) continue;
                    const auto near = [&](std::size_t i) { return int(std::floor(object.position[i] / 16)); };
                    places.emplace(object.model, near(0), near(1), near(2));
                }
                const bool version = std::any_of(seen.begin(), seen.end(), [&](const std::set<Place>& other) {
                    std::size_t both = 0;
                    for (const auto& place : places) both += other.contains(place);
                    return both > 0 && both * 4 >= std::min(places.size(), other.size());
                });
                seen.push_back(std::move(places));
                if (version) continue;
                for (const auto* object : own) {
                    city.push_back(object);
                    cityModels.insert(object->model);
                }
            }
            // Big first: a wall covers its parts.
            std::vector<float> sizes;
            for (const auto* object : city) {
                const auto* shapes = shapesOf(*object);
                sizes.push_back(shapes ? SizeOf(*shapes) * object->scale : 0);
            }
            std::vector<std::size_t> order(city.size());
            std::iota(order.begin(), order.end(), std::size_t(0));
            std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return sizes[a] > sizes[b]; });

            constexpr float kTile = 4096;
            const auto tile = [&](float value) { return int(std::floor(value / kTile)); };
            std::map<std::pair<int, int>, std::vector<std::size_t>> at;
            for (std::size_t i = 0; i < city.size(); ++i) {
                if (sizes[i] >= smallest(*city[i])) at[{ tile(city[i]->position[0]), tile(city[i]->position[1]) }].push_back(i);
            }
            std::vector<std::pair<const Object*, bool>> shown;
            Boxes boxes;
            std::set<std::size_t> twice;
            for (const auto& object : world.objects) {
                const float size = tree(object) ? 0 : sizeOf(object);
                bool replaced = false, near = false;
                if (size > 0) {
                    for (int i = 0; i < 25; ++i) {
                        const auto there = at.find({ tile(object.position[0]) + i % 5 - 2, tile(object.position[1]) + i / 5 - 2 });
                        if (there == at.end()) continue;
                        near = true;
                        // The same tower, moved a little. The patch has put its name before some.
                        const auto file = object.model.substr(object.model.find_last_of('\\') + 1);
                        for (const auto k : there->second) {
                            const float x = city[k]->position[0] - object.position[0], y = city[k]->position[1] - object.position[1];
                            if (x * x + y * y < size * size / 4 && std::abs(sizes[k] - size) < size / 20 &&
                                city[k]->model.ends_with(file)) twice.insert(k);
                        }
                        // A plain house in the place of a real one: no city has it itself.
                        if (!cityWins || !object.distant || size >= kOwnMesh || cityModels.contains(object.model)) continue;
                        for (const auto k : there->second) {
                            const float x = city[k]->position[0] - object.position[0], y = city[k]->position[1] - object.position[1];
                            replaced |= x * x + y * y < size * size / 4 && sizes[k] > size / 2 && sizes[k] < size * 2;
                        }
                    }
                }
                if (replaced) continue;
                shown.emplace_back(&object, false);
                if (near) boxes.Add(*shapesOf(object), object);
            }
            for (const auto i : order) {
                const auto& object = *city[i];
                if (!tree(object)) {
                    if (sizes[i] < smallest(object) || twice.contains(i)) continue;
                    const auto& shapes = *shapesOf(object);
                    if (boxes.Cover(shapes, object, !cityWins && IsFlat(shapes))) continue;
                    if (sizes[i] >= kSmallest) boxes.Add(shapes, object);
                }
                shown.emplace_back(&object, true);
            }
            return shown;
        }

        // A list the game has already; nothing when it is damaged.
        std::optional<CellList> ReadList(std::span<const std::byte> bytes)
        {
            std::size_t at = 0;
            const auto read = [&](auto& value) {
                if (bytes.size() - at < sizeof value) return false;
                std::memcpy(&value, bytes.data() + at, sizeof value);
                at += sizeof value;
                return true;
            };
            std::uint32_t bases = 0;
            if (!read(bases)) return std::nullopt;
            CellList list;
            for (std::uint32_t i = 0; i < bases; ++i) {
                std::uint32_t base = 0, count = 0;
                if (!read(base) || !read(count) || count > (bytes.size() - at) / 28) return std::nullopt;
                std::vector<Entry> entries(count);
                for (auto& entry : entries) read(entry.position);
                for (auto& entry : entries) read(entry.angles);
                for (auto& entry : entries) read(entry.scale);
                auto& all = list[base];
                all.insert(all.end(), entries.begin(), entries.end());
            }
            return list;
        }

        float ScaleOf(float scale) { return std::floor(scale * 100 + 0.5f) + 0.97f; }
    }

    bool IsCrossed(const std::vector<ModelShape>& shapes)
    {
        constexpr std::size_t kMost = 16;
        std::size_t triangles = 0;
        std::array<float, 2> first{};
        bool across = false;
        for (const auto& shape : shapes) {
            if (!shape.alpha || (triangles += shape.triangles.size()) > kMost) return false;
            for (const auto& t : shape.triangles) {
                const auto &a = shape.vertices[t[0]].position, &b = shape.vertices[t[1]].position, &c = shape.vertices[t[2]].position;
                std::array<float, 3> way{};
                for (std::size_t i = 0; i < 3; ++i) {
                    const auto j = (i + 1) % 3, k = (i + 2) % 3;
                    way[i] = (b[j] - a[j]) * (c[k] - a[k]) - (b[k] - a[k]) * (c[j] - a[j]);
                }
                const float flat = std::hypot(way[0], way[1]);
                if (flat <= std::abs(way[2]) * 4) return false;
                const std::array<float, 2> now{ way[0] / flat, way[1] / flat };
                if (first == std::array<float, 2>{}) first = now;
                across = across || std::abs(first[0] * now[0] + first[1] * now[1]) < 0.5f;
            }
        }
        return across;
    }

    bool IsFlat(const std::vector<ModelShape>& shapes)
    {
        std::array<float, 3> low, high;
        low.fill(std::numeric_limits<float>::max());
        high.fill(std::numeric_limits<float>::lowest());
        for (const auto& shape : shapes) {
            for (const auto& vertex : shape.vertices) {
                for (std::size_t i = 0; i < 3; ++i) {
                    low[i] = std::min(low[i], vertex.position[i]);
                    high[i] = std::max(high[i], vertex.position[i]);
                }
            }
        }
        return (high[2] - low[2]) * 5 < std::max(high[0] - low[0], high[1] - low[1]);
    }

    float SizeOf(const std::vector<ModelShape>& shapes)
    {
        std::array<float, 3> low{ 1e9f, 1e9f, 1e9f }, high{ -1e9f, -1e9f, -1e9f };
        for (const auto& shape : shapes) {
            for (const auto& triangle : shape.triangles) {
                for (const auto index : triangle) {
                    for (std::size_t i = 0; i < 3; ++i) {
                        low[i] = std::min(low[i], shape.vertices[index].position[i]);
                        high[i] = std::max(high[i], shape.vertices[index].position[i]);
                    }
                }
            }
        }
        if (low[0] > high[0]) return 0;
        float sum = 0;
        for (std::size_t i = 0; i < 3; ++i) sum += (high[i] - low[i]) * (high[i] - low[i]);
        return std::sqrt(sum);
    }

    void DropBuried(ModelShape& shape, const World& world, const std::array<float, 3>& origin, bool anyWater)
    {
        std::vector<char> buried(shape.vertices.size());
        for (std::size_t i = 0; i < buried.size(); ++i) {
            const auto& p = shape.vertices[i].position;
            const float x = (p[0] + origin[0]) / 128, y = (p[1] + origin[1]) / 128;
            const int px = int(std::floor(x)), py = int(std::floor(y));
            const auto cell = [](int point) { return (point >= 0 ? point : point - 31) / 32; };
            const auto land = world.lands.find({ cell(py), cell(px) });
            if (land == world.lands.end()) continue;
            const auto at = std::size_t((py - cell(py) * 32) * 33 + px - cell(px) * 32);
            const auto& heights = land->second.heights;
            const float low = std::min({ heights[at], heights[at + 1], heights[at + 33], heights[at + 34] });
            buried[i] = p[2] + origin[2] < low - kBuried;
            // Nothing under water: it is not seen, but the water reflects it.
            const float water = anyWater ? land->second.water : std::min(land->second.water, 0.0f);
            if (p[2] + origin[2] < water) {
                buried[i] = true;
                shape.vertices[i].position[2] = water - origin[2];
            }
        }
        std::erase_if(shape.triangles, [&](const auto& t) { return buried[t[0]] && buried[t[1]] && buried[t[2]]; });
    }

    void PaintModel(std::vector<ModelShape>& shapes, const std::vector<ogc::AssetSourcePtr>& assets,
        std::map<std::string, std::size_t>& notes)
    {
        std::map<std::string, std::optional<SmallPicture>> pictures;
        std::erase_if(shapes, [&](ModelShape& shape) {
            const auto [found, added] = pictures.try_emplace(shape.texture);
            if (added && !shape.texture.empty()) {
                const auto asset = ogc::ResolveTextureAsset(shape.texture, assets);
                if (const auto picture = asset ? DecodeDds(asset.bytes) : std::nullopt) found->second = Shrink(*picture);
                else ++notes["texture not read: " + shape.texture];
            }
            if (!found->second || ((shape.blended || shape.tested) && found->second->solid < 0.5f)) return true;
            Paint(shape, *found->second);
            return false;
        });
    }

    std::vector<std::pair<const Object*, bool>> ObjectsWithCities(const World& world,
        const std::function<const std::vector<ModelShape>*(const Object&)>& shapesOf,
        const std::function<float(const Object&)>& sizeOf, const std::function<float(const Object&)>& smallest)
    {
        return WithCities(world, shapesOf, sizeOf, smallest, false);
    }

    std::vector<ModelShape> ReadModelShapes(const Game& game, std::span<const std::byte> nif, bool asPlaced)
    {
        const auto blocks = game.blocks(nif);
        if (!blocks) throw std::runtime_error(blocks.error);
        return ShapeReader(blocks.directory, asPlaced).Read();
    }

    FarMesh SimplifyModel(const std::vector<ModelShape>& shapes, float error)
    {
        const auto [positions, originals, indices] = Simplify(shapes, error, 0, true);
        FarMesh mesh;
        const auto sideOf = [](const std::array<float, 3>& face) {
            std::size_t axis = 0;
            for (std::size_t i = 1; i < 3; ++i) {
                if (std::abs(face[i]) > std::abs(face[axis])) axis = i;
            }
            return axis * 2 + (face[axis] < 0);
        };

        // The colour of a point that is left is the mean of what was nearest to it and looked the
        // same way, by area. One point alone can be on a dark spot of its texture.
        struct Mean
        {
            Color sum{};
            float area{};
        };
        std::vector<unsigned> left(indices);
        std::sort(left.begin(), left.end());
        left.erase(std::unique(left.begin(), left.end()), left.end());
        std::vector<std::array<Mean, 6>> colors(positions.size());
        std::map<std::array<float, 3>, unsigned> nearest;
        for (const auto& shape : shapes) {
            for (const auto& triangle : shape.triangles) {
                if (left.empty()) break;
                const auto face = Cross(shape.vertices[triangle[0]].position, shape.vertices[triangle[1]].position, shape.vertices[triangle[2]].position);
                const float area = std::sqrt(face[0] * face[0] + face[1] * face[1] + face[2] * face[2]);
                if (!(area > 0) || !std::isfinite(area)) continue;
                for (const auto index : triangle) {
                    const auto& vertex = shape.vertices[index];
                    const auto [found, added] = nearest.try_emplace(vertex.position, left[0]);
                    if (added) {
                        float best = std::numeric_limits<float>::max();
                        for (const auto other : left) {
                            float far = 0;
                            for (std::size_t i = 0; i < 3; ++i) far += (positions[other][i] - vertex.position[i]) * (positions[other][i] - vertex.position[i]);
                            if (far < best) {
                                best = far;
                                found->second = other;
                            }
                        }
                    }
                    auto& mean = colors[found->second][sideOf(face)];
                    for (std::size_t i = 0; i < 3; ++i) mean.sum[i] += vertex.color[i] * area;
                    mean.area += area;
                }
            }
        }

        // A corner for each point of the model and way to look, as the grain needs it.
        std::map<std::tuple<unsigned, const ShapeVertex*, std::size_t>, std::uint32_t> corners;
        std::set<std::array<std::uint32_t, 3>> seen;
        for (std::size_t t = 0; t < indices.size(); t += 3) {
            const auto face = Cross(positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]]);
            const auto side = sideOf(face), axis = side / 2;
            std::array<std::uint32_t, 3> corner{};
            for (std::size_t k = 0; k < 3; ++k) {
                const auto index = indices[t + k];
                // Of the points the model has here, the one that looks most as the triangle does.
                const ShapeVertex* original = nullptr;
                float most = 0;
                for (const auto* vertex : originals[index]) {
                    const auto& n = vertex->normal;
                    const float value = n[0] * face[0] + n[1] * face[1] + n[2] * face[2];
                    if (!original || value > most) {
                        original = vertex;
                        most = value;
                    }
                }
                const auto [found, added] = corners.try_emplace({ index, original, side }, std::uint32_t(mesh.vertices.size()));
                if (added) {
                    const auto& p = positions[index];
                    const std::size_t u = axis == 0 ? 1 : 0, v = axis == 2 ? 1 : 2;
                    auto color = original->color;
                    const auto& mean = colors[index][side];
                    for (std::size_t i = 0; i < 3 && mean.area > 0; ++i) color[i] = mean.sum[i] / mean.area;
                    mesh.vertices.push_back({ p, {}, color, { p[u] / kGrain, p[v] / kGrain } });
                }
                corner[k] = found->second;
                auto& normal = mesh.vertices[corner[k]].normal;
                if (most > 0) {
                    normal = original->normal;
                } else {  // the model has none that fits
                    for (std::size_t i = 0; i < 3; ++i) normal[i] += face[i];
                }
            }
            auto key = corner;
            std::rotate(key.begin(), std::min_element(key.begin(), key.end()), key.end());
            if (!seen.insert(key).second) continue;
            if (mesh.vertices.size() > 65535) throw std::runtime_error("too many vertices");
            mesh.triangles.push_back({ std::uint16_t(corner[0]), std::uint16_t(corner[1]), std::uint16_t(corner[2]) });
        }
        for (auto& vertex : mesh.vertices) {
            auto& n = vertex.normal;
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            for (std::size_t i = 0; i < 3; ++i) n[i] = length > 0 ? n[i] / length : (i == 2 ? 1.0f : 0.0f);
        }
        return mesh;
    }

    std::string FarNif(const FarMesh& mesh)
    {
        Bytes nif;
        nif.data = "Gamebryo File Format, Version 20.0.0.5\n";
        nif.Add(std::uint32_t(0x14000005));
        nif.Add(std::uint8_t(1));
        nif.Add(std::uint32_t(11));
        constexpr const char* types[] = { "NiNode", "NiTriShape", "NiBinaryExtraData", "NiMaterialProperty",
            "NiVertexColorProperty", "NiTexturingProperty", "NiSourceTexture", "NiTriShapeData" };
        nif.Add(std::uint32_t(std::size(types)));
        nif.Add(std::uint32_t(11));
        nif.Add(std::uint8_t(sizeof kMark));
        nif.data.append(kMark, sizeof kMark);
        for (int text = 0; text < 2; ++text) {
            nif.Add(std::uint8_t(1));
            nif.Add(std::uint8_t(0));
        }
        nif.Add(std::uint16_t(std::size(types)));
        for (const auto* type : types) nif.Text(type);
        for (std::size_t i = 0; i < std::size(types); ++i) nif.Add(std::uint16_t(i));
        nif.Add(std::uint32_t(0));  // groups

        const auto none = std::int32_t(-1);
        const auto placed = [&] {
            nif.Add(none);              // controller
            nif.Add(std::uint16_t(16));  // flags
            for (const float value : { 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1 }) nif.Add(value);
        };
        nif.Text("Scene Root");
        nif.Add(std::uint32_t(0));
        placed();
        nif.Add(std::uint32_t(0));  // properties
        nif.Add(none);              // collision
        nif.Add(std::uint32_t(1));  // children
        nif.Add(std::uint32_t(1));
        nif.Add(std::uint32_t(0));  // effects

        nif.Text("Objects");
        nif.Add(std::uint32_t(1));
        nif.Add(std::uint32_t(2));
        placed();
        nif.Add(std::uint32_t(3));
        for (const std::uint32_t property : { 3u, 4u, 5u }) nif.Add(property);
        nif.Add(none);              // collision
        nif.Add(std::uint32_t(7));  // data
        nif.Add(none);              // skin
        nif.Add(std::uint8_t(0));   // shader

        // The texture is flat: any two directions along the surface do.
        nif.Text("Tangent space (binormal & tangent vectors)");
        nif.Add(std::uint32_t(mesh.vertices.size() * 24));
        for (const bool second : { false, true }) {
            for (const auto& vertex : mesh.vertices) {
                const auto& n = vertex.normal;
                std::array<float, 3> t = std::abs(n[2]) < 0.9f ? std::array<float, 3>{ -n[1], n[0], 0 } :
                    std::array<float, 3>{ 0, -n[2], n[1] };
                const float length = std::sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
                for (auto& value : t) value /= length;
                if (second) t = { n[1] * t[2] - n[2] * t[1], n[2] * t[0] - n[0] * t[2], n[0] * t[1] - n[1] * t[0] };
                for (const float value : t) nif.Add(value);
            }
        }

        nif.Text("Objects");  // material
        nif.Add(std::uint32_t(0));
        nif.Add(none);
        for (const float value : { 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 10, 1 }) nif.Add(value);

        nif.Text("");  // vertex colours: ambient and diffuse, lit
        nif.Add(std::uint32_t(0));
        nif.Add(none);
        nif.Add(std::uint16_t(0));
        nif.Add(std::uint32_t(2));
        nif.Add(std::uint32_t(1));

        nif.Text("");  // texturing
        nif.Add(std::uint32_t(0));
        nif.Add(none);
        nif.Add(std::uint32_t(2));  // modulate
        nif.Add(std::uint32_t(7));
        nif.Add(std::uint8_t(1));
        nif.Add(std::uint32_t(6));
        nif.Add(std::uint32_t(3));  // wrap
        nif.Add(std::uint32_t(2));  // trilinear
        nif.Add(std::uint32_t(0));  // first set
        nif.Add(std::uint8_t(0));   // no transform
        for (int slot = 1; slot < 7; ++slot) nif.Add(std::uint8_t(0));
        nif.Add(std::uint32_t(0));  // shader textures

        nif.Text("");  // source
        nif.Add(std::uint32_t(0));
        nif.Add(none);
        nif.Add(std::uint8_t(1));
        nif.Text(kPlain);
        nif.Add(none);
        nif.Add(std::uint32_t(5));  // pixel layout, mipmaps, alpha: defaults
        nif.Add(std::uint32_t(2));
        nif.Add(std::uint32_t(3));
        nif.Add(std::uint8_t(1));
        nif.Add(std::uint8_t(1));

        nif.Add(std::uint32_t(0));
        nif.Add(std::uint16_t(mesh.vertices.size()));
        nif.Add(std::uint16_t(0));
        nif.Add(std::uint8_t(1));
        std::array<float, 3> low = mesh.vertices.front().position, high = low;
        for (const auto& vertex : mesh.vertices) {
            for (std::size_t i = 0; i < 3; ++i) {
                nif.Add(vertex.position[i]);
                low[i] = std::min(low[i], vertex.position[i]);
                high[i] = std::max(high[i], vertex.position[i]);
            }
        }
        nif.Add(std::uint16_t(1));  // one set of texture coordinates
        nif.Add(std::uint8_t(1));
        for (const auto& vertex : mesh.vertices) {
            for (const float value : vertex.normal) nif.Add(value);
        }
        float radius = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            nif.Add((low[i] + high[i]) / 2);
            radius += (high[i] - low[i]) * (high[i] - low[i]) / 4;
        }
        nif.Add(std::sqrt(radius) + 1);
        nif.Add(std::uint8_t(1));
        for (const auto& vertex : mesh.vertices) {
            for (const float value : vertex.color) nif.Add(value / 255);
            nif.Add(1.0f);
        }
        for (const auto& vertex : mesh.vertices) {
            for (const float value : vertex.uv) nif.Add(value);
        }
        nif.Add(std::uint16_t(0x4000));  // static
        nif.Add(none);
        nif.Add(std::uint16_t(mesh.triangles.size()));
        nif.Add(std::uint32_t(mesh.triangles.size() * 3));
        nif.Add(std::uint8_t(1));
        for (const auto& triangle : mesh.triangles) {
            for (const auto index : triangle) nif.Add(index);
        }
        nif.Add(std::uint16_t(0));

        nif.Add(std::uint32_t(1));  // roots
        nif.Add(std::uint32_t(0));
        return nif.data;
    }

    bool IsOurFarNif(std::span<const std::byte> nif)
    {
        const std::string_view head(reinterpret_cast<const char*>(nif.data()), std::min<std::size_t>(nif.size(), 128));
        return head.find(kMark) != head.npos;
    }

    std::string MarkNif(std::span<const std::byte> nif)
    {
        const std::string_view text(reinterpret_cast<const char*>(nif.data()), nif.size());
        const auto line = text.find('\n');
        // Version, byte order, user version, blocks, stream, then the author's name.
        constexpr std::size_t before = 4 + 1 + 4 + 4 + 4;
        if (line == text.npos || nif.size() < line + 1 + before + 1) return {};
        std::uint32_t version, user;
        std::memcpy(&version, nif.data() + line + 1, 4);
        std::memcpy(&user, nif.data() + line + 1 + 5, 4);
        if (version < 0x14000004u || user < 10) return {};
        const auto name = line + 1 + before;
        const auto rest = name + 1 + std::size_t(std::uint8_t(nif[name]));
        if (rest > nif.size()) return {};
        std::string marked(text.substr(0, name));
        marked += char(sizeof kMark);
        marked.append(kMark, sizeof kMark);
        marked += text.substr(rest);
        return marked;
    }

    void StandIns::Wait(std::size_t turn)
    {
        std::unique_lock hold(lock_);
        passed_.wait(hold, [&] { return turn_ >= turn; });
    }

    void StandIns::Done(std::size_t turn)
    {
        const std::scoped_lock hold(lock_);
        done_.insert(turn);
        while (done_.contains(turn_)) ++turn_;
        passed_.notify_all();
    }

    namespace
    {
        std::vector<Color> Grain()
        {
            auto grain = LandNoise(kGrainSide);
            for (auto& pixel : grain) {
                for (auto& value : pixel) value = std::clamp((value - 190) * 1.8f + 180, 0.0f, 255.0f);
            }
            return grain;
        }
    }

    void WriteObjectTextures(const std::filesystem::path& data)
    {
        std::filesystem::create_directories(data / "Textures" / "LandscapeLOD");
        const auto texture = [&](const char* name, std::vector<Color> pixels, int side) {
            const auto dds = EncodeDds(std::move(pixels), side);
            Write(data / "Textures" / "LandscapeLOD" / name, dds.data(), dds.size());
        };
        texture("Objects.dds", Grain(), kGrainSide);
        texture("Objects_n.dds", std::vector<Color>(16, { 128, 128, 255 }), 4);
    }

    ObjectLodCount WriteObjectLod(const std::filesystem::path& data, const Game& game, const World& world,
        const std::vector<ogc::AssetSourcePtr>& assets, ObjectLodParts parts, StandIns& standIns, std::size_t turn,
        unsigned threads, std::map<std::string, std::size_t>& notes)
    {
        ObjectLodCount total;
        if (std::none_of(world.objects.begin(), world.objects.end(), [](const Object& o) { return o.distant; })) return total;
        struct Model
        {
            std::vector<ModelShape> shapes;
            float size{};
            bool far{};
            std::string file;  // to be written as it is, for the biggest
            std::string error;
        };
        const auto hasFar = [&](const std::string& path) {
            const auto asset = ogc::ResolveGrassModelAsset(FarPath(path), assets);
            return asset && !IsOurFarNif(asset.bytes);
        };
        std::map<std::string, Model> models;
        for (const auto& object : world.objects) {
            const bool solid = object.baseType == Tag("STAT") || object.baseType == Tag("ACTI") || object.baseType == Tag("DOOR");
            if (object.model.ends_with(".nif") && (solid || object.distant)) models.try_emplace(object.model);
        }
        for (const auto& [id, objects] : world.cities) {
            for (const auto& object : objects) {
                if (IsOfCity(object)) models.try_emplace(object.model);
            }
        }
        std::vector<std::pair<const std::string, Model>*> list;
        for (auto& model : models) list.push_back(&model);
        Parallel(list.size(), threads, [&](std::size_t i) {
            auto& [path, model] = *list[i];
            const auto asset = ogc::ResolveGrassModelAsset(path, assets);
            if (!asset) {
                model.error = "file not found";
                return;
            }
            try {
                model.shapes = ReadModelShapes(game, asset.bytes);
                model.size = SizeOf(model.shapes);
                model.far = hasFar(path);
                if (!model.far) model.file = MarkNif(asset.bytes);
            } catch (const std::runtime_error& error) {
                model.error = error.what();
            }
        });

        const auto shown = WithCities(world, [&](const Object& object) {
            const auto model = models.find(object.model);
            return model == models.end() ? nullptr : &model->second.shapes;
        }, [&](const Object& object) {
            const auto model = models.find(object.model);
            if (model == models.end()) return 0.0f;
            const float size = model->second.size * object.scale;
            return size >= kSmallest || (object.distant && model->second.far) ? size : 0.0f;
        }, [](const Object&) { return kCitySmallest; }, true);

        // Colours, only of what will be merged.
        std::map<std::string, float> biggest;
        std::set<std::string> ofCity;
        std::set<const Object*> cityObjects;
        for (const auto& [pointer, inCity] : shown) {
            const auto& object = *pointer;
            if (inCity) {
                ofCity.insert(object.model);
                cityObjects.insert(&object);
            }
            const auto model = models.find(object.model);
            if (model == models.end()) continue;
            auto& size = biggest[object.model];
            size = std::max(size, model->second.size * object.scale);
            if (!model->second.error.empty()) ++notes["object with a model not read: " + model->second.error];
        }
        std::map<std::string, std::optional<SmallPicture>> pictures;
        for (auto& [path, model] : models) {
            if (model.far || biggest[path] < (ofCity.contains(path) ? kCitySmallest : kSmallest)) {
                model.shapes.clear();
            }
            for (const auto& shape : model.shapes) pictures.try_emplace(shape.texture);
        }
        std::vector<std::pair<const std::string, std::optional<SmallPicture>>*> toRead;
        for (auto& picture : pictures) toRead.push_back(&picture);
        Parallel(toRead.size(), threads, [&](std::size_t i) {
            if (toRead[i]->first.empty()) return;
            const auto asset = ogc::ResolveTextureAsset(toRead[i]->first, assets);
            if (const auto picture = asset ? DecodeDds(asset.bytes) : std::nullopt) toRead[i]->second = Shrink(*picture);
        });
        for (const auto& [path, picture] : pictures) {
            if (!picture) ++notes["texture not read: " + path];
        }
        Parallel(list.size(), threads, [&](std::size_t i) {
            auto& shapes = list[i]->second.shapes;
            std::erase_if(shapes, [&](const ModelShape& shape) {
                const auto& picture = pictures.at(shape.texture);
                return !picture || (shape.blended && picture->solid < 0.5f);
            });
            for (auto& shape : shapes) Paint(shape, *pictures.at(shape.texture));
        });

        const auto grain = Grain();
        double mean = 0;
        for (const auto& pixel : grain) {
            mean += double(pixel[0]) / double(grain.size());
        }
        for (auto* model : list) {  // the grain darkens
            for (auto& shape : model->second.shapes) {
                for (auto& vertex : shape.vertices) {
                    for (auto& value : vertex.color) value = std::min(value * float(255 / mean), 255.0f);
                }
            }
        }

        std::map<CellCoordinates, CellList> cells;
        std::map<CellCoordinates, std::vector<const Object*>> merge;
        std::map<std::string, std::uint32_t> copies;  // model -> the base object it is on
        const auto freeStandIn = [&]() -> const std::pair<std::uint32_t, std::string>* {
            auto& used = standIns.used;
            while (used < world.standIns.size() && hasFar(world.standIns[used].second)) ++used;
            return used < world.standIns.size() ? &world.standIns[used++] : nullptr;
        };
        const auto listName = [&](const CellCoordinates& cell) {
            return world.name + "_" + std::to_string(cell.second) + "_" + std::to_string(cell.first) + ".lod";
        };
        standIns.Wait(turn);
        for (const auto& [cell, land] : world.lands) {
            auto& list = cells[cell];
            if (parts.objects && parts.trees) continue;
            const auto asset = ogc::ResolveDataAsset("DistantLOD\\" + listName(cell), assets);
            if (!asset) continue;  // nothing is seen of this cell
            const auto old = ReadList(asset.bytes);
            if (!old) {
                ++notes["the game's own list of a cell is damaged"];
                continue;
            }
            for (const auto& [base, entries] : *old) {
                const bool tree = world.treeSizes.contains(base);
                if (!entries.empty() && !(tree ? parts.trees : parts.objects)) list[base] = entries;
            }
        }
        for (const auto& [pointer, inCity] : shown) {
            const auto& object = *pointer;
            const CellCoordinates cell{ int(std::floor(object.position[1] / kCell)), int(std::floor(object.position[0] / kCell)) };
            Entry entry{ {}, object.angles, ScaleOf(object.scale) };
            // The parts of a unit light a tree, as the slope of its land. The real slope
            // makes trees on steep land nearly black; this is level land.
            constexpr std::array<float, 3> part{ 0.5f, 0.5f, 0.97f };
            for (std::size_t i = 0; i < 3; ++i) entry.position[i] = std::floor(object.position[i]) + part[i];
            if (object.baseType == Tag("TREE")) {
                if (!parts.trees) continue;
                const auto size = world.treeSizes.find(object.base);
                if ((!object.distant && !inCity) || size == world.treeSizes.end() || size->second < kTreeSize) continue;
                cells[cell][object.base].push_back(entry);
                ++total.trees;
                continue;
            }
            if (!parts.objects) continue;
            const auto found = models.find(object.model);
            if (found == models.end()) continue;
            const auto& model = found->second;
            const float size = model.size * object.scale;
            if (!(object.distant && model.far) && size < (inCity ? kCitySmallest : kSmallest)) continue;
            if (!model.far && model.shapes.empty()) continue;
            if (!model.far && (size < kOwnMesh || model.file.empty())) {
                merge[cell].push_back(&object);
                continue;
            }
            auto base = object.base;
            if (!model.far) {
                const auto [copy, added] = copies.try_emplace(object.model, 0);
                if (added) {
                    if (const auto* standIn = freeStandIn()) {
                        copy->second = standIn->first;
                        Write(MeshFile(data, FarPath(standIn->second)), model.file.data(), model.file.size());
                        ++total.meshes;
                    }
                }
                base = copy->second;
                if (base == 0) {
                    ++notes["big object left out: no base object is free"];
                    continue;
                }
            }
            if (inCity && !model.far && IsFlat(model.shapes)) entry.position[2] += kLift;
            cells[cell][base].push_back(entry);
            ++total.listed;
        }

        struct Job
        {
            CellCoordinates cell;
            const std::vector<const Object*>* objects;
            const std::pair<std::uint32_t, std::string>* standIn;
            float height{};
            std::string error;
        };
        std::vector<Job> jobs;
        for (const auto& [cell, objects] : merge) {
            const auto* standIn = freeStandIn();
            if (!standIn) {
                notes["cell without its distant objects: no base object is free"] += 1;
                continue;
            }
            jobs.push_back({ cell, &objects, standIn, 0, {} });
        }
        standIns.Done(turn);
        Parallel(jobs.size(), threads, [&](std::size_t i) {
            auto& job = jobs[i];
            job.height = std::floor(job.objects->front()->position[2]);
            const std::array<float, 3> origin{ (float(job.cell.second) + 0.5f) * kCell, (float(job.cell.first) + 0.5f) * kCell, job.height };
            FarMesh all;
            const auto merged = [&](float coarser) {
                all = {};
                for (const auto* object : *job.objects) {
                    Transform place{ ogc::NgioReferenceRotation(object->angles), {}, object->scale };
                    const Transform turn{ place.rotation, {}, 1 };
                    for (std::size_t k = 0; k < 3; ++k) place.translation[k] = object->position[k] - origin[k];
                    auto shapes = models.at(object->model).shapes;
                    for (auto& shape : shapes) {
                        for (auto& vertex : shape.vertices) {
                            vertex.position = place(vertex.position);
                            vertex.normal = turn(vertex.normal);
                        }
                        DropBuried(shape, world, origin);
                    }
                    if (cityObjects.contains(object) && IsFlat(models.at(object->model).shapes)) {
                        for (auto& shape : shapes) {
                            for (auto& vertex : shape.vertices) vertex.position[2] += kLift;
                        }
                    }
                    const float size = models.at(object->model).size * object->scale;
                    const bool rock = object->model.find("rocks\\") != std::string::npos;
                    const float error = rock ? std::max(kError, size / kParts) :
                        cityObjects.contains(object) ? std::max(kCityError, size / kCityParts) :
                        std::max(kFineError, size / kFineParts);
                    const auto mesh = SimplifyModel(shapes, coarser * error);
                    const auto first = all.vertices.size();
                    if (first + mesh.vertices.size() > 65535 || all.triangles.size() + mesh.triangles.size() > 65535) {
                        return false;
                    }
                    all.vertices.insert(all.vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
                    for (const auto& t : mesh.triangles) {
                        all.triangles.push_back({ std::uint16_t(t[0] + first), std::uint16_t(t[1] + first), std::uint16_t(t[2] + first) });
                    }
                }
                return true;
            };
            try {
                float coarser = 1;
                while (!merged(coarser)) {
                    coarser *= 1.5f;
                    if (coarser > 16) throw std::runtime_error("too many objects in one cell");
                }
            } catch (const std::runtime_error& error) {
                job.error = error.what();
                return;
            }
            if (all.triangles.empty()) {
                job.error = "nothing to see";
                return;
            }
            const auto nif = FarNif(all);
            Write(MeshFile(data, FarPath(job.standIn->second)), nif.data(), nif.size());
        });
        for (const auto& job : jobs) {
            if (!job.error.empty()) {
                ++notes["cell without its distant objects: " + job.error];
                continue;
            }
            cells[job.cell][job.standIn->first].push_back({ { (float(job.cell.second) + 0.5f) * kCell + 0.5f,
                (float(job.cell.first) + 0.5f) * kCell + 0.5f, job.height + 0.97f }, {}, ScaleOf(1) });
            ++total.meshes;
            total.merged += job.objects->size();
        }

        std::filesystem::create_directories(data / "DistantLOD");
        Bytes known;
        for (const auto& [cell, objects] : cells) {
            Bytes file;
            file.Add(std::uint32_t(objects.size()));
            bool solid = false;
            for (const auto& [base, entries] : objects) {
                solid |= !world.treeSizes.contains(base);
                file.Add(base);
                file.Add(std::uint32_t(entries.size()));
                for (const auto& entry : entries) {
                    for (const float value : entry.position) file.Add(value);
                }
                for (const auto& entry : entries) {
                    for (const float value : entry.angles) file.Add(value);
                }
                for (const auto& entry : entries) file.Add(entry.scale);
            }
            if (solid) known.Add(std::uint32_t(cell.second) << 16 | (std::uint32_t(cell.first) & 0xFFFFu));
            Write(data / "DistantLOD" / listName(cell), file.data.data(), file.data.size());
        }
        known.Add(std::uint32_t(7));  // it has trees and objects
        Write(data / "DistantLOD" / (world.name + ".cmp"), known.data.data(), known.data.size());
        return total;
    }
}
