#include "ogc/gamebryo/LandLod.h"

#include "ogc/gamebryo/LandTexture.h"

#include "ogc/gamebryo/Objects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <queue>
#include <set>
#include <stdexcept>
#include <utility>

namespace ogc::gamebryo
{
    namespace
    {
        constexpr int kCell = 32;  // land points along a cell
        constexpr std::size_t kMaxTriangles = 65535;  // NiTriShapeData counts in 16 bits
        // Land over grass hides it; land under it only shows a gap from the side.
        constexpr double kOverGrass = 4.0;
        // Where a loaded cell ends, distant land over the real land is a wall.
        constexpr double kOverBorder = 8.0, kUnderBorder = 2.0;
        constexpr double kEdgeOver = 12.0, kEdgeUnder = 36.0;
        constexpr int kFitPasses = 24;

        struct Point
        {
            int x, y;
        };

        std::int64_t Cross(Point a, Point b, Point c)
        {
            return std::int64_t(b.x - a.x) * (c.y - a.y) - std::int64_t(b.y - a.y) * (c.x - a.x);
        }

        // d is inside the circle through a, b, c (counter-clockwise). Exact.
        bool InCircle(Point a, Point b, Point c, Point d)
        {
            const std::int64_t ax = a.x - d.x, ay = a.y - d.y, bx = b.x - d.x, by = b.y - d.y,
                cx = c.x - d.x, cy = c.y - d.y;
            return (ax * ax + ay * ay) * (bx * cy - cx * by) - (bx * bx + by * by) * (ax * cy - cx * ay) +
                (cx * cx + cy * cy) * (ax * by - bx * ay) > 0;
        }

        // Calls use(x, y, wa, wb, wc) for the land points of a triangle, edges
        // included, with the weights of its corners.
        template <class Use>
        void Scan(Point a, Point b, Point c, const Use& use)
        {
            const double area = double(Cross(a, b, c));
            const int y0 = std::min({ a.y, b.y, c.y }), y1 = std::max({ a.y, b.y, c.y });
            const int x0 = std::min({ a.x, b.x, c.x }), x1 = std::max({ a.x, b.x, c.x });
            for (int y = y0; y <= y1; ++y) {
                auto wa = Cross(b, c, { x0, y }), wb = Cross(c, a, { x0, y }), wc = Cross(a, b, { x0, y });
                for (int x = x0; x <= x1; ++x) {
                    if (wa >= 0 && wb >= 0 && wc >= 0) {
                        use(x, y, double(wa) / area, double(wb) / area, double(wc) / area);
                    }
                    wa -= c.y - b.y;
                    wb -= a.y - c.y;
                    wc -= b.y - a.y;
                }
            }
        }

        class Simplifier
        {
        public:
            Simplifier(const LodLand& land, double flatEnough) :
                land_(land), cells_(land.cells), last_(land.cells * kCell), flatEnough_(flatEnough),
                vertexAt_(land.heights.size(), -1)
            {
                // Two triangles for each cell: 2 n below the diagonal, 2 n + 1 above it.
                for (int y = 0; y <= cells_; ++y) {
                    for (int x = 0; x <= cells_; ++x) AddVertex({ x * kCell, y * kCell });
                }
                const auto triangle = [this](int x, int y, int upper) {
                    if (x < 0 || y < 0 || x >= cells_ || y >= cells_) return -1;
                    return (y * cells_ + x) * 2 + upper;
                };
                for (int y = 0; y < cells_; ++y) {
                    for (int x = 0; x < cells_; ++x) {
                        const int v = y * (cells_ + 1) + x, above = v + cells_ + 1;
                        triangles_.push_back({ { v, v + 1, above + 1 },
                            { triangle(x, y - 1, 1), triangle(x + 1, y, 1), triangle(x, y, 1) } });
                        triangles_.push_back({ { v, above + 1, above },
                            { triangle(x, y, 0), triangle(x, y + 1, 0), triangle(x - 1, y, 0) } });
                    }
                }
                for (int i = 0; i < cells_ * cells_ * 2; ++i) Measure(i);
                for (int side = 0; side < 4; ++side) {
                    for (int from = 0; from < last_; from += kCell) {
                        std::vector<int> cuts;
                        CutEdge(side, from, from + kCell, cuts);
                        for (const int cut : cuts) InsertInCell(OnEdge(side, cut));
                    }
                }
                // A cell without a point inside would not sink as a whole.
                for (int y = kCell / 2; y < last_; y += kCell) {
                    for (int x = kCell / 2; x < last_; x += kCell) InsertInCell({ x, y });
                }
            }

