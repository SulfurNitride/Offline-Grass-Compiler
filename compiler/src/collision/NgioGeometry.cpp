// Transforms, and distances between a segment and triangles or hulls.
#include "NgioGeometry.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <vector>

namespace ogc
{
    namespace
    {
        // Ericson, Real-Time Collision Detection 5.1.5.
        [[nodiscard]] Vec3 ClosestPointTriangle(const Vec3& p, const Vec3& a,
            const Vec3& b, const Vec3& c) noexcept
        {
            const auto ab = Sub(b, a);
            const auto ac = Sub(c, a);
            const auto ap = Sub(p, a);
            const float d1 = Dot(ab, ap);
            const float d2 = Dot(ac, ap);
            if (d1 <= 0 && d2 <= 0) return a;
            const auto bp = Sub(p, b);
            const float d3 = Dot(ab, bp);
            const float d4 = Dot(ac, bp);
            if (d3 >= 0 && d4 <= d3) return b;
            const float vc = d1 * d4 - d3 * d2;
            if (vc <= 0 && d1 >= 0 && d3 <= 0) {
                return Add(a, Mul(ab, d1 / (d1 - d3)));
            }
            const auto cp = Sub(p, c);
            const float d5 = Dot(ab, cp);
            const float d6 = Dot(ac, cp);
            if (d6 >= 0 && d5 <= d6) return c;
            const float vb = d5 * d2 - d1 * d6;
            if (vb <= 0 && d2 >= 0 && d6 <= 0) {
                return Add(a, Mul(ac, d2 / (d2 - d6)));
            }
            const float va = d3 * d6 - d5 * d4;
            if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
                return Add(b, Mul(Sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
            }
            const float denominator = va + vb + vc;
            if (denominator == 0.0F) return a;
            const float v = vb / denominator;
            const float w = vc / denominator;
            return Add(a, Add(Mul(ab, v), Mul(ac, w)));
        }

        // Closest point to the origin on a simplex of up to four points;
        // reduces the simplex to the supporting feature.
        [[nodiscard]] Vec3 ClosestOnSimplex(std::vector<Vec3>& simplex) noexcept
        {
            const Vec3 origin{};
            if (simplex.size() == 1) {
                return simplex[0];
            }
            if (simplex.size() == 2) {
                const auto& a = simplex[0];
                const auto ab = Sub(simplex[1], a);
                const float denominator = Dot(ab, ab);
                float t = denominator > 0 ? -Dot(a, ab) / denominator : 0.0F;
                if (t <= 0) {
                    simplex = { a };
                    return a;
                }
                if (t >= 1) {
                    simplex = { simplex[1] };
                    return simplex[0];
                }
                return Add(a, Mul(ab, t));
            }
            if (simplex.size() == 3) {
                const auto point = ClosestPointTriangle(origin, simplex[0], simplex[1], simplex[2]);
                // Keep the points whose removal moves the closest point.
                std::vector<Vec3> kept;
                for (std::size_t drop = 0; drop < 3; ++drop) {
                    std::vector<Vec3> edge;
                    for (std::size_t i = 0; i < 3; ++i) {
                        if (i != drop) edge.push_back(simplex[i]);
                    }
                    auto copy = edge;
                    const auto onEdge = ClosestOnSimplex(copy);
                    const auto difference = Sub(onEdge, point);
                    if (Dot(difference, difference) <= 1e-10F * (1.0F + Dot(point, point))) {
                        simplex = copy;
                        return onEdge;
                    }
                }
                return point;
            }
            // Tetrahedron: if the origin is inside, the distance is zero.
            const auto& a = simplex[0];
            const auto& b = simplex[1];
            const auto& c = simplex[2];
            const auto& d = simplex[3];
            const std::array<std::array<int, 4>, 4> faces{ {
                { 0, 1, 2, 3 }, { 0, 1, 3, 2 }, { 0, 2, 3, 1 }, { 1, 2, 3, 0 },
            } };
            // A flat tetrahedron (coplanar or repeated hull points) has no
            // separating face, so the sign test would call the origin
            // inside. It is the closest of its faces instead.
            float longest = 0.0F;
            for (std::size_t i = 1; i < 4; ++i) {
                const auto edge = Sub(simplex[i], a);
                longest = std::max(longest, Dot(edge, edge));
            }
            const float volume = Dot(Sub(b, a), Cross(Sub(c, a), Sub(d, a)));
            const bool flat = std::abs(volume) <= 1e-5F * longest * std::sqrt(longest);
            bool inside = !flat;
            float bestDistance = std::numeric_limits<float>::max();
            std::vector<Vec3> bestSimplex;
            Vec3 bestPoint{};
            for (const auto& face : faces) {
                const auto& p0 = simplex[face[0]];
                const auto& p1 = simplex[face[1]];
                const auto& p2 = simplex[face[2]];
                const auto& opposite = simplex[face[3]];
                const auto normal = Cross(Sub(p1, p0), Sub(p2, p0));
                const float originSide = Dot(Sub(origin, p0), normal);
                const float otherSide = Dot(Sub(opposite, p0), normal);
                if (flat || originSide * otherSide < 0) {
                    inside = false;
                    std::vector<Vec3> triangle{ p0, p1, p2 };
                    const auto point = ClosestOnSimplex(triangle);
                    const float distance = Dot(point, point);
                    if (distance < bestDistance) {
                        bestDistance = distance;
                        bestSimplex = triangle;
                        bestPoint = point;
                    }
                }
            }
            (void)a;
            (void)b;
            (void)c;
            (void)d;
            if (inside) {
                return origin;
            }
            simplex = bestSimplex;
            return bestPoint;
        }
    }

