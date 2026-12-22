// The scene: models, their instances in a grid, and the capsule check.
#include "NgioGeometry.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <span>

namespace ogc
{
    void BuildBvh(NgioModelCollision& model)
    {
        model.order.resize(model.pieces.size());
        std::iota(model.order.begin(), model.order.end(), 0u);
        model.nodes.clear();
        model.bounds = EmptyBox();
        for (const auto& piece : model.pieces) {
            Merge(model.bounds, piece.bounds);
        }
        if (model.pieces.empty()) {
            return;
        }
        struct Task
        {
            std::uint32_t node;
            std::uint32_t first;
            std::uint32_t count;
        };
        model.nodes.push_back({});
        std::vector<Task> stack{ { 0u, 0u, static_cast<std::uint32_t>(model.pieces.size()) } };
        while (!stack.empty()) {
            const auto task = stack.back();
            stack.pop_back();
            auto box = EmptyBox();
            auto centres = EmptyBox();
            for (std::uint32_t i = task.first; i < task.first + task.count; ++i) {
                const auto& bounds = model.pieces[model.order[i]].bounds;
                Merge(box, bounds);
                Vec3 centre{};
                for (std::size_t axis = 0; axis < 3; ++axis) {
                    centre[axis] = 0.5F * (bounds.minimum[axis] + bounds.maximum[axis]);
                }
                Grow(centres, centre, 0.0F);
            }
            model.nodes[task.node].bounds = box;
            if (task.count <= 4) {
                model.nodes[task.node].first = task.first;
                model.nodes[task.node].count = task.count;
                continue;
            }
            std::size_t axis = 0;
            for (std::size_t a = 1; a < 3; ++a) {
                if (centres.maximum[a] - centres.minimum[a] >
                    centres.maximum[axis] - centres.minimum[axis]) {
                    axis = a;
                }
            }
            const auto begin = model.order.begin() + task.first;
            const auto middle = begin + task.count / 2;
            const auto end = begin + task.count;
            std::nth_element(begin, middle, end, [&](std::uint32_t l, std::uint32_t r) {
                const auto& lb = model.pieces[l].bounds;
                const auto& rb = model.pieces[r].bounds;
                return lb.minimum[axis] + lb.maximum[axis] < rb.minimum[axis] + rb.maximum[axis];
            });
            const auto left = static_cast<std::uint32_t>(model.nodes.size());
            model.nodes.push_back({});
            model.nodes.push_back({});
            model.nodes[task.node].first = left;
            model.nodes[task.node].count = 0;
            const auto half = task.count / 2;
            stack.push_back({ left, task.first, half });
            stack.push_back({ left + 1, task.first + half, task.count - half });
        }
    }

    std::uint32_t NgioCollisionWorld::AddModel(NgioModelCollision model)
    {
        if (model.nodes.empty() && !model.pieces.empty()) {
            BuildBvh(model);
        }
        models_.push_back(std::move(model));
        return static_cast<std::uint32_t>(models_.size() - 1);
    }

