// NGIO's grass cliffs: standing grass on a cliff's surface.
#include "NgioGeometry.h"

#include "ogc/collision/NativeRefrRotation.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <immintrin.h>
#include <limits>

namespace ogc
{
    namespace
    {
        using Matrix3 = std::array<std::array<float, 3>, 3>;

        Matrix3 Multiply(const Matrix3& a, const Matrix3& b)
        {
            Matrix3 product{};
            for (int r = 0; r < 3; ++r) {
                for (int c = 0; c < 3; ++c) {
                    product[r][c] = (a[r][0] * b[0][c] + a[r][1] * b[1][c]) + a[r][2] * b[2][c];
                }
            }
            return product;
        }

        // hkQuaternion::set(hkRotation) then hkRotation::set(hkQuaternion).
        Matrix3 ThroughQuaternion(const Matrix3& body)
        {
            float q[4]{};
            const float trace = (body[0][0] + body[1][1]) + body[2][2];
            if (trace > 0.0F) {
                const float sq = std::sqrt(trace + 1.0F);
                const float t = 0.5F / sq;
                q[0] = (body[2][1] - body[1][2]) * t;
                q[1] = (body[0][2] - body[2][0]) * t;
                q[2] = (body[1][0] - body[0][1]) * t;
                q[3] = 0.5F * sq;
            } else {
                const int next[3] = { 1, 2, 0 };
                int i = 0;
                if (body[1][1] > body[0][0]) i = 1;
                if (body[2][2] > body[i][i]) i = 2;
                const int j = next[i];
                const int k = next[j];
                const float sq = std::sqrt((body[i][i] - (body[j][j] + body[k][k])) + 1.0F);
                const float t = 0.5F / sq;
                q[i] = 0.5F * sq;
                q[3] = (body[k][j] - body[j][k]) * t;
                q[j] = (body[j][i] + body[i][j]) * t;
                q[k] = (body[k][i] + body[i][k]) * t;
            }
            const float x2 = q[0] + q[0], y2 = q[1] + q[1], z2 = q[2] + q[2];
            const float xx = q[0] * x2, xy = q[0] * y2, xz = q[0] * z2;
            const float yy = q[1] * y2, yz = q[1] * z2, zz = q[2] * z2;
            const float wx = q[3] * x2, wy = q[3] * y2, wz = q[3] * z2;
            return { {
                { 1.0F - (yy + zz), xy - wz, xz + wy },
                { xy + wz, 1.0F - (xx + zz), yz - wx },
                { xz - wy, yz + wx, 1.0F - (xx + yy) },
            } };
        }