    // Ericson 5.1.9.
    float SegmentSegmentDistanceSquared(const Vec3& p1, const Vec3& q1,
        const Vec3& p2, const Vec3& q2) noexcept
    {
        const auto d1 = Sub(q1, p1);
        const auto d2 = Sub(q2, p2);
        const auto r = Sub(p1, p2);
        const float a = Dot(d1, d1);
        const float e = Dot(d2, d2);
        const float f = Dot(d2, r);
        float s{};
        float t{};
        constexpr float epsilon = 1e-12F;
        if (a <= epsilon && e <= epsilon) {
            return Dot(r, r);
        }
        if (a <= epsilon) {
            s = 0;
            t = std::clamp(f / e, 0.0F, 1.0F);
        } else {
            const float c = Dot(d1, r);
            if (e <= epsilon) {
                t = 0;
                s = std::clamp(-c / a, 0.0F, 1.0F);
            } else {
                const float b = Dot(d1, d2);
                const float denominator = a * e - b * b;
                s = denominator != 0 ? std::clamp((b * f - c * e) / denominator, 0.0F, 1.0F) : 0.0F;
                t = (b * s + f) / e;
                if (t < 0) {
                    t = 0;
                    s = std::clamp(-c / a, 0.0F, 1.0F);
                } else if (t > 1) {
                    t = 1;
                    s = std::clamp((b - c) / a, 0.0F, 1.0F);
                }
            }
        }
        const auto c1 = Add(p1, Mul(d1, s));
        const auto c2 = Add(p2, Mul(d2, t));
        const auto d = Sub(c1, c2);
        return Dot(d, d);
    }

    std::array<float, 3> NgioTransform::Apply(
        const std::array<float, 3>& point) const noexcept
    {
        std::array<float, 3> result{};
        for (std::size_t row = 0; row < 3; ++row) {
            result[row] = scale * (rotation[row][0] * point[0] +
                rotation[row][1] * point[1] + rotation[row][2] * point[2]) +
                translation[row];
        }
        return result;
    }

