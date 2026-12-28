#include "ogc/fallout4/ObjectLod.h"

#include "ogc/collision/NgioCollisionWorld.h"
#include "ogc/fallout4/LodModel.h"
#include "ogc/gamebryo/DrawOrder.h"
#include "ogc/gamebryo/LodParts.h"
#include "ogc/gamebryo/Placement.h"
#include "ogc/gamebryo/Objects.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <unordered_map>

namespace ogc::fallout4
{
    namespace
    {
        using namespace gamebryo;
        using namespace gamebryo::lod;
        using Vec = std::array<float, 3>;
        using Turn = std::array<Vec, 3>;

        constexpr float kCell = 4096;
        constexpr std::size_t kLevels = 4;
        constexpr int kLargestAtlas = 16384;
        constexpr std::size_t kMost = 65535;  // points of one shape

        struct Quality
        {
            Detail detail;
            // Units: what has no model for afar is shown in tiles of 4, 8, 16 and 32 cells from this size.
            std::array<float, kLevels> smallest;
            std::size_t mostOfModel;  // triangles of all copies of a model we make, on one map
            float smallestMade;  // the same at level 8 for cars, signs and the like, which stand out from the land
            std::size_t trunk, crown;  // of a tree at level 4; 0: pictures of it
            double fewestTwigs;        // the part of its twigs that stays; they get larger
            float unitsOfTriangle;  // a model we make has a triangle for each so many units of its size
            float smallestOfLand;   // rocks at level 4: there are very many
            std::size_t atlas;  // pixels
        };

        // Rims of the round towers are up to 60 units outside the game's model for afar, which is 700 large.
        constexpr float kReach = 10;
        // Units: a chimney is less than 150 from the flat card the game has for it.
        constexpr float kBeside = 40;