            // Adds the worst point until there are that many triangles.
            void Refine(std::size_t count)
            {
                while (triangles_.size() + 2 <= count && !worst_.empty()) {
                    const auto next = worst_.top();
                    worst_.pop();
                    if (next.version != triangles_[std::size_t(next.triangle)].version) continue;
                    Insert(next.point, next.triangle);
                }
            }

            LodMesh Mesh() const
            {
                const auto z = Fit();
                LodMesh mesh;
                for (std::size_t i = 0; i < points_.size(); ++i) {
                    mesh.vertices.push_back({ float(points_[i].x) * kLodSpacing,
                        float(points_[i].y) * kLodSpacing, float(std::floor(z[i])) });
                }
                for (const auto& t : triangles_) {
                    mesh.triangles.push_back({ std::uint16_t(t.v[0]), std::uint16_t(t.v[1]), std::uint16_t(t.v[2]) });
                }
                return mesh;
            }

        private:
            struct Triangle
            {
                std::array<int, 3> v;   // counter-clockwise
                std::array<int, 3> to;  // neighbour over the edge v[i], v[i + 1]
                int version{};
            };
            struct Worst
            {
                double cost;
                int triangle, version;
                Point point;
                bool operator<(const Worst& other) const
                {
                    if (cost != other.cost) return cost < other.cost;
                    return std::pair(point.y, point.x) > std::pair(other.point.y, other.point.x);
                }
            };

            double Ground(Point p) const { return land_.heights[At(p.x, p.y)]; }

            double Cost(int x, int y, double over) const
            {
                return std::abs(over) * Weight(x, y, over);
            }

            double Weight(int x, int y, double over) const
            {
                if (x % kCell == 0 || y % kCell == 0) return over > 0 ? kOverBorder : kUnderBorder;
                return over > 0 && land_.grass[At(x, y)] ? kOverGrass : 1.0;
            }

            static bool OnBorder(Point a, Point b)
            {
                return (a.x == b.x && a.x % kCell == 0) || (a.y == b.y && a.y % kCell == 0);
            }

            Point OnEdge(int side, int i) const
            {
                switch (side) {
                case 0: return { i, 0 };
                case 1: return { i, last_ };
                case 2: return { 0, i };
                default: return { last_, i };
                }
            }

            // Only from the edge's own land, so that both quads cut it the same.
            void CutEdge(int side, int from, int to, std::vector<int>& cuts) const
            {
                const double a = Ground(OnEdge(side, from)), b = Ground(OnEdge(side, to));
                double worst = 1;
                int where = -1;
                for (int i = from + 1; i < to; ++i) {
                    const double over = a + (b - a) * (i - from) / (to - from) - Ground(OnEdge(side, i));
                    const double cost = over > 0 ? over / kEdgeOver : -over / kEdgeUnder;
                    if (cost > worst) {
                        worst = cost;
                        where = i;
                    }
                }
                if (where < 0) return;
                cuts.push_back(where);
                CutEdge(side, from, where, cuts);
                CutEdge(side, where, to, cuts);
            }

            int AddVertex(Point p)
            {
                points_.push_back(p);
                return vertexAt_[At(p.x, p.y)] = int(points_.size()) - 1;
            }

            Point P(int vertex) const { return points_[std::size_t(vertex)]; }

