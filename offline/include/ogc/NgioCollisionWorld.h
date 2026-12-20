#pragma once

// Stage 2, Match NGIO: an approximate collision scene for NGIO-NG's capsule
// check (RaycastHelper.cpp at 0173e22). Unlike the fail-closed collision
// preflight (ADR-0015), this scene admits every reference and every shape it
// can decode, in float geometry, and reports what it could not decode. Its
// accuracy is measured per check against engine runs (ADR-0126); it is never
// claimed to be byte-exact.

#include "ogc/AssetProvider.h"
#include "ogc/CollisionGeometry.h"
#include "ogc/GrassSceneQuery.h"
#include "ogc/PluginScanner.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ogc
{
    // 1 / 0.0142875, the scale NGIO uses between game and Havok units.
    inline constexpr float kNgioHavokToGame = 69.99125F;

    // A rigid transform with uniform scale: world = scale * (R * p) + t,
    // with (R * p)_i = sum_j rotation[i][j] * p_j.
    struct NgioTransform
    {
        std::array<std::array<float, 3>, 3> rotation{ {
            { 1.0F, 0.0F, 0.0F },
            { 0.0F, 1.0F, 0.0F },
            { 0.0F, 0.0F, 1.0F },
        } };
        std::array<float, 3> translation{};
        float scale{ 1.0F };

        [[nodiscard]] std::array<float, 3> Apply(
            const std::array<float, 3>& point) const noexcept;
        [[nodiscard]] NgioTransform Compose(
            const NgioTransform& inner) const noexcept;
        [[nodiscard]] NgioTransform Inverse() const noexcept;
    };

    // A convex piece: the hull of its points, grown by radius. Triangles,
    // boxes, hulls, capsules (two points) and spheres (one point).
    struct NgioConvexPiece
    {
        std::uint32_t firstPoint{};
        std::uint16_t pointCount{};
        std::uint8_t layer{};
        float radius{};
        CollisionAabb bounds{};
    };

    struct NgioBvhNode
    {
        CollisionAabb bounds{};
        // Leaf: first/count index `order`. Inner: first is the left child,
        // the right child is first + 1; count is 0.
        std::uint32_t first{};
        std::uint32_t count{};
    };

    struct NgioModelCollision
    {
        std::vector<std::array<float, 3>> points;
        // Research: each point in its shape's own frame, in Havok units, and
        // each piece's shape-to-model rotation (an index into nodeRotations).
        std::vector<std::array<float, 3>> localPoints;
        std::vector<std::uint32_t> pieceNode;
        // 0 other, 1 compressed big triangle, 2 compressed chunk, 3 compressed
        // chunk with a transform, 4 packed strips, 5 tri strips.
        std::vector<std::uint8_t> pieceKind;
        std::vector<std::array<std::array<float, 3>, 3>> nodeRotations;
        std::vector<NgioConvexPiece> pieces;
        std::vector<std::uint32_t> order;
        std::vector<NgioBvhNode> nodes;
        CollisionAabb bounds{};
        std::uint32_t bodies{};
        // Shape or block types that were present but not decoded, by name.
        std::map<std::string, std::uint32_t> unsupported;
        // Empty when the file decoded; otherwise why it did not.
        std::string error;

        [[nodiscard]] bool Empty() const noexcept { return pieces.empty(); }
    };

    // --improved, visual meshes (ADR 0125 #7): for models without usable
    // collision, the triangles of the shapes that look solid, on their own
    // layer so Match NGIO's layer mask never sees them.
    inline constexpr std::uint8_t kNgioVisualLayer = 62;
    // Visual meshes that are not closed and wound outward (planes, city LOD
    // sheets): they count where grass touches them, never as "inside".
    inline constexpr std::uint8_t kNgioVisualOpenLayer = 61;

    // One shape of a NIF as the visual decoder read it (research report and
    // the nifly cross-check).
    struct NgioVisualShape
    {
        std::uint32_t block{};
        std::string type;
        std::string shader;  // shader property block type, "-" if none
        std::uint32_t shaderType{};
        std::uint32_t flags1{};
        std::uint32_t flags2{};
        bool hasAlpha{};
        std::uint16_t alphaFlags{};
        std::uint8_t alphaThreshold{};
        std::uint32_t vertices{};
        std::uint32_t triangles{};
        std::array<float, 3> minimum{};
        std::array<float, 3> maximum{};
        // Empty when the shape is solid; otherwise why it is left out.
        std::string skipped;
    };

    struct NgioVisualExtract
    {
        // Solid shapes' triangles, root frame: layer kNgioVisualLayer when
        // closed, else kNgioVisualOpenLayer.
        NgioModelCollision model;
        std::vector<NgioVisualShape> shapes;
        // Share of distinct edges (positions rounded to 0.1 unit) used by
        // exactly two triangles, and signed volume (positive: wound outward).
        double pairedEdges{};
        double volume{};
        // pairedEdges >= kNgioVisualClosedEdges and volume > 0.
        bool closed{};
    };
    inline constexpr double kNgioVisualClosedEdges = 0.95;

    [[nodiscard]] NgioVisualExtract ExtractNgioVisualSolids(
        std::span<const std::byte> nifBytes);

    struct NgioModelExtractOptions
    {
        // Research switches for conventions that are not yet confirmed.
        bool transposeNodeRotation{};
    };

    [[nodiscard]] NgioModelCollision ExtractNgioModelCollision(
        std::span<const std::byte> nifBytes,
        const NgioModelExtractOptions& options = {});

    // Reference angles (radians) to the 3D root rotation. Inference:
    // CommonLib NiMatrix3::SetEulerAnglesXYZ. `transpose` is a research
    // switch.
    [[nodiscard]] std::array<std::array<float, 3>, 3> NgioReferenceRotation(
        const std::array<float, 3>& radians,
        bool transpose) noexcept;

    // Distance tests, exposed for unit tests.
    [[nodiscard]] float NgioSegmentTriangleDistanceSquared(
        const std::array<float, 3>& p0,
        const std::array<float, 3>& p1,
        const std::array<float, 3>& a,
        const std::array<float, 3>& b,
        const std::array<float, 3>& c) noexcept;
    [[nodiscard]] float NgioSegmentHullDistance(
        const std::array<float, 3>& p0,
        const std::array<float, 3>& p1,
        std::span<const std::array<float, 3>> points) noexcept;

    struct NgioInstance
    {
        std::uint32_t model{};
        // The reference's rotation, in radians (x, y, z).
        std::array<float, 3> angles{};
        NgioTransform toWorld;
        NgioTransform toModel;
        CollisionAabb worldBounds{};
        // Base object, as plugin/local id.
        std::string basePlugin;
        std::uint32_t baseLocalId{};
        std::array<std::int32_t, 2> cell{};
        // The reference, as plugin/local id, and whether it has XESP.
        std::string referencePlugin;
        std::uint32_t referenceLocalId{};
        bool hasEnableParent{};
        // From the worldspace's persistent cell (CELL child group 8).
        bool persistent{};
        // Listed in its worldspace's large-reference data (RNAM) for its
        // own cell.
        bool large{};
    };

    struct NgioCapsuleHit
    {
        std::uint32_t instance{};
        std::uint32_t piece{};
    };

    // A ray hit, in the frame the ray was given in: the fraction along the
    // ray and the unit surface normal, facing the ray's start (as Havok
    // reports it, which NGIO negates for an upward cliff ray).
    struct NgioRayHit
    {
        float fraction{};
        std::array<float, 3> normal{};
        std::uint32_t instance{};
        std::uint32_t piece{};
    };

    // Ray against one piece (model frame). Triangles are two-sided and take
    // no radius unless triangleRadius is set; other pieces are the hull of
    // their points grown by radius. A ray starting inside reports nothing.
    [[nodiscard]] std::optional<NgioRayHit> NgioRayPiece(
        const std::array<float, 3>& from,
        const std::array<float, 3>& to,
        std::span<const std::array<float, 3>> points,
        float radius,
        bool triangleRadius = false) noexcept;

    class NgioCollisionWorld
    {
    public:
        // Takes ownership of a model and returns its index.
        std::uint32_t AddModel(NgioModelCollision model);
        void AddInstance(std::uint32_t worldspace, NgioInstance instance);

        // Capsule from p0 to p1 with radius. `cellAllowed` filters by the
        // instance's cell; `baseAllowed` by base. Returns the first piece
        // whose layer is in `layerMask` and that the capsule touches.
        template <typename CellFilter, typename BaseFilter>
        [[nodiscard]] std::optional<NgioCapsuleHit> QueryCapsule(
            std::uint32_t worldspace,
            const std::array<float, 3>& p0,
            const std::array<float, 3>& p1,
            float radius,
            std::uint64_t layerMask,
            CellFilter&& cellAllowed,
            BaseFilter&& baseAllowed) const;

        // Research: the smallest (distance - reach) in game units over the
        // pieces within pad of the capsule, layer-filtered; pad if none.
        // Every instance the segment hits, with its closest hit (world
        // frame), in instance order.
        template <typename BaseFilter>
        [[nodiscard]] std::vector<NgioRayHit> CastRay(
            std::uint32_t worldspace,
            const std::array<float, 3>& from,
            const std::array<float, 3>& to,
            std::uint64_t layerMask,
            BaseFilter&& baseAllowed) const;

        // The CastRay hit with the smallest fraction, ties to the lower
        // instance: the same answer, but instances that begin beyond the
        // best hit so far are skipped. Fractions are along from..to.
        template <typename BaseFilter>
        [[nodiscard]] std::optional<NgioRayHit> NearestRay(
            std::uint32_t worldspace,
            const std::array<float, 3>& from,
            const std::array<float, 3>& to,
            std::uint64_t layerMask,
            BaseFilter&& baseAllowed) const;

        [[nodiscard]] float MinimumClearance(
            std::uint32_t worldspace,
            const std::array<float, 3>& p0,
            const std::array<float, 3>& p1,
            float radius,
            std::uint64_t layerMask,
            float pad,
            std::uint32_t* instanceOut = nullptr,
            std::uint32_t* pieceOut = nullptr) const;

        [[nodiscard]] const NgioModelCollision& Model(std::uint32_t index) const
        {
            return models_[index];
        }
        [[nodiscard]] const NgioInstance& Instance(std::uint32_t index) const
        {
            return instances_[index];
        }
        [[nodiscard]] std::size_t ModelCount() const noexcept
        {
            return models_.size();
        }
        [[nodiscard]] std::uint32_t InstanceIndex(const NgioInstance& instance) const noexcept
        {
            return static_cast<std::uint32_t>(&instance - instances_.data());
        }

        // Every instance whose world box overlaps box, each once.
        void InstancesInBox(std::uint32_t worldspace, const CollisionAabb& box,
            std::vector<std::uint32_t>& out) const;

        [[nodiscard]] std::size_t InstanceCount() const noexcept
        {
            return instances_.size();
        }

    private:
        static constexpr float kGridSize = 1024.0F;
        // Grid square that holds instances spanning more than 64 squares.
        static constexpr std::int32_t kOversizeCell = -0x7FFFFF;
        [[nodiscard]] static std::uint64_t GridKey(
            std::uint32_t worldspace, std::int32_t x, std::int32_t y) noexcept;
        // maxFraction: pieces wholly beyond it along the ray are skipped;
        // hits are still measured along the whole from..to.
        [[nodiscard]] std::optional<NgioRayHit> InstanceRay(
            const NgioInstance& instance,
            const std::array<float, 3>& from,
            const std::array<float, 3>& to,
            std::uint64_t layerMask,
            float maxFraction = 1.0F) const;
        [[nodiscard]] bool InstanceHits(
            const NgioInstance& instance,
            const std::array<float, 3>& p0,
            const std::array<float, 3>& p1,
            float radius,
            std::uint64_t layerMask,
            std::uint32_t& piece) const;

        std::vector<NgioModelCollision> models_;
        std::vector<NgioInstance> instances_;
        std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> grid_;
    };

    template <typename CellFilter, typename BaseFilter>
    std::optional<NgioCapsuleHit> NgioCollisionWorld::QueryCapsule(
        std::uint32_t worldspace,
        const std::array<float, 3>& p0,
        const std::array<float, 3>& p1,
        float radius,
        std::uint64_t layerMask,
        CellFilter&& cellAllowed,
        BaseFilter&& baseAllowed) const
    {
        CollisionAabb box;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            box.minimum[axis] = (p0[axis] < p1[axis] ? p0[axis] : p1[axis]) - radius;
            box.maximum[axis] = (p0[axis] > p1[axis] ? p0[axis] : p1[axis]) + radius;
        }
        const auto gx0 = static_cast<std::int32_t>(std::floor(box.minimum[0] / kGridSize));
        const auto gx1 = static_cast<std::int32_t>(std::floor(box.maximum[0] / kGridSize));
        const auto gy0 = static_cast<std::int32_t>(std::floor(box.minimum[1] / kGridSize));
        const auto gy1 = static_cast<std::int32_t>(std::floor(box.maximum[1] / kGridSize));
        std::optional<NgioCapsuleHit> best;
        // The last pass visits the instances too large for the grid.
        for (auto gx = gx0; gx <= gx1 + 1; ++gx) {
            for (auto gy = gy0; gy <= gy1; ++gy) {
                if (gx > gx1 && gy > gy0) {
                    break;
                }
                const auto found = grid_.find(gx > gx1 ?
                    GridKey(worldspace, kOversizeCell, kOversizeCell) :
                    GridKey(worldspace, gx, gy));
                if (found == grid_.end()) {
                    continue;
                }
                for (const auto index : found->second) {
                    if (best && best->instance <= index) {
                        continue;
                    }
                    const auto& instance = instances_[index];
                    bool overlaps = true;
                    for (std::size_t axis = 0; axis < 3 && overlaps; ++axis) {
                        overlaps = instance.worldBounds.minimum[axis] <= box.maximum[axis] &&
                            instance.worldBounds.maximum[axis] >= box.minimum[axis];
                    }
                    if (!overlaps || !cellAllowed(instance.cell) ||
                        !baseAllowed(instance)) {
                        continue;
                    }
                    std::uint32_t piece{};
                    if (InstanceHits(instance, p0, p1, radius, layerMask, piece)) {
                        best = NgioCapsuleHit{ index, piece };
                    }
                }
            }
        }
        return best;
    }

    template <typename BaseFilter>
    std::vector<NgioRayHit> NgioCollisionWorld::CastRay(
        std::uint32_t worldspace,
        const std::array<float, 3>& from,
        const std::array<float, 3>& to,
        std::uint64_t layerMask,
        BaseFilter&& baseAllowed) const
    {
        CollisionAabb box;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            box.minimum[axis] = from[axis] < to[axis] ? from[axis] : to[axis];
            box.maximum[axis] = from[axis] > to[axis] ? from[axis] : to[axis];
        }
        const auto gx0 = static_cast<std::int32_t>(std::floor(box.minimum[0] / kGridSize));
        const auto gx1 = static_cast<std::int32_t>(std::floor(box.maximum[0] / kGridSize));
        const auto gy0 = static_cast<std::int32_t>(std::floor(box.minimum[1] / kGridSize));
        const auto gy1 = static_cast<std::int32_t>(std::floor(box.maximum[1] / kGridSize));
        std::vector<NgioRayHit> hits;
        const auto visit = [&](const std::vector<std::uint32_t>& indices) {
            for (const auto index : indices) {
                const auto& instance = instances_[index];
                bool overlaps = true;
                for (std::size_t axis = 0; axis < 3 && overlaps; ++axis) {
                    overlaps = instance.worldBounds.minimum[axis] <= box.maximum[axis] &&
                        instance.worldBounds.maximum[axis] >= box.minimum[axis];
                }
                if (!overlaps || !baseAllowed(instance)) {
                    continue;
                }
                if (auto hit = InstanceRay(instance, from, to, layerMask)) {
                    hit->instance = index;
                    hits.push_back(*hit);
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
        if (const auto found = grid_.find(GridKey(worldspace, kOversizeCell, kOversizeCell));
            found != grid_.end()) {
            visit(found->second);
        }
        std::sort(hits.begin(), hits.end(),
            [](const NgioRayHit& a, const NgioRayHit& b) { return a.instance < b.instance; });
        hits.erase(std::unique(hits.begin(), hits.end(),
            [](const NgioRayHit& a, const NgioRayHit& b) { return a.instance == b.instance; }),
            hits.end());
        return hits;
    }

    template <typename BaseFilter>
    std::optional<NgioRayHit> NgioCollisionWorld::NearestRay(
        std::uint32_t worldspace,
        const std::array<float, 3>& from,
        const std::array<float, 3>& to,
        std::uint64_t layerMask,
        BaseFilter&& baseAllowed) const
    {
        CollisionAabb box;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            box.minimum[axis] = from[axis] < to[axis] ? from[axis] : to[axis];
            box.maximum[axis] = from[axis] > to[axis] ? from[axis] : to[axis];
        }
        // Where the ray enters an instance's box, as a fraction (padded by
        // one unit); none when it misses the box.
        const auto entry = [&](const CollisionAabb& b) -> std::optional<float> {
            float t0 = 0.0F;
            float t1 = 1.0F;
            for (std::size_t axis = 0; axis < 3; ++axis) {
                const float d = to[axis] - from[axis];
                const float lo = b.minimum[axis] - 1.0F;
                const float hi = b.maximum[axis] + 1.0F;
                if (d == 0.0F) {
                    if (from[axis] < lo || from[axis] > hi) {
                        return std::nullopt;
                    }
                    continue;
                }
                float a = (lo - from[axis]) / d;
                float c = (hi - from[axis]) / d;
                if (a > c) {
                    std::swap(a, c);
                }
                t0 = a > t0 ? a : t0;
                t1 = c < t1 ? c : t1;
                if (t0 > t1) {
                    return std::nullopt;
                }
            }
            return t0;
        };
        thread_local std::vector<std::pair<float, std::uint32_t>> candidates;
        candidates.clear();
        const auto visit = [&](const std::vector<std::uint32_t>& indices) {
            for (const auto index : indices) {
                const auto& instance = instances_[index];
                bool overlaps = true;
                for (std::size_t axis = 0; axis < 3 && overlaps; ++axis) {
                    overlaps = instance.worldBounds.minimum[axis] <= box.maximum[axis] &&
                        instance.worldBounds.maximum[axis] >= box.minimum[axis];
                }
                if (!overlaps) {
                    continue;
                }
                if (const auto t = entry(instance.worldBounds); t && baseAllowed(instance)) {
                    candidates.emplace_back(*t, index);
                }
            }
        };
        const auto gx0 = static_cast<std::int32_t>(std::floor(box.minimum[0] / kGridSize));
        const auto gx1 = static_cast<std::int32_t>(std::floor(box.maximum[0] / kGridSize));
        const auto gy0 = static_cast<std::int32_t>(std::floor(box.minimum[1] / kGridSize));
        const auto gy1 = static_cast<std::int32_t>(std::floor(box.maximum[1] / kGridSize));
        for (auto gx = gx0; gx <= gx1; ++gx) {
            for (auto gy = gy0; gy <= gy1; ++gy) {
                if (const auto found = grid_.find(GridKey(worldspace, gx, gy)); found != grid_.end()) {
                    visit(found->second);
                }
            }
        }
        if (const auto found = grid_.find(GridKey(worldspace, kOversizeCell, kOversizeCell));
            found != grid_.end()) {
            visit(found->second);
        }
        std::sort(candidates.begin(), candidates.end());
        candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());
        // Margin on fractions for the skip: far above float error.
        constexpr float kSlack = 1.0e-3F;
        std::optional<NgioRayHit> best;
        for (const auto& [t, index] : candidates) {
            if (best && t > best->fraction + kSlack) {
                break;
            }
            const float limit = best ? best->fraction + kSlack : 1.0F;
            if (auto hit = InstanceRay(instances_[index], from, to, layerMask,
                    limit < 1.0F ? limit : 1.0F)) {
                hit->instance = index;
                if (!best || hit->fraction < best->fraction ||
                    (hit->fraction == best->fraction && index < best->instance)) {
                    best = *hit;
                }
            }
        }
        return best;
    }

    struct NgioWorldBuildOptions
    {
        bool transposeReferenceRotation{};
        bool transposeNodeRotation{};
        // Model-decode workers; 0 = one per hardware thread.
        std::size_t threads{ 1 };
        // Research (OGC_IMPROVED_AUDIT): also build auditBoxes.
        bool auditBoxes{};
        // --improved: references whose model has no usable collision get
        // its solid visual triangles (ExtractNgioVisualSolids), as instances
        // after every collision instance, so those keep their indices.
        bool visualMeshes{};
    };

    struct NgioWorldBuildCounters
    {
        std::size_t cells{};
        std::size_t references{};
        std::size_t disabledReferences{};
        std::size_t referencesWithoutModel{};
        std::size_t referencesMissingAsset{};
        std::size_t referencesUndecodedModel{};
        std::size_t referencesWithoutCollision{};
        std::size_t largeReferences{};
        std::size_t instances{};
        std::size_t models{};
        std::size_t modelsMissing{};
        std::size_t modelsUndecoded{};
        std::size_t modelsWithoutCollision{};
        std::size_t pieces{};
        // Visual meshes (visualMeshes): models with solid triangles, their
        // triangles, and the references placed with them.
        std::size_t visualModels{};
        std::size_t visualTriangles{};
        std::size_t visualInstances{};
    };

    struct NgioWorldBuildResult
    {
        std::unique_ptr<NgioCollisionWorld> world;
        // Worldspace (plugin, local id) to the id used in queries.
        std::map<std::pair<std::string, std::uint32_t>, std::uint32_t> worldspaces;
        NgioWorldBuildCounters counters;
        // Undecoded shape/block types, summed over instances' models.
        std::map<std::string, std::size_t> unsupported;
        // Model decode errors, first words, counted by model.
        std::map<std::string, std::size_t> modelErrors;
        // Visual meshes: shapes by verdict ("solid" or why left out), and
        // shapes or roots not read, summed over the models read.
        std::map<std::string, std::size_t> visualShapes;
        // Research: per base with references, its model and decode state.
        struct BaseModel
        {
            std::string model;
            std::string state;
            std::size_t pieces{};
            std::string unsupported;
        };
        std::map<std::pair<std::string, std::uint32_t>, BaseModel> baseModels;
        // Research (OGC_IMPROVED_AUDIT): one box per enabled reference whose
        // model gives no usable collision (no collision, undecoded or
        // missing), from its base's OBND, with the same worldspace ids.
        // auditBoxKind names each box instance's reason and record type.
        std::unique_ptr<NgioCollisionWorld> auditBoxes;
        std::vector<std::string> auditBoxKind;
        std::string error;
    };

    // Every exterior reference whose base has a model, placed by its
    // position, rotation and scale. Initially disabled references are left
    // out; enable parents are not evaluated (reported, Hypothesis).
    [[nodiscard]] NgioWorldBuildResult BuildNgioCollisionWorld(
        std::span<const ScannedPluginSnapshot* const> plugins,
        std::span<const AssetSourcePtr> orderedSources,
        const NgioWorldBuildOptions& options);

    // NGIO's capsule check (RaycastHelper.cpp at 0173e22): from z - 5 to
    // z + 150, one radius for the whole run (the resize never lands), the
    // default layer mask 1 2 13 20 31, first hit rejects.
    // NGIO 0173e22 src/RaycastHelper.cpp:321-339: half the larger half-width
    // of the grass bounds, times Ray-cast-width-multiplier (default 0.3f,
    // include/GrassControl/Config.h:29); 20 times it when an X bound is 0.
    [[nodiscard]] float NgioCapsuleRadiusForBounds(
        const std::optional<GrassObjectBounds>& bounds,
        double widthMultiplier = static_cast<double>(0.3F)) noexcept;

    struct NgioCapsuleSettings
    {
        float radius{ 6.0F };
        float depth{ 5.0F };
        float height{ 150.0F };
        std::uint64_t layerMask{ (1ull << 1u) | (1ull << 2u) | (1ull << 13u) |
            (1ull << 20u) | (1ull << 31u) };
        // The visit's load centre. With one, an object outside the
        // (2 * gridHalf + 1) square counts only when persistent, or when a
        // large reference within largeHalf cells (uLargeRefLODGridSize 11).
        // Without one, every object counts.
        std::optional<std::array<std::int32_t, 2>> loadCentre;
        std::int32_t gridHalf{ 2 };
        std::int32_t largeHalf{ 5 };
        // Ray-cast-width-multiplier and Ray-cast-width (RaycastHelper.cpp
        // :321-339 at 0173e22): a positive width fixes the radius at half
        // of it. They decide FirstCandidateRadius only; `radius` is used.
        double widthMultiplier{ static_cast<double>(0.3F) };
        double fixedWidth{ 0.0 };
        // Ray-cast-ignore-grass-forms, by runtime GRAS FormID: such grass is
        // placed with no check (RaycastHelper.cpp:545-551).
        const std::unordered_set<std::uint32_t>* ignoredGrass{};
        // Ray-cast-ignore-forms, per world instance: their hits are dropped
        // (RaycastHelper.cpp:110-121). Empty: none.
        const std::vector<std::uint8_t>* ignoredInstances{};
        // Grass-cliffs-enabled, with Grass-cliffs-forms per world instance
        // (RaycastHelper.cpp:679-826, Hooks.cpp:215-330).
        bool cliffs{};
        const std::vector<std::uint8_t>* cliffInstances{};
        // Which body a capsule touching both a cliff and another object
        // reports first. Havok's order is Unknown; research switch.
        // phantom: Havok's phantom overlap list (bodies in the order their
        // broadphase boxes began overlapping the capsule's), kept per cell.
        enum class CliffOrder : std::uint8_t { lowestInstance, cliffFirst, objectFirst, phantom };
        CliffOrder cliffOrder{ CliffOrder::phantom };
        // Research (OGC_IMPROVED_AUDIT): classify every check for the
        // Improved mode's measurement. Never changes the result.
        bool audit{};
        // --improved (ADR 0125): instead of NGIO's z - depth .. z + height
        // capsule, the grass's own space (z - depth .. top of its bounds,
        // this radius) against every object, then remove grass whose first
        // surface straight above faces up (inside a solid).
        bool improved{};
        // --improved-footprint: the grass's own space is this share of its
        // width (OBND's larger span) across, never narrower than `radius`.
        // 0.25: a quarter of the width (ADR 0125). 0: `radius` only.
        float improvedFootprint{ 0.25F };
        // --improved trunks: tree trunks (layer 9, outside NGIO's default
        // layers) are checked at `radius` in the grass's own space.
        bool improvedTrunks{ true };
        const NgioCollisionWorld* auditBoxes{};
        const std::vector<std::string>* auditBoxKind{};
    };

    // Research (OGC_IMPROVED_AUDIT): per-check counts by cause, and per cause
    // the objects involved. Queries add theirs when they are destroyed.
    struct NgioImprovedAudit
    {
        std::map<std::string, std::uint64_t, std::less<>> counts;
        std::map<std::string, std::map<std::string, std::uint64_t, std::less<>>, std::less<>> objects;

        void Add(std::string_view cause, std::uint64_t n = 1);
        void AddObject(std::string_view cause, std::string_view object);
        void Merge(const NgioImprovedAudit& other);
    };
    void NgioImprovedAuditCollect(const NgioImprovedAudit& audit);
    [[nodiscard]] NgioImprovedAudit NgioImprovedAuditTotal();

    // The capsule radius NGIO computes for one grass check.
    [[nodiscard]] float NgioCheckRadius(
        const NgioCapsuleSettings& settings,
        const std::optional<GrassObjectBounds>& bounds) noexcept;

    class NgioWorldSceneQuery final : public GrassSceneQuery
    {
    public:
        // Without a worldspace every candidate is accepted.
        NgioWorldSceneQuery(
            const NgioCollisionWorld& world,
            std::optional<std::uint32_t> worldspace,
            const NgioCapsuleSettings& settings,
            const GrassSceneCellIdentity& identity) noexcept
            : world_(world), worldspace_(worldspace), settings_(settings),
              identity_(identity)
        {
        }
        NgioWorldSceneQuery(const NgioWorldSceneQuery&) = delete;
        NgioWorldSceneQuery& operator=(const NgioWorldSceneQuery&) = delete;
        ~NgioWorldSceneQuery() override;

        [[nodiscard]] const GrassSceneCellIdentity& CellIdentity()
            const noexcept override
        {
            return identity_;
        }

        [[nodiscard]] GrassSceneQueryResult Evaluate(
            const GrassSceneCandidate& candidate) const override;

        [[nodiscard]] std::uint32_t Checks() const noexcept { return checks_; }
        [[nodiscard]] std::uint32_t Rejections() const noexcept { return rejections_; }
        [[nodiscard]] std::uint32_t CliffRelocations() const noexcept { return relocations_; }
        // NGIO's radius for the first candidate evaluated: a process keeps
        // its first check's radius (hkpCapsuleShape resize writes +0x28).
        [[nodiscard]] std::optional<float> FirstCandidateRadius() const noexcept
        {
            return firstRadius_;
        }

    private:
        const NgioCollisionWorld& world_;
        std::optional<std::uint32_t> worldspace_;
        NgioCapsuleSettings settings_;
        GrassSceneCellIdentity identity_;
        mutable std::uint32_t checks_{};
        mutable std::uint32_t rejections_{};
        mutable std::uint32_t relocations_{};
        mutable std::vector<std::uint32_t> phantomList_;
        mutable std::optional<CollisionAabb> phantomBox_;
        mutable std::vector<std::uint32_t> rayList_;
        mutable std::optional<CollisionAabb> rayBox_;
        void UpdatePhantom(std::vector<std::uint32_t>& list,
            std::optional<CollisionAabb>& previous, const CollisionAabb& box) const;
        mutable std::optional<float> firstRadius_;
        mutable NgioImprovedAudit audit_;
        // The first surface straight above p within 4096 units, when it is a
        // triangle facing up (p is inside a solid, for outward winding).
        [[nodiscard]] GrassSceneQueryResult EvaluateImproved(
            const GrassSceneCandidate& candidate) const;
        [[nodiscard]] std::optional<std::uint32_t> SolidAbove(
            const std::array<float, 3>& p) const;
        template <typename Present>
        void Audit(const GrassSceneCandidate& candidate,
            const std::optional<NgioCapsuleHit>& hit, Present&& present) const;

        // CreateGrassCliff: the new height and normal, if the grass moves.
        // Sets fitsToSlope when NGIO sets GrassParam::fitsToSlope.
        template <typename Present>
        [[nodiscard]] std::optional<std::pair<float, std::array<float, 3>>> CreateGrassCliff(
            const GrassSceneCandidate& candidate, Present&& present, bool& fitsToSlope) const;
    };
}

