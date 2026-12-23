#include "BakeModel.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <tuple>

namespace ogc::gamebryo
{
    namespace
    {
        using Vec = std::array<float, 3>;

        constexpr int kLargestSkin = 256;
        constexpr std::size_t kMostCharts = 4000;
        constexpr float kDeep = 16.0f, kBeside = 4.0f, kGone = 24.0f;  // units
        constexpr int kSpace = 2;  // pixels around a chart

        Vec Minus(const Vec& a, const Vec& b) { return { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; }
        Vec Along(const Vec& a, const Vec& d, float t) { return { a[0] + d[0] * t, a[1] + d[1] * t, a[2] + d[2] * t }; }
        float Dot(const Vec& a, const Vec& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
        Vec Cross(const Vec& a, const Vec& b)
        {
            return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        }

        // The real model: its triangles in a tree of boxes.
        class RealModel
        {
        public:
            struct Triangle
            {
                Vec a, e, f, normal;  // a corner, two sides, length 1
                std::array<std::array<float, 2>, 3> uv;
                std::array<Color, 3> color;
                const Skins::Levels* skin;
                float unitsPerPixel;  // of the largest level
                bool bothSides, holes;
            };

            struct Hit
            {
                const Triangle* triangle{};
                float distance{}, u{}, v{};
            };

            RealModel(const std::vector<ModelShape>& shapes, Skins& skins)
            {
                for (const auto& shape : shapes) {
                    if (shape.texture.empty() || shape.decal) continue;
                    auto skin = skins.Get(shape.texture);
                    if (!skin) continue;
                    const auto& top = skin->levels.front();
                    for (const auto& t : shape.triangles) {
                        const auto &a = shape.vertices[t[0]], &b = shape.vertices[t[1]], &c = shape.vertices[t[2]];
                        Triangle out{};
                        out.a = a.position;
                        out.e = Minus(b.position, a.position);
                        out.f = Minus(c.position, a.position);
                        out.normal = Cross(out.e, out.f);
                        const float area = std::sqrt(Dot(out.normal, out.normal));
                        if (!(area > 1e-4f) || !std::isfinite(area)) continue;
                        for (auto& value : out.normal) value /= area;
                        out.uv = { a.uv, b.uv, c.uv };
                        bool finite = true;
                        for (const auto& uv : out.uv) finite &= std::abs(uv[0]) < 1e4f && std::abs(uv[1]) < 1e4f;
                        if (!finite) continue;
                        out.color = { a.color, b.color, c.color };
                        const float pixels = std::abs((b.uv[0] - a.uv[0]) * (c.uv[1] - a.uv[1]) - (b.uv[1] - a.uv[1]) * (c.uv[0] - a.uv[0])) *
                            float(top.width) * float(top.height);
                        out.unitsPerPixel = std::sqrt(area / std::max(pixels, 1e-3f));
                        out.skin = skin.get();
                        out.bothSides = shape.bothSides;
                        out.holes = shape.blended || shape.tested || (shape.alpha && skin->holes);
                        triangles_.push_back(out);
                    }
                    kept_.push_back(std::move(skin));
                }
                if (!triangles_.empty()) Build(0, triangles_.size());
            }

            bool empty() const { return triangles_.empty(); }

            // The first surface on the way that looks back and is no hole.
            Hit Ray(const Vec& from, const Vec& way, float length) const
            {
                Hit best;
                best.distance = length;
                Walk([&](const Box& box) {
                    float in = 0, out = best.distance;
                    for (std::size_t i = 0; i < 3; ++i) {
                        if (std::abs(way[i]) < 1e-8f) {
                            if (from[i] < box.low[i] || from[i] > box.high[i]) return false;
                            continue;
                        }
                        float a = (box.low[i] - from[i]) / way[i], b = (box.high[i] - from[i]) / way[i];
                        if (a > b) std::swap(a, b);
                        in = std::max(in, a - 0.01f);
                        out = std::min(out, b + 0.01f);
                    }
                    return in <= out;
                }, [&](const Triangle& t) {
                    const float facing = Dot(t.normal, way);
                    if (facing > -0.05f && (!t.bothSides || facing < 0.05f)) return;
                    const Vec p = Cross(way, t.f);
                    const float size = Dot(t.e, p);
                    if (std::abs(size) < 1e-9f) return;
                    const Vec s = Minus(from, t.a);
                    const float u = Dot(s, p) / size;
                    if (u < -1e-4f || u > 1.0001f) return;
                    const Vec q = Cross(s, t.e);
                    const float v = Dot(way, q) / size;
                    if (v < -1e-4f || u + v > 1.0001f) return;
                    const float distance = Dot(t.f, q) / size;
                    if (distance < 0 || distance >= best.distance) return;
                    if (t.holes && Look(t, u, v, 0)[3] < 128) return;
                    best = { &t, distance, u, v };
                });
                return best;
            }

            // The nearest surface that looks about the same way, else the nearest of all.
            Hit Near(const Vec& p, const Vec& normal, float within) const
            {
                Hit best;
                float least = within * within;
                Walk([&](const Box& box) {
                    float d = 0;
                    for (std::size_t i = 0; i < 3; ++i) {
                        const float out = std::max({ box.low[i] - p[i], p[i] - box.high[i], 0.0f });
                        d += out * out;
                    }
                    return d < least;
                }, [&](const Triangle& t) {
                    const auto [u, v] = Closest(t, p);
                    const Vec to = Minus(Along(Along(t.a, t.e, u), t.f, v), p);
                    // One that looks elsewhere counts as twice as far.
                    const float facing = t.bothSides ? std::abs(Dot(t.normal, normal)) : Dot(t.normal, normal);
                    const float d = Dot(to, to) * (facing > 0.3f ? 1.0f : 4.0f);
                    if (d >= least || (t.holes && Look(t, u, v, 0)[3] < 128)) return;
                    least = d;
                    best = { &t, std::sqrt(d), u, v };
                });
                return best;
            }

            // Its colour there, for a pixel of so many units.
            static std::array<float, 3> ColorAt(const Hit& hit, float units)
            {
                const auto& t = *hit.triangle;
                std::size_t level = 0;
                for (float size = t.unitsPerPixel * 1.5f; size < units && level + 1 < t.skin->levels.size(); size *= 2) ++level;
                const auto look = Look(t, hit.u, hit.v, level);
                std::array<float, 3> out{};
                for (std::size_t c = 0; c < 3; ++c) {
                    const float light = t.color[0][c] * (1 - hit.u - hit.v) + t.color[1][c] * hit.u + t.color[2][c] * hit.v;
                    out[c] = float(look[c]) * std::clamp(light / 255.0f, 0.0f, 1.0f);
                }
                return out;
            }

        private:
            struct Box
            {
                Vec low{ 1e30f, 1e30f, 1e30f }, high{ -1e30f, -1e30f, -1e30f };
                std::uint32_t first{}, count{}, right{};  // count 0: the left one follows
            };

            static std::array<std::uint8_t, 4> Look(const Triangle& t, float u, float v, std::size_t level)
            {
                const auto& picture = t.skin->levels[std::min(level, t.skin->levels.size() - 1)];
                std::array<int, 2> at{};
                const std::array<int, 2> side{ picture.width, picture.height };
                for (std::size_t i = 0; i < 2; ++i) {
                    const float value = t.uv[0][i] * (1 - u - v) + t.uv[1][i] * u + t.uv[2][i] * v;
                    at[i] = std::clamp(int((value - std::floor(value)) * float(side[i])), 0, side[i] - 1);
                }
                const auto* pixel = &picture.pixels[(std::size_t(at[1]) * std::size_t(picture.width) + std::size_t(at[0])) * 4];
                return { pixel[0], pixel[1], pixel[2], pixel[3] };
            }

            static std::pair<float, float> Closest(const Triangle& t, const Vec& p)
            {
                const Vec ap = Minus(p, t.a);
                const float ee = Dot(t.e, t.e), ef = Dot(t.e, t.f), ff = Dot(t.f, t.f), d1 = Dot(t.e, ap), d2 = Dot(t.f, ap);
                const float size = ee * ff - ef * ef;
                if (size > 1e-9f) {
                    const float u = (ff * d1 - ef * d2) / size, v = (ee * d2 - ef * d1) / size;
                    if (u >= 0 && v >= 0 && u + v <= 1) return { u, v };
                }
                // On a side: try all three.
                std::pair<float, float> best{ 0.0f, 0.0f };
                float least = 1e30f;
                const auto attempt = [&](float u, float v) {
                    const Vec to = Minus(Along(Along(t.a, t.e, u), t.f, v), p);
                    if (const float d = Dot(to, to); d < least) {
                        least = d;
                        best = { u, v };
                    }
                };
                attempt(ee > 0 ? std::clamp(d1 / ee, 0.0f, 1.0f) : 0.0f, 0);
                attempt(0, ff > 0 ? std::clamp(d2 / ff, 0.0f, 1.0f) : 0.0f);
                const Vec g = Minus(t.f, t.e);
                const float gg = Dot(g, g), s = gg > 0 ? std::clamp((Dot(g, ap) - Dot(g, t.e)) / gg, 0.0f, 1.0f) : 0.0f;
                attempt(1 - s, s);
                return best;
            }

            template <class Enter, class Visit>
            void Walk(const Enter& enter, const Visit& visit) const
            {
                std::array<std::uint32_t, 64> open{};
                std::size_t count = 1;
                while (count > 0) {
                    const auto at = open[--count];
                    const auto& box = boxes_[at];
                    if (!enter(box)) continue;
                    for (std::uint32_t i = 0; i < box.count; ++i) visit(triangles_[box.first + i]);
                    if (box.count == 0 && count + 2 <= open.size()) {
                        open[count++] = box.right;
                        open[count++] = at + 1;
                    }
                }
            }

            std::uint32_t Build(std::size_t first, std::size_t last)
            {
                const auto at = std::uint32_t(boxes_.size());
                Box box;
                Vec low = box.low, high = box.high;  // of the middles
                const auto middle = [](const Triangle& t, std::size_t i) { return t.a[i] + (t.e[i] + t.f[i]) / 3; };
                for (std::size_t n = first; n < last; ++n) {
                    const auto& t = triangles_[n];
                    for (std::size_t i = 0; i < 3; ++i) {
                        box.low[i] = std::min({ box.low[i], t.a[i], t.a[i] + t.e[i], t.a[i] + t.f[i] });
                        box.high[i] = std::max({ box.high[i], t.a[i], t.a[i] + t.e[i], t.a[i] + t.f[i] });
                        low[i] = std::min(low[i], middle(t, i));
                        high[i] = std::max(high[i], middle(t, i));
                    }
                }
                boxes_.push_back(box);
                if (last - first <= 4) {
                    boxes_[at].first = std::uint32_t(first);
                    boxes_[at].count = std::uint32_t(last - first);
                    return at;
                }
                std::size_t axis = 0;
                for (std::size_t i = 1; i < 3; ++i) if (high[i] - low[i] > high[axis] - low[axis]) axis = i;
                // Halves, so the tree is never deeper than Walk has room for.
                std::stable_sort(triangles_.begin() + std::ptrdiff_t(first), triangles_.begin() + std::ptrdiff_t(last),
                    [&](const Triangle& a, const Triangle& b) { return middle(a, axis) < middle(b, axis); });
                const auto half = first + (last - first) / 2;
                Build(first, half);
                const auto right = Build(half, last);
                boxes_[at].right = right;
                return at;
            }

            std::vector<Triangle> triangles_;
            std::vector<Box> boxes_;
            std::vector<std::shared_ptr<const Skins::Levels>> kept_;
        };

        struct Face
        {
            std::array<ShapeVertex, 3> corner;
            Vec normal;
            std::size_t chart;
            const Skins::Levels* own;  // its texture for afar; null: only colours
            bool holes;
        };

        // Faces that meet and look the same of six ways, flat on that side.
        struct Chart
        {
            std::array<std::size_t, 2> axes{};
            std::array<float, 2> low{ 1e30f, 1e30f }, high{ -1e30f, -1e30f };
            int x{}, y{}, width{}, height{};
            std::vector<std::size_t> faces;
        };

        // Places all in a square, in rows. False: no room.
        bool Arrange(std::vector<Chart>& charts, float units, int side)
        {
            std::vector<std::size_t> order(charts.size());
            std::iota(order.begin(), order.end(), std::size_t(0));
            for (auto& chart : charts) {
                chart.width = int(std::ceil((chart.high[0] - chart.low[0]) / units)) + 1 + 2 * kSpace;
                chart.height = int(std::ceil((chart.high[1] - chart.low[1]) / units)) + 1 + 2 * kSpace;
                if (chart.width > side || chart.height > side) return false;
            }
            std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return charts[a].height > charts[b].height; });
            int x = 0, y = 0, row = 0;
            for (const auto i : order) {
                auto& chart = charts[i];
                if (x + chart.width > side) {
                    y += row;
                    x = row = 0;
                }
                if (y + chart.height > side) return false;
                chart.x = x;
                chart.y = y;
                x += chart.width;
                row = std::max(row, chart.height);
            }
            return true;
        }
    }

