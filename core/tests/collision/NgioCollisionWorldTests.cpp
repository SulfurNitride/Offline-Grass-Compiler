#include <sstream>
#include "ogc/collision/NgioCollisionWorld.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace
{
    using namespace ogc;
    using Vec3 = std::array<float, 3>;

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            throw std::runtime_error(message);
        }
    }

    bool Near(float a, float b, float tolerance = 1e-4F)
    {
        return std::abs(a - b) <= tolerance;
    }

    bool Near(const Vec3& a, const Vec3& b, float tolerance = 1e-4F)
    {
        return Near(a[0], b[0], tolerance) && Near(a[1], b[1], tolerance) &&
            Near(a[2], b[2], tolerance);
    }

    void SegmentTriangleDistance()
    {
        const Vec3 a{ -10.0F, -10.0F, 0.0F };
        const Vec3 b{ 10.0F, -10.0F, 0.0F };
        const Vec3 c{ 0.0F, 10.0F, 0.0F };
        // Crossing the face.
        Require(Near(NgioSegmentTriangleDistanceSquared({ 0, 0, -5 }, { 0, 0, 5 }, a, b, c), 0.0F),
            "segment through the face has zero distance");
        // Entirely above the face.
        Require(Near(NgioSegmentTriangleDistanceSquared({ 0, 0, 3 }, { 0, 0, 8 }, a, b, c), 9.0F),
            "segment above the face is at its lower end's height");
        // Vertical segment beside the edge a-b (y = -10).
        Require(Near(NgioSegmentTriangleDistanceSquared({ 0, -14, -5 }, { 0, -14, 5 }, a, b, c), 16.0F),
            "segment beside an edge is at the edge distance");
        // Beside vertex b.
        Require(Near(NgioSegmentTriangleDistanceSquared({ 13, -14, -5 }, { 13, -14, 5 }, a, b, c), 25.0F),
            "segment beside a vertex is at the vertex distance");
    }

    void SegmentHullDistance()
    {
        std::vector<Vec3> cube;
        for (int i = 0; i < 8; ++i) {
            cube.push_back({ i & 1 ? 1.0F : -1.0F, i & 2 ? 1.0F : -1.0F, i & 4 ? 1.0F : -1.0F });
        }
        Require(Near(NgioSegmentHullDistance({ 3, 0, -5 }, { 3, 0, 5 }, cube), 2.0F, 1e-3F),
            "segment beside a cube face");
        Require(Near(NgioSegmentHullDistance({ 0, 0, -5 }, { 0, 0, 5 }, cube), 0.0F, 1e-3F),
            "segment through a cube");
        Require(Near(NgioSegmentHullDistance({ 4, 5, -5 }, { 4, 5, 5 }, cube), 5.0F, 1e-3F),
            "segment beside a cube edge");
        Require(Near(NgioSegmentHullDistance({ 0, 0, 4 }, { 0, 0, 9 }, cube), 3.0F, 1e-3F),
            "segment above a cube");
    }

    void FlatHullWithRepeatedPoints()
    {
        // A wide, low hull with a sloped rim and near-repeated points (as
        // in buried rocks and campfires). GJK once met a flat tetrahedron
        // here, found no separating face and reported contact. Expected
        // distances are exact (convex hull, point-triangle) to 0.25 units.
        std::vector<Vec3> hull;
        for (int k = 0; k < 12; ++k) {
            const float a = 2.0F * std::numbers::pi_v<float> * static_cast<float>(k) / 12.0F;
            hull.push_back({ 350.0F * std::cos(a), 350.0F * std::sin(a), -1.0F });
            hull.push_back({ 550.0F * std::cos(a + 0.1F), 550.0F * std::sin(a + 0.1F), -63.0F });
        }
        hull.push_back({ 0.0F, -36.7F, 41.0F });
        hull.push_back({ 0.0F, -36.62F, 41.0F });
        hull.push_back({ 271.6F, 250.9F, -0.9F });
        hull.push_back({ 271.68F, 250.9F, -0.91F });
        const auto vertical = [&](float x, float y, float z) {
            return NgioSegmentHullDistance({ x, y, z }, { x, y, z + 150.0F }, hull);
        };
        Require(Near(vertical(-470.0F, -28.0F, 0.0F), 37.003F, 0.3F), "above the sloped rim");
        Require(Near(vertical(0.0F, 0.0F, 60.0F), 22.844F, 0.3F), "above the apex pair");
        Require(Near(vertical(-450.0F, 300.0F, -20.0F), 43.008F, 0.3F), "beside the rim");
        Require(Near(vertical(440.0F, -30.0F, -10.0F), 21.104F, 0.3F), "over the far rim");
        Require(Near(vertical(0.0F, 0.0F, 30.0F), 0.0F, 1e-3F), "through the apex");
    }

    void TransformsAndRotation()
    {
        // Measured on the Frostbound checks: M * p, not its transpose, so a
        // positive Z angle turns north (+Y) to east (+X).
        const auto rotation = NgioReferenceRotation({ 0.0F, 0.0F, std::numbers::pi_v<float> / 2.0F });
        NgioTransform transform;
        transform.rotation = rotation;
        transform.translation = { 100.0F, 200.0F, 300.0F };
        transform.scale = 2.0F;
        Require(Near(transform.Apply({ 0, 1, 0 }), { 102.0F, 200.0F, 300.0F }),
            "heading 90 degrees turns +Y to +X, then scales and translates");
        const auto inverse = transform.Inverse();
        const Vec3 point{ 7.0F, -3.0F, 11.0F };
        Require(Near(inverse.Apply(transform.Apply(point)), point, 1e-3F),
            "inverse undoes the transform");
        NgioTransform inner;
        inner.translation = { 1.0F, 0.0F, 0.0F };
        Require(Near(transform.Compose(inner).Apply(point), transform.Apply(inner.Apply(point)), 1e-3F),
            "compose applies the inner transform first");
    }

    NgioModelCollision OneTriangle()
    {
        NgioModelCollision model;
        model.points = { { -50, -50, 0 }, { 50, -50, 0 }, { 0, 50, 0 } };
        NgioConvexPiece piece;
        piece.firstPoint = 0;
        piece.pointCount = 3;
        piece.layer = 1;
        piece.radius = 0.0F;
        piece.bounds.minimum = { -50, -50, 0 };
        piece.bounds.maximum = { 50, 50, 0 };
        model.pieces.push_back(piece);
        return model;
    }

    void CapsuleQueries()
    {
        NgioCollisionWorld world;
        const auto model = world.AddModel(OneTriangle());
        NgioInstance instance;
        instance.model = model;
        instance.toWorld.translation = { 1000.0F, 1000.0F, 500.0F };
        world.AddInstance(0, instance);
        const auto any = [](const auto&) { return true; };
        constexpr std::uint64_t staticLayer = 1ull << 1u;
        // Capsule z-5..z+150 standing on the triangle.
        Require(world.QueryCapsule(0, { 1000, 1000, 495 }, { 1000, 1000, 650 }, 6.0F, staticLayer, any, any).has_value(),
            "a capsule through the triangle hits");
        // Clear above it by more than the radius.
        Require(!world.QueryCapsule(0, { 1000, 1000, 510 }, { 1000, 1000, 665 }, 6.0F, staticLayer, any, any).has_value(),
            "a capsule 10 units above misses with radius 6");
        Require(world.QueryCapsule(0, { 1000, 1000, 510 }, { 1000, 1000, 665 }, 10.5F, staticLayer, any, any).has_value(),
            "the same capsule hits with radius 10.5");
        // The layer mask applies.
        Require(!world.QueryCapsule(0, { 1000, 1000, 495 }, { 1000, 1000, 650 }, 6.0F, 1ull << 13u, any, any).has_value(),
            "a layer outside the mask is ignored");
        // Other worldspaces do not see it.
        Require(!world.QueryCapsule(1, { 1000, 1000, 495 }, { 1000, 1000, 650 }, 6.0F, staticLayer, any, any).has_value(),
            "instances belong to one worldspace");
    }

    void LargeTrianglePierce()
    {
        // Skyrim.esm 0C5048 (Tamriel -9,4), collision triangle 60, about
        // 1,200 units across. The capsule axis crosses its face, but float
        // error puts the computed crossing point ~0.002 off the plane: an
        // absolute tolerance on that point reported 17.17 for some of these
        // axes, depending on the last bit of sin/cos.
        const Vec3 a{ 769.025696F, 3.28712606F, -96.7117081F };
        const Vec3 b{ -441.4729F, 14.9056644F, 26.2629128F };
        const Vec3 c{ -428.384552F, -57.7452431F, 12.7545967F };
        NgioTransform toWorld;
        toWorld.rotation = { {
            { -0.872503579F, 0.393423527F, 0.289750576F },
            { -0.370385885F, -0.919316471F, 0.132934079F },
            { 0.318671912F, 0.00866592675F, 0.947825491F },
        } };
        toWorld.translation = { -34952.3203F, 17178.7637F, -6312.0752F };
        const auto toModel = toWorld.Inverse();
        int missed = 0;
        for (int i = -50; i <= 50; ++i) {
            const float x = -35072.0F + static_cast<float>(i) * 0.01F;
            const auto p0 = toModel.Apply({ x, 17136.0F, -6422.0F });
            const auto p1 = toModel.Apply({ x, 17136.0F, -6267.0F });
            missed += NgioSegmentTriangleDistanceSquared(p0, p1, a, b, c) != 0.0F;
        }
        Require(missed == 0, "an axis through a large triangle's face touches it");
    }

    void CapsuleRadiusFromBounds()
    {
        // NGIO 0173e22 src/RaycastHelper.cpp:321-339 with the default 0.3f.
        GrassObjectBounds bounds;
        bounds.minimum = { -50, -40, 0 };
        bounds.maximum = { 49, 40, 30 };
        Require(Near(NgioCapsuleRadiusForBounds(bounds), 7.425F), "width 99 gives 7.425");
        bounds.minimum = { -20, -71, 0 };
        bounds.maximum = { 20, 71, 30 };
        Require(Near(NgioCapsuleRadiusForBounds(bounds), 10.65F), "the wider Y side decides");
        bounds.minimum[0] = 0;
        Require(Near(NgioCapsuleRadiusForBounds(bounds), 6.0F), "a zero X bound gives 20 x 0.3");
        Require(Near(NgioCapsuleRadiusForBounds(std::nullopt), 6.0F), "no bounds gives 20 x 0.3");

        // The query records the first candidate's radius, also in a world
        // with no collision objects.
        NgioCollisionWorld world;
        const NgioWorldSceneQuery query(world, std::nullopt, {}, {});
        GrassSceneCandidate first;
        first.objectBounds = GrassObjectBounds{ { -50, -40, 0 }, { 49, 40, 30 } };
        GrassSceneCandidate second;
        Require(!query.FirstCandidateRadius(), "no radius before a check");
        (void)query.Evaluate(first);
        (void)query.Evaluate(second);
        Require(query.FirstCandidateRadius() && Near(*query.FirstCandidateRadius(), 7.425F),
            "the first candidate's radius is kept");
    }

    void OversizeInstances()
    {
        NgioCollisionWorld world;
        auto huge = OneTriangle();
        for (auto& point : huge.points) {
            point[0] *= 2000.0F;
            point[1] *= 2000.0F;
        }
        huge.pieces[0].bounds.minimum = { -100000, -100000, 0 };
        huge.pieces[0].bounds.maximum = { 100000, 100000, 0 };
        NgioInstance instance;
        instance.model = world.AddModel(std::move(huge));
        world.AddInstance(0, instance);
        const auto any = [](const auto&) { return true; };
        Require(world.QueryCapsule(0, { 30000, 10000, -5 }, { 30000, 10000, 150 }, 6.0F, 1ull << 1u, any, any).has_value(),
            "an instance wider than the grid is still found");
    }
}