            void Measure(int index)
            {
                auto& t = triangles_[std::size_t(index)];
                ++t.version;
                const auto a = P(t.v[0]), b = P(t.v[1]), c = P(t.v[2]);
                const double za = Ground(a), zb = Ground(b), zc = Ground(c);
                Worst worst{ flatEnough_, index, t.version, { -1, -1 } };
                Scan(a, b, c, [&](int x, int y, double wa, double wb, double wc) {
                    // The outer edge has its points already.
                    if (x == 0 || y == 0 || x == last_ || y == last_) return;
                    const double cost = Cost(x, y, wa * za + wb * zb + wc * zc - Ground({ x, y }));
                    if (cost > worst.cost && vertexAt_[At(x, y)] < 0) {
                        worst.cost = cost;
                        worst.point = { x, y };
                    }
                });
                if (worst.point.x >= 0) worst_.push(worst);
            }

            void Relink(int triangle, int from, int to)
            {
                if (triangle < 0) return;
                for (auto& neighbour : triangles_[std::size_t(triangle)].to) {
                    if (neighbour == from) {
                        neighbour = to;
                        return;
                    }
                }
            }

            // Walks from the cell's first triangle, which stays in the cell.
            void InsertInCell(Point p)
            {
                const int x = std::min(p.x / kCell, cells_ - 1), y = std::min(p.y / kCell, cells_ - 1);
                int at = (y * cells_ + x) * 2;
                for (std::size_t steps = 0; steps <= triangles_.size(); ++steps) {
                    const auto& t = triangles_[std::size_t(at)];
                    int next = -1;
                    for (std::size_t i = 0; i < 3 && next < 0; ++i) {
                        if (Cross(P(t.v[i]), P(t.v[(i + 1) % 3]), p) < 0) next = t.to[i];
                    }
                    if (next < 0) return Insert(p, at);
                    at = next;
                }
                throw std::logic_error("land LOD: point not found");
            }

            void Insert(Point p, int first)
            {
                const int v = AddVertex(p);
                const auto t = triangles_[std::size_t(first)];
                std::vector<int> changed;
                std::size_t on = 3;
                for (std::size_t i = 0; i < 3; ++i) {
                    if (Cross(P(t.v[i]), P(t.v[(i + 1) % 3]), p) == 0) on = i;
                }
                const auto added = [&](Triangle triangle) {
                    triangles_.push_back(triangle);
                    return int(triangles_.size()) - 1;
                };
                if (on == 3) {
                    const int b = added({ { t.v[1], t.v[2], v }, { t.to[1], -1, first } });
                    const int c = added({ { t.v[2], t.v[0], v }, { t.to[2], first, b } });
                    triangles_[std::size_t(b)].to[1] = c;
                    triangles_[std::size_t(first)] = { { t.v[0], t.v[1], v }, { t.to[0], b, c }, t.version };
                    Relink(t.to[1], first, b);
                    Relink(t.to[2], first, c);
                    changed = { first, b, c };
                } else {
                    // On the edge v[on], v[on + 1]: split what is on both sides.
                    const int a0 = t.v[on], a1 = t.v[(on + 1) % 3], top = t.v[(on + 2) % 3];
                    const int right = t.to[(on + 1) % 3], left = t.to[(on + 2) % 3], other = t.to[on];
                    const int b = added({ { v, a1, top }, { -1, right, first } });
                    triangles_[std::size_t(first)] = { { a0, v, top }, { -1, b, left }, t.version };
                    Relink(right, first, b);
                    changed = { first, b };
                    if (other >= 0) {
                        const auto o = triangles_[std::size_t(other)];
                        std::size_t at = 0;
                        while (o.v[at] != a1) ++at;
                        const int bottom = o.v[(at + 2) % 3];
                        const int near0 = o.to[(at + 1) % 3], near1 = o.to[(at + 2) % 3];
                        const int d = added({ { v, a0, bottom }, { first, near0, other } });
                        triangles_[std::size_t(other)] = { { a1, v, bottom }, { b, d, near1 }, o.version };
                        triangles_[std::size_t(first)].to[0] = d;
                        triangles_[std::size_t(b)].to[0] = other;
                        Relink(near0, other, d);
                        changed.push_back(other);
                        changed.push_back(d);
                    }
                }
                auto pending = changed;
                while (!pending.empty()) {
                    const int at = pending.back();
                    pending.pop_back();
                    Flip(at, v, pending, changed);
                }
                std::sort(changed.begin(), changed.end());
                changed.erase(std::unique(changed.begin(), changed.end()), changed.end());
                for (const int at : changed) Measure(at);
            }