    std::shared_ptr<const Skins::Levels> Skins::Get(const std::string& path)
    {
        std::shared_ptr<Entry> entry;
        {
            const std::scoped_lock hold(lock_);
            auto& found = entries_[path];
            if (!found) found = std::make_shared<Entry>();
            entry = found;
        }
        std::call_once(entry->once, [&] {
            const auto asset = ogc::ResolveTextureAsset(path, assets_);
            auto picture = asset ? DecodeDds(asset.bytes) : std::nullopt;
            if (!picture || picture->width < 1 || picture->height < 1) return;
            auto out = std::make_shared<Levels>();
            out->levels.push_back(Resized(*picture, std::min(picture->width, kLargestSkin), std::min(picture->height, kLargestSkin)));
            std::size_t holes = 0;
            const auto& top = out->levels.front();
            for (std::size_t i = 3; i < top.pixels.size(); i += 4) holes += top.pixels[i] < 128;
            out->holes = holes * 50 > top.pixels.size() / 4;
            while (out->levels.back().width > 4 && out->levels.back().height > 4) {
                const auto& last = out->levels.back();
                auto next = Resized(last, last.width / 2, last.height / 2);
                out->levels.push_back(std::move(next));
            }
            entry->levels = std::move(out);
        });
        return entry->levels;
    }