namespace
{
    void RayPieces()
    {
        // Two-sided triangle at z = 10, hit from below and above.
        const std::vector<Vec3> tri{ Vec3{ -10, -10, 10 }, Vec3{ 10, -10, 10 }, Vec3{ 0, 10, 10 } };
        auto up = NgioRayPiece({ 0, 0, 0 }, { 0, 0, 100 }, tri, 0.0F);
        Require(up && Near(up->fraction, 0.1F) && Near(up->normal, { 0, 0, -1 }), "triangle from below");
        auto down = NgioRayPiece({ 0, 0, 100 }, { 0, 0, 0 }, tri, 0.0F);
        Require(down && Near(down->fraction, 0.9F) && Near(down->normal, { 0, 0, 1 }), "triangle from above");
        Require(!NgioRayPiece({ 20, 0, 0 }, { 20, 0, 100 }, tri, 0.0F), "triangle missed");
        Require(!NgioRayPiece({ 0, 0, 0 }, { 0, 0, 5 }, tri, 0.0F), "triangle beyond the ray");
        // Box hull from z = 20 to 30.
        std::vector<Vec3> box;
        for (int i = 0; i < 8; ++i) {
            box.push_back({ i & 1 ? 5.0F : -5.0F, i & 2 ? 5.0F : -5.0F, i & 4 ? 30.0F : 20.0F });
        }
        auto hull = NgioRayPiece({ 1, 2, 0 }, { 1, 2, 100 }, box, 0.0F);
        Require(hull && Near(hull->fraction, 0.2F, 1e-4F) && Near(hull->normal, { 0, 0, -1 }, 1e-3F),
            "box from below");
        auto grown = NgioRayPiece({ 1, 2, 0 }, { 1, 2, 100 }, box, 2.0F);
        Require(grown && Near(grown->fraction, 0.18F, 1e-4F), "box with radius");
        auto side = NgioRayPiece({ -50, 0, 25 }, { 50, 0, 25 }, box, 0.0F);
        Require(side && Near(side->fraction, 0.45F, 1e-4F) && Near(side->normal, { -1, 0, 0 }, 1e-3F),
            "box from the side");
        Require(!NgioRayPiece({ 0, 0, 25 }, { 0, 0, 100 }, box, 0.0F), "a ray starting inside reports nothing");
        // Sphere: one point with a radius.
        const std::vector<Vec3> sphere{ Vec3{ 0, 0, 50 } };
        auto ball = NgioRayPiece({ 3, 0, 0 }, { 3, 0, 100 }, sphere, 5.0F);
        Require(ball && Near(ball->fraction, 0.46F, 1e-4F) && Near(ball->normal, { 0.6F, 0, -0.8F }, 1e-3F),
            "sphere");
        Require(!NgioRayPiece({ 6, 0, 0 }, { 6, 0, 100 }, sphere, 5.0F), "sphere missed");
    }

