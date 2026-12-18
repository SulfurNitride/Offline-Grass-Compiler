#include "ogc/NormalizedCollisionSceneProvider.h"

#include "../src/CollisionCapsuleFilter.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <string_view>
#include <vector>

namespace
{
    struct Witness
    {
        std::string_view name;
        ogc::CollisionTriangle triangle;
        ogc::NgioCastRequest request;
        bool expectedHit;
        std::uint32_t expectedCandidates;
    };

    [[nodiscard]] bool ParseCount(const char* text, std::uint32_t maximum,
        std::uint32_t& value)
    {
        const std::string_view input{ text };
        const auto parsed = std::from_chars(input.data(), input.data() + input.size(), value);
        return parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() &&
            value > 0u && value <= maximum;
    }

    [[nodiscard]] ogc::CollisionTriangle Triangle(
        std::array<ogc::CollisionVec3, 3> vertices)
    {
        ogc::CollisionTriangle triangle{};
        triangle.key = { 1u, 1u };
        triangle.vertices = vertices;
        triangle.bounds = { vertices[0], vertices[0] };
        for (const auto& vertex : vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                triangle.bounds.minimum[axis] = std::min(
                    triangle.bounds.minimum[axis], vertex[axis]);
                triangle.bounds.maximum[axis] = std::max(
                    triangle.bounds.maximum[axis], vertex[axis]);
            }
        }
        return triangle;
    }

    [[nodiscard]] ogc::NgioCastRequest Request(ogc::CollisionVec3 start,
        ogc::CollisionVec3 end, float radius, float verticalSpan)
    {
        ogc::NgioCastRequest request{};
        request.shape = ogc::NgioCastShape::capsule;
        request.start = start;
        request.end = end;
        request.capsuleRadius = radius;
        request.verticalSpan = verticalSpan;
        request.halfExtents = { radius, radius, verticalSpan * 0.5F };
        return request;
    }

    [[nodiscard]] std::vector<Witness> MakeWitnesses()
    {
        std::vector<Witness> witnesses;
        const auto thin = Triangle({
            ogc::CollisionVec3{ 0.0F, 0.0F, 0.0F },
            ogc::CollisionVec3{ 32768.0F, 1.0F, 0.0F },
            ogc::CollisionVec3{ 65536.0F, 2.0F + 0x1p-20F, 0.0F } });
        witnesses.push_back({ "thin-coplanar-crossing", thin,
            Request({ -32768.0F, -1.0F - 0x1p-10F, 0.0F },
                { 98304.0F, 3.0F + 0x1p-11F, 0.0F }, 0x1p-20F, 2.0F), true, 1u });

        constexpr float length = 234.382537841796875F;
        constexpr float radius = 33.0634765625F;
        const auto tangent = Triangle({
            ogc::CollisionVec3{}, ogc::CollisionVec3{ length, 0.0F, 0.0F },
            ogc::CollisionVec3{ 0.0F, length, 0.0F } });
        const ogc::CollisionVec3 tangentStart{
            46.876506805419921875F, 46.876506805419921875F, radius };
        const ogc::CollisionVec3 tangentEnd{
            70.31475830078125F, 70.31475830078125F, radius };
        witnesses.push_back({ "nonintegral-face-tangent", tangent,
            Request(tangentStart, tangentEnd, radius, 2.0F), true, 1u });
        witnesses.push_back({ "one-ulp-below-tangent", tangent,
            Request(tangentStart, tangentEnd, std::nextafter(radius, 0.0F), 2.0F), false, 0u });

        const auto ordinary = Triangle({
            ogc::CollisionVec3{ 0.0F, 0.0F, 0.0F },
            ogc::CollisionVec3{ 128.0F, 0.0F, 0.0F },
            ogc::CollisionVec3{ 0.0F, 128.0F, 0.0F } });
        witnesses.push_back({ "ordinary-interior", ordinary,
            Request({ 40.0F, 40.0F, 80.0F }, { 40.0F, 40.0F, -16.0F },
                8.0F, 96.0F), true, 1u });
        witnesses.push_back({ "ordinary-bounds-miss", ordinary,
            Request({ 100.0F, 100.0F, 80.0F }, { 100.0F, 100.0F, -16.0F },
                8.0F, 96.0F), false, 1u });
        return witnesses;
    }

    [[nodiscard]] bool ValidResult(const ogc::NgioHitBatchResult& result,
        bool expectedHit, std::uint32_t expectedCandidates,
        const ogc::GrassSceneCellIdentity& identity)
    {
        return result.status == (expectedHit ? ogc::NgioProviderStatus::ready :
                ogc::NgioProviderStatus::noHit) && result.reportedIdentity != nullptr &&
            *result.reportedIdentity == identity && result.error.empty() &&
            result.hits.size() == (expectedHit ? 1u : 0u) &&
            result.bodies.size() == (expectedHit ? 1u : 0u) &&
            result.narrowPhaseCandidateCount == expectedCandidates &&
            (!expectedHit || result.hits[0].bodyId == 1u);
    }
}

