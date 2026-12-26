// The distant objects of Fallout 3 and New Vegas. See docs/experiments/E-fnv-object-lod.md.
#include "ogc/gamebryo/ObjectLod.h"

#include "BakeModel.h"

#include "ogc/collision/NgioCollisionWorld.h"
#include "ogc/gamebryo/Objects.h"


#include <algorithm>
#include <cmath>
#include <bitset>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <optional>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace ogc::gamebryo
{
    namespace
    {
        constexpr float kCell = 4096.0f;
        constexpr int kTile = 4;                  // cells
        constexpr float kSmallest = 400.0f;       // units; smaller objects need a model of their own
        constexpr float kCitySmallest = 300.0f;   // the same in a city
        constexpr float kHigh = 1000.0f;          // units above the ground, for the top of a tower
        constexpr float kPavement = 100.0f;       // and of its pavements, which have holes otherwise
        constexpr float kMoved = 1000.0f;         // units a city may have a thing elsewhere than the worldspace
        constexpr float kRim = 800.0f;            // units from walkable ground that a squeezed city keeps free: its walls are there
        struct Detail
        {
            // Objects of this size are also shown in the far range, the High files, which begin
            // some 30,000 units away: there 1,000 units are 40 pixels on a 1440p screen.
            float landmark;
            // Of a model we make: units it may be off. 4 are a pixel at 4K where distant objects begin.
            float error;
            // The same in the far range, where 12 are a pixel at 4K.
            float farError;
            // Of a model painted anew: units to a pixel, and the largest picture for one.
            float paint;
            int largestPaint;
            // In the near range a tree has branches: triangles for each unit of its size, of the
            // crown, and units the trunk may be off. 0: it stays crossed pictures.
            float crown, trunk;
            std::size_t mostBranches;  // triangles of branches in one file; its largest trees have them
            // Points loaded at once. The game has 4 GB of addresses, where Direct3D keeps all meshes, 72
            // bytes a point, and crashes when they are full: docs/experiments/E-ttw.md.
            std::size_t mostPoints;
            int largestTexture;
            std::size_t mostSolid;  // atlases
        };

        constexpr Detail DetailOf(LodDetail detail)
        {
            switch (detail) {
            case LodDetail::high: return { 700, 2, 12, 4, 1024, 0.6f, 6, 40'000, 8'000'000, 1024, 4 };
            case LodDetail::low: return { 1000, 8, 32, 16, 256, 0, 12, 0, 6'000'000, 512, 1 };
            default: return { 1000, 4, 16, 8, 512, 0.3f, 12, 20'000, 7'000'000, 1024, 2 };
            }
        }

        // Trees that are crossed pictures cost next to nothing, and a bare hill shows.
        constexpr float kFarTree = 300.0f;
        constexpr int kTreePicture = 128;  // pixels: enough where a large tree is a picture, and for a small one near
        constexpr std::size_t kTrunk = 64;     // triangles a trunk may always have
        constexpr float kLargerLeaves = 2.0f;  // at most
        // Triangles a model we make may always have: thin things go first.
        constexpr std::size_t kFewest = 256;
        constexpr std::size_t kFewestFar = 64;
        constexpr int kNearTiles = 2, kFarTiles = 7;  // loaded around the player, near and far range
        constexpr int kMostSteps = 24;
        constexpr std::size_t kMostOfModel = 150'000;  // triangles of all copies of a model we make, on one map
        constexpr float kPlainFar = 2500.0f;  // units: larger ones keep their painted texture there, some 100 pixels high
        constexpr int kLargestAtlas = 8192, kOneAtlas = 4096;
        constexpr std::size_t kMostClear = 1;     // atlases of that size
        constexpr std::size_t kMost = 65535;      // points, and triangles, of one shape
        // A model for afar lacks what it has nothing within so many units of, or this part of its size.
        constexpr float kBesideReal = 150.0f, kPartOfReal = 0.04f;
        constexpr double kMostLacking = 0.15;  // of what one sees; more: we make one
        constexpr double kFewHoles = 0.03, kMostHoles = 0.5;  // fences and masts keep their own
        constexpr char kPainted[] = "?painted\\";
        constexpr char kWater[] = "?water\\";     // RRGGBB\\path: a model of placed water
        constexpr char kCellWater[] = "?cell";    // as that path: a square of a cell
        // The game loses the distant water of a lake when its land changes to the next level of
        // detail. Under small lakes we put water of our own: this far, and up to so many cells.
        constexpr float kUnderLake = 32.0f;
        constexpr std::size_t kSmallLake = 16;
        constexpr char kWhite[] = "?white";       // of models with coloured vertices

        // A texture as a shape uses it. Whether one can see through it is up to the shape:
        // solid ones may keep something else in their alpha, but LOD Fixes tests it for all.
        // See HasHoles for the exception.
        using Skin = std::pair<std::string, bool>;  // path, see-through

        struct Place
        {
            int x{}, y{}, width{}, height{};
        };

        // The textures of many models in one picture, and their normals in another of
        // half the size.
        struct Atlas
        {
            int width{}, height{};
            bool transparent{};
            std::map<Skin, Place> places;
        };

        int PowerOfTwo(int side)
        {
            int power = 4;
            while (power * 2 <= side) power *= 2;
            return power;
        }

        // Fills one atlas as far as they fit and returns the rest. Sides are powers of two
        // and the largest come first, so rows leave little empty.
        std::vector<std::pair<Skin, Place>> Pack(Atlas& atlas, std::vector<std::pair<Skin, Place>> list)
        {
            std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) {
                return std::tuple(-a.second.height, -a.second.width, a.first) < std::tuple(-b.second.height, -b.second.width, b.first);
            });
            int x = 0, y = 0, row = 0;
            std::vector<std::pair<Skin, Place>> rest;
            for (auto [skin, place] : list) {
                int nextX = x, nextY = y, nextRow = row;
                if (nextX + place.width > atlas.width) {
                    nextY += nextRow;
                    nextX = nextRow = 0;
                }
                if (place.width > atlas.width || nextY + place.height > atlas.height) {
                    rest.push_back({ skin, place });
                    continue;
                }
                place.x = nextX;
                place.y = nextY;
                x = nextX + place.width;
                y = nextY;
                row = std::max(nextRow, place.height);
                atlas.places[skin] = place;
            }
            return rest;
        }

        // Atlases for all, each as small as it can be; none when they need more than `most`.
        std::vector<Atlas> Packed(std::vector<std::pair<Skin, Place>> list, int largest, std::size_t most, bool transparent)
        {
            std::vector<Atlas> atlases;
            while (!list.empty()) {
                if (atlases.size() == most) return {};
                Atlas atlas;
                std::vector<std::pair<Skin, Place>> rest;
                for (int width = 512, height = 512;; (width > height ? height : width) *= 2) {
                    atlas = { width, height, transparent, {} };
                    rest = Pack(atlas, list);
                    if (rest.empty() || (width == largest && height == largest)) break;
                }
                if (atlas.places.empty()) return {};
                atlases.push_back(std::move(atlas));
                list = std::move(rest);
            }
            return atlases;
        }

        // Textures repeat, an atlas cannot: cuts the triangles where a repeat begins.
        void CutRepeats(ModelShape& shape)
        {
            constexpr float slack = 1.0f / 128;
            ModelShape out = shape;
            out.vertices.clear();
            out.triangles.clear();
            std::map<std::tuple<std::uint32_t, int, int>, std::uint32_t> kept;
            const auto between = [](const ShapeVertex& a, const ShapeVertex& b, float part) {
                ShapeVertex v;
                for (std::size_t i = 0; i < 3; ++i) {
                    v.position[i] = a.position[i] + (b.position[i] - a.position[i]) * part;
                    v.normal[i] = a.normal[i] + (b.normal[i] - a.normal[i]) * part;
                    v.tangent[i] = a.tangent[i] + (b.tangent[i] - a.tangent[i]) * part;
                    v.bitangent[i] = a.bitangent[i] + (b.bitangent[i] - a.bitangent[i]) * part;
                    v.color[i] = a.color[i] + (b.color[i] - a.color[i]) * part;
                }
                for (std::size_t i = 0; i < 2; ++i) v.uv[i] = a.uv[i] + (b.uv[i] - a.uv[i]) * part;
                return v;
            };
            // The part of a polygon on one side of a line of the texture.
            const auto cut = [&](const std::vector<ShapeVertex>& polygon, std::size_t axis, float line, bool above) {
                std::vector<ShapeVertex> part;
                for (std::size_t i = 0; i < polygon.size(); ++i) {
                    const auto& a = polygon[i];
                    const auto& b = polygon[(i + 1) % polygon.size()];
                    const float da = (a.uv[axis] - line) * (above ? 1.0f : -1.0f), db = (b.uv[axis] - line) * (above ? 1.0f : -1.0f);
                    if (da >= 0) part.push_back(a);
                    if ((da > 0 && db < 0) || (da < 0 && db > 0)) part.push_back(between(a, b, da / (da - db)));
                }
                return part;
            };
            for (const auto& triangle : shape.triangles) {
                std::array<int, 2> first{}, last{};
                bool finite = true;
                for (std::size_t axis = 0; axis < 2; ++axis) {
                    float low = shape.vertices[triangle[0]].uv[axis], high = low;
                    for (const auto index : triangle) {
                        finite &= std::isfinite(shape.vertices[index].uv[axis]) && std::abs(shape.vertices[index].uv[axis]) < 1e4f;
                        low = std::min(low, shape.vertices[index].uv[axis]);
                        high = std::max(high, shape.vertices[index].uv[axis]);
                    }
                    if (!finite) break;
                    first[axis] = int(std::floor(low + slack));
                    last[axis] = std::max(first[axis], int(std::ceil(high - slack)) - 1);
                }
                if (!finite) continue;
                if (first == last || (last[0] - first[0] + 1) * (last[1] - first[1] + 1) > 256) {
                    std::array<std::uint32_t, 3> corner;
                    for (std::size_t k = 0; k < 3; ++k) {
                        const auto [found, added] = kept.try_emplace({ triangle[k], first[0], first[1] }, std::uint32_t(out.vertices.size()));
                        if (added) {
                            out.vertices.push_back(shape.vertices[triangle[k]]);
                            for (std::size_t axis = 0; axis < 2; ++axis) out.vertices.back().uv[axis] -= float(first[axis]);
                        }
                        corner[k] = found->second;
                    }
                    out.triangles.push_back(corner);
                    continue;
                }
                for (int u = first[0]; u <= last[0]; ++u) {
                    std::vector<ShapeVertex> column{ shape.vertices[triangle[0]], shape.vertices[triangle[1]], shape.vertices[triangle[2]] };
                    if (u > first[0]) column = cut(column, 0, float(u), true);
                    if (u < last[0]) column = cut(column, 0, float(u + 1), false);
                    for (int v = first[1]; v <= last[1]; ++v) {
                        auto part = column;
                        if (v > first[1]) part = cut(part, 1, float(v), true);
                        if (v < last[1]) part = cut(part, 1, float(v + 1), false);
                        if (part.size() < 3) continue;
                        const auto start = std::uint32_t(out.vertices.size());
                        for (auto& vertex : part) {
                            vertex.uv[0] -= float(u);
                            vertex.uv[1] -= float(v);
                            out.vertices.push_back(vertex);
                        }
                        for (std::uint32_t i = 2; i < part.size(); ++i) out.triangles.push_back({ start, start + i - 1, start + i });
                    }
                }
            }
            shape = std::move(out);
        }

        // For shapes whose model has none: from the triangles and their texture.
        void AddDirections(ModelShape& shape)
        {
            const auto dot = [](const auto& a, const auto& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
            const auto unit = [&](std::array<float, 3>& v, const std::array<float, 3>& other) {
                const float length = std::sqrt(dot(v, v));
                if (!(length > 1e-6f)) v = other;
                else for (auto& value : v) value /= length;
            };
            const auto empty = [&](auto field) {
                return std::all_of(shape.vertices.begin(), shape.vertices.end(), [&](const auto& v) { return dot(v.*field, v.*field) == 0; });
            };
            const bool normals = empty(&ShapeVertex::normal), tangents = empty(&ShapeVertex::tangent) || empty(&ShapeVertex::bitangent);
            if (tangents) {
                for (auto& v : shape.vertices) v.tangent = v.bitangent = {};
            }
            for (const auto& t : shape.triangles) {
                if (!normals && !tangents) break;
                const auto &a = shape.vertices[t[0]], &b = shape.vertices[t[1]], &c = shape.vertices[t[2]];
                std::array<float, 3> e{}, f{}, n{}, tangent{}, bitangent{};
                for (std::size_t i = 0; i < 3; ++i) {
                    e[i] = b.position[i] - a.position[i];
                    f[i] = c.position[i] - a.position[i];
                }
                n = { e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0] };
                const float u1 = b.uv[0] - a.uv[0], v1 = b.uv[1] - a.uv[1], u2 = c.uv[0] - a.uv[0], v2 = c.uv[1] - a.uv[1];
                const float sign = u1 * v2 - u2 * v1 < 0 ? -1.0f : 1.0f;
                for (std::size_t i = 0; i < 3; ++i) {
                    tangent[i] = (f[i] * u1 - e[i] * u2) * sign;
                    bitangent[i] = (e[i] * v2 - f[i] * v1) * sign;
                }
                for (const auto index : t) {
                    auto& v = shape.vertices[index];
                    for (std::size_t i = 0; i < 3; ++i) {
                        if (normals) v.normal[i] += n[i];
                        if (tangents) v.tangent[i] += tangent[i];
                        if (tangents) v.bitangent[i] += bitangent[i];
                    }
                }
            }
            for (auto& v : shape.vertices) {
                unit(v.normal, { 0, 0, 1 });
                unit(v.tangent, { 0, 1, 0 });
                unit(v.bitangent, { 1, 0, 0 });
            }
        }

        struct Shape  // of a tile
        {
            std::vector<ShapeVertex> vertices;
            std::vector<std::array<std::uint16_t, 3>> triangles;
            std::array<std::uint32_t, kTile * kTile + 2> segments{};  // where each begins
            std::size_t atlas{};
        };

        template <class T>
        void Add(std::string& data, T value)
        {
            data.append(reinterpret_cast<const char*>(&value), sizeof value);
        }

        std::string BlockNif(const std::vector<Shape>& shapes, const std::vector<std::string>& atlases, const std::array<float, 3>& corner)
        {
            const auto none = std::int32_t(-1);
            const char* types[] = { "BSMultiBoundNode", "BSSegmentedTriShape", "BSShaderPPLightingProperty",
                "BSShaderTextureSet", "NiTriShapeData", "BSMultiBound", "BSMultiBoundAABB" };
            std::vector<std::pair<std::uint16_t, std::string>> blocks;
            const auto placed = [&](std::string& b, std::uint32_t flags, const std::array<float, 3>& at) {
                Add(b, none);  // name
                Add(b, std::uint32_t(0));
                Add(b, none);
                Add(b, flags);
                for (const float value : at) Add(b, value);
                for (const float value : { 1, 0, 0, 0, 1, 0, 0, 0, 1, 1 }) Add(b, value);
            };
            const auto bound = std::uint32_t(1 + shapes.size() * 4);
            auto& root = blocks.emplace_back(std::uint16_t(0), std::string{}).second;
            placed(root, 0x0008080E, {});
            Add(root, std::uint32_t(0));  // properties
            Add(root, none);              // collision
            Add(root, std::uint32_t(shapes.size()));
            for (std::uint32_t i = 0; i < shapes.size(); ++i) Add(root, 1 + i * 4);
            Add(root, std::uint32_t(0));  // effects
            Add(root, bound);
            std::array<float, 3> low{ 1e30f, 1e30f, 1e30f }, high{ -1e30f, -1e30f, -1e30f };
            for (std::uint32_t i = 0; i < shapes.size(); ++i) {
                const auto& shape = shapes[i];
                std::string node, shader, textures, geometry;
                placed(node, 0x0008000E, corner);
                Add(node, std::uint32_t(1));
                Add(node, 2 + i * 4);
                Add(node, none);              // collision
                Add(node, 4 + i * 4);         // data
                Add(node, none);              // skin
                Add(node, std::uint32_t(0));  // materials
                Add(node, std::uint32_t(0));
                Add(node, std::uint8_t(0));
                // The game shows and hides 16. One more stays as our plugin loads it: shown.
                const std::size_t segments = kTile * kTile + (shape.segments[kTile * kTile + 1] > shape.segments[kTile * kTile]);
                Add(node, std::uint32_t(segments));
                for (std::size_t s = 0; s < segments; ++s) {
                    Add(node, std::uint8_t(0));
                    Add(node, shape.segments[s] * 3);
                    Add(node, shape.segments[s + 1] - shape.segments[s]);
                }
                Add(shader, none);
                Add(shader, std::uint32_t(0));
                Add(shader, none);
                Add(shader, std::uint16_t(1));
                Add(shader, std::uint32_t(1));       // default shader
                Add(shader, std::uint32_t(0x2000));  // as the game's own
                Add(shader, std::uint32_t(0x24));    // and colours at the vertices
                Add(shader, 1.0f);
                Add(shader, std::uint32_t(0));       // clamp
                Add(shader, 3 + i * 4);
                Add(shader, 0.0f);
                Add(shader, std::uint32_t(0));
                Add(shader, 8.0f);
                Add(shader, 1.0f);
                Add(textures, std::uint32_t(6));
                for (const auto& path : { atlases[shape.atlas] + ".dds", atlases[shape.atlas] + "_n.dds", std::string{}, std::string{}, std::string{}, std::string{} }) {
                    Add(textures, std::uint32_t(path.size()));
                    textures += path;
                }
                std::array<float, 3> least{ 1e30f, 1e30f, 1e30f }, most{ -1e30f, -1e30f, -1e30f };
                Add(geometry, std::uint32_t(0));
                Add(geometry, std::uint16_t(shape.vertices.size()));
                Add(geometry, std::uint16_t(0x33));
                Add(geometry, std::uint8_t(1));
                for (const auto& vertex : shape.vertices) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        Add(geometry, vertex.position[c]);
                        least[c] = std::min(least[c], vertex.position[c]);
                        most[c] = std::max(most[c], vertex.position[c]);
                        low[c] = std::min(low[c], vertex.position[c] + corner[c]);
                        high[c] = std::max(high[c], vertex.position[c] + corner[c]);
                    }
                }
                Add(geometry, std::uint16_t(0x1001));
                Add(geometry, std::uint8_t(1));
                for (const auto field : { &ShapeVertex::normal, &ShapeVertex::tangent, &ShapeVertex::bitangent }) {
                    for (const auto& vertex : shape.vertices) {
                        for (const float value : vertex.*field) Add(geometry, value);
                    }
                }
                float radius = 0;
                for (std::size_t c = 0; c < 3; ++c) {
                    Add(geometry, (least[c] + most[c]) / 2);
                    radius += (most[c] - least[c]) * (most[c] - least[c]) / 4;
                }
                Add(geometry, std::sqrt(radius) + 1.0f);
                Add(geometry, std::uint8_t(1));
                for (const auto& vertex : shape.vertices) {
                    for (const float value : vertex.color) Add(geometry, std::clamp(value / 255, 0.0f, 1.0f));
                    Add(geometry, 1.0f);
                }
                for (const auto& vertex : shape.vertices) {
                    for (const float value : vertex.uv) Add(geometry, value);
                }
                Add(geometry, std::uint16_t(0));
                Add(geometry, none);
                Add(geometry, std::uint16_t(shape.triangles.size()));
                Add(geometry, std::uint32_t(shape.triangles.size() * 3));
                Add(geometry, std::uint8_t(1));
                for (const auto& triangle : shape.triangles) {
                    for (const auto index : triangle) Add(geometry, index);
                }
                Add(geometry, std::uint16_t(0));
                blocks.emplace_back(std::uint16_t(1), std::move(node));
                blocks.emplace_back(std::uint16_t(2), std::move(shader));
                blocks.emplace_back(std::uint16_t(3), std::move(textures));
                blocks.emplace_back(std::uint16_t(4), std::move(geometry));
            }
            std::string multi, box;
            Add(multi, bound + 1);
            for (std::size_t c = 0; c < 3; ++c) Add(box, (low[c] + high[c]) / 2);
            for (std::size_t c = 0; c < 3; ++c) Add(box, (high[c] - low[c]) / 2);
            blocks.emplace_back(std::uint16_t(5), std::move(multi));
            blocks.emplace_back(std::uint16_t(6), std::move(box));

            std::string nif = "Gamebryo File Format, Version 20.2.0.7\n";
            Add(nif, std::uint32_t(0x14020007));
            Add(nif, std::uint8_t(1));
            Add(nif, std::uint32_t(11));
            Add(nif, std::uint32_t(blocks.size()));
            Add(nif, std::uint32_t(34));
            for (int text = 0; text < 3; ++text) {
                Add(nif, std::uint8_t(1));
                Add(nif, std::uint8_t(0));
            }
            Add(nif, std::uint16_t(std::size(types)));
            for (const std::string type : types) {
                Add(nif, std::uint32_t(type.size()));
                nif += type;
            }
            for (const auto& [type, block] : blocks) Add(nif, type);
            for (const auto& [type, block] : blocks) Add(nif, std::uint32_t(block.size()));
            Add(nif, std::uint32_t(0));  // strings
            Add(nif, std::uint32_t(0));
            Add(nif, std::uint32_t(0));  // groups
            for (const auto& [type, block] : blocks) nif += block;
            Add(nif, std::uint32_t(1));  // roots
            Add(nif, std::uint32_t(0));
            return nif;
        }

        struct Model
        {
            std::vector<ModelShape> shapes;
            std::vector<ModelShape> tree;  // a tree with branches, for the near range
            std::vector<ModelShape> far;   // coarser, with coloured points; none: as near
            bool made{};  // by us, from the model seen from near
            bool pavement{};
            std::optional<Picture> painted, paintedBumps;  // for the shape with the texture kPainted + path
            std::string error;
            std::map<std::string, std::size_t> notes;
        };

        // Some models have a texture with holes and no setting for it. Alpha that
        // is nearly all on or off is holes; anything between is shine or the like.
        bool HasHoles(const Picture& picture)
        {
            std::size_t holes = 0, between = 0;
            const auto count = picture.pixels.size() / 4;
            for (std::size_t i = 3; i < picture.pixels.size(); i += 4) {
                holes += picture.pixels[i] < 32;
                between += picture.pixels[i] >= 32 && picture.pixels[i] < 224;
            }
            return holes * 50 > count && holes * 100 < count * 98 && between * 5 < count;
        }

        // The part of the faces one can see through. Many textures have empty corners that no
        // face uses.
        double ClearPart(const ModelShape& shape, const Picture& picture)
        {
            double clear = 0, all = 0;
            for (const auto& t : shape.triangles) {
                const auto &a = shape.vertices[t[0]], &b = shape.vertices[t[1]], &c = shape.vertices[t[2]];
                std::array<double, 3> e{}, f{};
                for (std::size_t i = 0; i < 3; ++i) {
                    e[i] = double(b.position[i]) - a.position[i];
                    f[i] = double(c.position[i]) - a.position[i];
                }
                const double x = e[1] * f[2] - e[2] * f[1], y = e[2] * f[0] - e[0] * f[2], z = e[0] * f[1] - e[1] * f[0];
                const double area = std::sqrt(x * x + y * y + z * z);
                if (!std::isfinite(area)) continue;
                constexpr int kSteps = 12;
                int empty = 0, looks = 0;
                for (int i = 0; i < kSteps; ++i) {
                    for (int j = 0; i + j < kSteps; ++j) {
                        const float u = (float(i) + 1.0f / 3) / kSteps, v = (float(j) + 1.0f / 3) / kSteps;
                        std::array<int, 2> at{};
                        const std::array<int, 2> side{ picture.width, picture.height };
                        for (std::size_t k = 0; k < 2; ++k) {
                            const float value = a.uv[k] * (1 - u - v) + b.uv[k] * u + c.uv[k] * v;
                            at[k] = std::clamp(int(value * float(side[k])), 0, side[k] - 1);
                        }
                        empty += picture.pixels[(std::size_t(at[1]) * std::size_t(picture.width) + std::size_t(at[0])) * 4 + 3] < 128;
                        ++looks;
                    }
                }
                clear += area * empty / looks;
                all += area;
            }
            return all > 0 ? clear / all : 0;
        }

        // Gives the solid shapes one new texture, with the look of the real model.
        void PaintAnew(Model& model, const std::string& path, std::vector<ModelShape> real, float scale, Skins& skins, const Detail& detail)
        {
            for (auto& shape : real) AddDirections(shape);
            std::vector<ModelShape> ours, rest;
            std::vector<char> holes;  // of ours
            for (auto& shape : model.shapes) {
                const auto skin = skins.Get(shape.texture);
                double clear = 0;
                if (skin && (shape.alpha ? skin->holes : HasHoles(skin->levels.front()))) clear = ClearPart(shape, skin->levels.front());
                if (clear > kMostHoles) {
                    rest.push_back(shape);
                    continue;
                }
                ours.push_back(shape);
                holes.push_back(clear > kFewHoles);
            }
            if (ours.empty()) return;
            auto baked = BakeModel(ours, holes, real, skins, detail.paint / std::max(scale, 0.1f), detail.largestPaint);
            if (!baked) return;
            baked->shape.texture = baked->shape.normals = kPainted + path;
            baked->shape.alpha = std::any_of(holes.begin(), holes.end(), [](char any) { return any != 0; });
            baked->shape.bothSides = std::any_of(ours.begin(), ours.end(), [](const ModelShape& shape) { return shape.bothSides; });
            rest.push_back(std::move(baked->shape));
            model.shapes = std::move(rest);
            model.painted = std::move(baked->picture);
            model.paintedBumps = std::move(baked->bumps);
        }

        // What must not get a model from us: the game's crude stand-ins lie over the real
        // walls and bridges; the others are light, air, lines too thin for a few points, or
        // trains, which move.
        bool NotSolid(std::string path)
        {
            for (auto& c : path) c = c == '/' ? '\\' : c >= 'A' && c <= 'Z' ? char(c + 32) : c;
            if (path.starts_with("effects\\")) return true;
            for (const char* part : { "\\effects\\", "imposter", "blackplane", "wires", "polewire", "lightpollution",
                     "lightswl", "neonwl", "glowswl", "_lights", "-neon", "monorailcar", "monorail_engine" }) {
                if (path.find(part) != std::string::npos) return true;
            }
            return false;
        }

        constexpr std::uint32_t Tag(const char (&t)[5])
        {
            return std::uint32_t(std::uint8_t(t[0])) | std::uint32_t(std::uint8_t(t[1])) << 8 |
                std::uint32_t(std::uint8_t(t[2])) << 16 | std::uint32_t(std::uint8_t(t[3])) << 24;
        }

        // The name of a model without what marks its plain copies: lucky38_wl, terminal02_imposter.
        std::string PlainName(const std::string& path)
        {
            auto name = path.substr(path.find_last_of('\\') + 1);
            if (name.ends_with(".nif")) name.resize(name.size() - 4);
            for (bool again = true; again;) {
                again = false;
                for (const std::string_view end : { "wl", "low", "imposter", "opt" }) {
                    if (!name.ends_with(end)) continue;
                    auto size = name.size() - end.size();
                    if (size > 0 && (name[size - 1] == '_' || name[size - 1] == '-')) --size;
                    if (size < 4) continue;
                    name.resize(size);
                    again = true;
                }
            }
            return name;
        }

        // Fallout's cities have coordinates of their own. One can have several pieces, each
        // from another place. The two worldspaces have some of the same things: from these,
        // where each piece is. Without those of which that is not known, such as Freeside and
        // the Strip, which are not built as the Mojave shows them.
        std::vector<Object> CityInPlace(const std::vector<Object>& objects, const std::vector<Object>& city)
        {
            // g++ 13 calls a constant that only a lambda uses unused.
            [[maybe_unused]] constexpr std::size_t kFewestInCell = 5;
            constexpr std::size_t kFewestInPiece = 60;
            constexpr std::size_t kCommon = 30;      // more of one name say little
            constexpr std::size_t kFewestNames = 8;  // the right places have 11 and more, wrong ones up to 3
            constexpr std::size_t kFewestNearby = 5;
            constexpr double kNear = 64, kDrift = 4000;
            constexpr float kCell = 4096;
            using Cell = std::pair<int, int>;
            std::map<Cell, std::vector<const Object*>> cells;
            for (const auto& object : city) {
                cells[{ int(std::floor(object.position[0] / kCell)), int(std::floor(object.position[1] / kCell)) }].push_back(&object);
            }
            std::erase_if(cells, [](const auto& cell) { return cell.second.size() < kFewestInCell; });
            std::map<std::string, std::vector<const Object*>> byName;
            for (const auto& object : objects) byName[PlainName(object.model)].push_back(&object);

            std::vector<Object> out;
            while (!cells.empty()) {
                std::vector<const Object*> piece;
                std::vector<Cell> open{ cells.begin()->first };
                while (!open.empty()) {
                    const auto at = open.back();
                    open.pop_back();
                    const auto cell = cells.find(at);
                    if (cell == cells.end()) continue;
                    piece.insert(piece.end(), cell->second.begin(), cell->second.end());
                    cells.erase(cell);
                    for (int i = 0; i < 9; ++i) open.push_back({ at.first + i % 3 - 1, at.second + i / 3 - 1 });
                }
                if (piece.size() < kFewestInPiece) continue;

                using Way = std::array<double, 3>;
                using Spot = std::array<int, 3>;
                struct Votes
                {
                    std::set<std::string> names;
                    std::vector<Way> ways;
                };
                // The way most of these have to their likes, if need be only one much like another.
                const auto elect = [&](const std::vector<const Object*>& voters, const Way* like) {
                    std::map<Spot, Votes> votes;  // each spot twice as wide as they are apart
                    for (const auto* own : voters) {
                        const auto name = PlainName(own->model);
                        const auto same = byName.find(name);
                        if (same == byName.end() || same->second.size() > kCommon) continue;
                        for (const auto* other : same->second) {
                            if (std::abs(std::remainder(double(own->angles[2]) - other->angles[2], 6.283185307179586)) > 0.03) continue;
                            Way way{};
                            bool alike = true;
                            for (std::size_t i = 0; i < 3; ++i) {
                                way[i] = double(other->position[i]) - own->position[i];
                                alike &= !like || std::abs(way[i] - (*like)[i]) < kDrift;
                            }
                            if (!alike) continue;
                            for (int k = 0; k < 8; ++k) {
                                Spot spot{};
                                for (std::size_t i = 0; i < 3; ++i) spot[i] = int(std::floor(way[i] / kNear)) - (k >> i & 1);
                                auto& vote = votes[spot];
                                vote.names.insert(name);
                                vote.ways.push_back(way);
                            }
                        }
                    }
                    Votes best;
                    for (auto& [spot, vote] : votes) {
                        if (std::pair(vote.names.size(), vote.ways.size()) > std::pair(best.names.size(), best.ways.size())) best = std::move(vote);
                    }
                    Way middle{};  // for each axis the one in the middle
                    for (std::size_t i = 0; i < 3 && !best.ways.empty(); ++i) {
                        std::sort(best.ways.begin(), best.ways.end(), [&](const Way& a, const Way& b) { return a[i] < b[i]; });
                        middle[i] = best.ways[best.ways.size() / 2][i];
                    }
                    return std::pair(best.names.size(), middle);
                };
                const auto [names, whole] = elect(piece, nullptr);
                if (names < kFewestNames) continue;
                // Places beside each other in the city are up to 2,000 units closer or farther
                // in the worldspace: each cell votes again, with those around it.
                std::map<Cell, std::vector<const Object*>> parts;
                for (const auto* object : piece) {
                    parts[{ int(std::floor(object->position[0] / kCell)), int(std::floor(object->position[1] / kCell)) }].push_back(object);
                }
                for (const auto& [at, own] : parts) {
                    std::vector<const Object*> around;
                    for (int i = 0; i < 9; ++i) {
                        const auto beside = parts.find({ at.first + i % 3 - 1, at.second + i / 3 - 1 });
                        if (beside != parts.end()) around.insert(around.end(), beside->second.begin(), beside->second.end());
                    }
                    const auto [some, near] = elect(around, &whole);
                    const auto& way = some >= kFewestNearby ? near : whole;
                    for (const auto* object : own) {
                        out.push_back(*object);
                        for (std::size_t i = 0; i < 3; ++i) out.back().position[i] += float(way[i]);
                    }
                }
            }
            return out;
        }

        // The cells of lakes with a height of their own that are not big, and that height.
        std::map<CellCoordinates, float> SmallLakes(const World& world)
        {
            const auto wet = [&](const CellCoordinates& cell) {
                const auto land = world.lands.find(cell);
                return world.lakeColors.contains(cell) && land != world.lands.end() &&
                    *std::min_element(land->second.heights.begin(), land->second.heights.end()) < land->second.water;
            };
            std::map<CellCoordinates, float> out;
            std::set<CellCoordinates> known;
            for (const auto& [start, color] : world.lakeColors) {
                if (!wet(start) || !known.insert(start).second) continue;
                const float height = world.lands.at(start).water;
                std::vector<CellCoordinates> lake{ start };
                for (std::size_t i = 0; i < lake.size(); ++i) {
                    const auto [y, x] = lake[i];
                    for (const auto& next : { CellCoordinates{ y, x + 1 }, { y, x - 1 }, { y + 1, x }, { y - 1, x } }) {
                        if (wet(next) && world.lands.at(next).water == height && known.insert(next).second) lake.push_back(next);
                    }
                }
                if (lake.size() > kSmallLake) continue;
                for (const auto& cell : lake) out[cell] = height;
            }
            return out;
        }

        // Of boxcarwall01 and boxcarwall03b: boxcarwall.
        std::string Family(const std::string& path)
        {
            auto name = PlainName(path);
            const auto digit = name.find_last_of("0123456789");
            if (digit == std::string::npos || name.size() - digit > 3) return name;
            const auto start = name.find_last_not_of("0123456789", digit);
            return start == std::string::npos ? name : name.substr(0, start + 1);
        }

        // Where one can walk, in squares.
        class Walkable
        {
        public:
            explicit Walkable(const std::vector<std::array<std::array<float, 2>, 3>>& triangles)
            {
                for (const auto& t : triangles) {
                    std::array<int, 2> low{}, high{};
                    bool good = true;
                    for (std::size_t i = 0; i < 2; ++i) {
                        const float least = std::min({ t[0][i], t[1][i], t[2][i] }), most = std::max({ t[0][i], t[1][i], t[2][i] });
                        good &= least > -1e6f && most < 1e6f;
                        if (!good) break;
                        low[i] = int(std::floor(least / kSquare));
                        high[i] = int(std::floor(most / kSquare));
                    }
                    if (!good) continue;
                    const auto side = [](const auto& a, const auto& b, float x, float y) {
                        return (double(b[0]) - a[0]) * (double(y) - a[1]) - (double(b[1]) - a[1]) * (double(x) - a[0]);
                    };
                    for (int y = low[1]; y <= high[1]; ++y) {
                        for (int x = low[0]; x <= high[0]; ++x) {
                            const float px = (float(x) + 0.5f) * kSquare, py = (float(y) + 0.5f) * kSquare;
                            const double a = side(t[0], t[1], px, py), b = side(t[1], t[2], px, py), c = side(t[2], t[0], px, py);
                            if ((a < 0 || b < 0 || c < 0) && (a > 0 || b > 0 || c > 0)) continue;
                            squares_[{ x >> 6, y >> 6 }].set(std::size_t((y & 63) * 64 + (x & 63)));
                        }
                    }
                }
            }
            [[nodiscard]] bool At(float x, float y) const
            {
                const int sx = int(std::floor(x / kSquare)), sy = int(std::floor(y / kSquare));
                const auto found = squares_.find({ sx >> 6, sy >> 6 });
                return found != squares_.end() && found->second.test(std::size_t((sy & 63) * 64 + (sx & 63)));
            }

            [[nodiscard]] bool Near(float x, float y, float reach) const
            {
                for (float dy = -reach; dy <= reach; dy += kSquare) {
                    for (float dx = -reach; dx <= reach; dx += kSquare) {
                        if (dx * dx + dy * dy <= reach * reach && At(x + dx, y + dy)) return true;
                    }
                }
                return false;
            }

        private:
            static constexpr float kSquare = 64;
            std::map<std::pair<int, int>, std::bitset<64 * 64>> squares_;
        };

        // Whether most of an object hangs over ground where one can walk.
        bool MostlyWalkable(const std::vector<ModelShape>& shapes, const Object& object, const Walkable& walkable)
        {
            const auto rotation = ogc::NgioReferenceRotation(object.angles);
            const auto place = [&](const std::array<float, 3>& v) {
                std::array<float, 3> out{};
                for (std::size_t i = 0; i < 3; ++i) {
                    out[i] = (rotation[i][0] * v[0] + rotation[i][1] * v[1] + rotation[i][2] * v[2]) * object.scale * object.squeeze[i] +
                        object.position[i];
                }
                return out;
            };
            double all = 0, over = 0;
            for (const auto& shape : shapes) {
                for (const auto& t : shape.triangles) {
                    const auto a = place(shape.vertices[t[0]].position), b = place(shape.vertices[t[1]].position), c = place(shape.vertices[t[2]].position);
                    const std::array<double, 3> u{ b[0] - a[0], b[1] - a[1], b[2] - a[2] }, v{ c[0] - a[0], c[1] - a[1], c[2] - a[2] };
                    const double x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2], z = u[0] * v[1] - u[1] * v[0];
                    const double area = std::sqrt(x * x + y * y + z * z);
                    constexpr int kSteps = 6;  // each of the points a little inside
                    for (int i = 0; i < kSteps; ++i) {
                        for (int j = 0; j < kSteps - i; ++j) {
                            const double p = (i + 1.0 / 3) / kSteps, q = (j + 1.0 / 3) / kSteps;
                            all += area;
                            if (walkable.At(float(a[0] + u[0] * p + v[0] * q), float(a[1] + u[1] * p + v[1] * q))) over += area;
                        }
                    }
                }
            }
            return over * 2 > all;
        }

        // Cuts off what of a city's thing hangs over ground where one can walk.
        void DropWalkable(ModelShape& shape, const Walkable& walkable, const std::array<float, 3>& corner)
        {
            constexpr float kPiece = 256;
            const auto over = [&](const std::array<float, 3>& p) { return walkable.At(p[0] + corner[0], p[1] + corner[1]); };
            // Only what is partly over it is cut into pieces.
            const bool touches = std::any_of(shape.triangles.begin(), shape.triangles.end(), [&](const auto& t) {
                const auto &a = shape.vertices[t[0]].position, &b = shape.vertices[t[1]].position, &c = shape.vertices[t[2]].position;
                for (int u = 0; u <= 8; ++u) {
                    for (int v = 0; v <= 8 - u; ++v) {
                        std::array<float, 3> p{};
                        for (std::size_t i = 0; i < 2; ++i) p[i] = a[i] + (b[i] - a[i]) * float(u) / 8 + (c[i] - a[i]) * float(v) / 8;
                        if (over(p)) return true;
                    }
                }
                return false;
            });
            if (!touches) return;
            auto open = std::move(shape.triangles);
            shape.triangles.clear();
            std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> middles;
            while (!open.empty()) {
                const auto t = open.back();
                open.pop_back();
                std::size_t longest = 0;
                float most = -1;
                for (std::size_t k = 0; k < 3; ++k) {
                    const auto &a = shape.vertices[t[k]].position, &b = shape.vertices[t[(k + 1) % 3]].position;
                    const float length = std::hypot(a[0] - b[0], a[1] - b[1]);
                    if (length > most) {
                        most = length;
                        longest = k;
                    }
                }
                if (most > kPiece) {
                    const auto a = t[longest], b = t[(longest + 1) % 3], c = t[(longest + 2) % 3];
                    const auto [found, added] = middles.try_emplace({ std::min(a, b), std::max(a, b) }, std::uint32_t(shape.vertices.size()));
                    if (added) {
                        ShapeVertex middle;
                        const auto &p = shape.vertices[a], &q = shape.vertices[b];
                        const auto half = [](const auto& one, const auto& other, auto& out) {
                            for (std::size_t i = 0; i < out.size(); ++i) out[i] = (one[i] + other[i]) / 2;
                        };
                        half(p.position, q.position, middle.position);
                        half(p.normal, q.normal, middle.normal);
                        half(p.tangent, q.tangent, middle.tangent);
                        half(p.bitangent, q.bitangent, middle.bitangent);
                        half(p.uv, q.uv, middle.uv);
                        half(p.color, q.color, middle.color);
                        shape.vertices.push_back(middle);
                    }
                    open.push_back({ a, found->second, c });
                    open.push_back({ found->second, b, c });
                    continue;
                }
                std::array<float, 3> centre{};
                for (const auto k : t) {
                    for (std::size_t i = 0; i < 2; ++i) centre[i] += shape.vertices[k].position[i] / 3;
                }
                if (!over(centre)) shape.triangles.push_back(t);
            }
        }

        // The Strip and Freeside are bigger than the gaps the game leaves for them in the
        // Mojave. This makes them fit: from the gates of Freeside, and the casinos' stand-ins.
        // An approximation. Without the casinos, whose stand-ins stay.
        std::optional<std::vector<Object>> SqueezedCity(const std::string& name, const std::vector<Object>& city)
        {
            struct Place
            {
                std::array<float, 3> squeeze, offset;
                std::array<float, 4> gap;  // west, south, east, north
            };
            constexpr Place strip{ { 0.512f, 1.063f, 1 }, { -20656, 90045, 3360 }, { -26600, 80000, -15200, 103000 } };
            constexpr Place freeside{ { 0.5967f, 0.5967f, 0.5967f }, { -15175, 107309, 3765 }, { -22000, 99500, -8000, 113000 } };
            const auto lower = [&] {
                std::string out = name;
                for (auto& c : out) c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
                return out;
            }();
            const Place* place = lower == "thestripworldnew" ? &strip : lower.starts_with("freeside") ? &freeside : nullptr;
            if (!place) return std::nullopt;
            std::vector<Object> out;
            for (auto object : city) {
                bool standIn = false;
                for (const char* part : { "lucky38", "lucky_38", "thetops", "topswindow", "gamorrah", "gomorrah", "ultralux", "_wl.", "-wl.", "\\nv_mr", "monorail",
                         "freesidesign" }) {
                    standIn |= object.model.find(part) != std::string::npos;
                }
                if (standIn) continue;
                for (std::size_t i = 0; i < 3; ++i) object.position[i] = object.position[i] * place->squeeze[i] + place->offset[i];
                object.squeeze = place->squeeze;
                const auto& gap = place->gap;
                if (object.position[0] < gap[0] || object.position[1] < gap[1] || object.position[0] > gap[2] || object.position[1] > gap[3]) continue;
                out.push_back(std::move(object));
            }
            return out;
        }

        // Our own model: fewer triangles, with the colours of its textures at the points. As
        // many go as leave it within `error` units of the real one, but not below kFewest.
        std::vector<ModelShape> SimplifiedModel(const std::vector<ModelShape>& shapes, float error, std::size_t fewest = kFewest,
            bool dropSmall = false)
        {
            const auto [positions, originals, indices] = Simplify(shapes, error, fewest, dropSmall);
            if (indices.empty()) return {};

            // A point has a normal for each of the six ways its triangles face: edges stay sharp.
            ModelShape out;
            out.texture = kWhite;
            std::map<std::pair<unsigned, int>, std::uint32_t> corners;
            for (std::size_t t = 0; t < indices.size(); t += 3) {
                const auto &a = positions[indices[t]], &b = positions[indices[t + 1]], &c = positions[indices[t + 2]];
                std::array<float, 3> e{}, f{};
                for (std::size_t i = 0; i < 3; ++i) {
                    e[i] = b[i] - a[i];
                    f[i] = c[i] - a[i];
                }
                const std::array<float, 3> normal{ e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0] };
                std::size_t axis = 0;
                for (std::size_t i = 1; i < 3; ++i) {
                    if (std::abs(normal[i]) > std::abs(normal[axis])) axis = i;
                }
                std::array<std::uint32_t, 3> triangle{};
                for (std::size_t k = 0; k < 3; ++k) {
                    const auto index = indices[t + k];
                    const auto [found, added] = corners.try_emplace({ index, int(axis) * 2 + (normal[axis] < 0) }, std::uint32_t(out.vertices.size()));
                    if (added) {
                        ShapeVertex v;
                        v.position = positions[index];
                        v.color = {};
                        for (const auto* original : originals[index]) {
                            for (std::size_t i = 0; i < 3; ++i) v.color[i] += original->color[i];
                        }
                        for (auto& value : v.color) value /= float(originals[index].size());
                        v.uv = { 0.5f, 0.5f };
                        out.vertices.push_back(v);
                    }
                    for (std::size_t i = 0; i < 3; ++i) out.vertices[found->second].normal[i] += normal[i];
                    triangle[k] = found->second;
                }
                out.triangles.push_back(triangle);
            }
            for (auto& v : out.vertices) {
                const float length = std::sqrt(v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] + v.normal[2] * v.normal[2]);
                if (!(length > 0)) v.normal = { 0, 0, 1 };
                else for (auto& value : v.normal) value /= length;
            }
            AddDirections(out);
            if (out.triangles.empty()) return {};
            return { std::move(out) };
        }

        std::vector<ModelShape> SimplifiedForMany(const std::vector<ModelShape>& shapes, float scale, std::size_t copies, const Detail& detail)
        {
            auto out = SimplifiedModel(shapes, detail.error / scale);
            // Rubble that lies about a thousand times is coarser, but not more than from far.
            for (float error = detail.error * 1.5f; error <= detail.farError && SizeOf(shapes) * scale < kPlainFar && !out.empty() &&
                 out[0].triangles.size() * copies > kMostOfModel; error *= 1.5f) {
                auto coarser = SimplifiedModel(shapes, error / scale, kFewestFar, true);
                if (coarser.empty()) break;
                out = std::move(coarser);
            }
            return out;
        }

        // Some models for afar lack a wing or the roofs of the real one: then ours is better, if it has more.
        void MakeWhole(Model& model, const std::vector<ModelShape>& real, float scale, std::size_t copies, Skins& skins,
            const std::vector<ogc::AssetSourcePtr>& assets, const Detail& detail)
        {
            scale = std::max(scale, 0.1f);
            auto shapes = real;
            std::erase_if(shapes, [](const ModelShape& shape) { return shape.texture.empty() || shape.decal; });
            const float size = SizeOf(shapes);
            if (size * scale < kSmallest) return;
            const float near = std::max(kBesideReal / scale, size * kPartOfReal);
            const double lacking = Lacking(model.shapes, shapes, skins, near);
            if (lacking < kMostLacking) return;
            PaintModel(shapes, assets, model.notes);
            auto own = SimplifiedForMany(shapes, scale, copies, detail);
            const double less = own.empty() ? 1.0 : Lacking(own, real, skins, near);
            if (less > lacking / 2) return;
            model.shapes = std::move(own);
            if (size * scale < kPlainFar) model.far = SimplifiedModel(shapes, detail.farError / scale, kFewestFar, true);
        }

        // Ruined walls and pillars can be crossed pictures too. Paths have small letters.
        bool IsPlant(const std::string& path)
        {
            for (const char* name : { "tree", "plant", "bush" }) {
                if (path.find(name) != std::string::npos) return true;
            }
            return false;
        }
    }

    std::vector<ModelShape> MakeTree(const std::vector<ModelShape>& real, float crown, float error,
        const std::vector<ogc::AssetSourcePtr>& assets, std::map<std::string, std::size_t>& notes)
    {
        std::vector<ModelShape> trunk, out;
        std::size_t all = 0;
        for (const auto& shape : real) {
            if (shape.blended || shape.tested) all += shape.triangles.size();
            else trunk.push_back(shape);
        }
        if (all == 0) return {};
        const double share = std::min(double(crown) / double(all), 1.0);
        for (const auto& shape : real) {
            if (!shape.blended && !shape.tested) continue;
            std::map<std::array<float, 3>, std::uint32_t> places;
            std::vector<std::uint32_t> parent, at;
            const auto root = [&](std::uint32_t i) {
                while (parent[i] != i) i = parent[i] = parent[parent[i]];
                return i;
            };
            for (const auto& vertex : shape.vertices) {
                for (const float value : vertex.position) {
                    if (!std::isfinite(value)) return {};
                }
                for (const float value : vertex.uv) {
                    if (!(value > -0.1f && value < 1.1f)) return {};
                }
                const auto [found, added] = places.try_emplace(vertex.position, std::uint32_t(parent.size()));
                if (added) parent.push_back(found->second);
                at.push_back(found->second);
            }
            for (const auto& t : shape.triangles) {
                for (const auto k : { t[1], t[2] }) parent[root(at[k])] = root(at[t[0]]);
            }
            std::map<std::uint32_t, std::vector<std::size_t>> cards;
            for (std::size_t t = 0; t < shape.triangles.size(); ++t) cards[root(at[shape.triangles[t][0]])].push_back(t);
            ModelShape left = shape;
            left.vertices.clear();
            left.triangles.clear();
            const float larger = std::min(float(1 / std::sqrt(share)), kLargerLeaves);
            double due = 0.5;
            for (const auto& [id, triangles] : cards) {
                due += share;
                if (due < 1) continue;
                due -= 1;
                std::map<std::uint32_t, std::uint32_t> known;
                std::array<float, 3> middle{};
                for (const auto t : triangles) {
                    std::array<std::uint32_t, 3> triangle{};
                    for (std::size_t k = 0; k < 3; ++k) {
                        const auto from = shape.triangles[t][k];
                        const auto [found, added] = known.try_emplace(from, std::uint32_t(left.vertices.size()));
                        if (added) {
                            left.vertices.push_back(shape.vertices[from]);
                            for (std::size_t c = 0; c < 3; ++c) middle[c] += shape.vertices[from].position[c];
                        }
                        triangle[k] = found->second;
                    }
                    left.triangles.push_back(triangle);
                }
                for (const auto& [from, to] : known) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        auto& value = left.vertices[to].position[c];
                        const float center = middle[c] / float(known.size());
                        value = center + (value - center) * larger;
                    }
                }
            }
            AddDirections(left);
            if (!left.triangles.empty()) out.push_back(std::move(left));
        }
        PaintModel(trunk, assets, notes);
        for (auto& shape : SimplifiedModel(trunk, error, kTrunk)) out.push_back(std::move(shape));
        return out;
    }

    std::optional<std::array<int, 2>> NestedLodCorner(const World& world, const std::vector<ogc::AssetSourcePtr>& assets)
    {
        const auto file = ogc::ResolveDataAsset("LODSettings\\" + world.name + ".dlodsettings", assets);
        if (!file || file.bytes.size() < 24) return std::nullopt;
        std::int16_t corner[2];
        std::int32_t level;
        std::memcpy(corner, file.bytes.data() + 12, sizeof corner);
        std::memcpy(&level, file.bytes.data() + 20, sizeof level);
        if (level != kTile) return std::nullopt;
        return std::array<int, 2>{ corner[0], corner[1] };
    }

    ObjectLodCount WriteNestedObjectLod(const std::filesystem::path& data, const Game& game, const World& world,
        const std::vector<ogc::AssetSourcePtr>& assets, unsigned threads, std::map<std::string, std::size_t>& notes, LodDetail lodDetail)
    {
        const auto detail = DetailOf(lodDetail);
        ObjectLodCount total;
        const auto southWest = NestedLodCorner(world, assets);
        if (!southWest) {
            ++notes["no distant objects: no LODSettings with objects in tiles of 4 cells"];
            return total;
        }
        const auto [west, south] = *southWest;

        // Which objects: as xLODGen, those that are always there. And water, and cities.
        World seen;
        const auto always = [](const Object& object) {
            return (object.baseType == Tag("STAT") || object.baseType == Tag("SCOL") || object.baseType == Tag("ACTI") ||
                       object.baseType == Tag("MSTT") || object.baseType == Tag("DOOR")) &&
                (!object.parented || object.distant) && object.model.size() >= 5;
        };
        const auto addWater = [&](std::vector<Object>& to, Object object) {
            const auto color = world.waterColors.find(object.base);
            if (color == world.waterColors.end() || object.parented) return;
            char text[7];
            std::snprintf(text, sizeof text, "%02x%02x%02x", color->second[0], color->second[1], color->second[2]);
            object.model = std::string(kWater) + text + "\\" + object.model;
            to.push_back(std::move(object));
        };
        for (const auto& object : world.objects) {
            if (object.baseType == Tag("PWAT")) addWater(seen.objects, object);
            else if (always(object) && object.baseType != Tag("DOOR")) seen.objects.push_back(object);
        }
        for (const auto& [cell, height] : SmallLakes(world)) {
            const auto& color = world.lakeColors.at(cell);
            Object lake;
            lake.baseType = Tag("PWAT");
            char text[7];
            std::snprintf(text, sizeof text, "%02x%02x%02x", color[0], color[1], color[2]);
            lake.model = std::string(kWater) + text + "\\" + kCellWater;
            lake.position = { float(cell.second) * kCell, float(cell.first) * kCell, height - kUnderLake };
            seen.objects.push_back(std::move(lake));
        }
        std::set<std::string> ofCities;
        const Walkable walkable(world.walkable);
        std::map<std::string, std::vector<const Object*>> byName;
        std::map<std::string, std::vector<const Object*>> byFamily;
        for (const auto& object : world.objects) {
            byName[PlainName(object.model)].push_back(&object);
            if (!object.parented) byFamily[Family(object.model)].push_back(&object);
        }
        // The same thing, moved a little: up close it is where the worldspace has it.
        const auto known = [&](const Object& object) {
            const auto same = byName.find(PlainName(object.model));
            // Of a tower there is one; of pavements there are many side by side.
            const float reach = same != byName.end() && same->second.size() <= 3 ? kMoved : 64.0f;
            return same != byName.end() && std::any_of(same->second.begin(), same->second.end(), [&](const Object* other) {
                return std::hypot(other->position[0] - object.position[0], other->position[1] - object.position[1]) < reach;
            });
        };
        std::set<std::tuple<std::string, int, int, int>> taken;  // Freeside is several worldspaces with the same streets
        for (const auto& [id, city] : world.cities) {
            auto& own = seen.cities[0];
            const auto name = world.cityNames.find(id);
            auto placed = SqueezedCity(name == world.cityNames.end() ? std::string{} : name->second, city);
            if (!placed) placed = CityInPlace(world.objects, city);
            std::vector<char> twice;
            std::vector<const Object*> left;
            for (const auto& object : *placed) {
                twice.push_back(known(object));
                if (twice.back()) left.push_back(&object);
            }
            for (std::size_t i = 0; i < placed->size(); ++i) {
                auto& object = (*placed)[i];
                // What is up in a tower that is not shown here would hang in the air.
                const bool hangs = std::any_of(left.begin(), left.end(), [&](const Object* tower) {
                    return object.position[2] - tower->position[2] > kHigh &&
                        std::hypot(object.position[0] - tower->position[0], object.position[1] - tower->position[1]) < kMoved;
                });
                if (hangs) continue;
                const auto near = [&](std::size_t i) { return int(std::floor(object.position[i] / 16)); };
                if (walkable.At(object.position[0], object.position[1]) || twice[i] ||
                    !taken.emplace(object.model, near(0), near(1), near(2)).second) continue;
                if (object.baseType == Tag("PWAT")) {
                    addWater(seen.objects, object);
                } else if (always(object)) {
                    ofCities.insert(object.model);
                    own.push_back(std::move(object));
                }
            }
        }
        std::map<std::string, float> biggest;
        std::map<std::string, std::size_t> placed;
        const auto measure = [&](const std::vector<Object>& objects) {
            for (const auto& object : objects) {
                ++placed[object.model];
                auto& scale = biggest[object.model];
                scale = std::max(scale, object.scale);
            }
        };
        measure(seen.objects);
        for (const auto& [id, city] : seen.cities) measure(city);
        std::map<std::string, Model> models;
        Skins skins(assets);
        for (const auto& [path, scale] : biggest) models[path];
        std::vector<std::pair<const std::string, Model>*> list;
        for (auto& model : models) list.push_back(&model);
        Parallel(list.size(), threads, [&](std::size_t i) {
            const auto& path = list[i]->first;
            auto& model = list[i]->second;
            try {
                if (path.starts_with(kWater)) {
                    const auto file = path.substr(sizeof kWater - 1 + 7);
                    if (file == kCellWater) {
                        auto& shape = model.shapes.emplace_back();
                        for (const auto& [x, y] : { std::pair{ 0.0f, 0.0f }, { kCell, 0.0f }, { kCell, kCell }, { 0.0f, kCell } }) {
                            shape.vertices.emplace_back().position = { x, y, 0 };
                        }
                        shape.triangles = { { 0, 1, 2 }, { 0, 2, 3 } };
                    } else {
                        const auto water = ogc::ResolveGrassModelAsset(file, assets);
                        if (!water) return;
                        model.shapes = ReadModelShapes(game, water.bytes, true);
                    }
                    model.made = true;
                    const auto rgb = std::stoul(path.substr(sizeof kWater - 1, 6), nullptr, 16);
                    for (auto& shape : model.shapes) {
                        const auto geometry = std::move(shape);
                        shape = {};
                        shape.triangles = geometry.triangles;
                        shape.texture = kWhite;
                        for (const auto& vertex : geometry.vertices) {
                            auto& own = shape.vertices.emplace_back();
                            own.position = vertex.position;
                            own.uv = { 0.5f, 0.5f };
                            own.color = { float(rgb >> 16), float(rgb >> 8 & 255), float(rgb & 255) };
                        }
                        AddDirections(shape);
                    }
                    return;
                }
                const auto far = ogc::ResolveGrassModelAsset(path.substr(0, path.size() - 4) + "_lod.nif", assets);
                if (far) {
                    model.shapes = ReadModelShapes(game, far.bytes);
                    std::erase_if(model.shapes, [](const ModelShape& shape) { return shape.texture.empty(); });
                    for (auto& shape : model.shapes) {
                        AddDirections(shape);
                        CutRepeats(shape);
                    }
                    if (const auto near = ogc::ResolveGrassModelAsset(path, assets)) {
                        try {
                            auto real = ReadModelShapes(game, near.bytes, true);
                            if (!IsPlant(path) && !NotSolid(path)) MakeWhole(model, real, biggest.at(path), placed.at(path), skins, assets, detail);
                            PaintAnew(model, path, real, biggest.at(path), skins, detail);
                            const float size = SizeOf(model.shapes) * biggest.at(path);
                            if (!IsPlant(path) || !IsCrossed(model.shapes)) return;
                            std::erase_if(real, [](const ModelShape& shape) { return shape.texture.empty() || shape.decal; });
                            for (auto& shape : real) AddDirections(shape);
                            if (auto picture = PictureOfTree(real, skins, kTreePicture)) {
                                picture->shape.texture = picture->shape.normals = kPainted + path;
                                model.shapes = { std::move(picture->shape) };
                                model.painted = std::move(picture->picture);
                                model.paintedBumps = std::move(picture->bumps);
                            }
                            if (size >= kFarTree && detail.crown > 0) {
                                model.tree = MakeTree(real, size * detail.crown, detail.trunk / std::max(biggest.at(path), 0.1f), assets, model.notes);
                            }
                        } catch (const std::runtime_error&) {
                            // Its model for afar can do without.
                        }
                    }
                    return;
                }
                if (NotSolid(path)) return;
                const auto near = ogc::ResolveGrassModelAsset(path, assets);
                if (!near) return;
                auto shapes = ReadModelShapes(game, near.bytes, true);
                std::erase_if(shapes, [](const ModelShape& shape) { return shape.texture.empty() || shape.decal; });
                const float size = SizeOf(shapes);
                const bool ofCity = ofCities.contains(path);
                model.pavement = ofCity && IsFlat(shapes) &&
                    std::none_of(shapes.begin(), shapes.end(), [](const ModelShape& shape) { return shape.blended || shape.tested; });
                if (size * biggest.at(path) < (model.pavement ? kPavement : ofCity ? kCitySmallest : kSmallest)) return;
                const auto real = shapes;
                PaintModel(shapes, assets, model.notes);
                model.made = true;
                const float scale = std::max(biggest.at(path), 0.1f);
                model.shapes = SimplifiedForMany(shapes, scale, placed.at(path), detail);
                PaintAnew(model, path, real, biggest.at(path), skins, detail);
                if (size * scale < kPlainFar) model.far = SimplifiedModel(shapes, detail.farError / scale, kFewestFar, true);
            } catch (const std::runtime_error& error) {
                model.shapes.clear();
                model.error = error.what();
            }
        });
        // The Strip is squeezed more one way than the other. Its streets are, to have no gaps;
        // what stands on them keeps its shape.
        for (auto& [id, city] : seen.cities) {
            for (auto& object : city) {
                const auto [x, y, z] = object.squeeze;
                const auto& shapes = models.at(object.model).shapes;
                if (x == y || shapes.empty() || IsFlat(shapes)) continue;
                object.squeeze.fill(std::sqrt(x * y));
            }
        }
        const auto skinOf = [](const ModelShape& shape) { return Skin{ shape.texture, shape.alpha }; };
        std::map<Skin, std::string> normals{ { { kWhite, false }, {} } };
        std::map<std::string, float> sizes;
        for (const auto& [path, model] : models) {
            if (!model.error.empty()) ++notes["object with a model not read: " + model.error];
            for (const auto& [note, count] : model.notes) notes[note] += count;
            for (const auto* shapes : { &model.shapes, &model.tree }) {
                for (const auto& shape : *shapes) normals.try_emplace(skinOf(shape), shape.normals);
            }
            sizes[path] = SizeOf(model.shapes);
        }

        // The atlases.
        std::vector<std::pair<Skin, std::string>> names(normals.begin(), normals.end());
        std::vector<std::optional<Picture>> colors(names.size()), bumps(names.size());
        std::vector<char> clearSkin(names.size());
        const auto read = [&](const std::string& path) -> std::optional<Picture> {
            const auto asset = path.empty() ? ogc::AssetReadResult{} : ogc::ResolveTextureAsset(path, assets);
            return asset ? DecodeDds(asset.bytes) : std::nullopt;
        };
        Parallel(names.size(), threads, [&](std::size_t i) {
            if (names[i].first.first == kWhite) {
                colors[i] = Picture{ 32, 32, std::vector<std::uint8_t>(32 * 32 * 4, 255) };
            } else if (names[i].first.first.starts_with(kPainted)) {
                colors[i] = std::move(models.at(names[i].first.first.substr(sizeof kPainted - 1)).painted);
                clearSkin[i] = names[i].first.second;
            } else if ((colors[i] = read(names[i].first.first))) {
                clearSkin[i] = names[i].first.second || HasHoles(*colors[i]);
                const auto side = [&](int from) { return std::min(PowerOfTwo(from), detail.largestTexture); };
                colors[i] = (clearSkin[i] ? ResizedWithHoles : Resized)(*colors[i], side(colors[i]->width), side(colors[i]->height));
                for (std::size_t p = 3; !clearSkin[i] && p < colors[i]->pixels.size(); p += 4) colors[i]->pixels[p] = 255;
            }
            if (!colors[i]) return;
            const int width = std::max(colors[i]->width / 2, 1), height = std::max(colors[i]->height / 2, 1);
            const auto bump = names[i].second.starts_with(kPainted) ?
                std::move(models.at(names[i].second.substr(sizeof kPainted - 1)).paintedBumps) : read(names[i].second);
            if (bump) {
                bumps[i] = Resized(*bump, width, height);
                MakeUnit(*bumps[i]);
            } else {
                bumps[i] = Picture{ width, height, std::vector<std::uint8_t>(std::size_t(width) * std::size_t(height) * 4) };
                for (std::size_t p = 0; p < bumps[i]->pixels.size(); p += 4) {
                    bumps[i]->pixels[p] = bumps[i]->pixels[p + 1] = 128;
                    bumps[i]->pixels[p + 2] = 255;
                }
            }
        });
        std::vector<std::pair<Skin, Place>> all, solid, clear;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (!colors[i]) {
                ++notes["texture not read: " + names[i].first.first];
                continue;
            }
            all.push_back({ names[i].first, { 0, 0, colors[i]->width, colors[i]->height } });
            (clearSkin[i] ? clear : solid).push_back(all.back());
        }
        // One atlas while it is small. More need LOD Fixes; solid ones take half the memory.
        auto atlases = Packed(all, kOneAtlas, 1, true);
        if (atlases.empty()) {
            const auto fit = [&](std::vector<std::pair<Skin, Place>>& list, std::size_t most) {
                auto packed = Packed(list, kLargestAtlas, most, &list == &clear);
                while (packed.empty() && !list.empty()) {
                    ++notes["textures of distant objects made smaller, to fit their atlases"];
                    for (auto& [skin, place] : list) {
                        place.width = std::max(place.width / 2, std::min(place.width, 32));
                        place.height = std::max(place.height / 2, std::min(place.height, 32));
                    }
                    packed = Packed(list, kLargestAtlas, most, &list == &clear);
                }
                for (auto& atlas : packed) atlases.push_back(std::move(atlas));
            };
            fit(solid, detail.mostSolid);
            fit(clear, kMostClear);
        }
        std::map<Skin, std::pair<std::size_t, Place>> places;
        std::vector<std::string> atlasNames;
        for (std::size_t a = 0; a < atlases.size(); ++a) {
            for (const auto& [skin, place] : atlases[a].places) places[skin] = { a, place };
            atlasNames.push_back(world.name + ".Buildings" + (a > 0 ? "0" + std::to_string(a) : ""));
        }

        // Which object belongs to which tile, and to which cell in it.
        struct Tile
        {
            std::array<std::vector<const Object*>, kTile * kTile + 1> cells;  // and what always stays
        };
        std::map<std::tuple<int, int, bool>, Tile> tiles;
        const auto smallest = [&](const Object& object) { return models.at(object.model).pavement ? kPavement : kCitySmallest; };
        const auto shown = ObjectsWithCities(seen, [&](const Object& object) { return &models.at(object.model).shapes; },
            [&](const Object& object) {
                const float size = sizes.at(object.model) * object.scale;
                return models.at(object.model).made && size < kSmallest ? 0.0f : size;
            }, smallest);
        struct Choice
        {
            const Object* object;
            std::pair<int, int> tile;
            std::size_t cell;
            float size, landmark;
        };
        std::vector<Choice> choices;
        for (const auto& [object, inCity] : shown) {
            const auto& model = models.at(object->model);
            if (model.shapes.empty() || (model.made && sizes.at(object->model) * object->scale < (inCity ? smallest(*object) : kSmallest))) continue;
            if (inCity && MostlyWalkable(model.shapes, *object, walkable)) continue;
            if (inCity && !IsFlat(model.shapes)) {
                // Its wall can be another variant of the one the worldspace has there.
                const auto same = byFamily.find(Family(object->model));
                const float reach = sizes.at(object->model) * object->scale / 2;
                if (same != byFamily.end() && std::any_of(same->second.begin(), same->second.end(), [&](const Object* other) {
                        return std::hypot(other->position[0] - object->position[0], other->position[1] - object->position[1]) < reach;
                    })) continue;
                if (object->squeeze != std::array<float, 3>{ 1, 1, 1 } && walkable.Near(object->position[0], object->position[1], kRim)) continue;
            }
            const int x = int(std::floor(object->position[0] / kCell)) - west;
            const int y = int(std::floor(object->position[1] / kCell)) - south;
            if (x < 0 || y < 0) continue;
            // What a city has would go when one comes near, for the worldspace itself has nothing there.
            const auto cell = inCity ? std::size_t(kTile * kTile) : std::size_t(y % kTile + x % kTile * kTile);
            choices.push_back({ object, { y / kTile, x / kTile }, cell, sizes.at(object->model) * object->scale,
                !inCity && IsCrossed(model.shapes) ? kFarTree : detail.landmark });
            ++total.merged;
            total.listed += model.made;
        }

        // Which trees of a tile have branches, and what is shown from far: less of both where a
        // map has so much that the game could not hold it.
        std::set<const Object*> branched;
        float landmarks = 1;
        const auto far = [&](const Choice& choice) {
            // What a mod has a model for stays: other tools show it too.
            const float least = models.at(choice.object->model).made ? choice.landmark * landmarks : choice.landmark;
            return choice.object->important || choice.size >= least;
        };
        const auto points = [](const std::vector<ModelShape>& shapes) {
            std::size_t count = 0;
            for (const auto& shape : shapes) count += shape.vertices.size() * (shape.bothSides ? 2 : 1);
            return count;
        };
        std::map<std::pair<int, int>, std::vector<const Choice*>> trees;
        for (const auto& choice : choices) {
            if (!models.at(choice.object->model).tree.empty() && choice.size >= kFarTree) trees[choice.tile].push_back(&choice);
        }
        for (auto& [tile, list] : trees) {
            std::stable_sort(list.begin(), list.end(), [](const Choice* a, const Choice* b) { return a->size > b->size; });
        }
        std::size_t branches = detail.mostBranches;
        for (int step = 0;; ++step) {
            branched.clear();
            for (const auto& [tile, list] : trees) {
                std::size_t all = 0;
                for (const auto* choice : list) {
                    for (const auto& shape : models.at(choice->object->model).tree) all += shape.triangles.size() * (shape.bothSides ? 2 : 1);
                    if (all > branches) break;
                    branched.insert(choice->object);
                }
            }
            std::map<std::pair<int, int>, std::array<std::size_t, 2>> loads;
            for (const auto& choice : choices) {
                const auto& model = models.at(choice.object->model);
                auto& load = loads[choice.tile];
                load[0] += points(branched.contains(choice.object) ? model.tree : model.shapes);
                if (far(choice)) load[1] += points(model.far.empty() ? model.shapes : model.far);
            }
            std::size_t most = 0;
            for (const auto& [at, own] : loads) {
                std::size_t here = 0;
                for (const auto& [tile, load] : loads) {
                    const int away = std::max(std::abs(tile.first - at.first), std::abs(tile.second - at.second));
                    if (away <= kFarTiles) here += load[away > kNearTiles];
                }
                most = std::max(most, here);
            }
            if (most <= detail.mostPoints || step == kMostSteps) {
                if (step > 0) ++notes["map with less in the distance, to fit into the game's memory"];
                break;
            }
            branches = branches / 2;
            landmarks *= 1.1f;
        }
        for (const auto& choice : choices) {
            tiles[{ choice.tile.first, choice.tile.second, false }].cells[choice.cell].push_back(choice.object);
            if (far(choice)) tiles[{ choice.tile.first, choice.tile.second, true }].cells[choice.cell].push_back(choice.object);
        }

        const auto folder = data / "Meshes" / "landscape" / "LOD" / world.name / "Blocks";
        const auto pictures = data / "Textures" / "landscape" / "LOD" / world.name / "Blocks";
        std::filesystem::create_directories(folder);
        std::filesystem::create_directories(pictures);
        const auto write = [](const std::filesystem::path& path, const std::string& bytes) {
            std::ofstream out(path, std::ios::binary);
            out.write(bytes.data(), std::streamsize(bytes.size()));
            if (!out.flush()) throw std::runtime_error("cannot write " + path.string());
        };
        const auto nameOf = [&](int x, int y, bool high) {
            return world.name + ".Level4." + (high ? "High." : "") + "X" + std::to_string(west + x * kTile) + ".Y" +
                std::to_string(south + y * kTile) + ".nif";
        };
        // The game's own files would show our atlas: each gets one of ours, if need be an empty one.
        if (!world.lands.empty()) {
            int right = world.lands.begin()->first.second, top = world.lands.rbegin()->first.first;
            for (const auto& [cell, land] : world.lands) right = std::max(right, cell.second);
            for (int y = 0; south + y * kTile <= top; ++y) {
                for (int x = 0; west + x * kTile <= right; ++x) {
                    for (const bool high : { false, true }) {
                        const auto path = "Landscape\\LOD\\" + world.name + "\\Blocks\\" + nameOf(x, y, high);
                        if (ogc::ResolveGrassModelAsset(path, assets)) tiles[{ y, x, high }];
                    }
                }
            }
        }
        std::vector<std::string> textures;
        for (const auto& name : atlasNames) textures.push_back("Data\\Textures\\Landscape\\LOD\\" + world.name + "\\Blocks\\" + name);
        std::vector<std::pair<const std::tuple<int, int, bool>, Tile>*> jobs;
        for (auto& tile : tiles) jobs.push_back(&tile);
        std::vector<std::size_t> pieces(jobs.size());
        Parallel(jobs.size(), threads, [&](std::size_t i) {
            const auto [ty, tx, high] = jobs[i]->first;
            const std::array<float, 3> corner{ float(west + tx * kTile) * kCell, float(south + ty * kTile) * kCell, 0 };
            std::vector<Shape> shapes(atlases.size());
            std::vector<std::size_t> open(atlases.size());  // the shape each atlas is filling
            for (std::size_t a = 0; a < atlases.size(); ++a) shapes[a].atlas = open[a] = a;
            for (std::size_t cell = 0; cell <= kTile * kTile; ++cell) {
                for (auto& shape : shapes) shape.segments[cell] = std::uint32_t(shape.triangles.size());
                for (const auto* object : jobs[i]->second.cells[cell]) {
                    const auto rotation = ogc::NgioReferenceRotation(object->angles);
                    const auto turn = [&](const std::array<float, 3>& v) {
                        std::array<float, 3> out{};
                        for (std::size_t r = 0; r < 3; ++r) out[r] = rotation[r][0] * v[0] + rotation[r][1] * v[1] + rotation[r][2] * v[2];
                        return out;
                    };
                    const auto& model = models.at(object->model);
                    for (auto part : !high && branched.contains(object) ? model.tree : high && !model.far.empty() ? model.far : model.shapes) {
                        const auto place = places.find(skinOf(part));
                        if (place == places.end()) continue;
                        const auto& [number, r] = place->second;
                        const auto& atlas = atlases[number];
                        for (auto& vertex : part.vertices) {
                            vertex.position = turn(vertex.position);
                            for (std::size_t c = 0; c < 3; ++c) {
                                vertex.position[c] = vertex.position[c] * object->scale * object->squeeze[c] + object->position[c] - corner[c];
                            }
                            vertex.normal = turn(vertex.normal);
                            if (object->squeeze != std::array<float, 3>{ 1, 1, 1 }) {
                                float length = 0;
                                for (std::size_t c = 0; c < 3; ++c) {
                                    vertex.normal[c] /= object->squeeze[c];
                                    length += vertex.normal[c] * vertex.normal[c];
                                }
                                for (auto& value : vertex.normal) value /= std::max(std::sqrt(length), 1e-6f);
                            }
                            vertex.tangent = turn(vertex.tangent);
                            vertex.bitangent = turn(vertex.bitangent);
                            // Half a pixel from the edge: beside it is another texture.
                            vertex.uv[0] = (float(r.x) + 0.5f + std::clamp(vertex.uv[0], 0.0f, 1.0f) * float(r.width - 1)) / float(atlas.width);
                            vertex.uv[1] = (float(r.y) + 0.5f + std::clamp(vertex.uv[1], 0.0f, 1.0f) * float(r.height - 1)) / float(atlas.height);
                        }
                        // A pond's corners are in the ground around it.
                        if (!object->model.starts_with(kWater)) DropBuried(part, world, corner, true);
                        if (cell == kTile * kTile) DropWalkable(part, walkable, corner);
                        if (part.bothSides) {
                            const auto count = std::uint32_t(part.vertices.size());
                            for (std::uint32_t v = 0; v < count; ++v) {
                                auto back = part.vertices[v];
                                for (auto& value : back.normal) value = -value;
                                part.vertices.push_back(back);
                            }
                            for (std::size_t t = 0, all = part.triangles.size(); t < all; ++t) {
                                const auto [a, b, c] = part.triangles[t];
                                part.triangles.push_back({ a + count, c + count, b + count });
                            }
                        }
                        std::vector<std::int64_t> index(part.vertices.size(), -1);
                        for (const auto& triangle : part.triangles) {
                            if (shapes[open[number]].vertices.size() + 3 > kMost || shapes[open[number]].triangles.size() + 1 > kMost) {
                                open[number] = shapes.size();
                                shapes.emplace_back().atlas = number;
                                std::fill(index.begin(), index.end(), -1);
                            }
                            auto& shape = shapes[open[number]];
                            std::array<std::uint16_t, 3> out;
                            for (std::size_t k = 0; k < 3; ++k) {
                                auto& at = index[triangle[k]];
                                if (at < 0) {
                                    at = std::int64_t(shape.vertices.size());
                                    shape.vertices.push_back(part.vertices[triangle[k]]);
                                }
                                out[k] = std::uint16_t(at);
                            }
                            shape.triangles.push_back(out);
                        }
                    }
                }
            }
            for (auto& shape : shapes) shape.segments[kTile * kTile + 1] = std::uint32_t(shape.triangles.size());
            std::erase_if(shapes, [](const Shape& shape) { return shape.triangles.empty(); });
            if (shapes.empty()) {
                shapes.emplace_back();
                shapes[0].vertices.assign(3, {});
                shapes[0].triangles = { { 0, 1, 2 } };
                shapes[0].segments[kTile * kTile] = shapes[0].segments[kTile * kTile + 1] = 1;
            }
            pieces[i] = shapes.size();
            write(folder / nameOf(tx, ty, high), BlockNif(shapes, textures, corner));
        });
        for (const auto count : pieces) {
            if (count > 1) ++notes["file of distant objects that needs the plugin LOD Fixes"];
        }
        total.meshes = jobs.size();

        for (std::size_t a = 0; a < atlases.size(); ++a) {
            for (const bool bump : { false, true }) {
                const auto& atlas = atlases[a];
                const int part = bump ? 2 : 1;
                Picture picture{ atlas.width / part, atlas.height / part, {} };
                picture.pixels.resize(std::size_t(picture.width) * std::size_t(picture.height) * 4);
                Parallel(names.size(), threads, [&](std::size_t i) {
                    const auto place = atlas.places.find(names[i].first);
                    if (place == atlas.places.end()) return;
                    const auto& r = place->second;
                    const auto own = (!bump && clearSkin[i] ? ResizedWithHoles : Resized)(bump ? *bumps[i] : *colors[i], std::max(r.width / part, 1), std::max(r.height / part, 1));
                    for (int y = 0; y < own.height; ++y) {
                        std::memcpy(&picture.pixels[(std::size_t(r.y / part + y) * std::size_t(picture.width) + std::size_t(r.x / part)) * 4],
                            &own.pixels[std::size_t(y) * std::size_t(own.width) * 4], std::size_t(own.width) * 4);
                    }
                });
                write(pictures / (atlasNames[a] + (bump ? "_n.dds" : ".dds")),
                    EncodeDds(std::move(picture), bump || atlas.transparent, threads, bump));
            }
        }
        return total;
    }
}
