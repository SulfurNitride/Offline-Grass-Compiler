#include "ogc/CollisionBvh.h"

#include "CollisionExactRay.h"
#include "CollisionIntervalArithmetic.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <new>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kMaximumTraversalStack = 64u;

        using WideVec3 = std::array<double, 3>;

        struct WideRay
        {
            CollisionRay source{};
            WideVec3 start{};
            WideVec3 direction{};
        };

        struct WideHit
        {
            float fraction{};
            CollisionVec3 position{};
            CollisionVec3 normal{};
        };

        enum class InternalQueryStatus : std::uint8_t
        {
            ready,
            invalidInput,
            unsupported,
            arithmeticOverflow,
        };

        struct InternalQueryValidation
        {
            InternalQueryStatus status{ InternalQueryStatus::invalidInput };
            WideRay ray{};
            std::string error;
        };

        struct AabbIntersection
        {
            bool hit{};
            double minimum{};
            double maximum{};
        };

        struct TriangleIntersection
        {
            InternalQueryStatus status{ InternalQueryStatus::ready };
            bool hit{};
            WideHit result{};
        };

        [[nodiscard]] bool IsFinite(double value) noexcept
        {
            return std::isfinite(value);
        }

        [[nodiscard]] WideVec3 ToWide(const CollisionVec3& value) noexcept
        {
            return {
                static_cast<double>(value[0]),
                static_cast<double>(value[1]),
                static_cast<double>(value[2]) };
        }

        [[nodiscard]] WideVec3 Subtract(
            const WideVec3& left,
            const WideVec3& right) noexcept
        {
            return {
                left[0] - right[0],
                left[1] - right[1],
                left[2] - right[2] };
        }

        [[nodiscard]] bool IsFinite(const WideVec3& value) noexcept
        {
            return IsFinite(value[0]) && IsFinite(value[1]) &&
                IsFinite(value[2]);
        }

        [[nodiscard]] bool IsValidEndpointPolicy(
            CollisionEndpointPolicy policy) noexcept
        {
            switch (policy) {
            case CollisionEndpointPolicy::inclusive:
            case CollisionEndpointPolicy::excludeStart:
            case CollisionEndpointPolicy::excludeEnd:
            case CollisionEndpointPolicy::exclusive:
            case CollisionEndpointPolicy::unknown:
                return true;
            }
            return false;
        }

        [[nodiscard]] bool IsValidBackfacePolicy(
            CollisionBackfacePolicy policy) noexcept
        {
            switch (policy) {
            case CollisionBackfacePolicy::twoSided:
            case CollisionBackfacePolicy::frontFaceOnly:
            case CollisionBackfacePolicy::unknown:
                return true;
            }
            return false;
        }

        [[nodiscard]] bool IsValidPolicy(
            const CollisionRayQueryOptions& options) noexcept
        {
            return IsValidEndpointPolicy(options.endpointPolicy) &&
                IsValidBackfacePolicy(options.backfacePolicy) &&
                options.endpointPolicy != CollisionEndpointPolicy::unknown &&
                options.backfacePolicy != CollisionBackfacePolicy::unknown;
        }

        [[nodiscard]] InternalQueryValidation ValidateQuery(
            const CollisionRay& ray,
            const CollisionRayQueryOptions& options)
        {
            InternalQueryValidation result{};
            if (!IsValidPolicy(options)) {
                result.status = InternalQueryStatus::unsupported;
                if (!IsValidEndpointPolicy(options.endpointPolicy) ||
                    !IsValidBackfacePolicy(options.backfacePolicy)) {
                    result.error =
                        "collision ray policy contains an invalid enum value";
                } else {
                    result.error =
                        "collision ray endpoint or backface semantics are unknown";
                }
                return result;
            }
            result.ray.source = ray;
            result.ray.start = ToWide(ray.start);
            const auto end = ToWide(ray.end);
            result.ray.direction = Subtract(end, result.ray.start);
            if (!IsFinite(result.ray.start) || !IsFinite(end) ||
                !IsFinite(result.ray.direction)) {
                result.status = InternalQueryStatus::invalidInput;
                result.error = "collision ray contains a non-finite coordinate";
                return result;
            }
            if (result.ray.direction[0] == 0.0 &&
                result.ray.direction[1] == 0.0 &&
                result.ray.direction[2] == 0.0) {
                result.status = InternalQueryStatus::invalidInput;
                result.error = "collision ray has zero segment length";
                return result;
            }
            result.status = InternalQueryStatus::ready;
            return result;
        }

        [[nodiscard]] AabbIntersection IntersectAabb(
            const CollisionAabb& bounds,
            const WideRay& ray) noexcept
        {
            // Broad-phase bounds may over-admit, but must never discard an
            // exact endpoint/edge hit through rounded slab division.
            detail::CollisionIntervalArithmetic arithmetic;
            AabbIntersection result{ true, 0.0, 1.0 };
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                const auto start = arithmetic.FromBinary32(ray.source.start[axis]);
                const auto end = arithmetic.FromBinary32(ray.source.end[axis]);
                const auto direction = arithmetic.Subtract(end, start);
                const auto minimum = arithmetic.FromBinary32(bounds.minimum[axis]);
                const auto maximum = arithmetic.FromBinary32(bounds.maximum[axis]);
                if (!arithmetic.Valid()) return { true, 0.0, 1.0 };
                if (direction.IsZero()) {
                    if (start.upper < minimum.lower || start.lower > maximum.upper) {
                        return { false, 0.0, 1.0 };
                    }
                    continue;
                }
                auto near = arithmetic.Divide(arithmetic.Subtract(minimum, start), direction);
                auto far = arithmetic.Divide(arithmetic.Subtract(maximum, start), direction);
                if (!arithmetic.Valid()) return { true, 0.0, 1.0 };
                if (direction.upper < 0.0) std::swap(near, far);
                result.minimum = (std::max)(result.minimum, near.lower);
                result.maximum = (std::min)(result.maximum, far.upper);
                if (result.minimum > result.maximum) {
                    result.hit = false;
                    return result;
                }
            }
            return result;
        }

        [[nodiscard]] TriangleIntersection IntersectTriangle(
            const CollisionTriangle& triangle,
            const WideRay& ray,
            const CollisionRayQueryOptions& options) noexcept
        {
            const auto exact = detail::CollisionExactRay(ray.source, triangle).Evaluate(options);
            TriangleIntersection result;
            if (exact.overflow) {
                result.status = InternalQueryStatus::arithmeticOverflow;
            } else if (exact.unrepresentableEndpoint) {
                result.status = InternalQueryStatus::unsupported;
            } else if (exact.hit) {
                result.hit = true;
                result.result = { exact.fraction, exact.position, exact.normal };
            }
            return result;
        }

        [[nodiscard]] bool HitComesBefore(
            const CollisionHit& left,
            const CollisionHit& right) noexcept
        {
            if (left.fraction != right.fraction) {
                return left.fraction < right.fraction;
            }
            return left.key < right.key;
        }

        void RecordHit(
            const CollisionHit& hit,
            std::span<CollisionHit> output,
            CollisionQueryResult& result) noexcept
        {
            if (result.totalHitCount !=
                std::numeric_limits<std::size_t>::max()) {
                ++result.totalHitCount;
            }
            if (output.empty()) {
                return;
            }
            const auto available = std::min(result.hitCount, output.size());
            std::size_t insertion = 0u;
            while (insertion < available &&
                   !HitComesBefore(hit, output[insertion])) {
                ++insertion;
            }
            if (available < output.size()) {
                for (std::size_t index = available; index > insertion; --index) {
                    output[index] = output[index - 1u];
                }
                output[insertion] = hit;
                ++result.hitCount;
                return;
            }
            if (insertion == available) {
                return;
            }
            for (std::size_t index = available - 1u; index > insertion;
                 --index) {
                output[index] = output[index - 1u];
            }
            output[insertion] = hit;
        }

        [[nodiscard]] CollisionQueryResult BeginQuery(
            const CollisionRay& ray,
            const CollisionRayQueryOptions& options,
            WideRay& wideRay)
        {
            CollisionQueryResult result{};
            const auto validation = ValidateQuery(ray, options);
            result.error = validation.error;
            if (validation.status == InternalQueryStatus::unsupported) {
                result.status = CollisionQueryStatus::unsupported;
                return result;
            }
            if (validation.status != InternalQueryStatus::ready) {
                result.status = CollisionQueryStatus::invalidInput;
                return result;
            }
            wideRay = validation.ray;
            result.status = CollisionQueryStatus::noHit;
            return result;
        }

        [[nodiscard]] CollisionQueryStatus TranslateInternalStatus(
            InternalQueryStatus status) noexcept
        {
            switch (status) {
            case InternalQueryStatus::ready:
                return CollisionQueryStatus::ready;
            case InternalQueryStatus::invalidInput:
                return CollisionQueryStatus::invalidInput;
            case InternalQueryStatus::unsupported:
                return CollisionQueryStatus::unsupported;
            case InternalQueryStatus::arithmeticOverflow:
                return CollisionQueryStatus::arithmeticOverflow;
            }
            return CollisionQueryStatus::invalidInput;
        }

        [[nodiscard]] CollisionBvhBuildResult BuildFailure(
            CollisionBvhStatus status,
            std::size_t index,
            const CollisionTriangleKey& key,
            std::string error)
        {
            CollisionBvhBuildResult result{};
            result.status = status;
            result.triangleIndex = index;
            result.key = key;
            result.error = std::move(error);
            return result;
        }

        [[nodiscard]] CollisionBvhStatus TranslateGeometryStatus(
            CollisionGeometryStatus status) noexcept
        {
            switch (status) {
            case CollisionGeometryStatus::ready:
                return CollisionBvhStatus::ready;
            case CollisionGeometryStatus::nonFiniteCoordinate:
                return CollisionBvhStatus::nonFiniteCoordinate;
            case CollisionGeometryStatus::malformedBounds:
                return CollisionBvhStatus::malformedBounds;
            case CollisionGeometryStatus::degenerateTriangle:
                return CollisionBvhStatus::degenerateTriangle;
            case CollisionGeometryStatus::arithmeticOverflow:
                return CollisionBvhStatus::arithmeticOverflow;
            case CollisionGeometryStatus::unsupportedRepresentation:
                return CollisionBvhStatus::unsupportedRepresentation;
            }
            return CollisionBvhStatus::invalidInput;
        }
    }

    CollisionBvhBuildResult CollisionBvh::Build(
        std::span<const CollisionTriangle> triangles,
        const CollisionBvhLimits& limits)
    {
        built_ = false;
        triangles_.clear();
        nodes_.clear();
        primitiveOrder_.clear();
        maximumNodes_ = 0u;

        if (triangles.empty()) {
            return BuildFailure(
                CollisionBvhStatus::emptyGeometry,
                0u,
                {},
                "collision geometry is empty");
        }
        if (limits.maximumTriangles == 0u ||
            triangles.size() > limits.maximumTriangles ||
            triangles.size() > std::numeric_limits<std::uint32_t>::max() ||
            limits.leafTriangleCount == 0u ||
            limits.leafTriangleCount >
                std::numeric_limits<std::uint32_t>::max() ||
            limits.maximumNodes == 0u) {
            return BuildFailure(
                CollisionBvhStatus::resourceLimit,
                0u,
                {},
                "collision BVH input exceeds configured limits");
        }

        try {
            triangles_.assign(triangles.begin(), triangles.end());
            for (std::size_t index = 0u; index < triangles_.size(); ++index) {
                const auto validation =
                    ValidateCollisionTriangle(triangles_[index]);
                if (!validation) {
                    const auto result = BuildFailure(
                        TranslateGeometryStatus(validation.status),
                        index,
                        triangles_[index].key,
                        validation.error);
                    triangles_.clear();
                    return result;
                }
            }
            std::sort(
                triangles_.begin(),
                triangles_.end(),
                [](const CollisionTriangle& left,
                   const CollisionTriangle& right) noexcept {
                    return left.key < right.key;
                });
            for (std::size_t index = 1u; index < triangles_.size(); ++index) {
                if (triangles_[index - 1u].key == triangles_[index].key) {
                    const auto result = BuildFailure(
                        CollisionBvhStatus::duplicateIdentity,
                        index,
                        triangles_[index].key,
                        "collision geometry has duplicate triangle identity");
                    triangles_.clear();
                    return result;
                }
            }

            // A balanced split can produce more leaves than ceil(N/leaf),
            // depending on remainders. The exact safe upper bound is one leaf
            // per primitive, hence 2*N-1 nodes.
            if (triangles_.size() >
                std::numeric_limits<std::size_t>::max() / 2u + 1u) {
                const auto result = BuildFailure(
                    CollisionBvhStatus::arithmeticOverflow,
                    0u,
                    {},
                    "collision BVH node count overflows");
                triangles_.clear();
                return result;
            }
            const auto requiredNodes = triangles_.size() * 2u - 1u;
            if (requiredNodes > std::numeric_limits<std::uint32_t>::max()) {
                const auto result = BuildFailure(
                    CollisionBvhStatus::resourceLimit,
                    0u,
                    {},
                    "collision BVH node count exceeds configured limits");
                triangles_.clear();
                return result;
            }
            nodes_.reserve(std::min(requiredNodes, limits.maximumNodes));
            primitiveOrder_.reserve(triangles_.size());
            std::vector<std::uint32_t> indices;
            indices.reserve(triangles_.size());
            for (std::size_t index = 0u; index < triangles_.size(); ++index) {
                indices.push_back(static_cast<std::uint32_t>(index));
            }

            CollisionBvhStatus recursiveStatus = CollisionBvhStatus::ready;
            auto buildRange = [&](auto&& self,
                                  std::size_t first,
                                  std::size_t count) -> std::uint32_t {
                if (recursiveStatus != CollisionBvhStatus::ready ||
                    nodes_.size() >= limits.maximumNodes) {
                    recursiveStatus = CollisionBvhStatus::resourceLimit;
                    return 0u;
                }
                const auto nodeIndex = static_cast<std::uint32_t>(nodes_.size());
                nodes_.push_back({});
                nodes_[nodeIndex].bounds.minimum =
                    triangles_[indices[first]].bounds.minimum;
                nodes_[nodeIndex].bounds.maximum =
                    triangles_[indices[first]].bounds.maximum;
                for (std::size_t offset = 1u; offset < count; ++offset) {
                    const auto& bounds = triangles_[indices[first + offset]].bounds;
                    for (std::size_t axis = 0u; axis < 3u; ++axis) {
                        nodes_[nodeIndex].bounds.minimum[axis] = std::min(
                            nodes_[nodeIndex].bounds.minimum[axis],
                            bounds.minimum[axis]);
                        nodes_[nodeIndex].bounds.maximum[axis] = std::max(
                            nodes_[nodeIndex].bounds.maximum[axis],
                            bounds.maximum[axis]);
                    }
                }
                if (count <= limits.leafTriangleCount) {
                    if (primitiveOrder_.size() >
                        std::numeric_limits<std::uint32_t>::max() - count) {
                        recursiveStatus = CollisionBvhStatus::arithmeticOverflow;
                        return nodeIndex;
                    }
                    nodes_[nodeIndex].first = static_cast<std::uint32_t>(
                        primitiveOrder_.size());
                    nodes_[nodeIndex].count = static_cast<std::uint32_t>(count);
                    for (std::size_t offset = 0u; offset < count; ++offset) {
                        primitiveOrder_.push_back(indices[first + offset]);
                    }
                    return nodeIndex;
                }

                std::array<double, 3> minimum{};
                std::array<double, 3> maximum{};
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    minimum[axis] = std::numeric_limits<double>::max();
                    maximum[axis] = std::numeric_limits<double>::lowest();
                }
                for (std::size_t offset = 0u; offset < count; ++offset) {
                    const auto& vertices =
                        triangles_[indices[first + offset]].vertices;
                    const auto centroid = std::array<double, 3>{
                        (static_cast<double>(vertices[0][0]) +
                         static_cast<double>(vertices[1][0]) +
                         static_cast<double>(vertices[2][0])) /
                            3.0,
                        (static_cast<double>(vertices[0][1]) +
                         static_cast<double>(vertices[1][1]) +
                         static_cast<double>(vertices[2][1])) /
                            3.0,
                        (static_cast<double>(vertices[0][2]) +
                         static_cast<double>(vertices[1][2]) +
                         static_cast<double>(vertices[2][2])) /
                            3.0 };
                    if (!IsFinite(centroid)) {
                        recursiveStatus = CollisionBvhStatus::arithmeticOverflow;
                        return nodeIndex;
                    }
                    for (std::size_t axis = 0u; axis < 3u; ++axis) {
                        minimum[axis] = std::min(minimum[axis], centroid[axis]);
                        maximum[axis] = std::max(maximum[axis], centroid[axis]);
                    }
                }
                const auto extents = std::array<double, 3>{
                    maximum[0] - minimum[0], maximum[1] - minimum[1],
                    maximum[2] - minimum[2] };
                if (!IsFinite(extents)) {
                    recursiveStatus = CollisionBvhStatus::arithmeticOverflow;
                    return nodeIndex;
                }
                std::size_t axis = 0u;
                if (extents[1] > extents[axis]) {
                    axis = 1u;
                }
                if (extents[2] > extents[axis]) {
                    axis = 2u;
                }
                std::stable_sort(
                    indices.begin() + static_cast<std::ptrdiff_t>(first),
                    indices.begin() + static_cast<std::ptrdiff_t>(first + count),
                    [&](std::uint32_t left, std::uint32_t right) noexcept {
                        const auto& leftVertices = triangles_[left].vertices;
                        const auto& rightVertices = triangles_[right].vertices;
                        const auto leftCentroid =
                            (static_cast<double>(leftVertices[0][axis]) +
                             static_cast<double>(leftVertices[1][axis]) +
                             static_cast<double>(leftVertices[2][axis])) /
                            3.0;
                        const auto rightCentroid =
                            (static_cast<double>(rightVertices[0][axis]) +
                             static_cast<double>(rightVertices[1][axis]) +
                             static_cast<double>(rightVertices[2][axis])) /
                            3.0;
                        if (leftCentroid != rightCentroid) {
                            return leftCentroid < rightCentroid;
                        }
                        return triangles_[left].key < triangles_[right].key;
                    });
                const auto leftCount = count / 2u;
                const auto rightCount = count - leftCount;
                const auto leftChild = self(self, first, leftCount);
                const auto rightChild = self(self, first + leftCount, rightCount);
                nodes_[nodeIndex].count = 0u;
                nodes_[nodeIndex].left = leftChild;
                nodes_[nodeIndex].right = rightChild;
                return nodeIndex;
            };
            buildRange(buildRange, 0u, indices.size());
            if (recursiveStatus != CollisionBvhStatus::ready) {
                const auto status = recursiveStatus;
                triangles_.clear();
                nodes_.clear();
                primitiveOrder_.clear();
                return BuildFailure(
                    status,
                    0u,
                    {},
                    "collision BVH construction failed");
            }
            maximumNodes_ = limits.maximumNodes;
            CollisionBvhBuildResult result{};
            result.status = CollisionBvhStatus::ready;
            built_ = true;
            return result;
        } catch (const std::bad_alloc&) {
            triangles_.clear();
            nodes_.clear();
            primitiveOrder_.clear();
            return BuildFailure(
                CollisionBvhStatus::allocationFailure,
                0u,
                {},
                "collision BVH allocation failed");
        }
    }

    CollisionQueryResult CollisionBvh::Query(
        const CollisionRay& ray,
        std::span<CollisionHit> output,
        const CollisionRayQueryOptions& options) const
    {
        if (!built_) {
            CollisionQueryResult result{};
            result.status = CollisionQueryStatus::unsupported;
            result.error =
                "collision BVH has not completed a successful build";
            return result;
        }
        WideRay wideRay{};
        auto result = BeginQuery(ray, options, wideRay);
        if (result.status == CollisionQueryStatus::invalidInput ||
            result.status == CollisionQueryStatus::unsupported) {
            return result;
        }
        if (nodes_.empty()) {
            return result;
        }

        std::array<std::uint32_t, kMaximumTraversalStack> stack{};
        std::size_t stackSize = 1u;
        stack[0] = 0u;
        while (stackSize != 0u) {
            const auto nodeIndex = stack[--stackSize];
            if (nodeIndex >= nodes_.size()) {
                result.status = CollisionQueryStatus::resourceLimit;
                result.error = "collision BVH node reference is out of range";
                return result;
            }
            const auto& node = nodes_[nodeIndex];
            if (!IntersectAabb(node.bounds, wideRay).hit) {
                continue;
            }
            if (node.IsLeaf()) {
                if (static_cast<std::size_t>(node.first) + node.count >
                    primitiveOrder_.size()) {
                    result.status = CollisionQueryStatus::resourceLimit;
                    result.error =
                        "collision BVH leaf primitive range is out of range";
                    return result;
                }
                for (std::size_t offset = 0u; offset < node.count; ++offset) {
                    const auto primitive = primitiveOrder_[node.first + offset];
                    if (primitive >= triangles_.size()) {
                        result.status = CollisionQueryStatus::resourceLimit;
                        result.error =
                            "collision BVH primitive reference is out of range";
                        return result;
                    }
                    const auto& triangle = triangles_[primitive];
                    if (!IntersectAabb(triangle.bounds, wideRay).hit) {
                        continue;
                    }
                    const auto intersection =
                        IntersectTriangle(triangle, wideRay, options);
                    if (intersection.status != InternalQueryStatus::ready) {
                        result.status =
                            TranslateInternalStatus(intersection.status);
                        result.error =
                            intersection.status == InternalQueryStatus::unsupported ?
                            "collision hit fraction cannot represent the requested endpoint policy" :
                            "collision triangle query arithmetic overflowed";
                        return result;
                    }
                    if (!intersection.hit) {
                        continue;
                    }
                    CollisionHit hit{};
                    hit.fraction = intersection.result.fraction;
                    hit.position = intersection.result.position;
                    hit.normal = intersection.result.normal;
                    hit.key = triangle.key;
                    if (!std::isfinite(hit.fraction)) {
                        result.status = CollisionQueryStatus::arithmeticOverflow;
                        result.error =
                            "collision hit fraction is not finite";
                        return result;
                    }
                    RecordHit(hit, output, result);
                }
                continue;
            }
            if (node.left >= nodes_.size() || node.right >= nodes_.size() ||
                stackSize + 2u > stack.size()) {
                result.status = CollisionQueryStatus::resourceLimit;
                result.error = "collision BVH traversal stack is exhausted";
                return result;
            }
            // Push right first so the deterministic left child is visited
            // first. Output is sorted independently by fraction/key.
            stack[stackSize++] = node.right;
            stack[stackSize++] = node.left;
        }
        if (result.totalHitCount == 0u) {
            result.status = CollisionQueryStatus::noHit;
        } else if (result.totalHitCount > output.size()) {
            result.status = CollisionQueryStatus::outputTooSmall;
            result.error = "collision query output span is too small";
        } else {
            result.status = CollisionQueryStatus::ready;
        }
        return result;
    }

    CollisionQueryResult CollisionBvh::QueryClosest(
        const CollisionRay& ray,
        CollisionHit& output,
        const CollisionRayQueryOptions& options) const
    {
        std::array<CollisionHit, 1> closest{};
        auto result = Query(ray, closest, options);
        if (result.status == CollisionQueryStatus::ready ||
            result.status == CollisionQueryStatus::outputTooSmall) {
            output = closest[0];
            result.status = CollisionQueryStatus::ready;
            result.hitCount = 1u;
        }
        return result;
    }

    CollisionQueryResult CollisionBvh::QueryAabb(
        const CollisionAabb& bounds,
        std::span<std::uint32_t> output) const
    {
        CollisionQueryResult result{};
        if (!built_) {
            result.status = CollisionQueryStatus::unsupported;
            result.error =
                "collision BVH has not completed a successful build";
            return result;
        }
        const auto validation = [&bounds]() noexcept {
            for (const auto& axis : bounds.minimum) {
                if (!std::isfinite(axis)) {
                    return false;
                }
            }
            for (const auto& axis : bounds.maximum) {
                if (!std::isfinite(axis)) {
                    return false;
                }
            }
            return bounds.minimum[0] <= bounds.maximum[0] &&
                bounds.minimum[1] <= bounds.maximum[1] &&
                bounds.minimum[2] <= bounds.maximum[2];
        }();
        if (!validation) {
            result.status = CollisionQueryStatus::invalidInput;
            result.error = "collision BVH AABB is non-finite or inverted";
            return result;
        }
        if (nodes_.empty()) {
            result.status = CollisionQueryStatus::noHit;
            return result;
        }
        const auto overlaps = [&bounds](const CollisionAabb& other) noexcept {
            return other.maximum[0] >= bounds.minimum[0] &&
                other.minimum[0] <= bounds.maximum[0] &&
                other.maximum[1] >= bounds.minimum[1] &&
                other.minimum[1] <= bounds.maximum[1] &&
                other.maximum[2] >= bounds.minimum[2] &&
                other.minimum[2] <= bounds.maximum[2];
        };
        std::array<std::uint32_t, kMaximumTraversalStack> stack{};
        std::size_t stackSize = 1u;
        stack[0] = 0u;
        while (stackSize != 0u) {
            const auto nodeIndex = stack[--stackSize];
            if (nodeIndex >= nodes_.size()) {
                result.status = CollisionQueryStatus::resourceLimit;
                result.error = "collision BVH node reference is out of range";
                return result;
            }
            const auto& node = nodes_[nodeIndex];
            if (!overlaps(node.bounds)) {
                continue;
            }
            if (node.IsLeaf()) {
                if (static_cast<std::size_t>(node.first) + node.count >
                    primitiveOrder_.size()) {
                    result.status = CollisionQueryStatus::resourceLimit;
                    result.error =
                        "collision BVH leaf primitive range is out of range";
                    return result;
                }
                for (std::size_t offset = 0u; offset < node.count; ++offset) {
                    const auto primitive = primitiveOrder_[node.first + offset];
                    if (primitive >= triangles_.size()) {
                        result.status = CollisionQueryStatus::resourceLimit;
                        result.error =
                            "collision BVH primitive reference is out of range";
                        return result;
                    }
                    if (!overlaps(triangles_[primitive].bounds)) {
                        continue;
                    }
                    if (result.totalHitCount !=
                        std::numeric_limits<std::size_t>::max()) {
                        ++result.totalHitCount;
                    }
                    if (result.hitCount < output.size()) {
                        output[result.hitCount++] = primitive;
                    }
                }
                continue;
            }
            if (node.left >= nodes_.size() || node.right >= nodes_.size() ||
                stackSize + 2u > stack.size()) {
                result.status = CollisionQueryStatus::resourceLimit;
                result.error = "collision BVH traversal stack is exhausted";
                return result;
            }
            stack[stackSize++] = node.right;
            stack[stackSize++] = node.left;
        }
        if (result.totalHitCount == 0u) {
            result.status = CollisionQueryStatus::noHit;
        } else if (result.totalHitCount > output.size()) {
            result.status = CollisionQueryStatus::outputTooSmall;
            result.error = "collision AABB output span is too small";
        } else {
            result.status = CollisionQueryStatus::ready;
        }
        return result;
    }

    CollisionQueryResult QueryCollisionTrianglesBruteForce(
        std::span<const CollisionTriangle> triangles,
        const CollisionRay& ray,
        std::span<CollisionHit> output,
        const CollisionRayQueryOptions& options)
    {
        WideRay wideRay{};
        auto result = BeginQuery(ray, options, wideRay);
        if (result.status == CollisionQueryStatus::invalidInput ||
            result.status == CollisionQueryStatus::unsupported) {
            return result;
        }
        for (std::size_t index = 0u; index < triangles.size(); ++index) {
            const auto validation = ValidateCollisionTriangle(triangles[index]);
            if (!validation) {
                result.status = CollisionQueryStatus::invalidInput;
                result.error = validation.error;
                return result;
            }
            for (std::size_t previous = 0u; previous < index; ++previous) {
                if (triangles[previous].key == triangles[index].key) {
                    result.status = CollisionQueryStatus::invalidInput;
                    result.error =
                        "collision geometry has duplicate triangle identity";
                    return result;
                }
            }
            if (!IntersectAabb(triangles[index].bounds, wideRay).hit) {
                continue;
            }
            const auto intersection =
                IntersectTriangle(triangles[index], wideRay, options);
            if (intersection.status != InternalQueryStatus::ready) {
                result.status = TranslateInternalStatus(intersection.status);
                result.error = intersection.status == InternalQueryStatus::unsupported ?
                            "collision hit fraction cannot represent the requested endpoint policy" :
                            "collision triangle query arithmetic overflowed";
                return result;
            }
            if (!intersection.hit) {
                continue;
            }
            CollisionHit hit{};
            hit.fraction = intersection.result.fraction;
            hit.position = intersection.result.position;
            hit.normal = intersection.result.normal;
            hit.key = triangles[index].key;
            if (!std::isfinite(hit.fraction)) {
                result.status = CollisionQueryStatus::arithmeticOverflow;
                result.error = "collision hit fraction is not finite";
                return result;
            }
            RecordHit(hit, output, result);
        }
        if (result.totalHitCount == 0u) {
            result.status = CollisionQueryStatus::noHit;
        } else if (result.totalHitCount > output.size()) {
            result.status = CollisionQueryStatus::outputTooSmall;
            result.error = "collision query output span is too small";
        } else {
            result.status = CollisionQueryStatus::ready;
        }
        return result;
    }
}