        // The upward world normal of a triangle piece, bit for bit as
        // Havok's triangle ray cast gives it (the operation order below is
        // part of the result; see the grass-cliffs experiment): the
        // shape-local triangle's normal, normalized with rsqrtss and one
        // Newton step, turned by the body rotation.
        Vec3 HavokTriangleNormal(const NgioInstance& instance, const NgioModelCollision& model,
            std::uint32_t pieceIndex)
        {
            // Havok's strip order: an odd step's first vertex is strip i + 2.
            const std::uint32_t start = (model.pieceKind[pieceIndex] % 20u) >= 10u ? 1u : 0u;
            const auto first = model.pieces[pieceIndex].firstPoint;
            const auto& v0 = model.localPoints[first + start % 3u];
            const auto& v1 = model.localPoints[first + (start + 1u) % 3u];
            const auto& v2 = model.localPoints[first + (start + 2u) % 3u];
            const Vec3 e1{ v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2] };
            const Vec3 e2{ v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2] };
            Vec3 n{
                e1[1] * e2[2] - e1[2] * e2[1],
                e1[2] * e2[0] - e1[0] * e2[2],
                e1[0] * e2[1] - e1[1] * e2[0],
            };
            const float length2 = (n[0] * n[0] + n[1] * n[1]) + n[2] * n[2];
            const float estimate = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(length2)));
            const float inverse = (0.5F * estimate) * (3.0F - (length2 * estimate) * estimate);
            for (auto& c : n) c = c * inverse;

            // The reference rotation from the engine's own sin/cos (ADR-0027).
            auto reference = instance.toWorld.rotation;
            if (const auto native = BuildNativeRefrRotation({
                    std::bit_cast<std::uint32_t>(instance.angles[0]),
                    std::bit_cast<std::uint32_t>(instance.angles[1]),
                    std::bit_cast<std::uint32_t>(instance.angles[2]) })) {
                for (std::size_t r = 0; r < 3; ++r) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        reference[r][c] = std::bit_cast<float>(native.matrixBits[r * 3 + c]);
                    }
                }
            }
            const auto& node = model.nodeRotations[model.pieceNode[pieceIndex]];
            const auto m = ThroughQuaternion(Multiply(reference, node));
            const Vec3 world{
                (m[0][0] * n[0] + m[0][1] * n[1]) + m[0][2] * n[2],
                (m[1][0] * n[0] + m[1][1] * n[1]) + m[1][2] * n[2],
                (m[2][0] * n[0] + m[2][1] * n[1]) + m[2][2] * n[2],
            };
            return world[2] < 0.0F ? Vec3{ -world[0], -world[1], -world[2] } : world;
        }
    }

    // NGIO's CreateGrassCliff. Nothing: the grass cannot stand on the cliff.
    std::optional<std::pair<float, std::array<float, 3>>> NgioWorldSceneQuery::CreateGrassCliff(
        const GrassSceneCandidate& candidate, bool& fitsToSlope) const
    {
        const auto present = [this](const NgioInstance& i) { return !Ignored(i) && Loaded(i); };
        // TESGrass::GRASS_WATER_STATE kBelowOnlyAtLeast / kBelowOnlyAtMost.
        if (candidate.waterState == 6u || candidate.waterState == 7u) {
            return std::nullopt;  // water
        }
        const auto isCliff = [this](std::uint32_t instance) {
            return (*settings_.cliffInstances)[instance] != 0;
        };
        // hkpCastRay: the collector's early-out keeps a hit only when it is
        // closer than every earlier one. Bodies are visited in the order of
        // NGIO's hkpAabbPhantom overlap list, whose box is the ray segment.
        const auto cast = [&](const Vec3& begin, const Vec3& end) {
            auto hits = world_.CastRay(*worldspace_, begin, end, settings_.layerMask, present);
            CollisionAabb box;
            for (std::size_t axis = 0; axis < 3; ++axis) {
                box.minimum[axis] = std::min(begin[axis], end[axis]);
                box.maximum[axis] = std::max(begin[axis], end[axis]);
            }
            UpdatePhantom(rayList_, rayBox_, box);
            const auto rank = [&](std::uint32_t instance) {
                return std::find(rayList_.begin(), rayList_.end(), instance) - rayList_.begin();
            };
            std::stable_sort(hits.begin(), hits.end(), [&](const NgioRayHit& l, const NgioRayHit& r) {
                return rank(l.instance) < rank(r.instance);
            });
            std::vector<NgioRayHit> chain;
            float earlyOut = 1.0F;
            for (const auto& hit : hits) {
                if (hit.fraction < earlyOut) {
                    chain.push_back(hit);
                    earlyOut = hit.fraction;
                }
            }
            return chain;
        };
        const float x = candidate.terrainPosition[0];
        const float y = candidate.terrainPosition[1];
        const float z = candidate.terrainPosition[2];
        const Vec3 begin{ x, y, z };
        const Vec3 end{ x, y, z + 600.0F };
        const auto up = cast(begin, end);
        // IsCliffObject: the closest hit must be a cliff.
        if (up.empty()) {
            return std::nullopt;  // up-nothing
        }
        if (!isCliff(up.back().instance)) {
            return std::nullopt;  // up-not-cliff
        }
        const auto acosf = [](float v) { return static_cast<float>(std::acos(static_cast<double>(v))); };
        const float maxSlope = static_cast<float>(candidate.maximumSlopeDegrees) * 0.017453292F;
        const float minSlope = static_cast<float>(candidate.minimumSlopeDegrees) * 0.017453292F;
        float best = z;
        float height = z;
        Vec3 normal{};
        const NgioRayHit* normalHit = nullptr;
        for (const auto& hit : up) {
            if (hit.fraction >= 1.0F) continue;
            // glm: (end - begin) * hitFraction + begin, in float.
            const float posZ = (end[2] - begin[2]) * hit.fraction + begin[2];
            if (isCliff(hit.instance) && posZ > best) {
                const Vec3 n{ -hit.normal[0], -hit.normal[1], -hit.normal[2] };
                const float angle = acosf(n[2]);
                if (angle > maxSlope || angle < minSlope) {
                    return std::nullopt;  // slope
                }
                normal = n;
                normalHit = &hit;
                height = posZ;
                best = posZ;
            }
        }
        fitsToSlope = true;
        float width = 80.0F;
        if (const auto& b = candidate.objectBounds; b && b->maximum[0] != 0 && b->minimum[0] != 0) {
            const float widthX = std::abs(static_cast<float>(b->maximum[0] - b->minimum[0]) / 2);
            const float widthY = std::abs(static_cast<float>(b->maximum[1] - b->minimum[1]) / 2);
            width = std::max(widthX, widthY) + 40.0F;
        }
        const float dif = 30.0F;
        const std::array<std::array<float, 2>, 4> offsets{ { { width, 0 }, { -width, 0 }, { 0, width }, { 0, -width } } };
        for (const auto& offset : offsets) {
            const Vec3 from{ x + offset[0], y + offset[1], height - dif };
            const Vec3 to{ x + offset[0], y + offset[1], height + dif };
            const auto support = cast(from, to);
            if (support.empty()) {
                return std::nullopt;  // support-nothing
            }
            float top = from[2];
            for (const auto& hit : support) {
                top = std::max(top, (to[2] - from[2]) * hit.fraction + from[2]);
            }
            if (!isCliff(support.back().instance) && std::abs(top - height) > 20.0F) {
                return std::nullopt;  // support-far
            }
        }
        if (height == z) {
            return std::nullopt;  // same-height
        }
        if (normalHit) {
            const auto& instance = world_.Instance(normalHit->instance);
            const auto& model = world_.Model(instance.model);
            if (model.pieces[normalHit->piece].pointCount == 3) {
                normal = HavokTriangleNormal(instance, model, normalHit->piece);
            }
        }
        return std::make_pair(height, normal);
    }
}