        // A pixel at 4K is some 4 units where distant objects begin, 26 where tiles of 8 cells do, and
        // 48 where those of 16 do, with the game's farthest settings.
        Quality QualityOf(LodDetail detail)
        {
            switch (detail) {
            case LodDetail::high: return { { 0, 4, 24, 12, 512, 0, 0, 0, 0, 1024, 1, kReach, kBeside, true }, { 250, 1200, 3000, 6000 }, 20'000, 400, 24, 28, 0.2, 25, 400, 1u << 28 };
            case LodDetail::low: return { { 0, 12, 40, 24, 256, 0, 0, 0, 0, 512, 1, kReach, kBeside, true }, { 700, 2500, 6000, 12000 }, 5'000, 1000, 0, 0, 0.5, 60, 1000, 1u << 26 };
            default: return { { 0, 6, 24, 16, 1024, 0, 0, 0, 0, 1024, 1, kReach, kBeside, true }, { 400, 1800, 4000, 8000 }, 8'000, 450, 12, 14, 0.1, 64, 900, 1u << 28 };
            }
        }

        // Of a model we make: triangles it may always have, and how much it may be off: a part of its
        // size, and of its width, or a trunk becomes a spike.
        constexpr std::size_t kFewestOwn = 24;
        // The same of smaller things at level 8, which are some 20 to 70 pixels wide there.
        constexpr std::size_t kSmallThing = 40;
        constexpr float kMostOffSmall = 0.1f, kPaintSmall = 3;
        constexpr float kMostOff = 0.08f, kMostOffWide = 0.25f, kMostOffBark = 0.15f;
        // Plants the game never shows from afar are shown from this size, in units, at each level.
        constexpr std::array<float, kLevels> kSmallestPlant{ 800, 1000, 2200, 1e9f };
        // Vines hang on trees, which look bare without them.
        constexpr std::array<float, kLevels> kSmallestVine{ 200, 400, 1e9f, 1e9f };
        constexpr float kLow = 1;  // of its width: lower plants are no pictures near by
        constexpr float kSmallestPaving = 150;
        constexpr int kTreePicture = 128, kNearTreePicture = 512;  // pixels a side; the near one at level 4
        constexpr double kMostlyHoles = 0.35;       // from here on a part is a lattice
        constexpr std::size_t kMostLatticed = 160;  // triangles of a part that is mostly holes
        constexpr std::size_t kMostLit = 1000;      // the same of lamps: a texture of one that repeats is cut up
        // A model for afar may cover this part of what one sees where the real one is open, such as a ruin
        // that is whole from afar. Looked at from this size on; near is this part of the size.
        // Holes in large things are seen from farther.
        constexpr double kMostCovered = 0.15, kMostCoveredLarge = 0.03;
        constexpr float kLargeCovering = 1500;
        constexpr float kSmallestCovering = 500, kPartOfCovered = 0.01f;
        constexpr std::size_t kMostItself = 6000;  // triangles of a real one that is shown as it is
        constexpr float kPaintFiner = 0.5f;
        constexpr double kMostUnlike = 7;           // of 255: from here on a model for afar is painted anew
        constexpr int kLargestLattice = 256;        // pixels

        // At each level: triangles for each unit of size, from where on a model is made simpler, and how much it may
        // be off, in units. The small ones are fine as they are: a sign lies a few units before its wall.
        constexpr std::array<float, kLevels> kThin{ 0.2f, 0.05f, 0.02f, 0.01f }, kOffThin{ 24, 26, 48, 96 };
        constexpr std::array<std::size_t, kLevels> kFewestThin{ 200, 60, 40, 24 };

        // A rock may be off by more, nobody knows its shape. In units.
        constexpr float kFarthestOff = 32, kUnitsOfTriangleLoose = 100, kThinLoose = 0.01f;
        constexpr double kMostDropped = 0.05;  // of the surface one sees
        constexpr std::size_t kMostToKeep = 80, kMostToKeepRare = 600, kMostToKeepAll = 1500;  // triangles of a model, of a rare one, and of all its copies
        constexpr float kSingle = 1.125f;
        constexpr std::size_t kFewestThinLoose = 60;

        constexpr float kSmallestSign = 150, kSignHigher = 4;  // units

        // What is a pole: in units, and how many times as long as thick.
        constexpr float kShortestPole = 150, kThinnestPole = 3, kThickestPole = 40, kSlender = 10;
        constexpr std::size_t kFewestOfPole = 6, kMostPoles = 40;

        // The middle one of its three sides.
        float WidthOf(const std::vector<ModelShape>& shapes)
        {
            Vec low{ 1e30f, 1e30f, 1e30f }, high{ -1e30f, -1e30f, -1e30f };
            for (const auto& shape : shapes) {
                for (const auto& vertex : shape.vertices) {
                    for (std::size_t i = 0; i < 3; ++i) {
                        low[i] = std::min(low[i], vertex.position[i]);
                        high[i] = std::max(high[i], vertex.position[i]);
                    }
                }
            }
            Vec sides{ high[0] - low[0], high[1] - low[1], high[2] - low[2] };
            std::sort(sides.begin(), sides.end());
            return std::max(sides[1], 0.0f);
        }

        // Poles, spokes and masts: thinner than what a model may be off, they would be gone. Each is taken out of `shapes`
        // and becomes three long sides.
        std::vector<ModelShape> Sticks(std::vector<ModelShape>& shapes, float scale)
        {
            struct Stick
            {
                Vec from, to, color;
                float half;
            };
            std::vector<std::pair<float, Stick>> found;  // by length
            struct Part
            {
                std::size_t shape;
                std::vector<std::size_t> triangles;
            };
            std::vector<Part> taken;
            for (std::size_t s = 0; s < shapes.size(); ++s) {
                const auto& shape = shapes[s];
                std::map<Vec, std::uint32_t> places;
                std::vector<std::uint32_t> at, parent;
                for (const auto& vertex : shape.vertices) {
                    const auto [place, added] = places.try_emplace(vertex.position, std::uint32_t(parent.size()));
                    if (added) parent.push_back(place->second);
                    at.push_back(place->second);
                }
                const auto root = [&](std::uint32_t i) {
                    while (parent[i] != i) i = parent[i] = parent[parent[i]];
                    return i;
                };
                for (const auto& t : shape.triangles) for (const auto k : { t[1], t[2] }) parent[root(at[k])] = root(at[t[0]]);
                std::map<std::uint32_t, std::vector<std::size_t>> parts;
                for (std::size_t t = 0; t < shape.triangles.size(); ++t) parts[root(at[shape.triangles[t][0]])].push_back(t);
                for (auto& [first, triangles] : parts) {
                    if (triangles.size() < kFewestOfPole) continue;
                    const auto each = [&](const auto& look) {
                        for (const auto t : triangles) for (const auto k : shape.triangles[t]) look(shape.vertices[k]);
                    };
                    const auto farthest = [&](const Vec& from) {
                        Vec best = from;
                        float most = 0;
                        each([&](const auto& vertex) {
                            float d = 0;
                            for (std::size_t c = 0; c < 3; ++c) d += (vertex.position[c] - from[c]) * (vertex.position[c] - from[c]);
                            if (d > most) most = d, best = vertex.position;
                        });
                        return best;
                    };
                    Stick stick{};
                    stick.from = farthest(shape.vertices[shape.triangles[triangles[0]][0]].position);
                    stick.to = farthest(stick.from);
                    Vec along{};
                    float length = 0;
                    for (std::size_t c = 0; c < 3; ++c) along[c] = stick.to[c] - stick.from[c], length += along[c] * along[c];
                    length = std::sqrt(length);
                    if (!(length * scale >= kShortestPole)) continue;
                    for (auto& value : along) value /= length;
                    // From corner to corner it is a little askew: the middle of what lies beside it is the pole.
                    double count = 0;
                    std::array<double, 3> middle{}, color{};
                    each([&](const auto& vertex) {
                        for (std::size_t c = 0; c < 3; ++c) middle[c] += vertex.position[c], color[c] += vertex.color[c];
                        ++count;
                    });
                    float half = 0;
                    each([&](const auto& vertex) {
                        float on = 0, off = 0;
                        for (std::size_t c = 0; c < 3; ++c) on += (vertex.position[c] - float(middle[c] / count)) * along[c];
                        for (std::size_t c = 0; c < 3; ++c) {
                            const float d = vertex.position[c] - float(middle[c] / count) - along[c] * on;
                            off += d * d;
                        }
                        half = std::max(half, std::sqrt(off));
                    });
                    if (half * 2 * kSlender > length || half * 2 * scale < kThinnestPole || half * 2 * scale > kThickestPole) continue;
                    float ends[2]{};
                    for (std::size_t c = 0; c < 3; ++c) {
                        ends[0] += (stick.from[c] - float(middle[c] / count)) * along[c];
                        ends[1] += (stick.to[c] - float(middle[c] / count)) * along[c];
                    }
                    for (std::size_t c = 0; c < 3; ++c) {
                        stick.from[c] = float(middle[c] / count) + along[c] * ends[0];
                        stick.to[c] = float(middle[c] / count) + along[c] * ends[1];
                        stick.color[c] = float(color[c] / count);
                    }
                    stick.half = half;
                    found.push_back({ length, stick });
                    taken.push_back({ s, std::move(triangles) });
                }
            }
            if (found.empty()) return {};
            std::vector<std::size_t> order(found.size());
            for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
            std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return found[a].first > found[b].first; });
            order.resize(std::min(order.size(), kMostPoles));
            ModelShape out;
            out.texture = kWhite;
            std::vector<std::vector<char>> gone(shapes.size());
            for (std::size_t s = 0; s < shapes.size(); ++s) gone[s].resize(shapes[s].triangles.size());
            for (const auto i : order) {
                for (const auto t : taken[i].triangles) gone[taken[i].shape][t] = 1;
                const auto& stick = found[i].second;
                Vec along{};
                for (std::size_t c = 0; c < 3; ++c) along[c] = (stick.to[c] - stick.from[c]) / found[i].first;
                std::size_t least = 0;
                for (std::size_t c = 1; c < 3; ++c) if (std::abs(along[c]) < std::abs(along[least])) least = c;
                Vec side{}, up{};
                side[least] = 1;
                for (std::size_t c = 0; c < 3; ++c) side[c] -= along[least] * along[c];
                const float length = std::sqrt(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
                for (auto& value : side) value /= length;
                for (std::size_t c = 0; c < 3; ++c) up[c] = along[(c + 1) % 3] * side[(c + 2) % 3] - along[(c + 2) % 3] * side[(c + 1) % 3];
                constexpr std::array<std::array<float, 2>, 3> kCorners{ { { 1, 0 }, { -0.5f, 0.8660254f }, { -0.5f, -0.8660254f } } };
                for (std::size_t k = 0; k < 3; ++k) {
                    const auto &a = kCorners[k], &b = kCorners[(k + 1) % 3];
                    const auto start = std::uint32_t(out.vertices.size());
                    for (const auto& [corner, end] : { std::pair(&a, &stick.from), { &b, &stick.from }, { &b, &stick.to }, { &a, &stick.to } }) {
                        gamebryo::ShapeVertex vertex;
                        for (std::size_t c = 0; c < 3; ++c) {
                            vertex.position[c] = (*end)[c] + (side[c] * (*corner)[0] + up[c] * (*corner)[1]) * stick.half;
                            vertex.normal[c] = side[c] * (a[0] + b[0]) + up[c] * (a[1] + b[1]);  // of length 1
                        }
                        vertex.color = stick.color;
                        vertex.uv = { 0.5f, 0.5f };
                        out.vertices.push_back(vertex);
                    }
                    out.triangles.push_back({ start, start + 1, start + 2 });
                    out.triangles.push_back({ start, start + 2, start + 3 });
                }
            }
            for (std::size_t s = 0; s < shapes.size(); ++s) {
                std::size_t t = 0;
                std::erase_if(shapes[s].triangles, [&](const auto&) { return gone[s][t++] != 0; });
            }
            std::erase_if(shapes, [](const ModelShape& shape) { return shape.triangles.empty(); });
            AddDirections(out);
            return { std::move(out) };
        }

        // Fewer triangles, and fewer still for what there is a lot of. `shapes` have their colours, `real` its textures.
        std::vector<ModelShape> Simpler(std::vector<ModelShape> shapes, const std::vector<ModelShape>& real, float scale, std::size_t copies, bool loose,
            const Quality& quality, gamebryo::Skins& skins)
        {
            float most = std::min(SizeOf(shapes) * kMostOff, WidthOf(shapes) * kMostOffWide) * scale;
            if (!loose) most = std::min(most, kFarthestOff);
            const auto wanted = std::max(kFewestOwn, std::size_t(SizeOf(shapes) * scale / (loose ? std::max(kUnitsOfTriangleLoose, quality.unitsOfTriangle) : quality.unitsOfTriangle)));
            auto sticks = Sticks(shapes, scale);
            std::vector<std::vector<ModelShape>> steps;
            for (float error = std::min(quality.detail.error, std::max(most, 1.0f)); !shapes.empty(); error *= 1.5f) {
                auto next = SimplifiedModel(shapes, error / scale, kFewestOwn, true);
                if (next.empty()) break;
                const auto left = next[0].triangles.size();
                next.insert(next.end(), sticks.begin(), sticks.end());
                steps.push_back(std::move(next));
                if ((left * copies <= quality.mostOfModel && left <= wanted) || error * 1.5f > most) break;
            }
            if (steps.empty()) return sticks;
            // A simplifier drops walls when it has too few triangles. Then the last step that has them is better.
            if (!loose && steps.size() > 1) {
                const float near = std::min(kFarthestOff / scale, SizeOf(real) * kMostOff);
                const double least = Lacking(steps.front(), real, skins, near);
                // Not at any price: a car has seats and a floor. What is rare may cost more.
                const auto dear = std::max({ wanted * 2, kMostToKeep, std::min(kMostToKeepAll / std::max<std::size_t>(copies, 1), kMostToKeepRare) });
                while (steps.size() > 1 && steps[steps.size() - 2][0].triangles.size() <= dear &&
                       Lacking(steps.back(), real, skins, near) > least + kMostDropped) steps.pop_back();
            }
            return std::move(steps.back());
        }

        constexpr std::uint32_t Tag(const char (&t)[5])
        {
            return std::uint32_t(std::uint8_t(t[0])) | std::uint32_t(std::uint8_t(t[1])) << 8 |
                std::uint32_t(std::uint8_t(t[2])) << 16 | std::uint32_t(std::uint8_t(t[3])) << 24;
        }

        // Light, smoke, water and what hangs in the air.
        bool NotSolid(const std::string& path)
        {
            for (const char* start : { "effects\\", "markers\\", "sky\\", "water\\", "actors\\", "interface\\" }) {
                if (path.starts_with(start)) return true;
            }
            for (const char* part : { "\\effects\\", "\\fx", "marker", "lightbeam", "godray", "fogplane", "\\kelp" }) {
                if (path.find(part) != std::string::npos) return true;
            }
            return false;
        }

        bool IsBush(const std::string& path) { return path.find("\\plants\\") != std::string::npos; }

        // Slabs, kerbs and paths: each is small, but they lie side by side and are seen as one.
        bool IsPaving(const std::string& path)
        {
            for (const char* part : { "\\sidewalks\\", "\\roads\\", "\\rwpiecesw" }) {
                if (path.find(part) != std::string::npos) return true;
            }
            return false;
        }

        // Two crossed pictures of a hedge are a cross, seen from above.
        bool IsLow(const std::vector<ModelShape>& shapes)
        {
            Vec low{ 1e9f, 1e9f, 1e9f }, high{ -1e9f, -1e9f, -1e9f };
            for (const auto& shape : shapes) for (const auto& vertex : shape.vertices) for (std::size_t c = 0; c < 3; ++c) {
                low[c] = std::min(low[c], vertex.position[c]);
                high[c] = std::max(high[c], vertex.position[c]);
            }
            return high[2] - low[2] < kLow * std::max(high[0] - low[0], high[1] - low[1]);
        }

        // Rocks and rubble look like the land around them.
        bool IsOfLand(const std::string& path)
        {
            for (const char* part : { "\\rocks\\", "\\forest\\", "mound", "cliff", "rubble" }) {
                if (path.find(part) != std::string::npos) return true;
            }
            return false;
        }

        // Nobody knows the shape of a heap either, and slabs are flat. Raised roads are not: they have railings.
        bool IsLoose(const std::string& path)
        {
            const bool raised = path.find("overpass") != std::string::npos || path.find("bridge") != std::string::npos || path.find("raised") != std::string::npos;
            return IsOfLand(path) || (IsPaving(path) && !raised) || path.find("pile") != std::string::npos;
        }

        // How a base object looks where it stands: what models it has, and in what materials.
        struct LookKey
        {
            std::string real;
            std::array<std::string, kLevels> far;
            std::uint32_t materials{};
            float palette{ -1 };
            auto operator<=>(const LookKey&) const = default;
        };

        struct Look
        {
            float largest{};       // scale
            std::size_t copies{};
            float size{};          // of the real one
            std::vector<Model> models;                  // each other than the others
            std::array<int, kLevels> of{ -1, -1, -1, -1 };  // which of them a level shows
            std::string error;
        };

        struct Placement
        {
            const std::pair<const LookKey, Look>* look{};
            Vec position{};
            Turn turn{};
            float scale{};
            std::uint32_t toggle{};
            std::array<bool, kLevels> hidden{};  // a model for a whole group stands there
        };

        Vec Turned(const Turn& turn, const Vec& v)
        {
            Vec out{};
            for (std::size_t r = 0; r < 3; ++r) out[r] = turn[r][0] * v[0] + turn[r][1] * v[1] + turn[r][2] * v[2];
            return out;
        }

        Turn Joined(const Turn& outer, const Turn& inner)
        {
            Turn out{};
            for (std::size_t r = 0; r < 3; ++r) {
                for (std::size_t c = 0; c < 3; ++c) {
                    for (std::size_t k = 0; k < 3; ++k) out[r][c] += outer[r][k] * inner[k][c];
                }
            }
            return out;
        }

        std::string Lower(std::string text)
        {
            for (auto& c : text) c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
            return text;
        }

        void Write(const std::filesystem::path& path, const std::string& bytes)
        {
            std::ofstream out(path, std::ios::binary);
            out.write(bytes.data(), std::streamsize(bytes.size()));
            if (!out.flush()) throw std::runtime_error("cannot write " + path.string());
        }

        // The south-west cell of the tiles.
        std::array<int, 2> CornerOf(const World& world, const std::vector<AssetSourcePtr>& assets)
        {
            if (const auto file = ResolveDataAsset("lodsettings\\" + Lower(world.name) + ".lod", assets); file && file.bytes.size() >= 4) {
                std::array<std::int16_t, 2> corner;
                std::memcpy(corner.data(), file.bytes.data(), sizeof corner);
                return { corner[0], corner[1] };
            }
            return { -96, -96 };
        }

        // What a texture of the atlases is made of.
        struct Source
        {
            std::string normals, gloss;
            Model* painted{};  // its pictures are taken from it
        };

        class Builder
        {
        public:
            Builder(const World& world, const std::vector<AssetSourcePtr>& plain, LodDetail detail, unsigned threads,
                std::map<std::string, std::size_t>& notes) :
                world_(world), records_(*world.distant), assets_(AddLooks(plain)), materials_(assets_), skins_(assets_, true),
                quality_(QualityOf(detail)), threads_(threads), notes_(notes)
            {}

            LodCount Build(const std::filesystem::path& data, const std::vector<int>& area)
            {
                const auto corner = CornerOf(world_, assets_);
                Collect(area);
                std::vector<std::pair<const LookKey, Look>*> list;
                for (auto& look : looks_) list.push_back(&look);
                Parallel(list.size(), threads_, [&](std::size_t i) {
                    try {
                        Prepare(list[i]->first, list[i]->second);
                        ThinForLevels(list[i]->second, IsLoose(list[i]->first.real));
                        for (auto& model : list[i]->second.models) {
                            if (!IsPlant(list[i]->first.real)) KeepSides(model);
                            HalveSides(model);
                            for (auto& shape : model.shapes) OrderForDrawing(shape.vertices, shape.triangles);
                        }
                    } catch (const std::runtime_error& error) {
                        list[i]->second.error = error.what();
                        list[i]->second.models.clear();
                        list[i]->second.of.fill(-1);
                    }
                });
                LodCount count;
                for (const auto& [key, look] : looks_) {
                    if (!look.error.empty()) ++notes_["object with a model not read: " + look.error];
                    for (const auto& model : look.models) {
                        for (const auto& [note, times] : model.notes) notes_[note] += times;
                        count.made += model.made;
                    }
                    count.models += look.models.size();
                }
                for (const auto& path : materials_.Missing()) ++notes_["material not read: " + path];
                const auto folder = data / "Textures" / "Terrain" / world_.name / "Objects";
                std::filesystem::create_directories(folder);
                skins_.Clear();
                ReturnMemory();
                WriteAtlases(folder, count);
                WriteTiles(data / "Meshes" / "Terrain" / world_.name / "Objects", corner, area, count);
                return count;
            }

        private:
            const Swaps* SwapsOf(std::uint32_t id) const
            {
                const auto found = records_.swaps.find(id);
                return found == records_.swaps.end() ? nullptr : &found->second;
            }

            // Lamps have a lit sheet and a dark one in the same place, each seen from its own side.
            // Only of what is made from the real one: the game's models for afar count on both sides.
            static void KeepSides(Model& model)
            {
                if (!model.made) return;
                for (auto& shape : model.shapes) shape.ownBacks |= shape.alpha && !shape.bothSides;
            }

            // Some mods have models for afar with thousands of triangles, and ours for near are shown farther away too.
            // Pictures of trees are as simple as can be.
            static void ThinForLevels(Look& look, bool loose)
            {
                const float scale = std::max(look.largest, 0.1f);
                const auto given = look.models.size();
                for (std::size_t level = 0; level < kLevels; ++level) {
                    const int from = look.of[level];
                    if (from < 0 || std::size_t(from) >= given) continue;
                    const auto& model = look.models[std::size_t(from)];
                    if (level == 0 && model.made) continue;  // it is as it should be there
                    std::size_t triangles = 0;
                    for (const auto& shape : model.shapes) triangles += shape.triangles.size();
                    const bool fine = level > 0 || !loose;
                    const auto most = std::max(fine ? kFewestThin[level] : kFewestThinLoose,
                        std::size_t(SizeOf(model.shapes) * scale * (fine ? kThin[level] : kThinLoose)));
                    if (triangles <= most) continue;
                    Model thin;
                    thin.shapes = model.shapes;
                    thin.made = model.made;
                    Thin(thin.shapes, most, kOffThin[level] / scale);
                    if (thin.shapes.empty()) continue;
                    look.of[level] = int(look.models.size());
                    look.models.push_back(std::move(thin));
                }
            }

            // The atlases of normals and shine have half the size: there is no use in keeping more.
            static void HalveSides(Model& model)
            {
                if (!model.painted) return;
                const int width = std::max(model.painted->width / 2, 1), height = std::max(model.painted->height / 2, 1);
                for (auto* side : { &model.paintedBumps, &model.paintedGloss }) if (*side) *side = Resized(**side, width, height);
            }

            void Collect(const std::vector<int>& area)
            {
                for (const auto& object : world_.objects) {
                    if (!area.empty()) {
                        const int x = int(std::floor(object.position[0] / kCell)), y = int(std::floor(object.position[1] / kCell));
                        constexpr int kLargestTile = 32;
                        if (x < area[0] - kLargestTile || y < area[1] - kLargestTile || x > area[2] + kLargestTile || y > area[3] + kLargestTile) continue;
                    }
                    const auto base = records_.bases.find(object.base);
                    if (base == records_.bases.end() || (base->second.marker && !base->second.distant)) continue;
                    std::array<bool, kLevels> hidden{};
                    if (const auto group = records_.bases.find(object.group); object.group != 0 && group != records_.bases.end()) {
                        for (std::size_t i = 0; i < kLevels; ++i) hidden[i] = !group->second.models[i].empty();
                    }
                    const auto turn = NgioReferenceRotation(object.angles);
                    if (base->second.type != Tag("SCOL")) {
                        Add(base->second, object.materials, object.position, turn, object.scale, object.toggle, hidden);
                        continue;
                    }
                    for (const auto& part : base->second.parts) {
                        const auto own = records_.bases.find(part.base);
                        if (own == records_.bases.end() || (own->second.marker && !own->second.distant)) continue;
                        for (const auto& place : part.places) {
                            Vec position = Turned(turn, { place[0], place[1], place[2] });
                            for (std::size_t i = 0; i < 3; ++i) position[i] = position[i] * object.scale + object.position[i];
                            Add(own->second, object.materials, position, Joined(turn, NgioReferenceRotation({ place[3], place[4], place[5] })),
                                object.scale * place[6], object.toggle, hidden);
                        }
                    }
                }
            }

            void Add(const DistantBase& base, std::uint32_t materials, const Vec& position, const Turn& turn, float scale,
                std::uint32_t toggle, const std::array<bool, kLevels>& hidden)
            {
                LookKey key;
                // A marker stands for a group of objects from level 8 on. Up close they are there themselves.
                if (!base.marker) key.real = base.model;
                if (base.distant) key.far = base.models;
                const bool listed = std::any_of(key.far.begin(), key.far.end(), [](const auto& path) { return !path.empty(); });
                if (!listed && (key.real.empty() || NotSolid(key.real) || (IsPlant(key.real) && quality_.crown == 0))) return;
                key.materials = materials != 0 ? materials : base.materials;
                if (!SwapsOf(key.materials)) key.materials = 0;
                key.palette = base.palette.value_or(-1.0f);
                auto& look = *looks_.try_emplace(key).first;
                look.second.largest = std::max(look.second.largest, scale);
                ++look.second.copies;
                placements_.push_back({ &look, position, turn, scale, toggle, hidden });
            }

            // Units: from this size on something without a model for this level is shown.
            float SmallestShown(const std::string& path, std::size_t level) const
            {
                if (path.find("vinehang") != std::string::npos) return kSmallestVine[level];
                if (IsPlant(path)) return kSmallestPlant[level];
                if (level < 2 && IsPaving(path)) return kSmallestPaving;
                if (level == 0 && IsOfLand(path)) return quality_.smallestOfLand;
                // A piece of a wall is small, but the wall is not.
                if (level == 0 && !path.starts_with("architecture\\") && !path.starts_with("interiors\\")) return quality_.smallest[0] * kSingle;
                return level == 1 && !IsOfLand(path) ? quality_.smallestMade : quality_.smallest[level];
            }

            std::vector<ModelShape> Read(const std::string& path, const LookKey& key, bool asPlaced)
            {
                const auto file = ResolveGrassModelAsset(path, assets_);
                if (!file) throw std::runtime_error(file.status == AssetReadStatus::notFound ? "file not found: " + path : file.error);
                const auto* swaps = SwapsOf(key.materials);
                auto shapes = ReadLodShapes(file.bytes, materials_, swaps ? *swaps : Swaps{},
                    key.palette >= 0 ? std::optional(key.palette) : std::nullopt, asPlaced);
                for (auto& shape : shapes) AddDirections(shape);
                return shapes;
            }

            void Prepare(const LookKey& key, Look& look)
            {
                const float scale = std::max(look.largest, 0.1f);
                std::vector<ModelShape> real;
                std::string error;
                try {
                    if (!key.real.empty()) real = Read(key.real, key, true);
                } catch (const std::runtime_error& problem) {
                    error = problem.what();
                }
                look.size = SizeOf(real);
                const bool solid = !real.empty() && !NotSolid(key.real) && !IsPlant(key.real);
                std::map<std::string, int> known;
                // A tree near enough to see its branches.
                if (!real.empty() && IsPlant(key.real) && !NotSolid(key.real)) {
                    auto bare = real;
                    std::erase_if(bare, [](const ModelShape& shape) { return shape.decal || shape.poster || shape.texture.empty(); });
                    const auto shown = [&](std::size_t level) { return !key.far[level].empty() || look.size * scale >= SmallestShown(key.real, level); };
                    const auto add = [&](std::size_t level, Model model) {
                        model.made = true;
                        look.of[level] = int(look.models.size());
                        look.models.push_back(std::move(model));
                    };
                    const auto picture = [&](std::size_t level, int side) {
                        auto drawn = PictureOfTree(bare, skins_, side);
                        if (!drawn) return;
                        LightFromAbove(drawn->shape);
                        // One looks through two pictures: each has less of the twigs' edges.
                        // Up close the edges are sharp, and thin twigs would go.
                        for (std::size_t i = 3; level > 0 && i < drawn->picture.pixels.size(); i += 4) {
                            drawn->picture.pixels[i] = std::uint8_t(drawn->picture.pixels[i] * 3 / 4);
                        }
                        Model model;
                        drawn->shape.texture = drawn->shape.normals = kPainted + Name(key, int(look.models.size()));
                        model.shapes = { std::move(drawn->shape) };
                        model.painted = std::move(drawn->picture);
                        model.paintedBumps = std::move(drawn->bumps);
                        add(level, std::move(model));
                    };
                    if (shown(0)) {
                        Model model;
                        // Bushes are a tangle of cards: a picture of them looks the same, with a thirtieth of the triangles.
                        if (quality_.crown > 0 && (!IsBush(key.real) || IsLow(bare))) {
                            model.shapes = ThinnedTree(bare, quality_.trunk, quality_.crown, WidthOf(bare) * kMostOffBark, quality_.fewestTwigs);
                        }
                        // A dense hedge has more twigs than a tree may.
                        for (const std::size_t more : { 3, 6 }) {  // times the twigs of a tree
                            if (!model.shapes.empty() || quality_.crown == 0 || !IsLow(bare)) break;
                            model.shapes = ThinnedTree(bare, quality_.trunk, quality_.crown * more, WidthOf(bare) * kMostOffBark, quality_.fewestTwigs / double(more));
                        }
                        for (auto& shape : model.shapes) for (auto& vertex : shape.vertices) vertex.color = { 255, 255, 255 };
                        if (model.shapes.empty()) picture(0, kNearTreePicture);
                        else add(0, std::move(model));
                    }
                    // Farther away it is less than 100 pixels high: two pictures of it do.
                    if (shown(1)) picture(1, kTreePicture);
                    if (shown(2)) look.of[2] = look.of[1];
                }
                for (std::size_t level = 0; level < kLevels; ++level) {
                    const auto& path = key.far[level];
                    if (path.empty() || look.of[level] >= 0) continue;
                    const auto [found, added] = known.try_emplace(path, int(look.models.size()));
                    if (added) {
                        Model model;
                        model.shapes = Read(path, key, true);
                        for (auto& shape : model.shapes) CutRepeats(shape);
                        auto detail = quality_.detail;
                        for (std::size_t i = 0; i < level; ++i) {  // it is seen from farther away
                            detail.paint *= 2;
                            detail.error *= 4;
                        }
                        detail.error = std::min(detail.error, detail.farError);
                        const auto given = model.shapes.size() == 1 ? model.shapes[0].texture : std::string{};
                        if (solid && level == 0) {
                            MakeWhole(model, real, scale, look.copies, skins_, assets_, detail);
                            if (MakeOpen(model, real, scale, look.copies, IsLoose(key.real))) {
                                look.of[level] = found->second;
                                look.models.push_back(std::move(model));
                                continue;
                            }
                        }
                        model.made = model.shapes.size() == 1 && model.shapes[0].texture == kWhite && given != kWhite;
                        if (model.made) for (auto& shape : Latticed(real, scale)) model.shapes.push_back(std::move(shape));
                        if (solid) {
                            // The game's own texture for afar is sharper, but often of another colour than the real thing.
                            const auto unlike = model.made ? std::nullopt : Unlike(model, real, scale, skins_, detail);
                            if (unlike) {  // it is seen beside those that are as sharp as the game's
                                detail.paint *= kPaintFiner;
                                detail.largestPaint = int(float(detail.largestPaint) / kPaintFiner);
                            }
                            if (model.made || (unlike && *unlike > kMostUnlike)) PaintAnew(model, Name(key, found->second), real, scale, skins_, detail);
                        }
                        look.models.push_back(std::move(model));
                    }
                    look.of[level] = found->second;
                }
                look.size = std::max(look.size, look.models.empty() ? 0.0f : SizeOf(look.models[0].shapes));
                if (!solid) {
                    if (look.models.empty() && !error.empty()) throw std::runtime_error(error);
                    return;
                }
                for (std::size_t level = 0; level < kLevels; ++level) {
                    if (look.of[level] >= 0 || look.size * scale < SmallestShown(key.real, level)) continue;
                    if (level == 1 && look.of[0] >= 0 && look.size * scale < quality_.smallest[1]) {
                        if (auto small = SmallThing(key, real, scale, int(look.models.size()))) {
                            look.of[1] = int(look.models.size());
                            look.models.push_back(std::move(*small));
                            continue;
                        }
                    }
                    // The one for nearer does, if there is one.
                    if (level > 0 && look.of[level - 1] >= 0) {
                        look.of[level] = look.of[level - 1];
                        continue;
                    }
                    if (level > 0) break;
                    Model model;
                    auto shapes = real;  // what lies flat on something is only painted
                    auto lamps = Lamps(real, scale);
                    std::erase_if(shapes, [&](const ModelShape& shape) {
                        return shape.decal || shape.poster || MostlyHoles(shape) || (shape.lit && !lamps.empty());
                    });
                    const auto solidOnes = shapes;
                    PaintModel(shapes, assets_, model.notes);
                    model.shapes = Simpler(shapes, solidOnes, scale, look.copies, IsLoose(key.real), quality_, skins_);
                    model.made = true;
                    for (auto& shape : Latticed(real, scale)) model.shapes.push_back(std::move(shape));
                    if (model.shapes.empty() && lamps.empty()) break;
                    if (!model.shapes.empty()) PaintAnew(model, Name(key, int(look.models.size())), real, scale, skins_, quality_.detail);
                    for (auto& shape : lamps) model.shapes.push_back(std::move(shape));
                    look.of[level] = int(look.models.size());
                    look.models.push_back(std::move(model));
                }
            }

            // Another model if this one covers what is open in the real one. True if it is the real one itself, which needs no paint.
            bool MakeOpen(Model& model, const std::vector<ModelShape>& real, float scale, std::size_t copies, bool loose)
            {
                auto shapes = real;
                std::erase_if(shapes, [](const ModelShape& shape) { return shape.decal || shape.poster || shape.texture.empty(); });
                const float size = SizeOf(shapes), near = size * kPartOfCovered;
                if (size * scale < kSmallestCovering) return false;
                const double covered = Lacking(shapes, model.shapes, skins_, near);
                if (covered < (size * scale >= kLargeCovering ? kMostCoveredLarge : kMostCovered)) return false;
                const auto better = [&](const std::vector<ModelShape>& own) {
                    return !own.empty() && Lacking(shapes, own, skins_, near) < covered / 2 && Lacking(own, shapes, skins_, near) < kMostLacking;
                };
                const auto itself = [&] {
                    auto own = shapes;
                    // Signs lie flat on it: a little higher, or the two would flicker from afar.
                    for (const auto& shape : real) {
                        if (!shape.poster || shape.texture.empty() || SizeOf({ shape }) * scale < kSmallestSign) continue;
                        auto& sign = own.emplace_back(shape);
                        for (auto& vertex : sign.vertices) for (std::size_t c = 0; c < 3; ++c) vertex.position[c] += vertex.normal[c] * kSignHigher / scale;
                    }
                    std::size_t triangles = 0;
                    for (auto& shape : own) {
                        CutRepeats(shape);
                        triangles += shape.triangles.size();
                        for (auto& vertex : shape.vertices) vertex.color = { 255, 255, 255 };
                    }
                    if (triangles > kMostItself || triangles * copies > quality_.mostOfModel || !better(own)) return false;
                    model.shapes = std::move(own);
                    model.made = true;
                    return true;
                };
                const bool large = size * scale >= kLargeCovering;
                if (large && itself()) return true;
                auto solid = shapes;
                std::erase_if(solid, [&](const ModelShape& shape) { return MostlyHoles(shape); });
                const auto unpainted = solid;
                PaintModel(solid, assets_, model.notes);
                auto own = Simpler(solid, unpainted, scale, copies, loose, quality_, skins_);
                auto whole = own;
                for (auto& shape : Latticed(real, scale)) whole.push_back(std::move(shape));
                if (!own.empty() && better(whole)) {
                    model.shapes = std::move(own);
                    return false;
                }
                return !large && itself();
            }

            // A few triangles with a small picture; none for what is mostly holes.
            std::optional<Model> SmallThing(const LookKey& key, const std::vector<ModelShape>& real, float scale, int number)
            {
                auto shapes = real;
                std::erase_if(shapes, [&](const ModelShape& shape) { return shape.decal || shape.poster || MostlyHoles(shape); });
                Model model;
                PaintModel(shapes, assets_, model.notes);
                const float most = SizeOf(shapes) * kMostOffSmall;
                for (float error = most / 8; error <= most; error *= 1.5f) {
                    auto next = SimplifiedModel(shapes, error, kFewestOwn, true);
                    if (next.empty()) break;
                    model.shapes = std::move(next);
                    if (model.shapes[0].triangles.size() <= kSmallThing) break;
                }
                if (model.shapes.empty()) return std::nullopt;
                model.made = true;
                auto detail = quality_.detail;
                detail.paint *= kPaintSmall;
                PaintAnew(model, Name(key, number), real, scale, skins_, detail);
                return model;
            }

            // Not of the whole texture: a frame often shares it with solid things.
            bool MostlyHoles(const ModelShape& shape)
            {
                if (!shape.tested || shape.decal || shape.poster || shape.texture.empty()) return false;
                const auto skin = skins_.Get(shape.texture);
                return skin && ClearPart(shape, skin->levels.front()) > kMostlyHoles;
            }

            // Lattices, fences and lamps: what is mostly holes keeps its own faces and texture.
            std::vector<ModelShape> Latticed(const std::vector<ModelShape>& real, float scale)
            {
                std::vector<ModelShape> out;
                for (const auto& shape : real) {
                    if (!shape.tested || shape.decal || shape.poster || shape.texture.empty()) continue;
                    std::vector<ModelShape> one{ shape };
                    if (SizeOf(one) * scale < quality_.smallest[0]) continue;
                    if (!MostlyHoles(shape)) continue;  // part of the rest
                    CutRepeats(one[0]);
                    for (auto& vertex : one[0].vertices) vertex.color = { 255, 255, 255 };
                    if (one[0].triangles.size() <= kMostLatticed) out.push_back(std::move(one[0]));
                }
                return out;
            }

            // What shines by itself keeps its own faces and texture as well: painted, it would be dark in the shade.
            // None when there is something it cannot be done for.
            std::vector<ModelShape> Lamps(const std::vector<ModelShape>& real, float scale)
            {
                std::vector<ModelShape> out;
                for (const auto& shape : real) {
                    if (!shape.lit || shape.decal || shape.poster || shape.texture.empty()) continue;
                    auto& own = out.emplace_back(shape);
                    if (SizeOf({ own }) * scale < quality_.smallest[0]) return {};
                    CutRepeats(own);
                    if (own.triangles.size() > kMostLit) return {};
                    for (auto& vertex : own.vertices) vertex.color = { 255, 255, 255 };
                }
                return out;
            }

            // Upright pictures have faces for each side, with normals that point up as well: twigs
            // get light from above. Faces seen from both sides would be dark on one.
            static void LightFromAbove(ModelShape& shape)
            {
                const auto old = shape;
                shape.vertices.clear();
                shape.triangles.clear();
                shape.bothSides = false;
                shape.ownBacks = true;
                constexpr float kOut = 0.6f, kUp = 0.8f;
                for (const auto& triangle : old.triangles) {
                    const auto &a = old.vertices[triangle[0]].position, &b = old.vertices[triangle[1]].position, &c = old.vertices[triangle[2]].position;
                    // Upright: only two parts of the normal are not 0.
                    const float x = (b[1] - a[1]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[1] - a[1]);
                    const float y = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]);
                    const float length = std::max(std::hypot(x, y), 1e-6f);
                    for (const float side : { 1.0f, -1.0f }) {
                        const auto first = std::uint32_t(shape.vertices.size());
                        for (const auto i : triangle) {
                            auto vertex = old.vertices[i];
                            vertex.normal = { x / length * side * kOut, y / length * side * kOut, kUp };
                            vertex.tangent = { -x / length * side * kUp, -y / length * side * kUp, kOut };
                            shape.vertices.push_back(vertex);
                        }
                        if (side > 0) shape.triangles.push_back({ first, first + 1, first + 2 });
                        else shape.triangles.push_back({ first, first + 2, first + 1 });
                    }
                }
            }

            static std::string Name(const LookKey& key, int number)
            {
                std::string name = key.real;
                for (const auto& path : key.far) name += "|" + path;
                return name + "|" + std::to_string(key.materials) + "|" + std::to_string(key.palette) + "|" + std::to_string(number);
            }

            // Square units that the whole texture covers on it.
            static double SurfaceOf(const ModelShape& shape)
            {
                double surface = 0, texture = 0;
                for (const auto& t : shape.triangles) {
                    const auto &a = shape.vertices[t[0]], &b = shape.vertices[t[1]], &c = shape.vertices[t[2]];
                    std::array<double, 3> e{}, f{};
                    for (std::size_t i = 0; i < 3; ++i) e[i] = double(b.position[i]) - a.position[i], f[i] = double(c.position[i]) - a.position[i];
                    const double x = e[1] * f[2] - e[2] * f[1], y = e[2] * f[0] - e[0] * f[2], z = e[0] * f[1] - e[1] * f[0];
                    surface += std::sqrt(x * x + y * y + z * z) / 2;
                    texture += std::abs((double(b.uv[0]) - a.uv[0]) * (double(c.uv[1]) - a.uv[1]) - (double(c.uv[0]) - a.uv[0]) * (double(b.uv[1]) - a.uv[1])) / 2;
                }
                constexpr double kLeast = 0.01;  // of the texture
                return surface / std::max(texture, kLeast);
            }

            static Skin SkinOf(const ModelShape& shape) { return { shape.texture, shape.alpha }; }

            // All in one atlas. What does not fit loses detail where one sees the least of it for its pixels.
            Atlas Fitted(std::vector<std::pair<Skin, Place>> list, const std::map<Skin, double>& weights)
            {
                constexpr int kSmallest = 16;
                std::set<std::pair<double, std::size_t>> least;
                double pixels = 0;
                const auto area = [&](std::size_t i) { return double(list[i].second.width) * list[i].second.height; };
                const auto add = [&](std::size_t i) {
                    if (std::min(list[i].second.width, list[i].second.height) > kSmallest) least.insert({ weights.at(list[i].first) / area(i), i });
                };
                for (std::size_t i = 0; i < list.size(); ++i) {
                    pixels += area(i);
                    if (list[i].first.first != kWhite) add(i);
                }
                for (double room = double(quality_.atlas);; room *= 0.98) {
                    while (pixels > room && !least.empty()) {
                        const auto i = least.begin()->second;
                        least.erase(least.begin());
                        pixels -= area(i);
                        list[i].second.width /= 2;
                        list[i].second.height /= 2;
                        pixels += area(i);
                        add(i);
                        ++notes_["textures of distant objects made smaller, to fit their atlas"];
                    }
                    auto packed = Packed(list, kLargestAtlas, 1, true);
                    if (packed.empty() && !list.empty() && least.empty()) throw std::runtime_error("too many textures of distant objects");
                    if (list.empty()) return {};
                    if (!packed.empty() && std::size_t(packed[0].width) * std::size_t(packed[0].height) <= quality_.atlas) return std::move(packed[0]);
                    if (least.empty()) return std::move(packed[0]);
                }
            }

            void WriteAtlases(const std::filesystem::path& folder, LodCount& count)
            {
                std::map<Skin, Source> sources;
                std::map<Skin, double> weights;  // how much of it one sees, roughly
                for (auto& [key, look] : looks_) {
                    for (std::size_t number = 0; number < look.models.size(); ++number) {
                        auto& model = look.models[number];
                        const auto nearest = std::find(look.of.begin(), look.of.end(), int(number)) - look.of.begin();
                        const double size = double(look.largest) / double(1 << nearest);
                        for (const auto& shape : model.shapes) {
                            if (shape.texture == kWhite) continue;
                            sources.try_emplace(SkinOf(shape), Source{ shape.normals, shape.gloss, shape.texture.starts_with(kPainted) ? &model : nullptr });
                            weights[SkinOf(shape)] += SurfaceOf(shape) * size * size * std::sqrt(std::sqrt(double(look.copies)));
                        }
                    }
                }
                sources[{ kWhite, false }];
                std::vector<std::pair<Skin, Source>> names(sources.begin(), sources.end());
                struct Pictures
                {
                    std::optional<Picture> color, normals, gloss;
                    bool holes{};

                    bool operator==(const Pictures& other) const
                    {
                        const auto same = [](const std::optional<Picture>& a, const std::optional<Picture>& b) {
                            return a.has_value() == b.has_value() && (!a || (a->width == b->width && a->height == b->height && a->pixels == b->pixels));
                        };
                        return holes == other.holes && same(color, other.color) && same(normals, other.normals) && same(gloss, other.gloss);
                    }
                };
                std::vector<Pictures> pictures(names.size());
                const auto read = [&](const std::string& path) -> std::optional<Picture> {
                    const auto asset = path.empty() ? AssetReadResult{} : ResolveTextureAsset(path, assets_);
                    return asset ? DecodeDds(asset.bytes) : std::nullopt;
                };
                const auto plain = [](int width, int height, std::array<std::uint8_t, 4> color) {
                    Picture out{ width, height, std::vector<std::uint8_t>(std::size_t(width) * std::size_t(height) * 4) };
                    for (std::size_t i = 0; i < out.pixels.size(); ++i) out.pixels[i] = color[i % 4];
                    return out;
                };
                Parallel(names.size(), threads_, [&](std::size_t i) {
                    const auto& [skin, source] = names[i];
                    auto& own = pictures[i];
                    if (skin.first == kWhite) {
                        own.color = plain(32, 32, { 255, 255, 255, 255 });
                    } else if (source.painted) {
                        own.color = std::move(source.painted->painted);
                        own.holes = skin.second;
                    } else if ((own.color = read(skin.first))) {
                        own.holes = skin.second;
                        const auto side = [&](int from) { return std::min(PowerOfTwo(from), own.holes && skin.first.find("lod") == std::string::npos && !IsPlant(skin.first) ? kLargestLattice : quality_.detail.largestTexture); };
                        own.color = (own.holes ? ResizedSharply : Resized)(*own.color, side(own.color->width), side(own.color->height));
                    }
                    if (!own.color) return;
                    if (!own.holes) for (std::size_t p = 3; p < own.color->pixels.size(); p += 4) own.color->pixels[p] = 255;
                    const int width = std::max(own.color->width / 2, 1), height = std::max(own.color->height / 2, 1);
                    auto normals = source.painted ? std::move(source.painted->paintedBumps) : read(source.normals);
                    auto gloss = source.painted ? std::move(source.painted->paintedGloss) : read(source.gloss);
                    if (normals && !source.painted) FillBlue(*normals);
                    own.normals = normals ? Resized(*normals, width, height) : plain(width, height, { 128, 128, 255, 255 });
                    if (normals) MakeUnit(*own.normals);
                    own.gloss = gloss ? Resized(*gloss, width, height) : plain(width, height, { 0, 0, 0, 255 });
                    for (std::size_t p = 3; p < own.gloss->pixels.size(); p += 4) own.gloss->pixels[p] = own.normals->pixels[p] = 255;
                });
                // Recoloured objects often look the same, as the colour is of a part they do not have.
                std::vector<std::size_t> hashes(names.size());
                Parallel(names.size(), threads_, [&](std::size_t i) {
                    for (const auto* picture : { &pictures[i].color, &pictures[i].normals, &pictures[i].gloss }) {
                        if (!*picture) continue;
                        const auto& pixels = (*picture)->pixels;
                        hashes[i] = hashes[i] * 31 + std::hash<std::string_view>{}({ reinterpret_cast<const char*>(pixels.data()), pixels.size() });
                    }
                });
                std::unordered_map<std::size_t, std::vector<std::size_t>> alike;  // by hash
                std::vector<std::pair<Skin, Skin>> copies;                        // and what it is a copy of
                std::vector<std::pair<Skin, Place>> list;
                for (std::size_t i = 0; i < names.size(); ++i) {
                    if (!pictures[i].color) {
                        ++notes_["texture not read: " + names[i].first.first];
                        continue;
                    }
                    auto& others = alike[hashes[i]];
                    const auto same = std::find_if(others.begin(), others.end(), [&](std::size_t other) { return pictures[i] == pictures[other]; });
                    if (same != others.end()) {
                        copies.push_back({ names[i].first, names[*same].first });
                        weights[names[*same].first] += weights[names[i].first];
                        pictures[i] = {};
                        continue;
                    }
                    others.push_back(i);
                    const auto& color = *pictures[i].color;
                    count.pixels += double(color.width) * color.height;
                    list.push_back({ names[i].first, { 0, 0, color.width, color.height } });
                }
                const auto atlas = Fitted(std::move(list), weights);
                if (atlas.places.empty()) return;
                size_ = { atlas.width, atlas.height };
                places_ = atlas.places;
                for (std::size_t kind = 0; kind < 3; ++kind) {
                    const int part = kind == 0 ? 1 : 2;
                    Picture whole = plain(atlas.width / part, atlas.height / part, kind == 0 ? std::array<std::uint8_t, 4>{} :
                        kind == 1 ? std::array<std::uint8_t, 4>{ 128, 128, 255, 255 } : std::array<std::uint8_t, 4>{ 0, 0, 0, 255 });
                    Parallel(names.size(), threads_, [&](std::size_t i) {
                        const auto place = atlas.places.find(names[i].first);
                        if (place == atlas.places.end()) return;
                        const auto& r = place->second;
                        auto& from = kind == 0 ? pictures[i].color : kind == 1 ? pictures[i].normals : pictures[i].gloss;
                        const auto own = (kind == 0 && pictures[i].holes ? ResizedSharply : Resized)(
                            *from, std::max(r.width / part, 1), std::max(r.height / part, 1));
                        for (int y = 0; y < own.height; ++y) {
                            std::memcpy(&whole.pixels[(std::size_t(r.y / part + y) * std::size_t(whole.width) + std::size_t(r.x / part)) * 4],
                                &own.pixels[std::size_t(y) * std::size_t(own.width) * 4], std::size_t(own.width) * 4);
                        }
                        from.reset();
                    });
                    // The game loads the one with this name whole. Others it loads in an eighth of their size, and may
                    // leave them so: docs/experiments/E-fo4-object-lod.md, "One atlas".
                    const auto name = world_.name + ".Objects" + (kind == 0 ? "" : kind == 1 ? "_n" : "_s") + ".dds";
                    atlasNames_[kind] = "Data\\Textures\\Terrain\\" + world_.name + "\\Objects\\" + name;
                    Write(folder / name, EncodeDds(std::move(whole), kind == 0, threads_, kind == 1, kind > 0, true));
                }
                for (const auto& [copy, first] : copies) places_[copy] = places_.at(first);
            }

            void WriteTiles(const std::filesystem::path& folder, const std::array<int, 2>& corner, const std::vector<int>& area, LodCount& count)
            {
                std::filesystem::create_directories(folder);
                struct Tile
                {
                    std::vector<std::pair<std::size_t, const Placement*>> objects;  // and the cell of each
                };
                std::map<std::tuple<std::size_t, int, int>, Tile> tiles;  // level, x, y
                for (const auto& object : placements_) {
                    const auto& look = object.look->second;
                    const int x = int(std::floor(object.position[0] / kCell)), y = int(std::floor(object.position[1] / kCell));
                    for (std::size_t level = 0; level < kLevels; ++level) {
                        if (look.of[level] < 0 || object.hidden[level]) continue;
                        // Without a model for this level only what is large enough where it stands.
                        if (object.look->first.far[level].empty() && look.size * object.scale <
                            SmallestShown(object.look->first.real, level)) continue;
                        const int side = 4 << level;
                        const auto start = [&](int cell, int from) { return from + int(std::floor(float(cell - from) / float(side))) * side; };
                        const int west = start(x, corner[0]), south = start(y, corner[1]);
                        if (!area.empty() && (west > area[2] || south > area[3] || west + side <= area[0] || south + side <= area[1])) continue;
                        tiles[{ level, west, south }].objects.push_back({ level == 0 ? std::size_t((x - west) * 4 + y - south) : 0, &object });
                        ++count.objects[level];
                    }
                }
                std::vector<std::pair<const std::tuple<std::size_t, int, int>, Tile>*> jobs;
                for (auto& tile : tiles) jobs.push_back(&tile);
                std::vector<std::size_t> triangles(jobs.size());
                Parallel(jobs.size(), threads_, [&](std::size_t i) {
                    const auto [level, west, south] = jobs[i]->first;
                    auto& objects = jobs[i]->second.objects;
                    std::stable_sort(objects.begin(), objects.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
                    const auto shapes = ShapesOf(objects, level, west, south);
                    if (shapes.empty()) return;
                    for (const auto& shape : shapes) triangles[i] += shape.triangles.size();
                    const int side = 4 << level;
                    Write(folder / (world_.name + "." + std::to_string(side) + "." + std::to_string(west) + "." + std::to_string(south) + ".bto"),
                        TileNif(shapes, side, { float(west) * kCell, float(south) * kCell }));
                });
                for (std::size_t i = 0; i < jobs.size(); ++i) {
                    const auto level = std::get<0>(jobs[i]->first);
                    count.triangles[level] += triangles[i];
                    count.files[level] += triangles[i] > 0;
                }
            }

            std::vector<TileShape> ShapesOf(const std::vector<std::pair<std::size_t, const Placement*>>& objects, std::size_t level, int west, int south) const
            {
                const Vec corner{ float(west) * kCell, float(south) * kCell, 0 };
                using Key = std::tuple<std::uint32_t, bool, bool, bool, Vec>;  // toggle, holes, both sides, coloured, own light
                std::map<Key, std::vector<TileShape>> shapes;  // the last of each is being filled
                std::size_t cell = 0;
                const auto start = [&](std::size_t next) {
                    for (; cell < next; ++cell) {
                        for (auto& [key, list] : shapes) for (auto& shape : list) shape.cells[cell + 1] = std::uint32_t(shape.triangles.size());
                    }
                };
                for (const auto& [own, object] : objects) {
                    start(own);
                    const auto& look = object->look->second;
                    for (auto part : look.models[std::size_t(look.of[level])].shapes) {
                        const auto place = places_.find(SkinOf(part));
                        if (place == places_.end()) continue;
                        const auto& r = place->second;
                        // The texture repeats: near 0, on either side of it, half floats are finer.
                        const auto along = [](int from, int side, float at, int all) {
                            return (float(from) + 0.5f + std::clamp(at, 0.0f, 1.0f) * float(side - 1)) / float(all) - (from * 2 >= all ? 1.0f : 0.0f);
                        };
                        for (auto& vertex : part.vertices) {
                            vertex.position = Turned(object->turn, vertex.position);
                            for (std::size_t c = 0; c < 3; ++c) vertex.position[c] = vertex.position[c] * object->scale + object->position[c] - corner[c];
                            vertex.normal = Turned(object->turn, vertex.normal);
                            vertex.tangent = Turned(object->turn, vertex.tangent);
                            vertex.bitangent = Turned(object->turn, vertex.bitangent);
                            // Half a pixel from the edge: beside it is another texture.
                            vertex.uv = { along(r.x, r.width, vertex.uv[0], size_[0]), along(r.y, r.height, vertex.uv[1], size_[1]) };
                        }
                        DropBuried(part, world_, corner);
                        const bool holes = part.alpha, colored = part.texture == kWhite;
                        const bool bothSides = part.bothSides || (holes && !part.ownBacks);
                        const Vec light = part.lit ? part.glows : Vec{};
                        auto& list = shapes[{ object->toggle, holes, bothSides, colored, light }];
                        const auto open = [&]() -> TileShape& {
                            auto& shape = list.emplace_back();
                            shape.textures = atlasNames_;
                            shape.holes = holes;
                            shape.light = light;
                            shape.bothSides = bothSides;
                            shape.colored = colored;
                            shape.toggle = object->toggle;
                            return shape;
                        };
                        if (list.empty()) open();
                        std::vector<std::int64_t> index(part.vertices.size(), -1);
                        for (const auto& triangle : part.triangles) {
                            if (list.back().vertices.size() + 3 > kMost) {
                                open();
                                std::fill(index.begin(), index.end(), -1);
                            }
                            auto& shape = list.back();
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
                start(16);
                std::vector<TileShape> out;
                for (auto& [key, list] : shapes) {
                    for (auto& shape : list) if (!shape.triangles.empty()) out.push_back(std::move(shape));
                }
                return out;
            }

            const World& world_;
            const DistantRecords& records_;
            const std::vector<AssetSourcePtr> assets_;
            Materials materials_;
            Skins skins_;
            Quality quality_;
            unsigned threads_;
            std::map<std::string, std::size_t>& notes_;
            std::map<LookKey, Look> looks_;
            std::vector<Placement> placements_;
            std::map<Skin, Place> places_;
            std::array<int, 2> size_{};  // of the atlas
            std::array<std::string, 3> atlasNames_;
        };
    }

    LodCount WriteObjectLod(const std::filesystem::path& data, const World& world, const std::vector<AssetSourcePtr>& assets,
        LodDetail detail, const std::vector<int>& area, unsigned threads, std::map<std::string, std::size_t>& notes)
    {
        if (!world.distant) throw std::runtime_error("the worldspace was read without its distant models");
        return Builder(world, assets, detail, threads, notes).Build(data, area);
    }
}
