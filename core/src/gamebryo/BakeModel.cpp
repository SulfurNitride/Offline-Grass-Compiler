#include "ogc/gamebryo/BakeModel.h"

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
        constexpr std::size_t kMostKept = std::size_t(512) << 20;  // bytes of textures
        constexpr std::size_t kMostCharts = 4000;
        constexpr float kDeep = 16.0f, kBeside = 4.0f;  // units
        constexpr float kFinest = 0.5f;    // of the units to a pixel asked for, where there is room
        constexpr float kSteepest = 0.2f;  // up against sideways, of a painted normal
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
                std::array<std::array<Vec, 3>, 3> ways;  // of each corner: tangent, bitangent, normal
                const Skins::Levels *skin, *bumps, *glow, *gloss;  // the last three may be null
                float unitsPerPixel, unitsPerBump, unitsPerGlow, unitsPerGloss;  // of the largest levels
                std::array<float, 3> glows;
                bool bothSides, holes, shiny, mirrors;
            };

            struct Hit
            {
                const Triangle* triangle{};
                float distance{}, u{}, v{};
            };

            // `all`: also decals, and shapes whose texture is missing as solid ones, to ask where they are.
            RealModel(const std::vector<ModelShape>& shapes, Skins& skins, bool all = false)
            {
                static const auto plain = std::make_shared<const Skins::Levels>(Skins::Levels{ { Picture{ 1, 1, { 255, 255, 255, 255 } } }, false });
                for (const auto& shape : shapes) {
                    if (shape.texture.empty() || (shape.decal && !all)) continue;
                    auto skin = skins.Get(shape.texture);
                    if (!skin && all) skin = plain;
                    if (!skin) continue;
                    auto bumps = shape.normals.empty() ? nullptr : skins.Get(shape.normals, true);
                    const bool lit = std::any_of(shape.glows.begin(), shape.glows.end(), [](float value) { return value > 0; });
                    auto glow = shape.glow.empty() || !lit ? nullptr : skins.Get(shape.glow);
                    auto gloss = shape.gloss.empty() ? nullptr : skins.Get(shape.gloss);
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
                        out.ways = { { { a.tangent, a.bitangent, a.normal }, { b.tangent, b.bitangent, b.normal }, { c.tangent, c.bitangent, c.normal } } };
                        const float part = std::abs((b.uv[0] - a.uv[0]) * (c.uv[1] - a.uv[1]) - (b.uv[1] - a.uv[1]) * (c.uv[0] - a.uv[0]));
                        const auto unitsOf = [&](const Picture& picture) {
                            return std::sqrt(area / std::max(part * float(picture.width) * float(picture.height), 1e-3f));
                        };
                        out.unitsPerPixel = unitsOf(top);
                        out.skin = skin.get();
                        out.bumps = bumps.get();
                        out.unitsPerBump = bumps ? unitsOf(bumps->levels.front()) : 0;
                        out.glow = glow.get();
                        out.unitsPerGlow = glow ? unitsOf(glow->levels.front()) : 0;
                        out.gloss = gloss.get();
                        out.unitsPerGloss = gloss ? unitsOf(gloss->levels.front()) : 0;
                        out.glows = shape.glows;
                        out.mirrors = shape.mirrors;
                        out.shiny = shape.shiny;
                        out.bothSides = shape.bothSides;
                        out.holes = shape.blended || shape.tested || (shape.alpha && skin->holes);
                        triangles_.push_back(out);
                    }
                    kept_.push_back(std::move(skin));
                    if (bumps) kept_.push_back(std::move(bumps));
                    if (glow) kept_.push_back(std::move(glow));
                    if (gloss) kept_.push_back(std::move(gloss));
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
                    if (t.holes && Look(t, *t.skin, u, v, 0)[3] < 128) return;
                    best = { &t, distance, u, v };
                });
                return best;
            }

            // The nearest surface that looks about the same way, else the nearest of all.
            // `guess`, any triangle of this model, only makes it faster.
            Hit Near(const Vec& p, const Vec& normal, float within, const Triangle* guess) const
            {
                Hit best;
                float least = within * within;
                const auto look = [&](const Triangle& t) {
                    const auto [u, v] = Closest(t, p);
                    const Vec to = Minus(Along(Along(t.a, t.e, u), t.f, v), p);
                    // One that looks elsewhere counts as twice as far.
                    const float facing = t.bothSides ? std::abs(Dot(t.normal, normal)) : Dot(t.normal, normal);
                    const float d = Dot(to, to) * (facing > 0.3f ? 1.0f : 4.0f);
                    if (d >= least || (t.holes && Look(t, *t.skin, u, v, 0)[3] < 128)) return;
                    least = d;
                    best = { &t, std::sqrt(d), u, v };
                };
                if (guess) {
                    look(*guess);
                    // As if not seen yet: of those as near, the first one found counts. A little
                    // more, because the distance to a box is rounded too.
                    if (best.triangle) least = std::min(least * 1.001f + 0.01f, within * within);
                    best = {};
                }
                Walk([&](const Box& box) {
                    float d = 0;
                    for (std::size_t i = 0; i < 3; ++i) {
                        const float out = std::max({ box.low[i] - p[i], p[i] - box.high[i], 0.0f });
                        d += out * out;
                    }
                    return d < least;
                }, look);
                return best;
            }

            // Its colour there, for a pixel of so many units.
            static std::array<float, 3> ColorAt(const Hit& hit, float units)
            {
                const auto& t = *hit.triangle;
                const auto look = Look(t, *t.skin, hit.u, hit.v, LevelFor(*t.skin, t.unitsPerPixel, units));
                std::array<float, 3> out{};
                for (std::size_t c = 0; c < 3; ++c) {
                    const float light = t.color[0][c] * (1 - hit.u - hit.v) + t.color[1][c] * hit.u + t.color[2][c] * hit.v;
                    out[c] = float(look[c]) * std::clamp(light / 255.0f, 0.0f, 1.0f);
                }
                if (t.glow) {
                    // Letters that shine have another colour than the paint under them.
                    const auto shine = Look(t, *t.glow, hit.u, hit.v, LevelFor(*t.glow, t.unitsPerGlow, units));
                    for (std::size_t c = 0; c < 3; ++c) {
                        out[c] = std::min(t.mirrors ? std::sqrt(out[c] * out[c] + float(shine[c]) * 255 * t.glows[c]) :
                            out[c] + float(shine[c]) * t.glows[c], 255.0f);
                    }
                }
                return out;
            }

            // How much it shines there and how smooth it is.
            static std::array<float, 2> GlossAt(const Hit& hit, float units)
            {
                const auto& t = *hit.triangle;
                if (!t.gloss) return {};
                const auto look = Look(t, *t.gloss, hit.u, hit.v, LevelFor(*t.gloss, t.unitsPerGloss, units));
                return { float(look[0]), float(look[1]) };
            }

            // The way it looks there with its bumps, on the side of `normal`, and its shine from 0 to 255.
            static std::pair<Vec, float> WayAt(const Hit& hit, float units, const Vec& normal)
            {
                const auto& t = *hit.triangle;
                std::array<Vec, 3> ways{};
                for (std::size_t w = 0; w < 3; ++w) {
                    for (std::size_t i = 0; i < 3; ++i) {
                        ways[w][i] = t.ways[0][w][i] * (1 - hit.u - hit.v) + t.ways[1][w][i] * hit.u + t.ways[2][w][i] * hit.v;
                    }
                }
                std::array<float, 3> bump{ 0, 0, 1 };
                float shine = 0;
                if (t.bumps) {
                    const auto look = Look(t, *t.bumps, hit.u, hit.v, LevelFor(*t.bumps, t.unitsPerBump, units));
                    for (std::size_t c = 0; c < 3; ++c) bump[c] = float(look[c]) / 127.5f - 1;
                    if (t.shiny) shine = float(look[3]);
                }
                // The other side of a thin one shows the same bumps the other way.
                if (t.bothSides && Dot(t.normal, normal) < 0) bump[2] = -bump[2];
                Vec out{};
                for (std::size_t i = 0; i < 3; ++i) out[i] = bump[0] * ways[1][i] + bump[1] * ways[0][i] + bump[2] * ways[2][i];
                const float length = std::sqrt(Dot(out, out));
                if (!(length > 1e-3f)) return { normal, shine };
                for (auto& value : out) value /= length;
                return { out, shine };
            }

        private:
            static std::size_t LevelFor(const Skins::Levels& skin, float unitsPerPixel, float units)
            {
                std::size_t level = 0;
                for (float size = unitsPerPixel * 1.5f; size < units && level + 1 < skin.levels.size(); size *= 2) ++level;
                return level;
            }

            struct Box
            {
                Vec low{ 1e30f, 1e30f, 1e30f }, high{ -1e30f, -1e30f, -1e30f };
                std::uint32_t first{}, count{}, right{};  // count 0: the left one follows
            };

            static std::array<std::uint8_t, 4> Look(const Triangle& t, const Skins::Levels& skin, float u, float v, std::size_t level)
            {
                const auto& picture = skin.levels[std::min(level, skin.levels.size() - 1)];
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

    std::shared_ptr<const Skins::Levels> Skins::Get(const std::string& path, bool bumps)
    {
        std::shared_ptr<Entry> entry;
        {
            const std::scoped_lock hold(lock_);
            auto& found = entries_[path];
            if (!found) found = std::make_shared<Entry>();
            found->used = ++calls_;
            entry = found;
        }
        bool added = false;
        std::call_once(entry->once, [&] {
            const auto asset = ogc::ResolveTextureAsset(path, assets_);
            auto picture = asset ? DecodeDds(asset.bytes) : std::nullopt;
            if (!picture || picture->width < 1 || picture->height < 1) return;
            if (bumps && fillsBlue_) FillBlue(*picture);
            auto out = std::make_shared<Levels>();
            out->levels.push_back(ResizedWithHoles(*picture, std::min(picture->width, kLargestSkin), std::min(picture->height, kLargestSkin)));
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
            added = true;
        });
        const auto levels = entry->levels;
        if (!added) return levels;
        // What was not needed for the longest time goes. It can be read again.
        const std::scoped_lock hold(lock_);
        for (const auto& level : levels->levels) entry->bytes += level.pixels.size();
        const auto own = entries_.find(path);
        if (own == entries_.end() || own->second != entry) return levels;
        bytes_ += entry->bytes;
        if (bytes_ <= kMostKept) return levels;
        std::vector<std::map<std::string, std::shared_ptr<Entry>>::iterator> oldest;
        for (auto at = entries_.begin(); at != entries_.end(); ++at) if (at->second->bytes > 0) oldest.push_back(at);
        std::sort(oldest.begin(), oldest.end(), [](const auto& a, const auto& b) { return a->second->used < b->second->used; });
        for (const auto& at : oldest) {
            if (bytes_ <= kMostKept / 4 * 3) break;
            bytes_ -= at->second->bytes;
            entries_.erase(at);
        }
        return levels;
    }

    void Skins::Clear()
    {
        const std::scoped_lock hold(lock_);
        entries_.clear();
        bytes_ = 0;
    }

    double Lacking(const std::vector<ModelShape>& far, const std::vector<ModelShape>& real, Skins& skins, float near)
    {
        const RealModel surface(real, skins), ours(far, skins, true);
        if (surface.empty()) return 0;
        Vec low{ 1e30f, 1e30f, 1e30f }, high{ -1e30f, -1e30f, -1e30f };
        for (const auto& shape : real) {
            for (const auto& vertex : shape.vertices) {
                for (std::size_t i = 0; i < 3; ++i) {
                    low[i] = std::min(low[i], vertex.position[i]);
                    high[i] = std::max(high[i], vertex.position[i]);
                }
            }
        }
        const Vec box = Minus(high, low), middle = Along(low, box, 0.5f);
        const float radius = std::sqrt(Dot(box, box)) / 2;
        if (!(radius > 0) || !std::isfinite(radius)) return 0;
        constexpr int kSide = 48;  // looks across each view
        std::size_t seen = 0, lost = 0;
        for (const auto& [x, y] : { std::pair{ 2, 0 }, { 0, 2 }, { -2, 0 }, { 0, -2 }, { 1, 1 }, { -1, 1 }, { -1, -1 }, { 1, -1 } }) {
            for (const float up : { 0.15f, 0.6f }) {
                const float flat = std::sqrt(float(x * x + y * y)), all = std::sqrt(1 + up * up);
                const Vec way{ -float(x) / flat / all, -float(y) / flat / all, -up / all };
                const Vec right{ -float(y) / flat, float(x) / flat, 0 };
                const Vec above = Cross(right, way);
                for (int i = 0; i < kSide * kSide; ++i) {
                    const float a = (float(i % kSide) + 0.5f) / kSide * 2 - 1, b = (float(i / kSide) + 0.5f) / kSide * 2 - 1;
                    const Vec from = Along(Along(Along(middle, way, -radius), right, a * radius), above, b * radius);
                    const auto hit = surface.Ray(from, way, radius * 2);
                    if (!hit.triangle) continue;
                    ++seen;
                    if (ours.empty()) {
                        ++lost;
                        continue;
                    }
                    const auto own = ours.Ray(from, way, hit.distance + near);
                    if (!own.triangle && !ours.Near(Along(from, way, hit.distance), hit.triangle->normal, near, nullptr).triangle) ++lost;
                }
            }
        }
        return seen > 0 ? double(lost) / double(seen) : 0;
    }

    std::optional<Baked> BakeModel(const std::vector<ModelShape>& far, const std::vector<char>& holes,
        const std::vector<ModelShape>& real, Skins& skins, float unitsPerPixel, int largest, float reach, bool fill)
    {
        const RealModel surface(real, skins);
        decltype(RealModel::Hit::triangle) nearLast{};  // what the pixel before was nearest to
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
        // What is left of the picture is of use too.
        while (fill && units > unitsPerPixel * kFinest) {
            auto finer = charts;
            if (!Arrange(finer, units * 0.95f, side)) break;
            int bottom = 0;
            for (const auto& chart : finer) bottom = std::max(bottom, chart.y + chart.height);
            if (bottom > tall) break;
            charts = std::move(finer);
            units *= 0.95f;
        }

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
        const float size = std::sqrt(Dot(box, box)), before = std::clamp(size / reach, 8.0f, 150.0f);

        Baked out;
        out.picture = { side, tall, std::vector<std::uint8_t>(std::size_t(side) * std::size_t(tall) * 4) };
        out.bumps = out.picture;
        if (std::any_of(real.begin(), real.end(), [](const ModelShape& shape) { return !shape.gloss.empty(); })) out.gloss = out.picture;
        std::vector<std::uint8_t> alpha(std::size_t(side) * std::size_t(tall), 255);
        std::vector<float> miss(std::size_t(side) * std::size_t(tall), 1e30f);  // how far outside its face a pixel is
        std::size_t found = 0, asked = 0;
        struct Patch
        {
            std::array<double, 3> before{}, after{};
            std::size_t pixels{};
        };
        constexpr int kPatch = 8;  // pixels a side: finer detail need not agree
        const auto patchesAcross = std::size_t((side + kPatch - 1) / kPatch);
        std::vector<Patch> patches(patchesAcross * std::size_t((tall + kPatch - 1) / kPatch));
        std::map<std::pair<decltype(Face::chart), Vec>, Vec> middles;  // of the faces of a chart that meet in a point
        for (const auto& face : faces) {
            for (const auto& corner : face.corner) {
                auto& middle = middles[{ face.chart, corner.position }];
                for (std::size_t i = 0; i < 3; ++i) middle[i] += face.normal[i];
            }
        }
        for (const auto& face : faces) {
            const auto& chart = charts[face.chart];
            std::array<std::array<float, 2>, 3> at{};  // in pixels
            std::array<std::array<Vec, 3>, 3> frame{};  // tangent, bitangent, normal
            for (std::size_t k = 0; k < 3; ++k) {
                at[k][0] = float(chart.x + kSpace) + 0.5f + (face.corner[k].position[chart.axes[0]] - chart.low[0]) / units;
                at[k][1] = float(chart.y + kSpace) + 0.5f + (face.corner[k].position[chart.axes[1]] - chart.low[1]) / units;
                auto vertex = face.corner[k];
                vertex.color = { 255, 255, 255 };
                // One normal around a sharp edge would leave too much to the bumps; one for each face would share no points.
                const auto& middle = middles.at({ face.chart, vertex.position });
                const float size = std::sqrt(Dot(middle, middle));
                if (size > 1e-3f && !(Dot(vertex.normal, middle) > 0.8f * size)) {
                    for (std::size_t i = 0; i < 3; ++i) vertex.normal[i] = middle[i] / size;
                }
                // In the picture u and v go along two of the axes.
                const auto along = [&](std::size_t axis) {
                    Vec way{};
                    way[axis] = 1;
                    way = Along(way, vertex.normal, -Dot(way, vertex.normal));
                    const float length = std::sqrt(Dot(way, way));
                    for (auto& value : way) value /= std::max(length, 1e-3f);
                    return way;
                };
                vertex.bitangent = along(chart.axes[0]);
                vertex.tangent = along(chart.axes[1]);
                frame[k] = { vertex.tangent, vertex.bitangent, vertex.normal };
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
                    std::array<Vec, 3> ways{};  // here, as the game mixes them
                    for (std::size_t w = 0; w < 3; ++w) {
                        for (std::size_t i = 0; i < 3; ++i) {
                            ways[w][i] = frame[0][w][i] * (1 - u - v) + frame[1][w][i] * u + frame[2][w][i] * v;
                        }
                    }
                    std::array<float, 3> sum{};
                    Vec facing{};
                    std::array<float, 2> glossy{};
                    float shine = 0;
                    int looks = 0;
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
                                const auto near = surface.Near(p, face.normal, std::max(before * 2, size / 4), nearLast);
                                if (near.triangle) nearLast = near.triangle;
                                const float beside = near.triangle ? near.distance : 1e30f;
                                if (!hit.triangle && beside > kBeside) ours = true;
                                else if (near.triangle && beside < behind && Dot(near.triangle->normal, face.normal) > 0.8f) hit = near;
                                else if (!hit.triangle) hit = near;
                            }
                            if (!ours && !hit.triangle) continue;
                            const auto color = ours ? ownColor : RealModel::ColorAt(hit, units / 2);
                            const auto [way, shines] = ours ? std::pair(ways[2], 0.0f) : RealModel::WayAt(hit, units, face.normal);
                            for (std::size_t c = 0; c < 3; ++c) {
                                sum[c] += color[c];
                                facing[c] += way[c];
                            }
                            shine += shines;
                            if (!out.gloss.pixels.empty() && !ours) {
                                const auto here = RealModel::GlossAt(hit, units);
                                for (std::size_t c = 0; c < 2; ++c) glossy[c] += here[c];
                            }
                            ++looks;
                        }
                    }
                    alpha[std::size_t(y) * std::size_t(side) + std::size_t(x)] = std::uint8_t(solid);
                    ++asked;
                    if (looks == 0) continue;
                    ++found;
                    auto* pixel = &out.picture.pixels[(std::size_t(y) * std::size_t(side) + std::size_t(x)) * 4];
                    for (std::size_t c = 0; c < 3; ++c) pixel[c] = std::uint8_t(std::clamp(sum[c] / float(looks) + 0.5f, 0.0f, 255.0f));
                    pixel[3] = 255;
                    if (outside == 0 && solid >= 128) {
                        auto& patch = patches[std::size_t(y / kPatch) * patchesAcross + std::size_t(x / kPatch)];
                        for (std::size_t c = 0; c < 3; ++c) {
                            patch.before[c] += ownColor[c];
                            patch.after[c] += sum[c] / float(looks);
                        }
                        ++patch.pixels;
                    }
                    // What the game multiplies with its three ways to get this one.
                    const Vec across = Cross(ways[0], ways[2]), up = Cross(ways[2], ways[1]), out3 = Cross(ways[1], ways[0]);
                    const float whole = Dot(ways[1], across);
                    Vec bump{ 0, 0, 1 };
                    if (std::abs(whole) > 1e-3f) bump = { Dot(facing, across) / whole, Dot(facing, up) / whole, Dot(facing, out3) / whole };
                    const float flat = std::hypot(bump[0], bump[1]);
                    bump[2] = std::max(bump[2], std::max(flat * kSteepest, 1e-3f));
                    const float length = std::sqrt(Dot(bump, bump));
                    auto* into = &out.bumps.pixels[(std::size_t(y) * std::size_t(side) + std::size_t(x)) * 4];
                    for (std::size_t c = 0; c < 3; ++c) into[c] = std::uint8_t(std::clamp((bump[c] / length + 1) * 127.5f + 0.5f, 0.0f, 255.0f));
                    into[3] = std::uint8_t(std::clamp(shine / float(looks) + 0.5f, 0.0f, 255.0f));
                    if (out.gloss.pixels.empty()) continue;
                    auto* smooth = &out.gloss.pixels[(std::size_t(y) * std::size_t(side) + std::size_t(x)) * 4];
                    for (std::size_t c = 0; c < 2; ++c) smooth[c] = std::uint8_t(std::clamp(glossy[c] / float(looks) + 0.5f, 0.0f, 255.0f));
                }
            }
        }
        if (found * 4 < asked) return std::nullopt;
        std::size_t compared = 0;
        for (const auto& patch : patches) {
            for (std::size_t c = 0; c < 3; ++c) out.unlike += std::abs(patch.before[c] - patch.after[c]) / 3;
            compared += patch.pixels;
        }
        out.unlike /= double(std::max<std::size_t>(compared, 1));
        // Where nothing was found, and between the faces: the mean, which smaller levels mix in.
        std::array<std::uint64_t, 4> mean{};
        std::uint64_t shines = 0;
        for (std::size_t i = 0; i < out.picture.pixels.size(); i += 4) {
            if (out.picture.pixels[i + 3] == 0) continue;
            for (std::size_t c = 0; c < 3; ++c) mean[c] += out.picture.pixels[i + c];
            ++mean[3];
            shines += out.bumps.pixels[i + 3];
        }
        for (std::size_t i = 0; i < out.picture.pixels.size(); i += 4) {
            if (out.picture.pixels[i + 3] != 0) continue;
            for (std::size_t c = 0; c < 3; ++c) out.picture.pixels[i + c] = std::uint8_t(mean[c] / std::max<std::uint64_t>(mean[3], 1));
            out.picture.pixels[i + 3] = 255;
            out.bumps.pixels[i] = out.bumps.pixels[i + 1] = 128;
            out.bumps.pixels[i + 2] = 255;
            out.bumps.pixels[i + 3] = std::uint8_t(shines / std::max<std::uint64_t>(mean[3], 1));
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

    std::optional<Baked> PictureOfTree(const std::vector<ModelShape>& real, Skins& skins, int side)
    {
        const RealModel surface(real, skins);
        if (surface.empty()) return std::nullopt;
        Vec low{ 1e30f, 1e30f, 1e30f }, high{ -1e30f, -1e30f, -1e30f };
        for (const auto& shape : real) {
            for (const auto& t : shape.triangles) {
                for (const auto index : t) {
                    for (std::size_t i = 0; i < 3; ++i) {
                        const float value = shape.vertices[index].position[i];
                        if (!std::isfinite(value)) return std::nullopt;
                        low[i] = std::min(low[i], value);
                        high[i] = std::max(high[i], value);
                    }
                }
            }
        }
        const Vec box = Minus(high, low);
        const float units = std::max({ box[0], box[1], box[2] }) / float(side - 2 * kSpace);
        if (!(units > 0)) return std::nullopt;

        Baked out;
        out.picture = { side * 2, side, std::vector<std::uint8_t>(std::size_t(side) * std::size_t(side) * 8) };
        out.bumps = out.picture;
        std::array<double, 4> mean{};
        double shines = 0;
        constexpr int kLooks = 4;  // each way, for a pixel
        for (std::size_t view = 0; view < 2; ++view) {
            const std::size_t along = view, across = 1 - view;
            Vec normal{}, right{};
            normal[across] = 1;
            right[along] = 1;
            const Vec up{ 0, 0, 1 }, back = Minus({}, normal);
            for (int y = 0; y < side; ++y) {
                for (int x = 0; x < side; ++x) {
                    std::array<float, 3> sum{};
                    Vec facing{};
                    float shine = 0;
                    int found = 0;
                    for (int look = 0; look < kLooks * kLooks; ++look) {
                        Vec p{};
                        p[along] = low[along] + (float(x - kSpace) + (float(look % kLooks) + 0.5f) / kLooks) * units;
                        p[2] = low[2] + (float(y - kSpace) + (float(look / kLooks) + 0.5f) / kLooks) * units;
                        p[across] = high[across] + 1;
                        const auto hit = surface.Ray(p, back, box[across] + 2);
                        if (!hit.triangle) continue;
                        const auto color = RealModel::ColorAt(hit, units / 2);
                        const auto [way, shining] = RealModel::WayAt(hit, units, normal);
                        for (std::size_t c = 0; c < 3; ++c) {
                            sum[c] += color[c];
                            facing[c] += way[c];
                        }
                        shine += shining;
                        ++found;
                    }
                    if (found == 0) continue;
                    const auto at = (std::size_t(y) * std::size_t(side) * 2 + view * std::size_t(side) + std::size_t(x)) * 4;
                    for (std::size_t c = 0; c < 3; ++c) {
                        out.picture.pixels[at + c] = std::uint8_t(std::clamp(sum[c] / float(found) + 0.5f, 0.0f, 255.0f));
                        mean[c] += sum[c];
                    }
                    mean[3] += found;
                    shines += shine;
                    out.picture.pixels[at + 3] = std::uint8_t(found * 255 / (kLooks * kLooks));
                    Vec bump{ Dot(facing, right), Dot(facing, up), Dot(facing, normal) };
                    bump[2] = std::max(bump[2], std::max(std::hypot(bump[0], bump[1]) * kSteepest, 1e-3f));
                    const float length = std::sqrt(Dot(bump, bump));
                    for (std::size_t c = 0; c < 3; ++c) out.bumps.pixels[at + c] = std::uint8_t(std::clamp((bump[c] / length + 1) * 127.5f + 0.5f, 0.0f, 255.0f));
                    out.bumps.pixels[at + 3] = std::uint8_t(std::clamp(shine / float(found) + 0.5f, 0.0f, 255.0f));
                }
            }
            // Its trunk stands at the model's own middle.
            const float middle = std::clamp(0.0f, low[across], high[across]);
            const auto first = std::uint32_t(out.shape.vertices.size());
            for (const auto& [u, v] : { std::pair{ 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } }) {
                auto& corner = out.shape.vertices.emplace_back();
                corner.position[along] = low[along] + box[along] * u;
                corner.position[across] = middle;
                corner.position[2] = low[2] + box[2] * v;
                corner.normal = normal;
                corner.tangent = up;
                corner.bitangent = right;
                corner.color = { 255, 255, 255 };
                corner.uv = { (float(view) * float(side) + kSpace + box[along] / units * u - 0.5f) / float(side * 2 - 1),
                    (kSpace + box[2] / units * v - 0.5f) / float(side - 1) };
            }
            if (view == 0) {
                out.shape.triangles.push_back({ first, first + 2, first + 1 });
                out.shape.triangles.push_back({ first, first + 3, first + 2 });
            } else {
                out.shape.triangles.push_back({ first, first + 1, first + 2 });
                out.shape.triangles.push_back({ first, first + 2, first + 3 });
            }
        }
        if (!(mean[3] > 0)) return std::nullopt;
        // The mean where nothing is: smaller levels mix it in.
        for (std::size_t i = 0; i < out.picture.pixels.size(); i += 4) {
            if (out.picture.pixels[i + 3] != 0) continue;
            for (std::size_t c = 0; c < 3; ++c) out.picture.pixels[i + c] = std::uint8_t(mean[c] / mean[3]);
            out.bumps.pixels[i] = out.bumps.pixels[i + 1] = 128;
            out.bumps.pixels[i + 2] = 255;
            out.bumps.pixels[i + 3] = std::uint8_t(shines / mean[3]);
        }
        out.shape.alpha = out.shape.tested = out.shape.bothSides = true;
        return out;
    }
}