            // Swaps the edge opposite v if the triangle behind it is too near.
            void Flip(int at, int v, std::vector<int>& pending, std::vector<int>& changed)
            {
                auto& t = triangles_[std::size_t(at)];
                std::size_t i = 0;
                while (t.v[i] != v) ++i;
                const int a = t.v[(i + 1) % 3], b = t.v[(i + 2) % 3], other = t.to[(i + 1) % 3];
                if (other < 0 || OnBorder(P(a), P(b))) return;
                auto& o = triangles_[std::size_t(other)];
                std::size_t j = 0;
                while (o.v[j] == a || o.v[j] == b) ++j;
                const int far = o.v[j];
                if (!InCircle(P(v), P(a), P(b), P(far))) return;
                const int va = t.to[i], bv = t.to[(i + 2) % 3];
                const int farB = o.to[j], aFar = o.to[(j + 2) % 3];
                t = { { v, a, far }, { va, aFar, other }, t.version };
                o = { { v, far, b }, { at, farB, bv }, o.version };
                Relink(aFar, other, at);
                Relink(bv, at, other);
                pending.push_back(at);
                pending.push_back(other);
                changed.push_back(other);
            }

            // The heights that fit the land best: a point on it is too high where
            // the land is hollow. Edges stay, for the quad next to this one.
            std::vector<double> Fit() const
            {
                std::vector<double> z(points_.size()), pull(points_.size()), weight(points_.size());
                for (std::size_t i = 0; i < z.size(); ++i) z[i] = Ground(points_[i]);
                for (int pass = 0; pass < kFitPasses; ++pass) {
                    std::fill(pull.begin(), pull.end(), 0.0);
                    std::fill(weight.begin(), weight.end(), 0.0);
                    for (const auto& t : triangles_) {
                        const auto a = std::size_t(t.v[0]), b = std::size_t(t.v[1]), c = std::size_t(t.v[2]);
                        Scan(points_[a], points_[b], points_[c], [&](int x, int y, double wa, double wb, double wc) {
                            const double over = wa * z[a] + wb * z[b] + wc * z[c] - Ground({ x, y });
                            const double weigh = Weight(x, y, over), w = weigh * weigh;
                            pull[a] += w * wa * over;
                            pull[b] += w * wb * over;
                            pull[c] += w * wc * over;
                            weight[a] += w * wa;
                            weight[b] += w * wb;
                            weight[c] += w * wc;
                        });
                    }
                    for (std::size_t i = 0; i < z.size(); ++i) {
                        const auto p = points_[i];
                        if (p.x == 0 || p.y == 0 || p.x == last_ || p.y == last_ || weight[i] == 0) continue;
                        z[i] -= pull[i] / weight[i];
                    }
                }
                return z;
            }

            std::size_t At(int x, int y) const { return std::size_t(y) * std::size_t(last_ + 1) + std::size_t(x); }

            const LodLand& land_;
            const int cells_, last_;  // cells and land points along the quad
            const double flatEnough_;  // units; no more triangles for less
            std::vector<Point> points_;
            std::vector<int> vertexAt_;
            std::vector<Triangle> triangles_;
            std::priority_queue<Worst> worst_;
        };

        struct Writer
        {
            std::string data;

            template <class T>
            void Add(T value)
            {
                data.append(reinterpret_cast<const char*>(&value), sizeof value);
            }
            void Text(const std::string& text)
            {
                Add(std::uint32_t(text.size()));
                data += text;
            }
        };
    }

