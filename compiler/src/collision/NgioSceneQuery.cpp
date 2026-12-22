// One cell's grass checks as NGIO makes them, in its order.
#include "NgioGeometry.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ogc
{
    float NgioCapsuleRadiusForBounds(
        const std::optional<GrassObjectBounds>& bounds,
        double widthMultiplier) noexcept
    {
        float radius = 20.0F;
        if (bounds && bounds->maximum[0] != 0 && bounds->minimum[0] != 0) {
            const float widthX = std::abs(static_cast<float>(
                bounds->maximum[0] - bounds->minimum[0]) * 0.5F);
            const float widthY = std::abs(static_cast<float>(
                bounds->maximum[1] - bounds->minimum[1]) * 0.5F);
            radius = std::max(widthX, widthY) * 0.5F;
        }
        return static_cast<float>(radius * widthMultiplier);
    }

    float NgioCheckRadius(
        const NgioCapsuleSettings& settings,
        const std::optional<GrassObjectBounds>& bounds) noexcept
    {
        if (settings.fixedWidth > 0.0) {
            return static_cast<float>(settings.fixedWidth * 0.5F);
        }
        return NgioCapsuleRadiusForBounds(bounds, settings.widthMultiplier);
    }

    // Havok phantom overlap list: bodies whose boxes overlap box, in the
    // order hkp3AxisSweep added them (see the grass-cliffs experiment).
    void NgioWorldSceneQuery::UpdatePhantom(std::vector<std::uint32_t>& list,
        std::optional<CollisionAabb>& previous, const CollisionAabb& box) const
    {
        std::vector<std::uint32_t> now;
        world_.InstancesInBox(*worldspace_, box, now);
        // Loaded cells only (ignore lists still sit in the broadphase).
        std::erase_if(now, [&](std::uint32_t index) {
            return !Loaded(world_.Instance(index));
        });
        for (std::size_t i = list.size(); i-- > 0;) {
            if (!std::binary_search(now.begin(), now.end(), list[i])) {
                list[i] = list.back();
                list.pop_back();
            }
        }
        std::vector<std::uint32_t> added;
        for (const auto index : now) {
            if (std::find(list.begin(), list.end(), index) == list.end()) {
                added.push_back(index);
            }
        }
        if (previous) {
            // hkp3AxisSweep: axes updated x, y, z; a pair appears on the
            // axis that completes the overlap, in the order the moving
            // box's edge passes the other box's edge.
            const auto old = *previous;
            struct Key { int axis; float edge; };
            const auto keyOf = [&](std::uint32_t i) -> Key {
                const auto& bb = world_.Instance(i).worldBounds;
                for (int k = 0; k < 3; ++k) {
                    bool before = true;
                    for (int axis = 0; axis < 3 && before; ++axis) {
                        const auto& use = axis < k ? box : old;
                        before = bb.minimum[axis] <= use.maximum[axis] && bb.maximum[axis] >= use.minimum[axis];
                    }
                    bool after = true;
                    for (int axis = 0; axis < 3 && after; ++axis) {
                        const auto& use = axis <= k ? box : old;
                        after = bb.minimum[axis] <= use.maximum[axis] && bb.maximum[axis] >= use.minimum[axis];
                    }
                    if (!before && after) {
                        const bool up = box.minimum[k] > old.minimum[k];
                        return { k, up ? bb.minimum[k] : -bb.maximum[k] };
                    }
                }
                return { 3, static_cast<float>(i) };
            };
            std::stable_sort(added.begin(), added.end(), [&](std::uint32_t l, std::uint32_t r) {
                const auto a = keyOf(l);
                const auto b = keyOf(r);
                return a.axis != b.axis ? a.axis < b.axis : a.edge < b.edge;
            });
        }
        list.insert(list.end(), added.begin(), added.end());
        previous = box;
    }

    NgioWorldSceneQuery::~NgioWorldSceneQuery()
    {
        if (settings_.audit && !audit_.counts.empty()) {
            CollectImprovedAudit(audit_);
        }
    }

    bool NgioWorldSceneQuery::Ignored(const NgioInstance& instance) const
    {
        return settings_.ignoredInstances && !settings_.ignoredInstances->empty() &&
            (*settings_.ignoredInstances)[world_.InstanceIndex(instance)];
    }

    bool NgioWorldSceneQuery::Loaded(const NgioInstance& instance) const
    {
        if (!settings_.loadCentre || instance.persistent) {
            return true;
        }
        const auto& centre = *settings_.loadCentre;
        const auto ring = std::max(std::abs(instance.cell[0] - centre[0]),
            std::abs(instance.cell[1] - centre[1]));
        return ring <= settings_.gridHalf ||
            (instance.large && ring <= settings_.largeHalf);
    }

    GrassSceneQueryResult NgioWorldSceneQuery::Evaluate(
        const GrassSceneCandidate& candidate) const
    {
        GrassSceneQueryResult result;
        // Ignored grass returns before the phantom cast, so it neither
        // checks nor sizes the capsule.
        if (settings_.ignoredGrass &&
            settings_.ignoredGrass->contains(candidate.runtimeGrassFormId)) {
            if (settings_.audit) {
                audit_.Add("ignored-grass");
            }
            return result;
        }
        if (!firstRadius_) {
            firstRadius_ = NgioCheckRadius(settings_, candidate.objectBounds);
        }
        if (!worldspace_) {
            if (settings_.audit) {
                audit_.Add("no-scene-worldspace");
            }
            return result;
        }
        ++checks_;
        const auto& p = candidate.terrainPosition;
        const auto any = [](const auto&) { return true; };
        if (settings_.improved) {
            return EvaluateImproved(candidate);
        }
        const auto present = [this](const NgioInstance& i) { return !Ignored(i) && Loaded(i); };
        const auto capsule = [&](auto&& filter) {
            return world_.QueryCapsule(
                *worldspace_,
                { p[0], p[1], p[2] - settings_.depth },
                { p[0], p[1], p[2] + settings_.height },
                settings_.radius,
                settings_.layerMask,
                any,
                filter);
        };
        std::optional<NgioCapsuleHit> hit;
        const bool cliffs = settings_.cliffs && settings_.cliffInstances &&
            !settings_.cliffInstances->empty();
        if (!cliffs) {
            hit = capsule(present);
        } else {
            const auto isCliff = [this](const NgioInstance& instance) {
                return (*settings_.cliffInstances)[world_.InstanceIndex(instance)] != 0;
            };
            const auto object = capsule([&](const NgioInstance& i) { return present(i) && !isCliff(i); });
            const auto cliff = capsule([&](const NgioInstance& i) { return present(i) && isCliff(i); });
            // The phantom's collector keeps only the first body it meets.
            // NGIO's phantom holds the bodies near the capsule in the order
            // their boxes began to overlap its own (grown by 14 units), and
            // is walked newest first.
            constexpr float kPhantomMargin = 14.0F;
            bool hitCliff = cliff && !object;
            CollisionAabb box;
            const std::array<float, 3> a{ p[0], p[1], p[2] - settings_.depth };
            const std::array<float, 3> b{ p[0], p[1], p[2] + settings_.height };
            for (std::size_t axis = 0; axis < 3; ++axis) {
                box.minimum[axis] = std::min(a[axis], b[axis]) - settings_.radius - kPhantomMargin;
                box.maximum[axis] = std::max(a[axis], b[axis]) + settings_.radius + kPhantomMargin;
            }
            UpdatePhantom(phantomList_, phantomBox_, box);
            if (cliff && object) {
                for (auto it = phantomList_.rbegin(); it != phantomList_.rend(); ++it) {
                    const auto index = *it;
                    if (index == cliff->instance || index == object->instance) {
                        hitCliff = index == cliff->instance;
                        break;
                    }
                    // Another overlapping body that the capsule really touches comes first.
                    const auto touched = capsule([&](const NgioInstance& i) {
                        return world_.InstanceIndex(i) == index && present(i);
                    });
                    if (touched) {
                        hitCliff = isCliff(world_.Instance(index));
                        break;
                    }
                }
            }
            hit = object ? object : cliff;
            if (hitCliff) {
                bool fitsToSlope = false;
                const auto relocation = CreateGrassCliff(candidate, fitsToSlope);
                result.forceFitToSlope = fitsToSlope;
                if (relocation) {
                    ++relocations_;
                    hit.reset();
                    result.status = GrassSceneQueryStatus::relocated;
                    result.relocatedHeight = relocation->first;
                    result.relocatedNormal = relocation->second;
                } else {
                    // falseCliff: CanPlaceGrass again with cliff hits ignored.
                    ++checks_;
                    hit = object;
                }
            }
        }
        if (hit) {
            ++rejections_;
            result.status = GrassSceneQueryStatus::rejected;
        }
        return result;
    }
}