    std::optional<Baked> BakeModel(const std::vector<ModelShape>& far, const std::vector<char>& holes,
        const std::vector<ModelShape>& real, Skins& skins, float unitsPerPixel, int largest)
    {
        const RealModel surface(real, skins);
        if (surface.empty()) return std::nullopt;

        using Point = std::array<std::int64_t, 3>;
        std::vector<Face> faces;
        std::vector<Chart> charts;
        std::vector<std::size_t> parent;
        const auto root = [&](std::size_t i) {
            while (parent[i] != i) i = parent[i] = parent[parent[i]];
            return i;
        };
        std::map<std::tuple<std::size_t, Point>, std::size_t> meeting;  // way and place: a face there
        std::vector<std::size_t> ways;
        std::vector<std::shared_ptr<const Skins::Levels>> own;
        for (std::size_t s = 0; s < far.size(); ++s) {
            const auto& shape = far[s];
            own.push_back(skins.Get(shape.texture));
            for (const auto& t : shape.triangles) {
                Face face{ { shape.vertices[t[0]], shape.vertices[t[1]], shape.vertices[t[2]] }, {}, 0, own.back().get(), own.back() && holes[s] };
                face.normal = Cross(Minus(face.corner[1].position, face.corner[0].position), Minus(face.corner[2].position, face.corner[0].position));
                const float area = std::sqrt(Dot(face.normal, face.normal));
                if (!(area > 1e-4f) || !std::isfinite(area)) continue;
                for (auto& value : face.normal) value /= area;
                std::size_t axis = 2;  // up or down unless clearly not
                for (std::size_t i = 0; i < 2; ++i) if (std::abs(face.normal[i]) > std::abs(face.normal[axis]) + 1e-3f) axis = i;
                const std::size_t way = axis * 2 + (face.normal[axis] < 0);
                const auto number = faces.size();
                parent.push_back(number);
                ways.push_back(way);
                for (const auto& corner : face.corner) {
                    Point at;
                    for (std::size_t i = 0; i < 3; ++i) at[i] = std::llround(double(corner.position[i]) * 4);
                    const auto [found, added] = meeting.try_emplace({ way, at }, number);
                    if (!added) parent[root(number)] = root(found->second);
                }
                faces.push_back(std::move(face));
            }
        }
        std::map<std::size_t, std::size_t> chartOf;
        for (std::size_t f = 0; f < faces.size(); ++f) {
            const auto [found, added] = chartOf.try_emplace(root(f), charts.size());
            if (added) {
                const auto axis = ways[f] / 2;
                charts.emplace_back().axes = { axis == 0 ? 1u : 0u, axis == 2 ? 1u : 2u };
            }
            auto& chart = charts[found->second];
            faces[f].chart = found->second;
            chart.faces.push_back(f);
            for (const auto& corner : faces[f].corner) {
                for (std::size_t i = 0; i < 2; ++i) {
                    chart.low[i] = std::min(chart.low[i], corner.position[chart.axes[i]]);
                    chart.high[i] = std::max(chart.high[i], corner.position[chart.axes[i]]);
                }
            }
        }
        if (charts.empty() || charts.size() > kMostCharts) return std::nullopt;

        // The smallest square with this many units to a pixel, else the largest with fewer.
        int side = 16;
        float units = unitsPerPixel;
        while (!Arrange(charts, units, side)) {
            // Twice the side for what would lose more than half its detail.
            if (side < largest) {
                side *= 2;
            } else if (side == largest && units > unitsPerPixel * 2) {
                side *= 2;  // rather than lose more than half the detail
                units = unitsPerPixel;
            } else {
                units *= 1.1f;
            }
            if (units > 1e5f) return std::nullopt;
        }

        int bottomRow = 0;
        for (const auto& chart : charts) bottomRow = std::max(bottomRow, chart.y + chart.height);
        int tall = side;
        while (tall > 8 && tall / 2 >= bottomRow) tall /= 2;

        std::array<float, 3> low{ 1e30f, 1e30f, 1e30f }, high{ -1e30f, -1e30f, -1e30f };
        for (const auto& face : faces) {
            for (const auto& corner : face.corner) {
                for (std::size_t i = 0; i < 3; ++i) {
                    low[i] = std::min(low[i], corner.position[i]);
                    high[i] = std::max(high[i], corner.position[i]);
                }
            }
        }
        const Vec box = Minus(high, low);
        const float size = std::sqrt(Dot(box, box)), before = std::clamp(size / 16, 8.0f, 150.0f);

        Baked out;
        out.picture = { side, tall, std::vector<std::uint8_t>(std::size_t(side) * std::size_t(tall) * 4) };
        std::vector<std::uint8_t> alpha(std::size_t(side) * std::size_t(tall), 255);
        std::vector<float> miss(std::size_t(side) * std::size_t(tall), 1e30f);  // how far outside its face a pixel is
        std::size_t found = 0, asked = 0;
        for (const auto& face : faces) {
            const auto& chart = charts[face.chart];
            std::array<std::array<float, 2>, 3> at{};  // in pixels
            for (std::size_t k = 0; k < 3; ++k) {
                at[k][0] = float(chart.x + kSpace) + 0.5f + (face.corner[k].position[chart.axes[0]] - chart.low[0]) / units;
                at[k][1] = float(chart.y + kSpace) + 0.5f + (face.corner[k].position[chart.axes[1]] - chart.low[1]) / units;
                auto vertex = face.corner[k];
                vertex.color = { 255, 255, 255 };
                vertex.uv = { (at[k][0] - 0.5f) / float(side - 1), (at[k][1] - 0.5f) / float(tall - 1) };
                out.shape.vertices.push_back(vertex);
            }
            const auto last = std::uint32_t(out.shape.vertices.size());
            out.shape.triangles.push_back({ last - 3, last - 2, last - 1 });
            const float area = (at[1][0] - at[0][0]) * (at[2][1] - at[0][1]) - (at[1][1] - at[0][1]) * (at[2][0] - at[0][0]);
            if (std::abs(area) < 1e-6f) continue;
            const int left = std::max(chart.x, int(std::min({ at[0][0], at[1][0], at[2][0] })) - kSpace);
            const int right = std::min(chart.x + chart.width - 1, int(std::max({ at[0][0], at[1][0], at[2][0] })) + kSpace);
            const int top = std::max(chart.y, int(std::min({ at[0][1], at[1][1], at[2][1] })) - kSpace);
            const int bottom = std::min(chart.y + chart.height - 1, int(std::max({ at[0][1], at[1][1], at[2][1] })) + kSpace);
            for (int y = top; y <= bottom; ++y) {
                for (int x = left; x <= right; ++x) {
                    const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                    float v = ((at[1][0] - at[0][0]) * (py - at[0][1]) - (at[1][1] - at[0][1]) * (px - at[0][0])) / area;
                    float u = ((px - at[0][0]) * (at[2][1] - at[0][1]) - (py - at[0][1]) * (at[2][0] - at[0][0])) / area;
                    // Outside: the nearest place on the face, for the space around it.
                    u = std::max(u, 0.0f);
                    v = std::max(v, 0.0f);
                    if (u + v > 1) {
                        const float sum = u + v;
                        u /= sum;
                        v /= sum;
                    }
                    const float dx = at[0][0] + (at[1][0] - at[0][0]) * u + (at[2][0] - at[0][0]) * v - px;
                    const float dy = at[0][1] + (at[1][1] - at[0][1]) * u + (at[2][1] - at[0][1]) * v - py;
                    const float outside = dx * dx + dy * dy;
                    auto& least = miss[std::size_t(y) * std::size_t(side) + std::size_t(x)];
                    if (outside >= least || outside > float((kSpace + 1) * (kSpace + 1))) continue;
                    least = outside;
                    std::array<float, 3> ownColor{};
                    float solid = 255;
                    for (std::size_t c = 0; c < 3; ++c) {
                        ownColor[c] = face.corner[0].color[c] * (1 - u - v) + face.corner[1].color[c] * u + face.corner[2].color[c] * v;
                    }
                    if (face.own) {
                        const auto& picture = face.own->levels.front();
                        const auto look = [&](std::size_t i, int size) {
                            const float value = face.corner[0].uv[i] * (1 - u - v) + face.corner[1].uv[i] * u + face.corner[2].uv[i] * v;
                            return std::size_t(std::clamp(int(value * float(size)), 0, size - 1));
                        };
                        const auto* pixel = &picture.pixels[(look(1, picture.height) * std::size_t(picture.width) + look(0, picture.width)) * 4];
                        for (std::size_t c = 0; c < 3; ++c) ownColor[c] *= float(pixel[c]) / 255;
                        if (face.holes) solid = float(pixel[3]);
                    }
                    // Four looks for each pixel.
                    std::array<float, 3> sum{};
                    int looks = 0, empty = 0;
                    for (const float ox : { -0.25f, 0.25f }) {
                        for (const float oy : { -0.25f, 0.25f }) {
                            Vec p{};
                            for (std::size_t i = 0; i < 3; ++i) {
                                p[i] = face.corner[0].position[i] + (face.corner[1].position[i] - face.corner[0].position[i]) * u +
                                    (face.corner[2].position[i] - face.corner[0].position[i]) * v;
                            }
                            p[chart.axes[0]] += ox * units;
                            p[chart.axes[1]] += oy * units;
                            const Vec back{ -face.normal[0], -face.normal[1], -face.normal[2] };
                            auto hit = surface.Ray(Along(p, face.normal, before), back, before * 2);
                            const float behind = hit.triangle ? hit.distance - before : 1e30f;
                            bool ours = false;
                            if (behind > kDeep) {
                                // Nothing, or only what is further in: the real one may have a hole here.
                                const auto near = surface.Near(p, face.normal, std::max(before * 2, size / 4));
                                const float beside = near.triangle ? near.distance : 1e30f;
                                empty += behind > kGone && beside > kGone;
                                if (!hit.triangle && beside > kBeside) ours = true;
                                else if (near.triangle && beside < behind && Dot(near.triangle->normal, face.normal) > 0.8f) hit = near;
                                else if (!hit.triangle) hit = near;
                            }
                            if (!ours && !hit.triangle) continue;
                            const auto color = ours ? ownColor : RealModel::ColorAt(hit, units / 2);
                            for (std::size_t c = 0; c < 3; ++c) sum[c] += color[c];
                            ++looks;
                        }
                    }
                    if (face.holes && empty == 4) solid = 0;
                    alpha[std::size_t(y) * std::size_t(side) + std::size_t(x)] = std::uint8_t(solid);
                    ++asked;
                    if (looks == 0) continue;
                    ++found;
                    auto* pixel = &out.picture.pixels[(std::size_t(y) * std::size_t(side) + std::size_t(x)) * 4];
                    for (std::size_t c = 0; c < 3; ++c) pixel[c] = std::uint8_t(std::clamp(sum[c] / float(looks) + 0.5f, 0.0f, 255.0f));
                    pixel[3] = 255;
                }
            }
        }
        if (found * 4 < asked) return std::nullopt;
        // Where nothing was found, and between the faces: the mean, which smaller levels mix in.
        std::array<std::uint64_t, 4> mean{};
        for (std::size_t i = 0; i < out.picture.pixels.size(); i += 4) {
            if (out.picture.pixels[i + 3] == 0) continue;
            for (std::size_t c = 0; c < 3; ++c) mean[c] += out.picture.pixels[i + c];
            ++mean[3];
        }
        for (std::size_t i = 0; i < out.picture.pixels.size(); i += 4) {
            if (out.picture.pixels[i + 3] != 0) continue;
            for (std::size_t c = 0; c < 3; ++c) out.picture.pixels[i + c] = std::uint8_t(mean[c] / std::max<std::uint64_t>(mean[3], 1));
            out.picture.pixels[i + 3] = 255;
        }
        for (std::size_t i = 0; i < alpha.size(); ++i) out.picture.pixels[i * 4 + 3] = alpha[i];
        // Corners that ended up the same are one again.
        std::map<std::tuple<std::array<float, 3>, std::array<float, 2>, std::array<float, 3>>, std::uint32_t> same;
        std::vector<ShapeVertex> vertices;
        for (auto& t : out.shape.triangles) {
            for (auto& index : t) {
                const auto& vertex = out.shape.vertices[index];
                const auto [at, added] = same.try_emplace({ vertex.position, vertex.uv, vertex.normal }, std::uint32_t(vertices.size()));
                if (added) vertices.push_back(vertex);
                index = at->second;
            }
        }
        out.shape.vertices = std::move(vertices);
        return out;
    }
}