    LodMesh SimplifyLand(const LodLand& land, std::size_t triangles, double flatEnough)
    {
        const auto side = std::size_t(land.cells * kCell + 1), size = side * side;
        if (land.heights.size() != size || land.grass.size() != size) {
            throw std::invalid_argument("land LOD: wrong size");
        }
        Simplifier simplifier(land, flatEnough);
        simplifier.Refine(std::min(triangles, kMaxTriangles));
        return simplifier.Mesh();
    }

    // Land just under the distant water flickers: from afar the game cannot tell which
    // is in front. Nobody sees how deep it is.
    static float UnderWater(float height, float water) { return height < water ? height - 128 : height; }

    LodLand LandOfQuad(const World& world, const std::vector<CellCoordinates>& cells,
        const std::vector<PlacedCell>& placed, int x, int y, int size)
    {
        const int last = size * kCell;
        const auto At = [&](int px, int py) { return std::size_t(py) * std::size_t(last + 1) + std::size_t(px); };
        constexpr float none = std::numeric_limits<float>::max();
        LodLand quad;
        quad.cells = size;
        quad.heights.assign(std::size_t(last + 1) * std::size_t(last + 1), none);
        quad.grass.assign(quad.heights.size(), 0);
        // With the cells around: neighbours can differ where they meet, and both
        // quads must take the same height there.
        for (int cy = -1; cy <= size; ++cy) {
            for (int cx = -1; cx <= size; ++cx) {
                const auto land = world.lands.find({ y + cy, x + cx });
                if (land == world.lands.end()) continue;
                // Oblivion's distant water is at 0 everywhere.
                const float water = world.rules.waterOnlyOverLand ? 0.0f : land->second.water;
                for (int j = std::max(0, -cy * 32); j <= std::min(32, last - cy * 32); ++j) {
                    for (int i = std::max(0, -cx * 32); i <= std::min(32, last - cx * 32); ++i) {
                        auto& height = quad.heights[At(cx * 32 + i, cy * 32 + j)];
                        height = std::min(height, UnderWater(land->second.heights[std::size_t(j * 33 + i)], water));
                    }
                }
            }
        }
        for (auto& height : quad.heights) {
            if (height == none) height = world.noLand;
        }
        for (std::size_t n = 0; n < cells.size(); ++n) {
            const int cx = cells[n].second - x, cy = cells[n].first - y;
            if (cx < 0 || cy < 0 || cx >= size || cy >= size) continue;
            for (const auto& chunk : placed[n].chunks) {
                const int left = cx * 32 + chunk.chunk % kChunksPerSide * 4;
                const int low = cy * 32 + chunk.chunk / kChunksPerSide * 4;
                for (const auto& plant : chunk.plants) {
                    const int px = std::clamp(left + int(std::floor(plant.x / kLodSpacing)), 0, last - 1);
                    const int py = std::clamp(low + int(std::floor(plant.y / kLodSpacing)), 0, last - 1);
                    for (const auto at : { At(px, py), At(px + 1, py), At(px, py + 1), At(px + 1, py + 1) }) {
                        quad.grass[at] = 1;
                    }
                }
            }
        }
        // Nor over the pavements of a city, which are barely above the ground: there
        // it is lower, by about what the simplified land is too high at worst.
        constexpr int around = 4;
        constexpr float lower = 40.0f, dry = 8.0f;
        std::vector<char> city(world.cities.empty() ? 0 : quad.heights.size());
        for (const auto& [id, objects] : world.cities) {
            for (const auto& object : objects) {
                const float left = (object.position[0] - float(x) * 4096) / kLodSpacing;
                const float low = (object.position[1] - float(y) * 4096) / kLodSpacing;
                if (!(left > -around && low > -around && left < last + around && low < last + around)) continue;
                const int px = int(std::floor(left)), py = int(std::floor(low));
                for (int j = std::max(0, py - around); j <= std::min(last, py + around); ++j) {
                    for (int i = std::max(0, px - around); i <= std::min(last, px + around); ++i) city[At(i, j)] = 1;
                }
            }
        }
        for (std::size_t i = 0; i < city.size(); ++i) {
            if (!city[i]) continue;
            quad.grass[i] = 1;
            auto& height = quad.heights[i];
            if (height > dry) height = std::max(height - lower, dry);
        }
        return quad;
    }

