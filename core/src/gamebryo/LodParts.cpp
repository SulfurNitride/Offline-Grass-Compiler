#include "ogc/gamebryo/LodParts.h"

#include <meshoptimizer.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

namespace ogc::gamebryo::lod
{
    int PowerOfTwo(int side)
    {
        int power = 4;
        while (power * 2 <= side) power *= 2;
        return power;
    }

    // Fills one atlas as far as they fit and returns the rest. Sides are powers of two
    // and the largest come first, so rows leave little empty.
    static std::vector<std::pair<Skin, Place>> Pack(Atlas& atlas, std::vector<std::pair<Skin, Place>> list)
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
                        at[k] = std::clamp(int((value - std::floor(value)) * float(side[k])), 0, side[k] - 1);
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

    // What PaintAnew paints, and what keeps its texture.
    struct Repainted
    {
        std::vector<ModelShape> ours, rest;
        std::vector<char> holes;  // of ours
        std::optional<Baked> baked;
    };

    static Repainted Repaint(const Model& model, std::vector<ModelShape> real, float scale, Skins& skins, const Detail& detail)
    {
        for (auto& shape : real) AddDirections(shape);
        Repainted out;
        for (auto& shape : model.shapes) {
            const auto skin = skins.Get(shape.texture);
            double clear = 0;
            if (skin && (shape.alpha ? skin->holes : HasHoles(skin->levels.front()))) clear = ClearPart(shape, skin->levels.front());
            if (clear > kMostHoles) {
                out.rest.push_back(shape);
                continue;
            }
            out.ours.push_back(shape);
            out.holes.push_back(clear > kFewHoles);
        }
        if (!out.ours.empty()) out.baked = BakeModel(out.ours, out.holes, real, skins, detail.paint / std::max(scale, 0.1f), detail.largestPaint, detail.reach, detail.fillPaint);
        return out;
    }

    std::optional<double> Unlike(const Model& model, const std::vector<ModelShape>& real, float scale, Skins& skins, const Detail& detail)
    {
        const auto painted = Repaint(model, real, scale, skins, detail).baked;
        return painted ? std::optional(painted->unlike) : std::nullopt;
    }

    void PaintAnew(Model& model, const std::string& path, std::vector<ModelShape> real, float scale, Skins& skins, const Detail& detail)
    {
        auto [ours, rest, holes, baked] = Repaint(model, std::move(real), scale, skins, detail);
        if (!baked) return;
        baked->shape.texture = baked->shape.normals = kPainted + path;
        baked->shape.alpha = std::any_of(holes.begin(), holes.end(), [](char any) { return any != 0; });
        baked->shape.bothSides = std::any_of(ours.begin(), ours.end(), [](const ModelShape& shape) { return shape.bothSides; });
        rest.push_back(std::move(baked->shape));
        model.shapes = std::move(rest);
        model.painted = std::move(baked->picture);
        model.paintedBumps = std::move(baked->bumps);
        if (!baked->gloss.pixels.empty()) model.paintedGloss = std::move(baked->gloss);
    }

    std::vector<ModelShape> SimplifiedModel(const std::vector<ModelShape>& shapes, float error, std::size_t fewest,
        bool dropSmall)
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

    struct TrunkMade
    {
        ModelShape shape;                 // empty: it is no trunk
        std::array<float, 3> low{}, high{};  // its ends
        float radius{};                   // halfway up
    };

