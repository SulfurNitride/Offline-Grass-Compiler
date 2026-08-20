#pragma once

#include "ogc/CollisionGeometry.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    struct CollisionBvhLimits
    {
        // These are defensive offline compiler limits, not format limits.
        std::size_t maximumTriangles{ 1024u * 1024u };
        std::size_t maximumNodes{ 2u * 1024u * 1024u };
        std::size_t leafTriangleCount{ 4u };
    };

    enum class CollisionBvhStatus : std::uint8_t
    {
        ready,
        emptyGeometry,
        invalidInput,
        nonFiniteCoordinate,
        malformedBounds,
        degenerateTriangle,
        duplicateIdentity,
        arithmeticOverflow,
        resourceLimit,
        allocationFailure,
        unsupportedRepresentation,
    };

    struct CollisionBvhBuildResult
    {
        CollisionBvhStatus status{ CollisionBvhStatus::invalidInput };
        std::size_t triangleIndex{};
        CollisionTriangleKey key{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CollisionBvhStatus::ready;
        }
    };

    enum class CollisionEndpointPolicy : std::uint8_t
    {
        inclusive,
        excludeStart,
        excludeEnd,
        exclusive,
        unknown,
    };

    enum class CollisionBackfacePolicy : std::uint8_t
    {
        twoSided,
        frontFaceOnly,
        unknown,
    };

    // Unknown is intentionally the default. The normalized policy below is
    // an explicit convention, not a claim about Skyrim/Havok endpoint or
    // backface behavior.
    struct CollisionRayQueryOptions
    {
        CollisionEndpointPolicy endpointPolicy{
            CollisionEndpointPolicy::unknown };
        CollisionBackfacePolicy backfacePolicy{
            CollisionBackfacePolicy::unknown };
    };

    [[nodiscard]] constexpr CollisionRayQueryOptions
        MakeNormalizedCollisionRayQueryOptions() noexcept
    {
        return {
            CollisionEndpointPolicy::inclusive,
            CollisionBackfacePolicy::twoSided };
    }

    struct CollisionRay
    {
        CollisionVec3 start{};
        CollisionVec3 end{};
    };

    struct CollisionHit
    {
        float fraction{};
        CollisionVec3 position{};
        CollisionVec3 normal{};
        CollisionTriangleKey key{};
    };

    enum class CollisionQueryStatus : std::uint8_t
    {
        ready,
        noHit,
        invalidInput,
        unsupported,
        outputTooSmall,
        arithmeticOverflow,
        resourceLimit,
    };

    struct CollisionQueryResult
    {
        CollisionQueryStatus status{ CollisionQueryStatus::invalidInput };
        std::size_t hitCount{};
        // totalHitCount is populated even when outputTooSmall is returned.
        std::size_t totalHitCount{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CollisionQueryStatus::ready ||
                status == CollisionQueryStatus::noHit;
        }
    };

    struct CollisionBvhNode
    {
        CollisionAabb bounds{};
        std::uint32_t first{};
        std::uint32_t count{};
        std::uint32_t left{};
        std::uint32_t right{};

        [[nodiscard]] bool IsLeaf() const noexcept
        {
            return count != 0u;
        }
    };

    class CollisionBvh
    {
    public:
        [[nodiscard]] CollisionBvhBuildResult Build(
            std::span<const CollisionTriangle> triangles,
            const CollisionBvhLimits& limits = {});

        [[nodiscard]] CollisionQueryResult Query(
            const CollisionRay& ray,
            std::span<CollisionHit> output,
            const CollisionRayQueryOptions& options = {}) const;

        [[nodiscard]] CollisionQueryResult QueryClosest(
            const CollisionRay& ray,
            CollisionHit& output,
            const CollisionRayQueryOptions& options = {}) const;

        [[nodiscard]] bool Empty() const noexcept
        {
            return triangles_.empty();
        }

        [[nodiscard]] bool Ready() const noexcept
        {
            return built_;
        }

        [[nodiscard]] std::span<const CollisionTriangle> Triangles()
            const noexcept
        {
            return triangles_;
        }

        [[nodiscard]] std::span<const CollisionBvhNode> Nodes()
            const noexcept
        {
            return nodes_;
        }

        // Primitive indices in leaf order. This is exposed for byte/field
        // deterministic-layout tests and remains stable across input shuffles
        // when keys are stable.
        [[nodiscard]] std::span<const std::uint32_t> PrimitiveOrder()
            const noexcept
        {
            return primitiveOrder_;
        }

    private:
        std::vector<CollisionTriangle> triangles_;
        std::vector<CollisionBvhNode> nodes_;
        std::vector<std::uint32_t> primitiveOrder_;
        std::size_t maximumNodes_{ 0u };
        bool built_{ false };
    };

    // Reference implementation used by differential tests and by future
    // adapters that want a bounded, acceleration-independent check. It uses
    // exactly the same explicit normalized policies and validation rules as
    // CollisionBvh::Query, but never depends on BVH layout.
    [[nodiscard]] CollisionQueryResult QueryCollisionTrianglesBruteForce(
        std::span<const CollisionTriangle> triangles,
        const CollisionRay& ray,
        std::span<CollisionHit> output,
        const CollisionRayQueryOptions& options = {});
}