    // Pixels along a quad: 64 units each, and 128, as far apart as land points.
    constexpr int kColorSide = 2048, kNormalSide = 1024, kNoiseSide = 1024;

    namespace
    {
        struct LodFile
        {
            int x, y;
            std::string name;
        };

        // The quads with land for which the game has a mesh.
        std::vector<LodFile> LodFiles(const World& world, const std::vector<ogc::AssetSourcePtr>& assets)
        {
            std::set<CellCoordinates> quads;
            const auto corner = [](int cell) { return (cell >= 0 ? cell : cell - kLodCells + 1) / kLodCells * kLodCells; };
            for (const auto& [cell, land] : world.lands) quads.insert({ corner(cell.first), corner(cell.second) });
            std::vector<LodFile> files;
            for (const auto& [y, x] : quads) {
                char name[64];
                std::snprintf(name, sizeof name, "%u.%02d.%02d.%d", unsigned(world.formId), x, y, kLodCells);
                if (ogc::ResolveGrassModelAsset("Landscape\\LOD\\" + std::string(name) + ".nif", assets)) {
                    files.push_back({ x, y, name });
                }
            }
            return files;
        }
    }

    bool HasLandLod(const Game& game, const World& world, const std::vector<ogc::AssetSourcePtr>& assets)
    {
        if (game.landLod == LandLod::nested) return HasNestedLandLod(world, assets);
        return !LodFiles(world, assets).empty();
    }

    void WriteLandNoise(const std::filesystem::path& data)
    {
        const auto folder = data / "Textures" / "Effects";
        std::filesystem::create_directories(folder);
        const auto dds = EncodeDds(LandNoise(kNoiseSide), kNoiseSide);
        std::ofstream out(folder / "TerrainNoise.dds", std::ios::binary);
        out.write(dds.data(), std::streamsize(dds.size()));
        if (!out.flush()) throw std::runtime_error("cannot write " + (folder / "TerrainNoise.dds").string());
    }

    std::size_t WriteLandLod(const std::filesystem::path& data, const Game& game, const World& world,
        const std::vector<CellCoordinates>& cells, const std::vector<PlacedCell>& placed,
        const std::vector<ogc::AssetSourcePtr>& assets, unsigned threads,
        std::map<std::string, std::size_t>& notes, int colorSide, LandDetail detail)
    {
        if (game.landLod == LandLod::nested) {
            return WriteNestedLandLod(data, game, world, cells, placed, assets, threads, notes, colorSide, detail);
        }
        const auto files = LodFiles(world, assets);
        if (files.empty()) return 0;
        // As object models name it: on Linux, another spelling is another folder.
        const auto folder = data / "Meshes" / "landscape" / "LOD";
        const auto pictures = data / "Textures" / "LandscapeLOD" / "Generated";
        std::filesystem::create_directories(folder);
        std::filesystem::create_directories(pictures);
        const auto write = [](const std::filesystem::path& path, const std::string& bytes) {
            std::ofstream out(path, std::ios::binary);
            out.write(bytes.data(), std::streamsize(bytes.size()));
            if (!out.flush()) throw std::runtime_error("cannot write " + path.string());
        };
        auto look = LoadLandLook(game, world, assets);
        const auto noise = LandNoise(kNoiseSide);
        double sum = 0;
        for (const auto& pixel : noise) sum += double(pixel[0]);
        look.noise = float(0.5 + 0.5 * sum / double(noise.size()) / 255.0);
        for (const auto& [note, count] : look.notes) notes[note] += count;
        std::map<CellCoordinates, const PlacedCell*> plants;
        for (std::size_t i = 0; i < cells.size(); ++i) plants[cells[i]] = &placed[i];
        std::vector<std::string> errors(files.size());
        Parallel(files.size(), threads, [&](std::size_t i) {
            try {
                const auto& file = files[i];
                const auto nif = LodNif(SimplifyLand(LandOfQuad(world, cells, placed, file.x, file.y)),
                    float(file.x) * 4096.0f, float(file.y) * 4096.0f);
                write(folder / (file.name + ".NIF"), nif);
                write(pictures / (file.name + ".dds"), EncodeDds(
                    LandColors(world, look, plants, file.x, file.y, kColorSide), kColorSide));
                write(pictures / (file.name + "_FN.dds"), EncodeDds(
                    LandNormals(world, file.x, file.y, kNormalSide), kNormalSide));
            } catch (const std::exception& error) {
                errors[i] = files[i].name + ": " + error.what();
            }
        });
        for (const auto& error : errors) {
            if (!error.empty()) throw std::runtime_error(error);
        }
        return files.size();
    }

