#include "ogc/CollisionBvh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    const auto kNormalizedOptions =
        ogc::MakeNormalizedCollisionRayQueryOptions();

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    ogc::CollisionTriangle MakeTriangle(
        std::uint64_t body,
        std::uint64_t triangle,
        ogc::CollisionVec3 first,
        ogc::CollisionVec3 second,
        ogc::CollisionVec3 third)
    {
        ogc::CollisionTriangle result{};
        result.key = { body, triangle };
        result.vertices = { first, second, third };
        result.bounds.minimum = first;
        result.bounds.maximum = first;
        for (const auto& vertex : result.vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                result.bounds.minimum[axis] = std::min(
                    result.bounds.minimum[axis], vertex[axis]);
                result.bounds.maximum[axis] = std::max(
                    result.bounds.maximum[axis], vertex[axis]);
            }
        }
        return result;
    }

    ogc::CollisionTriangle MakeHorizontal(
        std::uint64_t body,
        std::uint64_t triangle,
        float z,
        float offset)
    {
        return MakeTriangle(
            body,
            triangle,
            { offset, offset, z },
            { offset + 0.75f, offset, z },
            { offset, offset + 0.75f, z });
    }

    ogc::CollisionRay VerticalRay(float bottom, float top)
    {
        return { { 0.25f, 0.25f, bottom }, { 0.25f, 0.25f, top } };
    }

    void RequireSameHit(
        const ogc::CollisionHit& left,
        const ogc::CollisionHit& right)
    {
        Require(left.fraction == right.fraction, "hit fractions agree");
        Require(left.position == right.position, "hit positions agree");
        Require(left.normal == right.normal, "hit normals agree");
        Require(left.key == right.key, "hit identities agree");
    }

    void TestDeterministicBuildAndQuery()
    {
        const auto first = MakeHorizontal(2u, 8u, 0.0f, 0.0f);
        const auto second = MakeHorizontal(1u, 4u, 1.0f, 0.0f);
        const auto third = MakeHorizontal(2u, 3u, 2.0f, 0.0f);
        const auto fourth = MakeHorizontal(5u, 1u, 0.5f, 2.0f);
        const std::array source{ first, second, third, fourth };
        ogc::CollisionBvh original;
        ogc::CollisionBvh repeated;
        ogc::CollisionBvh shuffled;
        const auto originalResult = original.Build(source);
        const auto repeatedResult = repeated.Build(source);
        const std::array shuffledInput{ third, first, fourth, second };
        const auto shuffledResult = shuffled.Build(shuffledInput);
        Require(originalResult.status == ogc::CollisionBvhStatus::ready,
            "first deterministic build succeeds");
        Require(repeatedResult.status == ogc::CollisionBvhStatus::ready,
            "repeated deterministic build succeeds");
        Require(shuffledResult.status == ogc::CollisionBvhStatus::ready,
            "shuffled deterministic build succeeds");
        Require(original.Triangles().size() == repeated.Triangles().size(),
            "repeated triangle count agrees");
        Require(original.Triangles().size() == shuffled.Triangles().size(),
            "shuffled triangle count agrees");
        for (std::size_t index = 0u; index < original.Triangles().size(); ++index) {
            Require(original.Triangles()[index].key == repeated.Triangles()[index].key,
                "repeated canonical key order agrees");
            Require(original.Triangles()[index].key == shuffled.Triangles()[index].key,
                "shuffled canonical key order agrees");
        }
        Require(original.Nodes().size() == repeated.Nodes().size(),
            "repeated node count agrees");
        Require(original.Nodes().size() == shuffled.Nodes().size(),
            "shuffled node count agrees");
        for (std::size_t index = 0u; index < original.Nodes().size(); ++index) {
            const auto& left = original.Nodes()[index];
            const auto& right = repeated.Nodes()[index];
            const auto& shuffledNode = shuffled.Nodes()[index];
            Require(left.bounds == right.bounds && left.first == right.first &&
                    left.count == right.count && left.left == right.left &&
                    left.right == right.right,
                "repeated node fields agree");
            Require(left.bounds == shuffledNode.bounds &&
                    left.first == shuffledNode.first &&
                    left.count == shuffledNode.count && left.left == shuffledNode.left &&
                    left.right == shuffledNode.right,
                "shuffled node fields agree");
        }
        Require(original.PrimitiveOrder().size() == shuffled.PrimitiveOrder().size(),
            "shuffled primitive count agrees");
        for (std::size_t index = 0u; index < original.PrimitiveOrder().size(); ++index) {
            Require(original.PrimitiveOrder()[index] == shuffled.PrimitiveOrder()[index],
                "shuffled primitive order agrees");
        }

        std::array<ogc::CollisionHit, 8> bvhHits{};
        std::array<ogc::CollisionHit, 8> bruteHits{};
        const auto bvhQuery = original.Query(
            VerticalRay(-1.0f, 3.0f), bvhHits, kNormalizedOptions);
        const auto bruteQuery = ogc::QueryCollisionTrianglesBruteForce(
            source, VerticalRay(-1.0f, 3.0f), bruteHits, kNormalizedOptions);
        Require(bvhQuery.status == ogc::CollisionQueryStatus::ready,
            "BVH query succeeds");
        Require(bruteQuery.status == ogc::CollisionQueryStatus::ready,
            "brute-force query succeeds");
        Require(bvhQuery.hitCount == 3u && bruteQuery.hitCount == 3u,
            "three vertical hits are returned");
        for (std::size_t index = 0u; index < bvhQuery.hitCount; ++index) {
            RequireSameHit(bvhHits[index], bruteHits[index]);
        }
        ogc::CollisionHit closest{};
        const auto closestResult = original.QueryClosest(
            VerticalRay(-1.0f, 3.0f), closest, kNormalizedOptions);
        Require(closestResult.status == ogc::CollisionQueryStatus::ready &&
                closest.key == (ogc::CollisionTriangleKey{ 2u, 8u }),
            "closest hit is stable by fraction then key");
    }

    void TestHitPoliciesAndTies()
    {
        const auto lower = MakeHorizontal(9u, 2u, 0.0f, 0.0f);
        const auto upper = MakeHorizontal(3u, 5u, 1.0f, 0.0f);
        const auto sameFractionA = MakeHorizontal(20u, 9u, 0.5f, 0.0f);
        const auto sameFractionB = MakeHorizontal(10u, 9u, 0.5f, 0.0f);
        const std::array triangles{ lower, upper, sameFractionA, sameFractionB };
        ogc::CollisionBvh bvh;
        Require(static_cast<bool>(bvh.Build(triangles)), "policy BVH build succeeds");

        std::array<ogc::CollisionHit, 8> hits{};
        const auto all = bvh.Query(
            VerticalRay(-1.0f, 2.0f), hits, kNormalizedOptions);
        Require(all.status == ogc::CollisionQueryStatus::ready &&
                all.hitCount == 4u,
            "multiple policy hits are returned");
        Require(hits[1].key == (ogc::CollisionTriangleKey{ 10u, 9u }) &&
                hits[2].key == (ogc::CollisionTriangleKey{ 20u, 9u }),
            "exact fraction ties use stable identity order");

        auto startRay = VerticalRay(0.0f, 1.0f);
        const auto startInclusive = bvh.Query(
            startRay, hits, kNormalizedOptions);
        Require(startInclusive.hitCount == 4u,
            "inclusive start endpoint is accepted");
        ogc::CollisionRayQueryOptions excludeStart{};
        excludeStart.endpointPolicy = ogc::CollisionEndpointPolicy::excludeStart;
        excludeStart.backfacePolicy = ogc::CollisionBackfacePolicy::twoSided;
        const auto startExcluded = bvh.Query(startRay, hits, excludeStart);
        Require(startExcluded.hitCount == 3u,
            "excluded start endpoint is rejected");

        auto endRay = VerticalRay(0.0f, 1.0f);
        ogc::CollisionRayQueryOptions excludeEnd{};
        excludeEnd.endpointPolicy = ogc::CollisionEndpointPolicy::excludeEnd;
        excludeEnd.backfacePolicy = ogc::CollisionBackfacePolicy::twoSided;
        const auto endExcluded = bvh.Query(endRay, hits, excludeEnd);
        Require(endExcluded.hitCount == 3u,
            "excluded end endpoint is rejected");

        ogc::CollisionRayQueryOptions unknown{};
        unknown.backfacePolicy = ogc::CollisionBackfacePolicy::unknown;
        const auto unsupported = bvh.Query(startRay, hits, unknown);
        Require(unsupported.status == ogc::CollisionQueryStatus::unsupported,
            "unknown backface semantics fail closed");

        const auto downward = MakeTriangle(
            30u,
            1u,
            { 0.0f, 0.0f, 0.0f },
            { 1.0f, 0.0f, 0.0f },
            { 0.0f, 1.0f, 0.0f });
        ogc::CollisionBvh one;
        Require(static_cast<bool>(one.Build(std::array{ downward })),
            "backface BVH build succeeds");
        ogc::CollisionRayQueryOptions frontFace{};
        frontFace.endpointPolicy = ogc::CollisionEndpointPolicy::inclusive;
        frontFace.backfacePolicy = ogc::CollisionBackfacePolicy::frontFaceOnly;
        const auto frontHit = one.Query(VerticalRay(-1.0f, 1.0f), hits, frontFace);
        const auto backHit = one.Query(VerticalRay(1.0f, -1.0f), hits, frontFace);
        Require(frontHit.status == ogc::CollisionQueryStatus::noHit &&
                backHit.status == ogc::CollisionQueryStatus::ready,
            "explicit front-face policy is deterministic");
        const auto backTwoSided = one.Query(
            VerticalRay(1.0f, -1.0f), hits, kNormalizedOptions);
        Require(backTwoSided.status == ogc::CollisionQueryStatus::ready,
            "explicit two-sided policy accepts back face");
    }

    void TestMalformedAndBoundedInputs()
    {
        auto valid = MakeHorizontal(1u, 1u, 0.0f, 0.0f);
        auto nonFinite = valid;
        nonFinite.vertices[1][0] = std::numeric_limits<float>::quiet_NaN();
        auto malformedBounds = valid;
        malformedBounds.bounds.minimum[0] = 4.0f;
        auto degenerate = valid;
        degenerate.vertices[2] = degenerate.vertices[1];

        ogc::CollisionBvh bvh;
        std::array<ogc::CollisionHit, 8> stateHits{};
        const auto neverBuilt = bvh.Query(
            VerticalRay(-1.0f, 1.0f), stateHits, kNormalizedOptions);
        Require(neverBuilt.status == ogc::CollisionQueryStatus::unsupported &&
                !bvh.Ready(),
            "never-built BVH fails closed");
        ogc::CollisionHit stateClosest{};
        const auto neverBuiltClosest = bvh.QueryClosest(
            VerticalRay(-1.0f, 1.0f), stateClosest, kNormalizedOptions);
        Require(neverBuiltClosest.status ==
                    ogc::CollisionQueryStatus::unsupported,
            "never-built closest query fails closed");
        auto result = bvh.Build(std::array{ nonFinite });
        Require(result.status == ogc::CollisionBvhStatus::nonFiniteCoordinate,
            "non-finite geometry is rejected");
        Require(bvh.Empty() && !bvh.Ready(),
            "failed build clears reusable BVH state");
        const auto afterFailedBuild = bvh.Query(
            VerticalRay(-1.0f, 1.0f), stateHits, kNormalizedOptions);
        Require(afterFailedBuild.status == ogc::CollisionQueryStatus::unsupported,
            "post-failed-build query fails closed");
        result = bvh.Build(std::array{ malformedBounds });
        Require(result.status == ogc::CollisionBvhStatus::malformedBounds,
            "malformed bounds are rejected");
        result = bvh.Build(std::array{ degenerate });
        Require(result.status == ogc::CollisionBvhStatus::degenerateTriangle,
            "degenerate triangles are rejected");
        auto duplicate = valid;
        duplicate = MakeHorizontal(1u, 1u, 3.0f, 0.0f);
        result = bvh.Build(std::array{ valid, duplicate });
        Require(result.status == ogc::CollisionBvhStatus::duplicateIdentity,
            "duplicate stable identities are rejected");

        const std::array validMany{
            MakeHorizontal(1u, 1u, 0.0f, 0.0f),
            MakeHorizontal(1u, 2u, 1.0f, 0.0f),
            MakeHorizontal(1u, 3u, 2.0f, 0.0f),
            MakeHorizontal(1u, 4u, 3.0f, 0.0f),
            MakeHorizontal(1u, 5u, 4.0f, 0.0f) };
        ogc::CollisionBvhLimits limits{};
        limits.maximumNodes = 1u;
        result = bvh.Build(validMany, limits);
        Require(result.status == ogc::CollisionBvhStatus::resourceLimit,
            "node resource limit is enforced");
        const auto empty = bvh.Build(std::span<const ogc::CollisionTriangle>{});
        Require(empty.status == ogc::CollisionBvhStatus::emptyGeometry,
            "empty geometry is rejected");

        std::array<ogc::CollisionHit, 1> tinyOutput{};
        Require(static_cast<bool>(bvh.Build(validMany)),
            "bounded test rebuild succeeds");
        Require(bvh.Ready(), "successful build marks BVH ready");
        const auto defaultPolicy = bvh.Query(
            VerticalRay(100.0f, 101.0f), stateHits);
        Require(defaultPolicy.status == ogc::CollisionQueryStatus::unsupported,
            "default unknown query policy fails closed");
        auto invalidEndpoint = kNormalizedOptions;
        invalidEndpoint.endpointPolicy =
            static_cast<ogc::CollisionEndpointPolicy>(0x7Fu);
        const auto invalidEndpointResult = bvh.Query(
            VerticalRay(-1.0f, 5.0f), stateHits, invalidEndpoint);
        Require(invalidEndpointResult.status ==
                    ogc::CollisionQueryStatus::unsupported,
            "invalid endpoint enum fails closed");
        auto invalidBackface = kNormalizedOptions;
        invalidBackface.backfacePolicy =
            static_cast<ogc::CollisionBackfacePolicy>(0x7Fu);
        const auto invalidBackfaceResult = bvh.Query(
            VerticalRay(-1.0f, 5.0f), stateHits, invalidBackface);
        Require(invalidBackfaceResult.status ==
                    ogc::CollisionQueryStatus::unsupported,
            "invalid backface enum fails closed");
        const auto successfulMiss = bvh.Query(
            { { 100.0f, 100.0f, -1.0f }, { 100.0f, 100.0f, 5.0f } },
            stateHits,
            kNormalizedOptions);
        Require(successfulMiss.status == ogc::CollisionQueryStatus::noHit,
            "successful empty-hit query remains noHit");
        const auto tooSmall = bvh.Query(
            VerticalRay(-1.0f, 5.0f), tinyOutput, kNormalizedOptions);
        Require(tooSmall.status == ogc::CollisionQueryStatus::outputTooSmall &&
                tooSmall.totalHitCount == 5u && tooSmall.hitCount == 1u,
            "bounded query output reports truncation");
        const auto badRay = bvh.Query(
            { { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f } },
            tinyOutput,
            kNormalizedOptions);
        Require(badRay.status == ogc::CollisionQueryStatus::invalidInput,
            "zero-length ray is rejected");

        const auto extreme = std::numeric_limits<float>::max() / 4.0f;
        const auto extremeTriangle = MakeTriangle(
            99u,
            1u,
            { -extreme, -extreme, 0.0f },
            { extreme, -extreme, 0.0f },
            { -extreme, extreme, 0.0f });
        ogc::CollisionBvh extremeBvh;
        Require(static_cast<bool>(extremeBvh.Build(
                    std::array{ extremeTriangle })),
            "finite extreme-coordinate geometry builds");
        std::array<ogc::CollisionHit, 2> extremeHits{};
        const auto extremeQuery = extremeBvh.Query(
            { { 0.0f, 0.0f, -extreme }, { 0.0f, 0.0f, extreme } },
            extremeHits,
            kNormalizedOptions);
        Require(extremeQuery.status == ogc::CollisionQueryStatus::ready &&
                extremeQuery.hitCount == 1u,
            "finite extreme-coordinate query remains supported");
    }

    void TestRandomizedDifferential()
    {
        std::mt19937 generator(0x4F474342u);
        std::uniform_real_distribution<float> position(-10.0f, 10.0f);
        std::vector<ogc::CollisionTriangle> triangles;
        triangles.reserve(192u);
        // A fixed stack of broad triangles guarantees actual interior and
        // multi-hit coverage; the remaining corpus retains randomized shape
        // and placement coverage.
        for (std::uint64_t index = 0u; index < 32u; ++index) {
            triangles.push_back(MakeTriangle(
                0u,
                index,
                { -2.0f, -2.0f, -8.0f + static_cast<float>(index) * 0.5f },
                { 2.0f, -2.0f, -8.0f + static_cast<float>(index) * 0.5f },
                { -2.0f, 2.0f, -8.0f + static_cast<float>(index) * 0.5f }));
        }
        for (std::uint64_t index = 32u; index < 192u; ++index) {
            const auto x = position(generator);
            const auto y = position(generator);
            const auto z = position(generator);
            triangles.push_back(MakeTriangle(
                index / 16u,
                index,
                { x, y, z },
                { x + 0.1f, y + 0.03f, z + 0.02f },
                { x - 0.04f, y + 0.11f, z + 0.07f }));
        }
        ogc::CollisionBvh bvh;
        ogc::CollisionBvhLimits limits{};
        limits.leafTriangleCount = 3u;
        Require(static_cast<bool>(bvh.Build(triangles, limits)),
            "random BVH build succeeds");
        std::array<ogc::CollisionHit, 256> bvhHits{};
        std::array<ogc::CollisionHit, 256> bruteHits{};
        std::size_t observedHitCount = 0u;
        for (std::size_t queryIndex = 0u; queryIndex < 256u; ++queryIndex) {
            ogc::CollisionRay ray{};
            if (queryIndex % 2u == 0u) {
                // x+y is strictly below zero, so this point is interior to
                // every broad triangle in the deterministic stack.
                const auto coordinate =
                    -1.0f + static_cast<float>(queryIndex % 20u) * 0.01f;
                ray = {
                    { coordinate, coordinate, -20.0f },
                    { coordinate, coordinate, 20.0f } };
            } else {
                ray = {
                    { position(generator), position(generator), -20.0f },
                    { position(generator), position(generator), 20.0f } };
            }
            const auto bvhResult = bvh.Query(ray, bvhHits, kNormalizedOptions);
            const auto bruteResult = ogc::QueryCollisionTrianglesBruteForce(
                triangles, ray, bruteHits, kNormalizedOptions);
            Require(bvhResult.status == bruteResult.status,
                "random BVH and brute statuses agree");
            Require(bvhResult.hitCount == bruteResult.hitCount &&
                    bvhResult.totalHitCount == bruteResult.totalHitCount,
                "random BVH and brute hit counts agree");
            observedHitCount += bvhResult.totalHitCount;
            for (std::size_t hitIndex = 0u; hitIndex < bvhResult.hitCount;
                 ++hitIndex) {
                RequireSameHit(bvhHits[hitIndex], bruteHits[hitIndex]);
            }
        }
        Require(observedHitCount >= 4096u,
            "differential corpus contains substantial actual hits");
    }
}

int main()
{
    TestDeterministicBuildAndQuery();
    TestHitPoliciesAndTies();
    TestMalformedAndBoundedInputs();
    TestRandomizedDifferential();
    std::cout << "All collision BVH tests passed\n";
    return EXIT_SUCCESS;
}