    void RayWorld()
    {
        NgioCollisionWorld world;
        NgioModelCollision model;
        model.points = { Vec3{ -10, -10, 0 }, Vec3{ 10, -10, 0 }, Vec3{ 0, 10, 0 } };
        model.pieces.push_back({ 0, 3, 1, 0.0F, {} });
        model.pieces[0].bounds = { { -10, -10, 0 }, { 10, 10, 0 } };
        model.order = { 0 };
        model.nodes.push_back({ model.pieces[0].bounds, 0, 1 });
        model.bounds = model.pieces[0].bounds;
        const auto index = world.AddModel(model);
        for (const float height : { 300.0F, 100.0F }) {
            NgioInstance instance;
            instance.model = index;
            instance.toWorld.translation = { 0, 0, height };
            world.AddInstance(7, instance);
        }
        const auto hits = world.CastRay(7, { 0, 0, 0 }, { 0, 0, 600 }, 1ull << 1, [](const auto&) { return true; });
        Require(hits.size() == 2 && hits[0].instance == 0 && Near(hits[0].fraction, 0.5F) &&
                hits[1].instance == 1 && Near(hits[1].fraction, 100.0F / 600.0F),
            "world ray: both instances, in instance order");
        Require(world.CastRay(7, { 0, 0, 0 }, { 0, 0, 600 }, 1ull << 2, [](const auto&) { return true; }).empty(),
            "world ray: layer mask");
    }

