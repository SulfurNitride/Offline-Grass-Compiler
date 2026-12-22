// Improved object avoidance (--improved, ADR 0125) and its audit.
#include "NgioGeometry.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ogc
{
    std::optional<std::uint32_t> NgioWorldSceneQuery::SolidAbove(
        const std::array<float, 3>& p) const
    {
        constexpr float kUp = 4096.0F;
        const auto every = [this](const NgioInstance& i) { return !Ignored(i); };
        // Nearest hit, ties to the lower instance.
        const auto nearest = world_.NearestRay(*worldspace_, p, { p[0], p[1], p[2] + kUp },
            settings_.layerMask | (1ull << kNgioVisualLayer), every);
        if (!nearest) {
            return std::nullopt;
        }
        const auto& instance = world_.Instance(nearest->instance);
        const auto& model = world_.Model(instance.model);
        const auto& piece = model.pieces[nearest->piece];
        if (piece.pointCount != 3) {
            return std::nullopt;  // a convex piece hit from outside
        }
        const auto v0 = instance.toWorld.Apply(model.points[piece.firstPoint]);
        const auto v1 = instance.toWorld.Apply(model.points[piece.firstPoint + 1]);
        const auto v2 = instance.toWorld.Apply(model.points[piece.firstPoint + 2]);
        const float up = (v1[0] - v0[0]) * (v2[1] - v0[1]) - (v1[1] - v0[1]) * (v2[0] - v0[0]);
        if (up > 0.0F) {
            return nearest->instance;
        }
        return std::nullopt;
    }

    // --improved (ADR 0125). Deterministic: QueryCapsule returns the lowest
    // instance index that touches, CastRay sorts by instance.
    GrassSceneQueryResult NgioWorldSceneQuery::EvaluateImproved(
        const GrassSceneCandidate& candidate) const
    {
        GrassSceneQueryResult result;
        const auto& p = candidate.terrainPosition;
        float height = 1.0F;
        float footprint = settings_.radius;
        if (const auto& b = candidate.objectBounds) {
            height = std::max(1.0F, static_cast<float>(b->maximum[2]));
            const float spanX = std::abs(static_cast<float>(b->maximum[0]) - b->minimum[0]);
            const float spanY = std::abs(static_cast<float>(b->maximum[1]) - b->minimum[1]);
            // A capsule of radius r is 2r across: a share f of the width is
            // radius f * width / 2.
            footprint = std::max(footprint,
                0.5F * settings_.improvedFootprint * std::max(spanX, spanY));
        }
        const auto any = [](const auto&) { return true; };
        const auto every = [this](const NgioInstance& i) { return !Ignored(i); };
        const std::array<float, 3> low{ p[0], p[1], p[2] - settings_.depth };
        const std::array<float, 3> top{ p[0], p[1], p[2] + height };
        constexpr std::uint64_t kTrunks = 1ull << 9u;  // SKYRIMCOLLISIONLAYER L_TREES
        // Visual meshes of objects without collision (#7) count as objects.
        const std::uint64_t mask = settings_.layerMask | (1ull << kNgioVisualLayer) |
            (1ull << kNgioVisualOpenLayer);
        // In order, first hit decides: own space at NGIO's radius, then the
        // footprint, then trunks, then a solid above.
        const auto own = world_.QueryCapsule(*worldspace_, low, top,
            settings_.radius, mask, any, every);
        std::optional<NgioCapsuleHit> foot;
        if (!own && footprint > settings_.radius) {
            // The wide capsule stays inside the grass's own span, z - depth
            // to its top: its round ends would otherwise reach a radius
            // below the ground and hit rocks buried under the terrain.
            float lo = p[2] - settings_.depth + footprint;
            float hi = p[2] + height - footprint;
            if (hi < lo) {
                lo = hi = 0.5F * (p[2] - settings_.depth + p[2] + height);
            }
            foot = world_.QueryCapsule(*worldspace_, { p[0], p[1], lo }, { p[0], p[1], hi },
                footprint, mask, any, every);
        }
        std::optional<NgioCapsuleHit> trunk;
        if (!own && !foot && settings_.improvedTrunks && !(settings_.layerMask & kTrunks)) {
            trunk = world_.QueryCapsule(*worldspace_, low, top,
                settings_.radius, kTrunks, any, every);
        }
        std::optional<std::uint32_t> solid;
        if (!own && !foot && !trunk) {
            solid = SolidAbove(p);
        }
        const bool reject = own || foot || trunk || solid;
        if (reject) {
            ++rejections_;
            result.status = GrassSceneQueryStatus::rejected;
        }
        if (settings_.audit) {
            AuditImproved(candidate, own, foot, trunk, solid);
        }
        return result;
    }

    // --improved-audit: the change against Match NGIO's decision.
    void NgioWorldSceneQuery::AuditImproved(const GrassSceneCandidate& candidate,
        const std::optional<NgioCapsuleHit>& own, const std::optional<NgioCapsuleHit>& foot,
        const std::optional<NgioCapsuleHit>& trunk, const std::optional<std::uint32_t>& solid) const
    {
        const auto& p = candidate.terrainPosition;
        const auto any = [](const auto&) { return true; };
        const auto present = [this](const NgioInstance& i) { return !Ignored(i) && Loaded(i); };
        const auto ngio = world_.QueryCapsule(*worldspace_,
            { p[0], p[1], p[2] - settings_.depth }, { p[0], p[1], p[2] + settings_.height },
            settings_.radius, settings_.layerMask, any, present);
        const auto addObject = [&](std::string_view cause, std::uint32_t index) {
            const auto& instance = world_.Instance(index);
            char id[16];
            std::snprintf(id, sizeof id, ":%06X", instance.baseLocalId);
            audit_.Add(cause);
            audit_.AddObject(cause, instance.basePlugin + id);
        };
        const auto isVisual = [&](std::uint32_t index) {
            const auto& model = world_.Model(world_.Instance(index).model);
            return !model.pieces.empty() && (model.pieces.front().layer == kNgioVisualLayer ||
                model.pieces.front().layer == kNgioVisualOpenLayer);
        };
        audit_.Add("improved/checks");
        if (ngio) {
            if (own || foot || trunk || solid) {
                audit_.Add(solid ? "improved/removed-by-both/inside-solid" :
                    trunk ? "improved/removed-by-both/trunk" :
                    foot ? "improved/removed-by-both/footprint" :
                    "improved/removed-by-both/own-space");
            } else {
                addObject("improved/kept-room-under-object", ngio->instance);
            }
            return;
        }
        // A removal NGIO would not make, decided by a visual mesh, is counted
        // here as well as under its own cause below.
        const auto decider = own ? std::optional(own->instance) :
            foot ? std::optional(foot->instance) : solid;
        if (decider && isVisual(*decider)) {
            addObject("improved/removed-visual-mesh", *decider);
            audit_.Add(own ? "improved/removed-visual-mesh/own-space" :
                foot ? "improved/removed-visual-mesh/footprint" :
                "improved/removed-visual-mesh/inside");
        }
        if (own) {
            addObject("improved/removed-object-outside-ngio-grid", own->instance);
        } else if (foot) {
            addObject("improved/removed-footprint-clip", foot->instance);
        } else if (trunk) {
            addObject("improved/removed-trunk", trunk->instance);
        } else if (solid) {
            addObject("improved/removed-inside-solid", *solid);
        } else {
            audit_.Add("improved/kept-by-both");
        }
    }
}