    std::uint64_t NgioCollisionWorld::GridKey(
        std::uint32_t worldspace, std::int32_t x, std::int32_t y) noexcept
    {
        return (static_cast<std::uint64_t>(worldspace & 0xFFFFu) << 48u) |
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x + 0x800000) & 0xFFFFFFu) << 24u) |
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(y + 0x800000) & 0xFFFFFFu);
    }

    void NgioCollisionWorld::AddInstance(std::uint32_t worldspace, NgioInstance instance)
    {
        const auto& model = models_[instance.model];
        instance.worldBounds = EmptyBox();
        for (int corner = 0; corner < 8; ++corner) {
            const Vec3 point{
                corner & 1 ? model.bounds.maximum[0] : model.bounds.minimum[0],
                corner & 2 ? model.bounds.maximum[1] : model.bounds.minimum[1],
                corner & 4 ? model.bounds.maximum[2] : model.bounds.minimum[2],
            };
            Grow(instance.worldBounds, instance.toWorld.Apply(point), 0.0F);
        }
        instance.toModel = instance.toWorld.Inverse();
        const auto index = static_cast<std::uint32_t>(instances_.size());
        const auto gx0 = static_cast<std::int32_t>(std::floor(instance.worldBounds.minimum[0] / kGridSize));
        const auto gx1 = static_cast<std::int32_t>(std::floor(instance.worldBounds.maximum[0] / kGridSize));
        const auto gy0 = static_cast<std::int32_t>(std::floor(instance.worldBounds.minimum[1] / kGridSize));
        const auto gy1 = static_cast<std::int32_t>(std::floor(instance.worldBounds.maximum[1] / kGridSize));
        instances_.push_back(std::move(instance));
        if (gx1 - gx0 > 64 || gy1 - gy0 > 64) {
            grid_[GridKey(worldspace, kOversizeCell, kOversizeCell)].push_back(index);
            return;
        }
        for (auto gx = gx0; gx <= gx1; ++gx) {
            for (auto gy = gy0; gy <= gy1; ++gy) {
                grid_[GridKey(worldspace, gx, gy)].push_back(index);
            }
        }
    }

    bool NgioCollisionWorld::InstanceHits(
        const NgioInstance& instance,
        const std::array<float, 3>& worldP0,
        const std::array<float, 3>& worldP1,
        float worldRadius,
        std::uint64_t layerMask,
        std::uint32_t& hitPiece) const
    {
        const auto& model = models_[instance.model];
        if (model.nodes.empty()) {
            return false;
        }
        const auto p0 = instance.toModel.Apply(worldP0);
        const auto p1 = instance.toModel.Apply(worldP1);
        const float radius = worldRadius * instance.toModel.scale;
        CollisionAabb box;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            box.minimum[axis] = std::min(p0[axis], p1[axis]) - radius;
            box.maximum[axis] = std::max(p0[axis], p1[axis]) + radius;
        }
        const auto overlaps = [&](const CollisionAabb& other) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                if (other.minimum[axis] > box.maximum[axis] ||
                    other.maximum[axis] < box.minimum[axis]) {
                    return false;
                }
            }
            return true;
        };
        std::uint32_t stack[128];
        int top = 0;
        stack[top++] = 0;
        while (top > 0) {
            const auto& node = model.nodes[stack[--top]];
            if (!overlaps(node.bounds)) {
                continue;
            }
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
                if ((layerMask & (1ull << (piece.layer & 63u))) == 0 || !overlaps(piece.bounds)) {
                    continue;
                }
                const float reach = radius + piece.radius;
                const std::span<const Vec3> points(
                    model.points.data() + piece.firstPoint, piece.pointCount);
                bool hit{};
                if (piece.pointCount == 3) {
                    hit = NgioSegmentTriangleDistanceSquared(
                        p0, p1, points[0], points[1], points[2]) < reach * reach;
                } else if (piece.pointCount == 1) {
                    hit = SegmentSegmentDistanceSquared(p0, p1, points[0], points[0]) < reach * reach;
                } else if (piece.pointCount == 2) {
                    hit = SegmentSegmentDistanceSquared(p0, p1, points[0], points[1]) < reach * reach;
                } else {
                    hit = NgioSegmentHullDistance(p0, p1, points) < reach;
                }
                if (hit) {
                    hitPiece = pieceIndex;
                    return true;
                }
            }
        }
        return false;
    }

    void NgioCollisionWorld::InstancesInBox(std::uint32_t worldspace, const CollisionAabb& box,
        std::vector<std::uint32_t>& out) const
    {
        out.clear();
        const auto gx0 = static_cast<std::int32_t>(std::floor(box.minimum[0] / kGridSize));
        const auto gx1 = static_cast<std::int32_t>(std::floor(box.maximum[0] / kGridSize));
        const auto gy0 = static_cast<std::int32_t>(std::floor(box.minimum[1] / kGridSize));
        const auto gy1 = static_cast<std::int32_t>(std::floor(box.maximum[1] / kGridSize));
        const auto visit = [&](const std::vector<std::uint32_t>& indices) {
            for (const auto index : indices) {
                const auto& b = instances_[index].worldBounds;
                bool overlaps = true;
                for (std::size_t axis = 0; axis < 3 && overlaps; ++axis) {
                    overlaps = b.minimum[axis] <= box.maximum[axis] && b.maximum[axis] >= box.minimum[axis];
                }
                if (overlaps) {
                    out.push_back(index);
                }
            }
        };
        for (auto gx = gx0; gx <= gx1; ++gx) {
            for (auto gy = gy0; gy <= gy1; ++gy) {
                if (const auto found = grid_.find(GridKey(worldspace, gx, gy)); found != grid_.end()) {
                    visit(found->second);
                }
            }
        }
        if (const auto found = grid_.find(GridKey(worldspace, kOversizeCell, kOversizeCell)); found != grid_.end()) {
            visit(found->second);
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
    }
}