    // NearestRay gives CastRay's nearest hit (ties to the lower instance).
    void NearestRayMatchesCastRay()
    {
        NgioCollisionWorld world;
        std::uint32_t seed = 12345u;
        const auto next = [&seed](float lo, float hi) {
            seed = seed * 1664525u + 1013904223u;
            return lo + (hi - lo) * static_cast<float>(seed >> 8) / 16777216.0F;
        };
        const auto model = world.AddModel(OneTriangle());
        for (int i = 0; i < 400; ++i) {
            NgioInstance instance;
            instance.model = model;
            instance.toWorld.translation = { next(-300, 300), next(-300, 300), next(-50, 3000) };
            world.AddInstance(0, instance);
            if (i % 10 == 0) {
                world.AddInstance(0, instance);  // an exact tie
            }
        }
        const auto any = [](const auto&) { return true; };
        int rays = 0, rayHits = 0;
        for (int r = 0; r < 2000; ++r) {
            const std::array<float, 3> from{ next(-300, 300), next(-300, 300), next(-100, 100) };
            const std::array<float, 3> to = r % 2 ?
                std::array<float, 3>{ from[0], from[1], from[2] + 4096.0F } :
                std::array<float, 3>{ from[0] + next(-500, 500), from[1] + next(-500, 500), from[2] + 3000.0F };
            const auto hits = world.CastRay(0, from, to, 1ull << 1u, any);
            const NgioRayHit* expected = nullptr;
            for (const auto& h : hits) {
                if (!expected || h.fraction < expected->fraction) {
                    expected = &h;
                }
            }
            const auto i = static_cast<std::uint32_t>(r) % 400u;
            Require(world.RayHits(world.Instance(i), from, to, 1ull << 1u) ==
                std::any_of(hits.begin(), hits.end(), [&](const auto& h) { return h.instance == i; }),
                "ray against one instance");
            rayHits += expected && world.RayHits(world.Instance(expected->instance), from, to, 1ull << 1u);
            const auto got = world.NearestRay(0, from, to, 1ull << 1u, any);
            Require(got.has_value() == (expected != nullptr), "nearest ray: hit or miss");
            if (got && expected) {
                Require(got->instance == expected->instance && got->piece == expected->piece &&
                    got->fraction == expected->fraction, "nearest ray: same hit");
                ++rays;
            }
        }
        Require(rays > 100 && rayHits == rays, "ray against the instance it hits");
    }