    // A trunk of three sides through the middles of the real one at a few heights, as thick as that, and up to two
    // limbs. A simplifier makes spikes of it. Its texture is there once.
    static TrunkMade Trunk(const ModelShape& shape, const std::vector<std::array<std::uint32_t, 3>>& piece, std::size_t rings, bool straight = false)
    {
        using Point = std::array<float, 3>;
        constexpr float kLowest = 0.05f, kHighest = 0.95f, kSlim = 5, kRound = 0.3f, kLimb = 0.35f, kSlender = 0.6f, kFlare = 1.15f, kWidestFoot = 1.6f;
        constexpr float kSides = 1.21f;  // three sides are as wide as a round trunk, seen from all around
        constexpr std::size_t kMostLimbs = 2;
        const auto less = [](const Point& a, const Point& b) { return Point{ a[0] - b[0], a[1] - b[1], a[2] - b[2] }; };
        const auto dot = [](const Point& a, const Point& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
        const auto farthest = [&](const Point& from) {
            Point best = from;
            float most = 0;
            for (const auto& t : piece) for (const auto k : t) {
                const auto way = less(shape.vertices[k].position, from);
                if (dot(way, way) > most) most = dot(way, way), best = shape.vertices[k].position;
            }
            return best;
        };
        auto from = farthest(shape.vertices[piece[0][0]].position), to = farthest(from);
        if (from[2] > to[2]) std::swap(from, to);
        auto along = less(to, from);
        const float length = std::sqrt(dot(along, along));
        if (!(length > 0)) return {};
        for (auto& value : along) value /= length;
        const auto height = [&](const Point& p) { return dot(less(p, from), along); };

        struct Cut
        {
            Point middle{};
            float radius{};
        };
        const auto cuts = [&](float part) {
            const float at = part * length;
            std::map<Point, std::uint32_t> known;
            std::vector<std::uint32_t> parent;
            const auto root = [&](std::uint32_t i) {
                while (parent[i] != i) i = parent[i] = parent[parent[i]];
                return i;
            };
            std::vector<std::array<Point, 2>> lines;
            std::vector<std::uint32_t> group;
            for (const auto& t : piece) {
                std::array<Point, 2> line{};
                std::size_t found = 0;
                for (std::size_t k = 0; k < 3 && found < 2; ++k) {
                    auto a = shape.vertices[t[k]].position, b = shape.vertices[t[(k + 1) % 3]].position;
                    if (b < a) std::swap(a, b);  // the same point for the triangle beside it
                    const float ha = height(a) - at, hb = height(b) - at;
                    if ((ha < 0) == (hb < 0)) continue;
                    for (std::size_t c = 0; c < 3; ++c) line[found][c] = a[c] + (b[c] - a[c]) * (ha / (ha - hb));
                    ++found;
                }
                if (found < 2) continue;
                std::array<std::uint32_t, 2> ends{};
                for (std::size_t k = 0; k < 2; ++k) {
                    const auto [place, added] = known.try_emplace(line[k], std::uint32_t(parent.size()));
                    if (added) parent.push_back(place->second);
                    ends[k] = place->second;
                }
                parent[root(ends[0])] = root(ends[1]);
                lines.push_back(line);
                group.push_back(ends[0]);
            }
            std::map<std::uint32_t, std::vector<std::size_t>> loops;
            for (std::size_t i = 0; i < lines.size(); ++i) loops[root(group[i])].push_back(i);
            std::vector<Cut> out;
            for (const auto& [first, own] : loops) {
                Cut cut;
                float all = 0;
                const auto each = [&](const auto& look) {
                    for (const auto i : own) {
                        const auto way = less(lines[i][1], lines[i][0]);
                        Point middle{};
                        for (std::size_t c = 0; c < 3; ++c) middle[c] = (lines[i][0][c] + lines[i][1][c]) / 2;
                        look(middle, std::sqrt(dot(way, way)));
                    }
                };
                each([&](const Point& p, float part) {
                    for (std::size_t c = 0; c < 3; ++c) cut.middle[c] += p[c] * part;
                    all += part;
                });
                if (!(all > 0)) continue;
                for (auto& value : cut.middle) value /= all;
                float least = 1e30f, most = 0;
                each([&](const Point& p, float part) {
                    const auto way = less(p, cut.middle);
                    const float d = std::sqrt(dot(way, way));
                    cut.radius += d * part / all;
                    least = std::min(least, d);
                    most = std::max(most, d);
                });
                if (cut.radius > 0 && least >= most * kRound) out.push_back(cut);
            }
            return out;
        };
        const auto nearest = [&](const std::vector<Cut>& list, const Point& p) {
            std::size_t best = 0;
            float most = 1e30f;
            for (std::size_t i = 0; i < list.size(); ++i) {
                const auto way = less(list[i].middle, p);
                if (dot(way, way) < most) most = dot(way, way), best = i;
            }
            return best;
        };

        std::vector<Cut> stem;
        std::vector<Cut> others;
        for (std::size_t i = 0; i < rings; ++i) {
            auto list = cuts(kLowest + (kHighest - kLowest) * float(i) / float(rings - 1));
            if (list.empty()) {  // broken off below its highest splinter
                if (stem.size() < 2) return {};
                break;
            }
            std::size_t own = 0;
            if (stem.empty()) {
                for (std::size_t k = 1; k < list.size(); ++k) if (list[k].radius > list[own].radius) own = k;
            } else {
                own = nearest(list, stem.back().middle);
            }
            stem.push_back(list[own]);
            list.erase(list.begin() + std::ptrdiff_t(own));
            others = std::move(list);
        }
        if (length < stem[stem.size() / 2].radius * 2 * kSlim) return {};
        // Down to the ground.
        for (std::size_t c = 0; c < 3; ++c) stem[0].middle[c] -= along[c] * height(stem[0].middle);
        // Roots spread out in the lowest part only. Three sides would be a cone.
        stem[0].radius = std::min(stem[0].radius * kFlare, stem[1].radius * kWidestFoot);

        // Where its texture lies, and which way it runs up the trunk.
        std::array<float, 2> low{ 1e30f, 1e30f }, high{ -1e30f, -1e30f }, with{};
        for (const auto& t : piece) for (const auto k : t) {
            const auto& vertex = shape.vertices[k];
            for (std::size_t a = 0; a < 2; ++a) {
                low[a] = std::min(low[a], vertex.uv[a]);
                high[a] = std::max(high[a], vertex.uv[a]);
            }
        }
        for (const auto& t : piece) for (const auto k : t) for (std::size_t a = 0; a < 2; ++a) {
            const auto& vertex = shape.vertices[k];
            if (high[a] > low[a]) with[a] += ((vertex.uv[a] - low[a]) / (high[a] - low[a]) - 0.5f) * (height(vertex.position) / length - 0.5f);
        }
        const std::size_t up = std::abs(with[1]) >= std::abs(with[0]) ? 1 : 0;

        ModelShape out = shape;
        out.vertices.clear();
        out.triangles.clear();
        Point side{};
        std::size_t least = 0;
        for (std::size_t c = 1; c < 3; ++c) if (std::abs(along[c]) < std::abs(along[least])) least = c;
        side[least] = 1;
        for (std::size_t c = 0; c < 3; ++c) side[c] -= along[least] * along[c];
        const float size = std::sqrt(dot(side, side));
        for (auto& value : side) value /= size;
        const Point across{ along[1] * side[2] - along[2] * side[1], along[2] * side[0] - along[0] * side[2], along[0] * side[1] - along[1] * side[0] };
        constexpr std::array<std::array<float, 2>, 4> kCorners{ { { 1, 0 }, { -0.5f, 0.8660254f }, { -0.5f, -0.8660254f }, { 1, 0 } } };
        const auto tube = [&](const std::vector<Cut>& list) {
            const auto start = std::uint32_t(out.vertices.size());
            const bool pointed = list.back().radius < list[list.size() - 2].radius * kSlender;
            for (const auto& ring : list) {
                const float part = std::clamp(height(ring.middle) / length, 0.0f, 1.0f);
                for (std::size_t k = 0; k < 4; ++k) {  // the first corner twice: the texture ends there
                    ShapeVertex vertex;
                    for (std::size_t c = 0; c < 3; ++c) {
                        vertex.normal[c] = side[c] * kCorners[k][0] + across[c] * kCorners[k][1];
                        vertex.position[c] = ring.middle[c] + vertex.normal[c] * (pointed && &ring == &list.back() ? 0 : ring.radius * kSides);
                    }
                    vertex.uv[up] = low[up] + (high[up] - low[up]) * (with[up] >= 0 ? part : 1 - part);
                    vertex.uv[1 - up] = low[1 - up] + (high[1 - up] - low[1 - up]) * float(k) / 3;
                    out.vertices.push_back(vertex);
                }
            }
            for (std::uint32_t ring = 0; ring + 1 < list.size(); ++ring) {
                for (std::uint32_t k = 0; k < 3; ++k) {
                    const auto a = start + ring * 4 + k;
                    if (!pointed || ring + 2 < list.size()) out.triangles.push_back({ a, a + 1, a + 5 });
                    else { out.triangles.push_back({ a, a + 1, a + 4 }); continue; }
                    out.triangles.push_back({ a, a + 5, a + 4 });
                }
            }
        };
        const auto fork = stem[stem.size() / 2];
        if (straight) stem.erase(stem.begin() + 1, stem.end() - 1);
        tube(stem);
        std::stable_sort(others.begin(), others.end(), [](const Cut& a, const Cut& b) { return a.radius > b.radius; });
        for (std::size_t i = 0; i < std::min(others.size(), straight ? 0 : kMostLimbs); ++i) {
            if (others[i].radius < fork.radius * kLimb) break;
            tube({ { fork.middle, std::min(fork.radius, others[i].radius * 1.5f) }, others[i] });
        }
        AddDirections(out);
        return { std::move(out), stem.front().middle, stem.back().middle, fork.radius };
    }

    // Split trees have their wood in a trunk of its own inside the bark, and some have two barks.
    static bool Inside(const TrunkMade& one, const TrunkMade& other)
    {
        constexpr float kLonger = 1.25f;
        std::array<float, 3> along{}, middle{};
        float length = 0, own = 0, on = 0;
        for (std::size_t c = 0; c < 3; ++c) {
            along[c] = other.high[c] - other.low[c];
            length += along[c] * along[c];
            own += (one.high[c] - one.low[c]) * (one.high[c] - one.low[c]);
            middle[c] = (one.low[c] + one.high[c]) / 2 - other.low[c];
        }
        if (!(length > 0) || own > length * kLonger * kLonger) return false;
        for (std::size_t c = 0; c < 3; ++c) on += middle[c] * along[c] / length;
        if (on < 0 || on > 1) return false;
        float off = 0;
        for (std::size_t c = 0; c < 3; ++c) off += (middle[c] - along[c] * on) * (middle[c] - along[c] * on);
        return std::sqrt(off) < other.radius;
    }

    std::vector<ModelShape> ThinnedTree(std::vector<ModelShape> real, std::size_t trunk, std::size_t crown, float error, double fewest)
    {
        constexpr std::size_t kCard = 12;  // triangles at most
        constexpr float kLargest = 2.2f;
        constexpr std::size_t kTooMany = 14;  // times the triangles wanted of the cards
        constexpr float kShortTrunk = 0.35f;  // of the longest
        constexpr float kBent = 0.15f;        // how far a card may be flattened, of its size
        using Triangles = std::vector<std::array<std::uint32_t, 3>>;
        struct Parts
        {
            std::vector<Triangles> bark, cards;
        };
        std::vector<Parts> parts;
        std::size_t barks = 0, cards = 0;
        double whole = 0, flat = 0;  // the area of the cards, and once they are flattened
        for (auto& shape : real) {
            for (const auto& vertex : shape.vertices) {
                for (const float value : vertex.position) if (!std::isfinite(value)) return {};
                for (const float value : vertex.uv) if (!std::isfinite(value)) return {};
            }
            // What hangs together, also where two points are in one place.
            std::map<std::array<float, 3>, std::uint32_t> places;
            std::vector<std::uint32_t> at, parent;
            for (const auto& vertex : shape.vertices) {
                const auto [found, added] = places.try_emplace(vertex.position, std::uint32_t(parent.size()));
                if (added) parent.push_back(found->second);
                at.push_back(found->second);
            }
            const auto root = [&](std::uint32_t i) {
                while (parent[i] != i) i = parent[i] = parent[parent[i]];
                return i;
            };
            for (const auto& t : shape.triangles) for (const auto k : { t[1], t[2] }) parent[root(at[k])] = root(at[t[0]]);
            const auto area = [&](const Triangles& triangles) {
                double sum = 0;
                for (const auto& t : triangles) {
                    const auto &a = shape.vertices[t[0]].position, &b = shape.vertices[t[1]].position, &c = shape.vertices[t[2]].position;
                    std::array<double, 3> across{};
                    for (std::size_t i = 0; i < 3; ++i) {
                        const std::size_t j = (i + 1) % 3, k = (i + 2) % 3;
                        across[i] = double(b[j] - a[j]) * double(c[k] - a[k]) - double(b[k] - a[k]) * double(c[j] - a[j]);
                    }
                    sum += std::sqrt(across[0] * across[0] + across[1] * across[1] + across[2] * across[2]) / 2;
                }
                return sum;
            };
            std::map<std::uint32_t, Triangles> pieces;
            for (const auto& t : shape.triangles) pieces[root(at[t[0]])].push_back(t);
            auto& own = parts.emplace_back();
            for (auto& [id, piece] : pieces) {
                if (piece.size() > kCard) {
                    // Bark that repeats is stretched to be there once: no triangle has to be cut.
                    std::set<std::uint32_t> points;
                    for (const auto& t : piece) points.insert(t.begin(), t.end());
                    for (std::size_t axis = 0; axis < 2; ++axis) {
                        float low = shape.vertices[*points.begin()].uv[axis], high = low;
                        for (const auto i : points) {
                            low = std::min(low, shape.vertices[i].uv[axis]);
                            high = std::max(high, shape.vertices[i].uv[axis]);
                        }
                        if (low >= -0.01f && high <= 1.01f) continue;
                        for (const auto i : points) shape.vertices[i].uv[axis] = (shape.vertices[i].uv[axis] - low) / std::max(high - low, 1.0f);
                    }
                    barks += piece.size();
                    own.bark.push_back(piece);
                } else {
                    whole += area(piece);
                    // A twig is often a bent card of some ten triangles. Two show the same from afar.
                    if (piece.size() > 2) {
                        std::vector<unsigned> indices;
                        for (const auto& t : piece) indices.insert(indices.end(), t.begin(), t.end());
                        std::array<float, 3> low = shape.vertices[indices[0]].position, high = low;
                        for (const auto i : indices) {
                            for (std::size_t c = 0; c < 3; ++c) {
                                low[c] = std::min(low[c], shape.vertices[i].position[c]);
                                high[c] = std::max(high[c], shape.vertices[i].position[c]);
                            }
                        }
                        const float size = std::max({ high[0] - low[0], high[1] - low[1], high[2] - low[2] });
                        std::vector<unsigned> fewer(indices.size());
                        fewer.resize(meshopt_simplify(fewer.data(), indices.data(), indices.size(), shape.vertices[0].position.data(),
                            shape.vertices.size(), sizeof(ShapeVertex), 6, size * kBent, meshopt_SimplifyErrorAbsolute | meshopt_SimplifySparse));
                        if (!fewer.empty()) {
                            piece.clear();
                            for (std::size_t i = 0; i + 2 < fewer.size(); i += 3) piece.push_back({ fewer[i], fewer[i + 1], fewer[i + 2] });
                        }
                    }
                    flat += area(piece);
                    cards += piece.size();
                    own.cards.push_back(std::move(piece));
                }
            }
        }
        if (cards > crown * kTooMany) return {};
        const double share = cards > 0 ? std::clamp(double(crown) / double(cards), fewest, 1.0) : 1;
        // As much of the twigs as before.
        const float larger = flat > 0 ? std::clamp(float(std::sqrt(whole / (flat * share))), 1.0f, kLargest) : 1.0f;
        const auto rings = std::clamp<std::size_t>(trunk / 6 + 1, 3, 8);
        std::vector<std::vector<TrunkMade>> trunks(real.size());
        std::vector<TrunkMade*> thickest;
        for (std::size_t s = 0; s < real.size(); ++s) {
            for (const auto& bark : parts[s].bark) trunks[s].push_back(Trunk(real[s], bark, rings));
        }
        for (auto& list : trunks) for (auto& one : list) if (!one.shape.triangles.empty()) thickest.push_back(&one);
        std::stable_sort(thickest.begin(), thickest.end(), [](const TrunkMade* a, const TrunkMade* b) { return a->radius > b->radius; });
        std::set<const TrunkMade*> hidden;
        for (std::size_t i = 1; i < thickest.size(); ++i) {
            for (std::size_t k = 0; k < i; ++k) if (!hidden.contains(thickest[k]) && Inside(*thickest[i], *thickest[k])) hidden.insert(thickest[i]);
        }
        // Splinters and stubs are no trunks of their own: dead trees have dozens.
        const auto lengthOf = [](const TrunkMade& one) {
            float sum = 0;
            for (std::size_t c = 0; c < 3; ++c) sum += (one.high[c] - one.low[c]) * (one.high[c] - one.low[c]);
            return std::sqrt(sum);
        };
        float longest = 0;
        for (const auto* one : thickest) longest = std::max(longest, lengthOf(*one));
        for (auto* one : thickest) if (lengthOf(*one) < longest * kShortTrunk) one->shape.triangles.clear(), one->shape.vertices.clear();
        // Of several stems one is bent and has limbs, when there are few triangles.
        if (rings == 3 && !thickest.empty()) {
            for (std::size_t s = 0; s < real.size(); ++s) {
                for (std::size_t i = 0; i < trunks[s].size(); ++i) {
                    auto& one = trunks[s][i];
                    if (&one != thickest[0] && !one.shape.triangles.empty() && !hidden.contains(&one)) one.shape = Trunk(real[s], parts[s].bark[i], rings, true).shape;
                }
            }
        }
        std::vector<ModelShape> out;
        for (std::size_t s = 0; s < real.size(); ++s) {
            const auto& shape = real[s];
            ModelShape left = shape;
            left.vertices.clear();
            left.triangles.clear();
            const auto add = [&](const Triangles& triangles, float scale) {
                std::map<std::uint32_t, std::uint32_t> known;
                std::array<float, 3> middle{};
                for (const auto& t : triangles) {
                    std::array<std::uint32_t, 3> triangle{};
                    for (std::size_t k = 0; k < 3; ++k) {
                        const auto [found, added] = known.try_emplace(t[k], std::uint32_t(left.vertices.size()));
                        if (added) {
                            left.vertices.push_back(shape.vertices[t[k]]);
                            for (std::size_t c = 0; c < 3; ++c) middle[c] += shape.vertices[t[k]].position[c];
                        }
                        triangle[k] = found->second;
                    }
                    left.triangles.push_back(triangle);
                }
                if (scale == 1) return;
                for (const auto& [from, to] : known) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        auto& value = left.vertices[to].position[c];
                        const float center = middle[c] / float(known.size());
                        value = center + (value - center) * scale;
                    }
                }
            };
            Triangles rest;  // roots, hedges and the like
            for (std::size_t i = 0; i < trunks[s].size(); ++i) {
                const auto &own = trunks[s][i].shape;
                const auto& bark = parts[s].bark[i];
                if (hidden.contains(&trunks[s][i])) continue;
                const auto start = std::uint32_t(left.vertices.size());
                left.vertices.insert(left.vertices.end(), own.vertices.begin(), own.vertices.end());
                for (const auto& t : own.triangles) left.triangles.push_back({ t[0] + start, t[1] + start, t[2] + start });
                if (own.triangles.empty()) rest.insert(rest.end(), bark.begin(), bark.end());
            }
            if (!rest.empty()) {
                std::vector<unsigned> indices;
                for (const auto& t : rest) indices.insert(indices.end(), t.begin(), t.end());
                const auto most = std::max<std::size_t>(trunk * rest.size() / barks, 8);
                std::vector<unsigned> fewer(indices.size());
                fewer.resize(meshopt_simplify(fewer.data(), indices.data(), indices.size(), shape.vertices[0].position.data(), shape.vertices.size(),
                    sizeof(ShapeVertex), std::min(most * 3, indices.size()), error, meshopt_SimplifyErrorAbsolute | meshopt_SimplifyPermissive));  // bark has seams all over
                Triangles triangles;
                for (std::size_t i = 0; i + 2 < fewer.size(); i += 3) triangles.push_back({ fewer[i], fewer[i + 1], fewer[i + 2] });
                add(triangles, 1);
            }
            double due = 0.5;
            for (const auto& card : parts[s].cards) {
                due += share;
                if (due < 1) continue;
                due -= 1;
                add(card, larger);
            }
            CutRepeats(left);  // of the cards
            if (!left.triangles.empty()) out.push_back(std::move(left));
        }
        return out;
    }

    void Thin(std::vector<ModelShape>& shapes, std::size_t most, float error)
    {
        constexpr float kSharp = 0.5f;  // cosine
        std::size_t all = 0;
        for (const auto& shape : shapes) all += shape.triangles.size();
        if (all <= most) return;
        for (auto& shape : shapes) {
            std::vector<unsigned> indices, fewer;
            bool finite = true;
            for (const auto& vertex : shape.vertices) {
                for (const float value : vertex.position) finite = finite && std::isfinite(value);
                for (const float value : vertex.uv) finite = finite && std::isfinite(value);
            }
            if (!finite || shape.triangles.empty()) continue;
            for (const auto& t : shape.triangles) indices.insert(indices.end(), t.begin(), t.end());
            // Points that differ only in the way they face would each be a seam: joined, unless the edge is sharp.
            std::vector<unsigned> first(shape.vertices.size());
            std::map<std::array<float, 5>, std::vector<unsigned>> known;
            for (std::size_t i = 0; i < first.size(); ++i) {
                const auto& v = shape.vertices[i];
                auto& same = known[{ v.position[0], v.position[1], v.position[2], v.uv[0], v.uv[1] }];
                const auto found = std::find_if(same.begin(), same.end(), [&](unsigned other) {
                    const auto& n = shape.vertices[other].normal;
                    return n[0] * v.normal[0] + n[1] * v.normal[1] + n[2] * v.normal[2] > kSharp;
                });
                first[i] = found != same.end() ? *found : unsigned(i);
                if (found == same.end()) same.push_back(unsigned(i));
            }
            for (auto& i : indices) i = first[i];
            fewer.resize(indices.size());
            const auto wanted = std::max<std::size_t>(most * shape.triangles.size() / all, 2) * 3;
            fewer.resize(meshopt_simplify(fewer.data(), indices.data(), indices.size(), shape.vertices[0].position.data(), shape.vertices.size(),
                sizeof(ShapeVertex), std::min(wanted, indices.size()), error, meshopt_SimplifyErrorAbsolute | meshopt_SimplifyPrune));
            std::vector<std::int64_t> at(shape.vertices.size(), -1);
            std::vector<ShapeVertex> vertices;
            shape.triangles.clear();
            for (std::size_t i = 0; i + 2 < fewer.size(); i += 3) {
                std::array<std::uint32_t, 3> t{};
                for (std::size_t k = 0; k < 3; ++k) {
                    auto& to = at[fewer[i + k]];
                    if (to < 0) {
                        to = std::int64_t(vertices.size());
                        vertices.push_back(shape.vertices[fewer[i + k]]);
                    }
                    t[k] = std::uint32_t(to);
                }
                shape.triangles.push_back(t);
            }
            shape.vertices = std::move(vertices);
        }
        std::erase_if(shapes, [](const ModelShape& shape) { return shape.triangles.empty(); });
    }

    void MakeWhole(Model& model, const std::vector<ModelShape>& real, float scale, std::size_t copies, Skins& skins,
        const std::vector<ogc::AssetSourcePtr>& assets, const Detail& detail)
    {
        scale = std::max(scale, 0.1f);
        auto shapes = real;
        std::erase_if(shapes, [](const ModelShape& shape) { return shape.texture.empty() || shape.decal; });
        const float size = SizeOf(shapes);
        if (size * scale < kSmallest) return;
        const float near = std::max(detail.beside / scale, size * kPartOfReal);
        const double lacking = Lacking(model.shapes, shapes, skins, near);
        if (lacking < kMostLacking) return;
        PaintModel(shapes, assets, model.notes);
        auto own = SimplifiedForMany(shapes, scale, copies, detail);
        const double less = own.empty() ? 1.0 : Lacking(own, real, skins, near);
        if (less > lacking / 2) return;
        model.shapes = std::move(own);
        if (size * scale < kPlainFar) model.far = SimplifiedModel(shapes, detail.farError / scale, kFewestFar, true);
    }

    bool IsPlant(const std::string& path)
    {
        for (const char* name : { "tree", "plant", "bush" }) {
            if (path.find(name) != std::string::npos) return true;
        }
        return false;
    }
}