    NgioTransform NgioTransform::Compose(const NgioTransform& inner) const noexcept
    {
        NgioTransform result;
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                result.rotation[row][column] =
                    rotation[row][0] * inner.rotation[0][column] +
                    rotation[row][1] * inner.rotation[1][column] +
                    rotation[row][2] * inner.rotation[2][column];
            }
        }
        result.translation = Apply(inner.translation);
        result.scale = scale * inner.scale;
        return result;
    }

    NgioTransform NgioTransform::Inverse() const noexcept
    {
        NgioTransform result;
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                result.rotation[row][column] = rotation[column][row];
            }
        }
        result.scale = scale != 0.0F ? 1.0F / scale : 0.0F;
        const auto rotated = Vec3{
            -(result.rotation[0][0] * translation[0] + result.rotation[0][1] * translation[1] +
                result.rotation[0][2] * translation[2]),
            -(result.rotation[1][0] * translation[0] + result.rotation[1][1] * translation[1] +
                result.rotation[1][2] * translation[2]),
            -(result.rotation[2][0] * translation[0] + result.rotation[2][1] * translation[1] +
                result.rotation[2][2] * translation[2]),
        };
        result.translation = Mul(rotated, result.scale);
        return result;
    }

    std::array<std::array<float, 3>, 3> NgioReferenceRotation(
        const std::array<float, 3>& radians) noexcept
    {
        // Single-precision sin/cos differ by an ulp between glibc and the
        // MSVC runtime, which moved grazing contacts between the Linux and
        // Windows builds. Both runtimes' double results round to the same
        // float.
        const auto sin = [](float x) { return static_cast<float>(std::sin(static_cast<double>(x))); };
        const auto cos = [](float x) { return static_cast<float>(std::cos(static_cast<double>(x))); };
        const float sx = sin(radians[0]);
        const float sy = sin(radians[1]);
        const float sz = sin(radians[2]);
        const float cx = cos(radians[0]);
        const float cy = cos(radians[1]);
        const float cz = cos(radians[2]);
        std::array<std::array<float, 3>, 3> m{ {
            { cy * cz, cy * sz, -sy },
            { sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy },
            { cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy },
        } };
        return m;
    }

    float NgioSegmentTriangleDistanceSquared(
        const std::array<float, 3>& p0,
        const std::array<float, 3>& p1,
        const std::array<float, 3>& a,
        const std::array<float, 3>& b,
        const std::array<float, 3>& c) noexcept
    {
        // Does the segment pierce the triangle?
        const auto ab = Sub(b, a);
        const auto ac = Sub(c, a);
        const auto normal = Cross(ab, ac);
        const float d0 = Dot(Sub(p0, a), normal);
        const float d1 = Dot(Sub(p1, a), normal);
        if ((d0 <= 0 && d1 >= 0) || (d0 >= 0 && d1 <= 0)) {
            // The line meets the triangle when the triple products of its
            // direction with each edge, seen from p0, share a sign. Unlike
            // testing the computed crossing point against an absolute
            // tolerance, this does not fail on large triangles, where float
            // error puts the crossing point off the plane.
            const auto direction = Sub(p1, p0);
            const auto pa = Sub(a, p0);
            const auto pb = Sub(b, p0);
            const auto pc = Sub(c, p0);
            const float u = Dot(direction, Cross(pb, pc));
            const float v = Dot(direction, Cross(pc, pa));
            const float w = Dot(direction, Cross(pa, pb));
            const bool coplanar = u == 0.0F && v == 0.0F && w == 0.0F;
            if (!coplanar && ((u >= 0 && v >= 0 && w >= 0) || (u <= 0 && v <= 0 && w <= 0))) {
                return 0.0F;
            }
        }
        float best = std::numeric_limits<float>::max();
        for (const auto& point : { p0, p1 }) {
            const auto closest = ClosestPointTriangle(point, a, b, c);
            const auto difference = Sub(point, closest);
            best = std::min(best, Dot(difference, difference));
        }
        best = std::min(best, SegmentSegmentDistanceSquared(p0, p1, a, b));
        best = std::min(best, SegmentSegmentDistanceSquared(p0, p1, b, c));
        best = std::min(best, SegmentSegmentDistanceSquared(p0, p1, c, a));
        return best;
    }

    float NgioSegmentHullDistance(
        const std::array<float, 3>& p0,
        const std::array<float, 3>& p1,
        std::span<const std::array<float, 3>> points) noexcept
    {
        if (points.empty()) {
            return std::numeric_limits<float>::max();
        }
        // GJK on the Minkowski difference segment - hull.
        const auto support = [&](const Vec3& direction) {
            const auto& a = Dot(p0, direction) >= Dot(p1, direction) ? p0 : p1;
            float best = std::numeric_limits<float>::max();
            Vec3 chosen = points[0];
            for (const auto& point : points) {
                const float value = Dot(point, direction);
                if (value < best) {
                    best = value;
                    chosen = point;
                }
            }
            return Sub(a, chosen);
        };
        std::vector<Vec3> simplex{ Sub(p0, points[0]) };
        Vec3 v = simplex[0];
        for (int iteration = 0; iteration < 64; ++iteration) {
            const float vv = Dot(v, v);
            if (vv <= 1e-12F) {
                return 0.0F;
            }
            const auto w = support(Mul(v, -1.0F));
            if (vv - Dot(v, w) <= 1e-6F * vv + 1e-9F) {
                return std::sqrt(vv);
            }
            // A support point already in the simplex adds nothing.
            for (const auto& point : simplex) {
                const auto difference = Sub(point, w);
                if (Dot(difference, difference) <= 1e-10F * (1.0F + vv)) {
                    return std::sqrt(vv);
                }
            }
            simplex.push_back(w);
            const auto next = ClosestOnSimplex(simplex);
            if (simplex.size() == 4) {
                return 0.0F;
            }
            // No progress: v is the closest point to float precision.
            if (Dot(next, next) >= vv) {
                return std::sqrt(vv);
            }
            v = next;
        }
        return std::sqrt(Dot(v, v));
    }
}