    // --improved (ADR 0125): the grass's own space, then the first surface
    // straight above (up-facing: inside a solid), against every object.
    void ImprovedDecision()
    {
        struct Case
        {
            float z;
            bool facesUp;
            std::array<std::int32_t, 2> cell;
            bool ngioRejects;
            bool improvedRejects;
            const char* what;
        };
        const Case cases[] = {
            { 100.0F, false, { 0, 0 }, true, false, "an underside 100 above leaves room" },
            { 100.0F, true, { 0, 0 }, true, true, "an up-facing surface above is inside a solid" },
            { 20.0F, false, { 0, 0 }, true, true, "an object within the grass's height" },
            { 300.0F, false, { 0, 0 }, false, false, "an underside 300 above" },
            { 1000.0F, true, { 0, 0 }, false, true, "buried 1000 under a solid" },
            { 20.0F, false, { 9, 9 }, false, true, "an object outside NGIO's load window" },
        };
        for (const auto& c : cases) {
            NgioCollisionWorld world;
            auto model = OneTriangle();
            if (!c.facesUp) {
                std::swap(model.points[1], model.points[2]);
            }
            NgioInstance instance;
            instance.model = world.AddModel(std::move(model));
            instance.toWorld.translation = { 0.0F, 0.0F, c.z };
            instance.cell = c.cell;
            world.AddInstance(0, instance);
            GrassSceneCandidate candidate;
            candidate.terrainPosition = { 0.0F, 0.0F, 0.0F };
            candidate.objectBounds = GrassObjectBounds{ { -20, -20, 0 }, { 20, 20, 30 } };
            NgioCapsuleSettings settings;
            settings.loadCentre = std::array<std::int32_t, 2>{ 0, 0 };
            const NgioWorldSceneQuery ngio(world, 0u, settings, {});
            settings.improved = true;
            settings.audit = true;
            const NgioWorldSceneQuery improved(world, 0u, settings, {});
            const auto rejected = [&](const NgioWorldSceneQuery& query) {
                return query.Evaluate(candidate).status == GrassSceneQueryStatus::rejected;
            };
            Require(rejected(ngio) == c.ngioRejects, c.what);
            Require(rejected(improved) == c.improvedRejects, c.what);
        }
    }

