// Ray casts against the Match NGIO collision scene, for NGIO's grass-cliff
// rays (RaycastHelper.cpp hkpCastRay and CreateGrassCliff at 0173e22).
// Computed in double and rounded, so every build gives the same result.
#include "ogc/collision/NgioCollisionWorld.h"

#include <cmath>
#include <limits>

namespace ogc
{
    namespace
    {
        using V = std::array<double, 3>;

        V D(const std::array<float, 3>& a) { return { a[0], a[1], a[2] }; }
        V Sub(const V& a, const V& b) { return { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; }
        V Add(const V& a, const V& b) { return { a[0] + b[0], a[1] + b[1], a[2] + b[2] }; }
        V Mul(const V& a, double s) { return { a[0] * s, a[1] * s, a[2] * s }; }
        double Dot(const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
        V Cross(const V& a, const V& b)
        {
            return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        }

        // The point of the hull of `ys` closest to the origin; `ys` is
        // reduced to the subset whose hull holds it. Brute force over the
        // (at most 15) subsets.
        V ClosestToOrigin(std::vector<V>& ys, std::vector<std::size_t>& keep)
        {
            const std::size_t n = ys.size();
            double best = std::numeric_limits<double>::max();
            V bestPoint{};
            std::size_t bestMask = 0;
            for (std::size_t mask = 1; mask < (1u << n); ++mask) {
                std::vector<std::size_t> idx;
                for (std::size_t i = 0; i < n; ++i) {
                    if (mask & (1u << i)) idx.push_back(i);
                }
                // Affine-hull closest point: solve the normal equations.
                const V& a = ys[idx[0]];
                const std::size_t m = idx.size() - 1;
                double lambda[3]{};
                if (m > 0) {
                    double g[3][3]{};
                    double rhs[3]{};
                    V e[3];
                    for (std::size_t i = 0; i < m; ++i) e[i] = Sub(ys[idx[i + 1]], a);
                    for (std::size_t i = 0; i < m; ++i) {
                        rhs[i] = -Dot(e[i], a);
                        for (std::size_t j = 0; j < m; ++j) g[i][j] = Dot(e[i], e[j]);
                    }
                    // Gaussian elimination.
                    bool singular = false;
                    for (std::size_t c = 0; c < m && !singular; ++c) {
                        std::size_t pivot = c;
                        for (std::size_t r = c + 1; r < m; ++r) {
                            if (std::abs(g[r][c]) > std::abs(g[pivot][c])) pivot = r;
                        }
                        if (std::abs(g[pivot][c]) < 1e-18) { singular = true; break; }
                        std::swap(g[c], g[pivot]);
                        std::swap(rhs[c], rhs[pivot]);
                        for (std::size_t r = 0; r < m; ++r) {
                            if (r == c) continue;
                            const double f = g[r][c] / g[c][c];
                            for (std::size_t k = c; k < m; ++k) g[r][k] -= f * g[c][k];
                            rhs[r] -= f * rhs[c];
                        }
                    }
                    if (singular) continue;
                    for (std::size_t i = 0; i < m; ++i) lambda[i] = rhs[i] / g[i][i];
                }
                double sum = 0.0;
                bool inside = true;
                for (std::size_t i = 0; i < m; ++i) {
                    inside = inside && lambda[i] > 0.0;
                    sum += lambda[i];
                }
                if (!inside || (m > 0 && sum >= 1.0)) continue;
                V point = a;
                for (std::size_t i = 0; i < m; ++i) point = Add(point, Mul(Sub(ys[idx[i + 1]], a), lambda[i]));
                const double norm = Dot(point, point);
                if (norm < best) {
                    best = norm;
                    bestPoint = point;
                    bestMask = mask;
                }
            }
            keep.clear();
            for (std::size_t i = 0; i < n; ++i) {
                if (bestMask & (1u << i)) keep.push_back(i);
            }
            return bestPoint;
        }

        std::optional<NgioRayHit> Triangle(const V& from, const V& dir,
            const V& a, const V& b, const V& c)
        {
            const V e1 = Sub(b, a);
            const V e2 = Sub(c, a);
            const V p = Cross(dir, e2);
            const double det = Dot(e1, p);
            if (std::abs(det) < 1e-18) return std::nullopt;
            const double inv = 1.0 / det;
            const V s = Sub(from, a);
            const double u = Dot(s, p) * inv;
            if (u < 0.0 || u > 1.0) return std::nullopt;
            const V q = Cross(s, e1);
            const double v = Dot(dir, q) * inv;
            if (v < 0.0 || u + v > 1.0) return std::nullopt;
            const double t = Dot(e2, q) * inv;
            if (t < 0.0 || t > 1.0) return std::nullopt;
            V n = Cross(e1, e2);
            if (Dot(n, dir) > 0.0) n = Mul(n, -1.0);
            const double length = std::sqrt(Dot(n, n));
            NgioRayHit hit;
            hit.fraction = static_cast<float>(t);
            for (int i = 0; i < 3; ++i) hit.normal[i] = static_cast<float>(n[i] / length);
            return hit;
        }

        // GJK ray cast (van den Bergen, 2004) against hull(points) + radius.
        std::optional<NgioRayHit> Convex(const V& from, const V& dir,
            std::span<const std::array<float, 3>> points, double radius)
        {
            const auto support = [&](const V& d) {
                double best = -std::numeric_limits<double>::max();
                V chosen{};
                for (const auto& point : points) {
                    const V p = D(point);
                    const double value = Dot(p, d);
                    if (value > best) { best = value; chosen = p; }
                }
                if (radius > 0.0) {
                    const double length = std::sqrt(Dot(d, d));
                    if (length > 0.0) chosen = Add(chosen, Mul(d, radius / length));
                }
                return chosen;
            };
            double lambda = 0.0;
            V x = from;
            V normal{};
            std::vector<V> simplex;  // support points of the shape
            V v = Sub(x, support({ 1.0, 0.0, 0.0 }));
            const double scale = 1.0 + Dot(dir, dir);
            for (int iteration = 0; iteration < 96; ++iteration) {
                const double vv = Dot(v, v);
                if (vv <= 1e-12 * scale) break;
                const V p = support(v);
                const V w = Sub(x, p);
                const double vw = Dot(v, w);
                if (vw > 0.0) {
                    const double vr = Dot(v, dir);
                    if (vr >= 0.0) return std::nullopt;
                    lambda -= vw / vr;
                    if (lambda > 1.0) return std::nullopt;
                    x = Add(from, Mul(dir, lambda));
                    normal = v;
                }
                bool duplicate = false;
                for (const auto& s : simplex) {
                    const V d = Sub(s, p);
                    duplicate = duplicate || Dot(d, d) <= 1e-18 * scale;
                }
                if (!duplicate) simplex.push_back(p);
                std::vector<V> ys;
                for (const auto& s : simplex) ys.push_back(Sub(x, s));
                std::vector<std::size_t> keep;
                const V next = ClosestToOrigin(ys, keep);
                std::vector<V> reduced;
                for (const auto k : keep) reduced.push_back(simplex[k]);
                simplex = std::move(reduced);
                if (duplicate && Dot(next, next) >= vv * (1.0 - 1e-12)) {
                    v = next;
                    break;
                }
                v = next;
                if (simplex.size() == 4) break;
            }
            // Havok reports nothing for a ray that starts inside a shape.
            if (lambda <= 0.0) return std::nullopt;
            if (radius > 0.0) {
                // On a grown shape the normal points from the closest point
                // of the core hull to the hit point (GJK distance).
                const auto core = [&](const V& d) {
                    double best = -std::numeric_limits<double>::max();
                    V chosen{};
                    for (const auto& point : points) {
                        const V q = D(point);
                        if (Dot(q, d) > best) { best = Dot(q, d); chosen = q; }
                    }
                    return chosen;
                };
                std::vector<V> hull{ D(points[0]) };
                V u = Sub(x, hull[0]);
                for (int iteration = 0; iteration < 96; ++iteration) {
                    const double uu = Dot(u, u);
                    if (uu <= 1e-18 * scale) break;
                    const V q = core(Mul(u, 1.0));
                    if (uu - Dot(u, Sub(x, q)) <= 1e-14 * uu) break;
                    bool seen = false;
                    for (const auto& h : hull) {
                        const V d = Sub(h, q);
                        seen = seen || Dot(d, d) <= 1e-24 * scale;
                    }
                    if (seen) break;
                    hull.push_back(q);
                    std::vector<V> ys;
                    for (const auto& h : hull) ys.push_back(Sub(x, h));
                    std::vector<std::size_t> keep;
                    u = ClosestToOrigin(ys, keep);
                    std::vector<V> reduced;
                    for (const auto k : keep) reduced.push_back(hull[k]);
                    hull = std::move(reduced);
                }
                if (Dot(u, u) > 1e-18 * scale) normal = u;
            }
            const double length = std::sqrt(Dot(normal, normal));
            if (length <= 0.0) return std::nullopt;
            NgioRayHit hit;
            hit.fraction = static_cast<float>(lambda);
            for (int i = 0; i < 3; ++i) hit.normal[i] = static_cast<float>(normal[i] / length);
            return hit;
        }
    }

    std::optional<NgioRayHit> NgioRayPiece(
        const std::array<float, 3>& from,
        const std::array<float, 3>& to,
        std::span<const std::array<float, 3>> points,
        float radius) noexcept
    {
        if (points.empty()) return std::nullopt;
        const V f = D(from);
        const V dir = Sub(D(to), f);
        if (points.size() == 3) {
            return Triangle(f, dir, D(points[0]), D(points[1]), D(points[2]));
        }
        return Convex(f, dir, points, radius);
    }

    std::optional<NgioRayHit> NgioCollisionWorld::InstanceRay(
        const NgioInstance& instance,
        const std::array<float, 3>& worldFrom,
        const std::array<float, 3>& worldTo,
        std::uint64_t layerMask,
        float maxFraction) const
    {
        const auto& model = models_[instance.model];
        if (model.nodes.empty()) return std::nullopt;
        const auto from = instance.toModel.Apply(worldFrom);
        const auto to = instance.toModel.Apply(worldTo);
        // The searched part of the ray: from..from + maxFraction (to - from).
        std::array<float, 3> end = to;
        if (maxFraction < 1.0F) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                end[axis] = from[axis] + (to[axis] - from[axis]) * maxFraction;
            }
        }
        CollisionAabb box;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            box.minimum[axis] = std::min(from[axis], end[axis]);
            box.maximum[axis] = std::max(from[axis], end[axis]);
        }
        const auto overlaps = [&](const CollisionAabb& other, float pad) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                if (other.minimum[axis] - pad > box.maximum[axis] ||
                    other.maximum[axis] + pad < box.minimum[axis]) {
                    return false;
                }
            }
            return true;
        };
        std::optional<NgioRayHit> best;
        std::uint32_t stack[128];
        int top = 0;
        stack[top++] = 0;
        while (top > 0) {
            const auto& node = model.nodes[stack[--top]];
            if (!overlaps(node.bounds, 0.0F)) continue;
            if (node.count == 0) {
                if (top + 2 <= 128) {
                    stack[top++] = node.first;
                    stack[top++] = node.first + 1;
                }
                continue;
            }
            for (std::uint32_t i = node.first; i < node.first + node.count; ++i) {
                const auto pieceIndex = model.order[i];
                const auto& piece = model.pieces[pieceIndex];
                if ((layerMask & (1ull << (piece.layer & 63u))) == 0 || !overlaps(piece.bounds, 0.0F)) {
                    continue;
                }
                const std::span<const std::array<float, 3>> points(
                    model.points.data() + piece.firstPoint, piece.pointCount);
                auto hit = NgioRayPiece(from, to, points, piece.radius);
                // Equal fractions (a ray through a shared edge) go to the
                // lower piece: the visit order comes from std::nth_element,
                // which orders equal keys differently in libstdc++ and the
                // MSVC STL.
                if (hit && (!best || hit->fraction < best->fraction ||
                        (hit->fraction == best->fraction && pieceIndex < best->piece))) {
                    hit->piece = pieceIndex;
                    best = hit;
                }
            }
        }
        if (best) {
            // Model normal to world: rotation only (uniform scale).
            const auto& r = instance.toWorld.rotation;
            std::array<double, 3> n{};
            for (int i = 0; i < 3; ++i) {
                n[i] = static_cast<double>(r[i][0]) * best->normal[0] +
                    static_cast<double>(r[i][1]) * best->normal[1] +
                    static_cast<double>(r[i][2]) * best->normal[2];
            }
            const double length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            for (int i = 0; i < 3; ++i) best->normal[i] = static_cast<float>(n[i] / length);
        }
        return best;
    }

    bool NgioCollisionWorld::RayHits(const NgioInstance& instance, const std::array<float, 3>& worldFrom,
        const std::array<float, 3>& worldTo, std::uint64_t layerMask) const
    {
        const auto& model = models_[instance.model];
        if (model.nodes.empty()) return false;
        const auto from = instance.toModel.Apply(worldFrom);
        const auto to = instance.toModel.Apply(worldTo);
        // Whether the ray itself passes a box, with a margin for rounding. A box
        // around a long, slanted ray would hold most of the model.
        std::array<double, 3> start{}, inverse{};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            start[axis] = from[axis];
            const double way = double(to[axis]) - from[axis];
            inverse[axis] = 1.0 / (std::abs(way) < 1e-9 ? 1e-9 : way);
        }
        const auto passes = [&](const CollisionAabb& box) {
            double t0 = 0, t1 = 1;
            for (std::size_t axis = 0; axis < 3; ++axis) {
                const double a = (box.minimum[axis] - 1.0 - start[axis]) * inverse[axis];
                const double b = (box.maximum[axis] + 1.0 - start[axis]) * inverse[axis];
                t0 = std::max(t0, std::min(a, b));
                t1 = std::min(t1, std::max(a, b));
            }
            return t0 <= t1;
        };
        std::uint32_t stack[128];
        int top = 0;
        stack[top++] = 0;
        while (top > 0) {
            const auto& node = model.nodes[stack[--top]];
            if (!passes(node.bounds)) continue;
            if (node.count == 0) {
                if (top + 2 <= 128) {
                    stack[top++] = node.first;
                    stack[top++] = node.first + 1;
                }
                continue;
            }
            for (std::uint32_t i = node.first; i < node.first + node.count; ++i) {
                const auto& piece = model.pieces[model.order[i]];
                if ((layerMask & (1ull << (piece.layer & 63u))) == 0 || !passes(piece.bounds)) continue;
                if (NgioRayPiece(from, to, std::span<const std::array<float, 3>>(
                        model.points.data() + piece.firstPoint, piece.pointCount), piece.radius)) return true;
            }
        }
        return false;
    }
}
