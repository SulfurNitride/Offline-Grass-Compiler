#include "ogc/gamebryo/LandLod.h"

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
        constexpr int kLast = kLodSide - 1;
        constexpr std::size_t kMaxStrip = 65535;  // NiTriStripsData counts in 16 bits
        // Land over grass hides it; land under it only shows a gap from the side.
        constexpr double kOverGrass = 4.0;
        constexpr double kFlatEnough = 6.0;  // units; no more triangles for less
        constexpr double kEdgeOver = 12.0, kEdgeUnder = 36.0;
        constexpr int kFitPasses = 24;

        struct Point
        {
            int x, y;
        };

        std::size_t At(int x, int y) { return std::size_t(y) * kLodSide + std::size_t(x); }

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
            explicit Simplifier(const LodLand& land) : land_(land), vertexAt_(land.heights.size(), -1)
            {
                AddVertex({ 0, 0 });
                AddVertex({ kLast, 0 });
                AddVertex({ kLast, kLast });
                AddVertex({ 0, kLast });
                triangles_.push_back({ { 0, 1, 2 }, { -1, -1, 1 } });
                triangles_.push_back({ { 0, 2, 3 }, { 0, -1, -1 } });
                Measure(0);
                Measure(1);
                for (int side = 0; side < 4; ++side) {
                    std::vector<int> cuts;
                    CutEdge(side, 0, kLast, cuts);
                    for (const int cut : cuts) Insert(OnEdge(side, cut));
                }
            }

            // Adds the worst point until there are that many triangles.
            void Refine(std::size_t count)
            {
                while (triangles_.size() + 2 <= count && !worst_.empty()) {
                    const auto next = worst_.top();
                    worst_.pop();
                    if (next.version != triangles_[std::size_t(next.triangle)].version) continue;
                    Insert(next.point);
                }
            }

            std::vector<std::array<std::uint16_t, 3>> Triangles() const
            {
                std::vector<std::array<std::uint16_t, 3>> list;
                for (const auto& t : triangles_) {
                    list.push_back({ std::uint16_t(t.v[0]), std::uint16_t(t.v[1]), std::uint16_t(t.v[2]) });
                }
                return list;
            }

            LodMesh Mesh() const
            {
                const auto z = Fit();
                LodMesh mesh;
                for (std::size_t i = 0; i < points_.size(); ++i) {
                    mesh.vertices.push_back({ float(points_[i].x) * kLodSpacing,
                        float(points_[i].y) * kLodSpacing, float(std::floor(z[i])) });
                }
                mesh.triangles = Triangles();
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
                    return At(point.x, point.y) > At(other.point.x, other.point.y);
                }
            };

            double Ground(Point p) const { return land_.heights[At(p.x, p.y)]; }

            double Cost(int x, int y, double over) const
            {
                if (over <= 0) return -over;
                return land_.grass[At(x, y)] ? over * kOverGrass : over;
            }

            static Point OnEdge(int side, int i)
            {
                switch (side) {
                case 0: return { i, 0 };
                case 1: return { i, kLast };
                case 2: return { 0, i };
                default: return { kLast, i };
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
                Worst worst{ kFlatEnough, index, t.version, { -1, -1 } };
                Scan(a, b, c, [&](int x, int y, double wa, double wb, double wc) {
                    // The outer edge has its points already.
                    if (x == 0 || y == 0 || x == kLast || y == kLast) return;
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

            // Walks to the triangle with p, from the one changed last.
            int Find(Point p) const
            {
                int at = last_;
                for (std::size_t steps = 0; steps <= triangles_.size(); ++steps) {
                    const auto& t = triangles_[std::size_t(at)];
                    int next = -1;
                    for (std::size_t i = 0; i < 3 && next < 0; ++i) {
                        if (Cross(P(t.v[i]), P(t.v[(i + 1) % 3]), p) < 0) next = t.to[i];
                    }
                    if (next < 0) return at;
                    at = next;
                }
                throw std::logic_error("land LOD: point not found");
            }

            void Insert(Point p)
            {
                const int first = Find(p);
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
                last_ = first;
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
                if (other < 0) return;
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
                            const double w = over > 0 && land_.grass[At(x, y)] ? kOverGrass * kOverGrass : 1.0;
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
                        if (p.x == 0 || p.y == 0 || p.x == kLast || p.y == kLast || weight[i] == 0) continue;
                        z[i] -= pull[i] / weight[i];
                    }
                }
                return z;
            }

            const LodLand& land_;
            std::vector<Point> points_;
            std::vector<int> vertexAt_;
            std::vector<Triangle> triangles_;
            std::priority_queue<Worst> worst_;
            int last_{};
        };

        // One strip over every triangle, joined by empty triangles. Starts where
        // the fewest neighbours are left, and takes the longest of the three ways.
        std::vector<std::uint16_t> MakeStrip(const std::vector<std::array<std::uint16_t, 3>>& triangles)
        {
            const int count = int(triangles.size());
            std::vector<std::pair<std::uint32_t, int>> edges;  // from << 16 | to, triangle
            for (int t = 0; t < count; ++t) {
                for (int i = 0; i < 3; ++i) {
                    const auto& v = triangles[std::size_t(t)];
                    edges.push_back({ std::uint32_t(v[std::size_t(i)]) << 16 | v[std::size_t((i + 1) % 3)], t });
                }
            }
            std::sort(edges.begin(), edges.end());
            const auto across = [&](std::uint16_t from, std::uint16_t to) {
                const std::pair<std::uint32_t, int> key{ std::uint32_t(from) << 16 | to, 0 };
                const auto found = std::lower_bound(edges.begin(), edges.end(), key);
                return found != edges.end() && found->first == key.first ? found->second : -1;
            };
            std::vector<int> used(triangles.size(), -1);  // the try that took it; count: taken
            const int taken = count * 3 + 3;
            const auto left = [&](int t) {
                int free = 0;
                const auto& v = triangles[std::size_t(t)];
                for (std::size_t i = 0; i < 3; ++i) {
                    const int next = across(v[(i + 1) % 3], v[i]);
                    free += next >= 0 && used[std::size_t(next)] != taken;
                }
                return free;
            };
            std::array<std::vector<int>, 4> queue;
            for (int t = count - 1; t >= 0; --t) queue[std::size_t(left(t))].push_back(t);

            std::vector<std::uint16_t> strip;
            int attempt = 0;
            for (;;) {
                int start = -1;
                for (std::size_t n = 0; n < 4 && start < 0; ++n) {
                    while (!queue[n].empty() && start < 0) {
                        const int t = queue[n].back();
                        queue[n].pop_back();
                        if (used[std::size_t(t)] != taken && left(t) == int(n)) start = t;
                    }
                }
                if (start < 0) break;
                std::vector<std::uint16_t> best;
                std::vector<int> bestPath;
                for (std::size_t turn = 0; turn < 3; ++turn) {
                    ++attempt;
                    const auto& v = triangles[std::size_t(start)];
                    std::vector<std::uint16_t> run{ v[turn], v[(turn + 1) % 3], v[(turn + 2) % 3] };
                    std::vector<int> path{ start };
                    used[std::size_t(start)] = attempt;
                    for (;;) {
                        // The next triangle has the last two points; odd ones are turned round.
                        const auto free = [&](int next) {
                            return next >= 0 && used[std::size_t(next)] != taken && used[std::size_t(next)] != attempt;
                        };
                        auto a = run[run.size() - 2];
                        const auto b = run.back();
                        int next = run.size() % 2 ? across(b, a) : across(a, b);
                        if (!free(next)) {
                            // Turn: p a b becomes p a p b, and goes on over p b.
                            const auto p = run[run.size() - 3];
                            next = run.size() % 2 ? across(p, b) : across(b, p);
                            if (p == a || p == b || !free(next)) break;
                            run.back() = p;
                            run.push_back(b);
                            a = p;
                        }
                        const auto& n = triangles[std::size_t(next)];
                        for (const auto p : n) {
                            if (p != a && p != b) {
                                run.push_back(p);
                                break;
                            }
                        }
                        used[std::size_t(next)] = attempt;
                        path.push_back(next);
                    }
                    if (path.size() > bestPath.size()) {
                        best = std::move(run);
                        bestPath = std::move(path);
                    }
                }
                if (!strip.empty()) {
                    const auto last = strip.back();
                    strip.push_back(last);
                    strip.push_back(best.front());
                    if (strip.size() % 2) strip.push_back(best.front());  // keep which side is up
                }
                strip.insert(strip.end(), best.begin(), best.end());
                for (const int t : bestPath) used[std::size_t(t)] = taken;
                for (const int t : bestPath) {
                    const auto& v = triangles[std::size_t(t)];
                    for (std::size_t i = 0; i < 3; ++i) {
                        const int next = across(v[(i + 1) % 3], v[i]);
                        if (next >= 0 && used[std::size_t(next)] != taken) queue[std::size_t(left(next))].push_back(next);
                    }
                }
            }
            return strip;
        }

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

    LodMesh SimplifyLand(const LodLand& land)
    {
        constexpr auto size = std::size_t(kLodSide) * kLodSide;
        if (land.heights.size() != size || land.grass.size() != size) {
            throw std::invalid_argument("land LOD: wrong size");
        }
        // The empty triangles between the runs of a strip count too, and how many
        // there are is only known afterwards.
        for (std::size_t count = 60000;;) {
            Simplifier simplifier(land);
            simplifier.Refine(count);
            auto strip = MakeStrip(simplifier.Triangles());
            if (strip.size() - 2 <= kMaxStrip) {
                auto mesh = simplifier.Mesh();
                mesh.strip = std::move(strip);
                return mesh;
            }
            count = std::min(count * 99 / 100, count * kMaxStrip / strip.size() * 995 / 1000);
        }
    }

    LodLand LandOfQuad(const World& world, const std::vector<CellCoordinates>& cells,
        const std::vector<PlacedCell>& placed, int x, int y)
    {
        constexpr float none = std::numeric_limits<float>::max();
        constexpr float noLand = -2048.0f;
        LodLand quad;
        quad.heights.assign(std::size_t(kLodSide) * kLodSide, none);
        quad.grass.assign(quad.heights.size(), 0);
        // With the cells around: neighbours can differ where they meet, and both
        // quads must take the same height there.
        for (int cy = -1; cy <= kLodCells; ++cy) {
            for (int cx = -1; cx <= kLodCells; ++cx) {
                const auto land = world.lands.find({ y + cy, x + cx });
                if (land == world.lands.end()) continue;
                for (int j = std::max(0, -cy * 32); j <= std::min(32, kLast - cy * 32); ++j) {
                    for (int i = std::max(0, -cx * 32); i <= std::min(32, kLast - cx * 32); ++i) {
                        auto& height = quad.heights[At(cx * 32 + i, cy * 32 + j)];
                        height = std::min(height, land->second.heights[std::size_t(j * 33 + i)]);
                    }
                }
            }
        }
        for (auto& height : quad.heights) {
            if (height == none) height = noLand;
        }
        for (std::size_t n = 0; n < cells.size(); ++n) {
            const int cx = cells[n].second - x, cy = cells[n].first - y;
            if (cx < 0 || cy < 0 || cx >= kLodCells || cy >= kLodCells) continue;
            for (const auto& chunk : placed[n].chunks) {
                const int left = cx * 32 + chunk.chunk % kChunksPerSide * 4;
                const int low = cy * 32 + chunk.chunk / kChunksPerSide * 4;
                for (const auto& plant : chunk.plants) {
                    const int px = std::clamp(left + int(std::floor(plant.x / kLodSpacing)), 0, kLast - 1);
                    const int py = std::clamp(low + int(std::floor(plant.y / kLodSpacing)), 0, kLast - 1);
                    for (const auto at : { At(px, py), At(px + 1, py), At(px, py + 1), At(px + 1, py + 1) }) {
                        quad.grass[at] = 1;
                    }
                }
            }
        }
        return quad;
    }

    std::size_t WriteLandLod(const std::filesystem::path& data, const World& world,
        const std::vector<CellCoordinates>& cells, const std::vector<PlacedCell>& placed,
        const std::vector<ogc::AssetSourcePtr>& assets, unsigned threads)
    {
        std::set<CellCoordinates> quads;
        const auto corner = [](int cell) { return (cell >= 0 ? cell : cell - kLodCells + 1) / kLodCells * kLodCells; };
        for (const auto& [cell, land] : world.lands) quads.insert({ corner(cell.first), corner(cell.second) });
        struct File
        {
            int x, y;
            std::string name;
        };
        std::vector<File> files;
        for (const auto& [y, x] : quads) {
            char name[64];
            std::snprintf(name, sizeof name, "%u.%02d.%02d.%d.NIF", unsigned(world.formId), x, y, kLodCells);
            if (ogc::ResolveGrassModelAsset("Landscape\\LOD\\" + std::string(name), assets)) {
                files.push_back({ x, y, name });
            }
        }
        if (files.empty()) return 0;
        const auto folder = data / "Meshes" / "Landscape" / "LOD";
        std::filesystem::create_directories(folder);
        std::vector<std::string> errors(files.size());
        Parallel(files.size(), threads, [&](std::size_t i) {
            try {
                const auto& file = files[i];
                const auto nif = LodNif(SimplifyLand(LandOfQuad(world, cells, placed, file.x, file.y)),
                    float(file.x) * 4096.0f, float(file.y) * 4096.0f);
                std::ofstream out(folder / file.name, std::ios::binary);
                out.write(nif.data(), std::streamsize(nif.size()));
                if (!out.flush()) errors[i] = "cannot write " + (folder / file.name).string();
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
        nif.Text("NiTriStrips");
        nif.Text("NiTriStripsData");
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
        constexpr float half = kLodSpacing * kLast / 2;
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
        nif.Add(std::uint16_t(mesh.strip.size() - 2));
        nif.Add(std::uint16_t(1));
        nif.Add(std::uint16_t(mesh.strip.size()));
        nif.Add(std::uint8_t(1));
        for (const auto index : mesh.strip) nif.Add(index);

        nif.Add(std::uint32_t(1));  // roots
        nif.Add(std::uint32_t(0));
        return nif.data;
    }
}