    // --improved-audit: the six decisions above, one cause each, and the file.
    void ImprovedAuditReport()
    {
        const auto audit = ImprovedAuditTotal();
        for (const char* cause : { "improved/kept-room-under-object",
                 "improved/removed-by-both/inside-solid", "improved/removed-by-both/own-space",
                 "improved/kept-by-both", "improved/removed-inside-solid",
                 "improved/removed-object-outside-ngio-grid" }) {
            const auto found = audit.counts.find(cause);
            Require(found != audit.counts.end() && found->second == 1u, cause);
        }
        Require(audit.counts.at("improved/checks") == 6u, "every check is counted once");
        ImprovedAudit small;
        small.Add("kept");
        small.AddObject("kept", "a.esm:00000A");
        std::ostringstream out;
        WriteImprovedAudit(out, small, { { { "a.esm", 10u }, "rocks\\r.nif" } });
        Require(out.str() == "{\"counts\":{\"kept\":1},\"objects\":"
            "{\"kept\":[[1,\"a.esm:00000A\",\"rocks\\\\r.nif\"]]}}\n", "the audit file");
    }

    // --improved footprint and trunks: a wall standing beside the grass.
    void ImprovedFootprintAndTrunks()
    {
        const auto wall = [](float x, std::uint8_t layer) {
            NgioModelCollision model;
            model.points = { { x, -50, -10 }, { x, 50, -10 }, { x, 0, 100 } };
            NgioConvexPiece piece;
            piece.firstPoint = 0;
            piece.pointCount = 3;
            piece.layer = layer;
            piece.bounds.minimum = { x, -50, -10 };
            piece.bounds.maximum = { x, 50, 100 };
            model.pieces.push_back(piece);
            return model;
        };
        struct Case
        {
            float x;
            std::uint8_t layer;
            float footprint;
            bool trunks;
            bool ngioRejects;
            bool improvedRejects;
            const char* what;
        };
        // Grass 120 wide: a quarter of it is radius 15; NGIO's radius is 6.
        const Case cases[] = {
            { 10.0F, 1, 0.25F, true, false, true, "a wall 10 away clips a quarter of the width" },
            { 10.0F, 1, 0.0F, true, false, false, "footprint 0 checks NGIO's radius only" },
            { 20.0F, 1, 0.25F, true, false, false, "a wall 20 away is outside a quarter" },
            { 4.0F, 9, 0.25F, true, false, true, "a trunk within NGIO's radius" },
            { 4.0F, 9, 0.25F, false, false, false, "trunks left out" },
            { 10.0F, 9, 0.25F, true, false, false, "trunks use NGIO's radius, not the footprint" },
        };
        for (const auto& c : cases) {
            NgioCollisionWorld world;
            NgioInstance instance;
            instance.model = world.AddModel(wall(c.x, c.layer));
            world.AddInstance(0, instance);
            GrassSceneCandidate candidate;
            candidate.terrainPosition = { 0.0F, 0.0F, 0.0F };
            candidate.objectBounds = GrassObjectBounds{ { -60, -60, 0 }, { 60, 60, 40 } };
            NgioCapsuleSettings settings;
            settings.loadCentre = std::array<std::int32_t, 2>{ 0, 0 };
            const NgioWorldSceneQuery ngio(world, 0u, settings, {});
            settings.improved = true;
            settings.improvedFootprint = c.footprint;
            settings.improvedTrunks = c.trunks;
            const NgioWorldSceneQuery improved(world, 0u, settings, {});
            const auto rejected = [&](const NgioWorldSceneQuery& query) {
                return query.Evaluate(candidate).status == GrassSceneQueryStatus::rejected;
            };
            Require(rejected(ngio) == c.ngioRejects, c.what);
            Require(rejected(improved) == c.improvedRejects, c.what);
        }
        // A rock buried 12 under the ground: the wide capsule stays above
        // z - depth, so it is not touched.
        NgioCollisionWorld world;
        NgioInstance instance;
        instance.model = world.AddModel(OneTriangle());
        instance.toWorld.translation = { 0.0F, 0.0F, -12.0F };
        world.AddInstance(0, instance);
        GrassSceneCandidate candidate;
        candidate.terrainPosition = { 0.0F, 0.0F, 0.0F };
        candidate.objectBounds = GrassObjectBounds{ { -60, -60, 0 }, { 60, 60, 40 } };
        NgioCapsuleSettings settings;
        settings.improved = true;
        const NgioWorldSceneQuery improved(world, 0u, settings, {});
        Require(improved.Evaluate(candidate).status != GrassSceneQueryStatus::rejected,
            "a rock buried under the ground does not clip the footprint");
    }