    std::string LodNif(const LodMesh& mesh, float cornerX, float cornerY)
    {
        Writer nif;
        nif.data = "Gamebryo File Format, Version 20.0.0.5\n";
        nif.Add(std::uint32_t(0x14000005));
        nif.Add(std::uint8_t(1));  // little-endian
        nif.Add(std::uint32_t(11));
        nif.Add(std::uint32_t(2));  // blocks
        nif.Add(std::uint32_t(11));
        nif.Add(std::uint8_t(1));  // 3 strings about the export, empty
        nif.Add(std::uint8_t(0));
        nif.Add(std::uint8_t(1));
        nif.Add(std::uint8_t(0));
        nif.Add(std::uint8_t(1));
        nif.Add(std::uint8_t(0));
        nif.Add(std::uint16_t(2));
        nif.Text("NiTriShape");
        nif.Text("NiTriShapeData");
        nif.Add(std::uint16_t(0));
        nif.Add(std::uint16_t(1));
        nif.Add(std::uint32_t(0));  // groups

        nif.Add(std::uint32_t(0));  // name
        nif.Add(std::uint32_t(0));  // extra data
        nif.Add(std::int32_t(-1));  // controller
        nif.Add(std::uint16_t(14));
        for (const float value : { cornerX, cornerY, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f }) {
            nif.Add(value);
        }
        nif.Add(std::uint32_t(0));  // properties
        nif.Add(std::int32_t(-1));  // collision
        nif.Add(std::int32_t(1));   // data
        nif.Add(std::int32_t(-1));  // skin
        nif.Add(std::uint8_t(0));   // shader

        nif.Add(std::uint32_t(0));  // group
        nif.Add(std::uint16_t(mesh.vertices.size()));
        nif.Add(std::uint16_t(0));  // keep and compress flags
        nif.Add(std::uint8_t(1));
        float low = mesh.vertices.front()[2], high = low;
        for (const auto& vertex : mesh.vertices) {
            for (const float value : vertex) nif.Add(value);
            low = std::min(low, vertex[2]);
            high = std::max(high, vertex[2]);
        }
        nif.Add(std::uint16_t(0x1001));  // one set of texture coordinates
        nif.Add(std::uint8_t(0));        // no normals: they are in the _FN texture
        constexpr float half = kLodSpacing * (kLodSide - 1) / 2;
        const float middle = (low + high) / 2, up = high - middle;
        nif.Add(half);
        nif.Add(half);
        nif.Add(middle);
        nif.Add(std::sqrt(half * half * 2 + up * up) + 1.0f);
        nif.Add(std::uint8_t(0));  // colors
        for (const auto& vertex : mesh.vertices) {
            nif.Add(vertex[0] / (half * 2));
            nif.Add(vertex[1] / (half * 2));
        }
        nif.Add(std::uint16_t(0));  // consistency
        nif.Add(std::int32_t(-1));  // additional data
        nif.Add(std::uint16_t(mesh.triangles.size()));
        nif.Add(std::uint32_t(mesh.triangles.size() * 3));
        nif.Add(std::uint8_t(1));
        for (const auto& triangle : mesh.triangles) {
            for (const auto index : triangle) nif.Add(index);
        }
        nif.Add(std::uint16_t(0));  // match groups

        nif.Add(std::uint32_t(1));  // roots
        nif.Add(std::uint32_t(0));
        return nif.data;
    }
}