// Diagnostic filter inspection happens outside the timed provider loop.
int main(int argc, char** argv)
{
    std::uint32_t count = 2000u;
    std::uint32_t repetitions = 3u;
    if (argc > 3 || (argc >= 2 && !ParseCount(argv[1], 10000u, count)) ||
        (argc == 3 && !ParseCount(argv[2], 9u, repetitions))) {
        std::cerr << "usage: offline_collision_predicate_scene_benchmark [count=2000 (1..10000)] [repetitions=3 (1..9)]\n";
        return 2;
    }
    const ogc::GrassSceneCellIdentity identity{
        { "PredicateBenchmark.esm", 1u }, { "PredicateBenchmark.esm", 2u }, { 0, 0 } };
    const std::array bodies{ ogc::NgioBodyMetadata{ 1u, 0u, std::nullopt, std::nullopt } };
    for (const auto& witness : MakeWitnesses()) {
        const std::array triangles{ witness.triangle };
        const std::array definitions{
            ogc::NormalizedCollisionSceneDefinition{ identity, triangles, bodies } };
        ogc::NormalizedCollisionSceneProvider provider;
        const auto buildStart = std::chrono::steady_clock::now();
        const auto built = provider.Build(definitions);
        const auto buildSeconds = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - buildStart).count();
        if (!built) {
            std::cerr << "scene build failed for " << witness.name << ": " << built.error << '\n';
            return 1;
        }
        const ogc::CollisionCapsule capsule{ witness.request.start,
            witness.request.end, witness.request.capsuleRadius };
        const auto certificate = ogc::detail::CollisionCapsuleFilter(
            capsule, witness.triangle).Evaluate();
        const auto classification = ogc::ClassifyNormalizedCapsuleTriangleOverlap(
            capsule, witness.triangle);
        const auto expectedClass = witness.expectedHit ?
            ogc::CollisionCapsuleOverlapStatus::overlap :
            ogc::CollisionCapsuleOverlapStatus::noOverlap;
        if (classification.status != expectedClass ||
            (certificate && *certificate != expectedClass)) {
            std::cerr << "kernel classification failed for " << witness.name << '\n';
            return 1;
        }
        for (std::uint32_t index = 0u; index < count; ++index) {
            const auto result = provider.QueryPhantom(identity, witness.request);
            if (!ValidResult(result, witness.expectedHit,
                    witness.expectedCandidates, identity)) {
                std::cerr << "provider preflight failed for " << witness.name
                          << " index=" << index << " status="
                          << static_cast<unsigned>(result.status) << " candidates="
                          << result.narrowPhaseCandidateCount.value_or(0u) << '\n';
                return 1;
            }
        }
        std::vector<double> durations;
        durations.reserve(repetitions);
        for (std::uint32_t repetition = 0u; repetition < repetitions; ++repetition) {
            std::uint64_t hits = 0u;
            std::uint64_t misses = 0u;
            std::uint64_t candidates = 0u;
            const auto begin = std::chrono::steady_clock::now();
            for (std::uint32_t index = 0u; index < count; ++index) {
                const auto result = provider.QueryPhantom(identity, witness.request);
                hits += result.hits.size();
                misses += result.status == ogc::NgioProviderStatus::noHit;
                candidates += result.narrowPhaseCandidateCount.value_or(0u);
            }
            durations.push_back(std::chrono::duration<double>(
                std::chrono::steady_clock::now() - begin).count());
            if (hits != (witness.expectedHit ? count : 0u) ||
                misses != (witness.expectedHit ? 0u : count) ||
                candidates != count * witness.expectedCandidates) {
                std::cerr << "timed result changed for " << witness.name << '\n';
                return 1;
            }
        }
        std::sort(durations.begin(), durations.end());
        std::cout << "witness=" << witness.name << " class="
                  << (witness.expectedHit ? "hit" : "miss") << " direct_kernel_filter="
                  << (certificate ? "interval-certificate" : "exact-fallback")
                  << " inferred_provider_filter="
                  << (witness.expectedCandidates == 0u ? "not-reached" :
                      (certificate ? "interval-certificate" : "exact-fallback"))
                  << " queries=" << count << " repetitions=" << repetitions
                  << " candidate_triangles=" << count * witness.expectedCandidates
                  << " build_seconds=" << buildSeconds
                  << " min_ns_per_query=" << durations.front() * 1.0e9 / count
                  << " median_ns_per_query=" << durations[durations.size() / 2u] * 1.0e9 / count
                  << " max_ns_per_query=" << durations.back() * 1.0e9 / count << '\n';
    }
    return 0;
}