    // Equal-fraction hits inside one model go to the lowest piece, whatever
    // order the model's tree visits them in (std::nth_element orders equal
    // keys differently between standard libraries).
    void RayTiesGoToLowestPiece()
    {
        // 64 copies of a flat pair sharing the edge x = 0 at z = 10: the
        // first triangle of each pair faces down, the second up.
        NgioModelCollision model;
        for (std::uint32_t copy = 0; copy < 64; ++copy) {
            const auto base = static_cast<std::uint32_t>(model.points.size());
            model.points.push_back({ 0, -50, 10 });
            model.points.push_back({ 0, 50, 10 });
            model.points.push_back({ -50, 0, 10 });
            model.points.push_back({ 50, 0, 10 });
            const std::array<std::array<std::uint32_t, 3>, 2> triangles{ {
                { base, base + 1u, base + 2u },
                { base, base + 3u, base + 1u },
            } };
            for (const auto& t : triangles) {
                NgioConvexPiece piece;
                piece.firstPoint = static_cast<std::uint32_t>(model.points.size());
                piece.pointCount = 3;
                piece.layer = 1;
                for (const auto index : t) {
                    model.points.push_back(model.points[index]);
                }
                piece.bounds.minimum = { -50, -50, 10 };
                piece.bounds.maximum = { 50, 50, 10 };
                model.pieces.push_back(piece);
            }
        }
        NgioCollisionWorld world;
        NgioInstance instance;
        instance.model = world.AddModel(std::move(model));
        world.AddInstance(0, instance);
        const auto any = [](const auto&) { return true; };
        const auto hit = world.NearestRay(0, { 0, 0, 0 }, { 0, 0, 100 }, 1ull << 1u, any);
        Require(hit && hit->piece == 0u, "a ray through a shared edge reports the lowest piece");
    }

    // --improved visual meshes: layer 62 (closed) counts for contact and
    // inside; layer 61 (open sheets) for contact only; NGIO sees neither.
    void ImprovedVisualLayers()
    {
        struct Case
        {
            float z;
            std::uint8_t layer;
            bool improvedRejects;
            const char* what;
        };
        const Case cases[] = {
            { 20.0F, kNgioVisualLayer, true, "a closed visual mesh within the grass's height" },
            { 20.0F, kNgioVisualOpenLayer, true, "an open visual sheet within the grass's height" },
            { 1000.0F, kNgioVisualLayer, true, "buried under a closed visual mesh" },
            { 1000.0F, kNgioVisualOpenLayer, false, "an open visual sheet far above is not inside" },
        };
        for (const auto& c : cases) {
            NgioCollisionWorld world;
            auto model = OneTriangle();
            model.pieces.front().layer = c.layer;
            NgioInstance instance;
            instance.model = world.AddModel(std::move(model));
            instance.toWorld.translation = { 0.0F, 0.0F, c.z };
            world.AddInstance(0, instance);
            GrassSceneCandidate candidate;
            candidate.terrainPosition = { 0.0F, 0.0F, 0.0F };
            candidate.objectBounds = GrassObjectBounds{ { -20, -20, 0 }, { 20, 20, 30 } };
            NgioCapsuleSettings settings;
            settings.loadCentre = std::array<std::int32_t, 2>{ 0, 0 };
            const NgioWorldSceneQuery ngio(world, 0u, settings, {});
            settings.improved = true;
            const NgioWorldSceneQuery improved(world, 0u, settings, {});
            Require(ngio.Evaluate(candidate).status != GrassSceneQueryStatus::rejected, c.what);
            Require((improved.Evaluate(candidate).status == GrassSceneQueryStatus::rejected) ==
                c.improvedRejects, c.what);
        }
    }
}

int main()
{
    try {
        SegmentTriangleDistance();
        SegmentHullDistance();
        FlatHullWithRepeatedPoints();
        TransformsAndRotation();
        CapsuleQueries();
        NearestRayMatchesCastRay();
        OversizeInstances();
        CapsuleRadiusFromBounds();
        LargeTrianglePierce();
        RayPieces();
        RayWorld();
        ImprovedDecision();
        ImprovedAuditReport();
        ImprovedFootprintAndTrunks();
        ImprovedVisualLayers();
        RayTiesGoToLowestPiece();
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    std::cout << "NgioCollisionWorld tests passed\n";
    return 0;
}
