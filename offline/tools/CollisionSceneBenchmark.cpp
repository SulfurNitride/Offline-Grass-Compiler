#include "ogc/NormalizedCollisionSceneProvider.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

namespace
{
    constexpr std::uint32_t kSide = 32u;

    ogc::CollisionVec3 Point(float x, float y)
    {
        return { x, y, (x + y) * 0.03125F };
    }

    ogc::CollisionTriangle Triangle(std::uint64_t body, std::uint64_t index,
        ogc::CollisionVec3 a, ogc::CollisionVec3 b, ogc::CollisionVec3 c)
    {
        ogc::CollisionTriangle result{};
        result.key = { body, index };
        result.vertices = { a, b, c };
        result.bounds.minimum = result.bounds.maximum = a;
        for (const auto& point : result.vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                result.bounds.minimum[axis] = (std::min)(result.bounds.minimum[axis], point[axis]);
                result.bounds.maximum[axis] = (std::max)(result.bounds.maximum[axis], point[axis]);
            }
        }
        return result;
    }
}

// Project-authored sloped tile; this measures provider cost, not a native
// Skyrim workload or correctness of native scene conversion.
int main(int argc, char** argv)
{
    std::uint32_t count = 50000u;
    if (argc > 2) return 2;
    if (argc == 2) {
        const std::string_view argument{ argv[1] };
        const auto parsed = std::from_chars(argument.data(), argument.data() + argument.size(), count);
        if (parsed.ec != std::errc{} || parsed.ptr != argument.data() + argument.size() ||
            count == 0u || count > 1000000u) {
            std::cerr << "query count must be between 1 and 1000000\n";
            return 2;
        }
    }
    std::vector<ogc::CollisionTriangle> triangles;
    std::vector<ogc::NgioBodyMetadata> bodies;
    triangles.reserve(kSide * kSide * 2u);
    bodies.reserve(kSide * kSide);
    for (std::uint32_t y = 0u; y < kSide; ++y) {
        for (std::uint32_t x = 0u; x < kSide; ++x) {
            const auto body = static_cast<std::uint64_t>(y * kSide + x + 1u);
            const float left = static_cast<float>(x * 128u);
            const float bottom = static_cast<float>(y * 128u);
            const auto a = Point(left, bottom);
            const auto b = Point(left + 128.0F, bottom);
            const auto c = Point(left, bottom + 128.0F);
            const auto d = Point(left + 128.0F, bottom + 128.0F);
            triangles.push_back(Triangle(body, 1u, a, b, c));
            triangles.push_back(Triangle(body, 2u, b, d, c));
            bodies.push_back({ body, 0u, std::nullopt, std::nullopt });
        }
    }
    const ogc::GrassSceneCellIdentity identity{ { "Benchmark.esm", 1u }, { "Benchmark.esm", 2u }, { 0, 0 } };
    const std::array definitions{ ogc::NormalizedCollisionSceneDefinition{ identity, triangles, bodies } };
    ogc::NormalizedCollisionSceneProvider provider;
    const auto buildStart = std::chrono::steady_clock::now();
    const auto built = provider.Build(definitions);
    if (!built) {
        std::cerr << "scene build failed: " << built.error << '\n';
        return 1;
    }
    const auto buildSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - buildStart).count();
    std::cout << "triangles=" << triangles.size() << " bodies=" << bodies.size()
              << " build_seconds=" << buildSeconds << '\n';
    bool failed = false;
    for (const auto shape : { ogc::NgioCastShape::ray, ogc::NgioCastShape::capsule }) {
        std::uint32_t random = 284288u;
        std::uint64_t hits = 0u, candidates = 0u, checksum = 0u, errors = 0u, misses = 0u;
        const auto begin = std::chrono::steady_clock::now();
        for (std::uint32_t index = 0u; index < count; ++index) {
            random = random * 1664525u + 1013904223u;
            const float x = static_cast<float>(random & 0xFFFFu) * 0.0625F;
            random = random * 1664525u + 1013904223u;
            const float y = static_cast<float>(random & 0xFFFFu) * 0.0625F;
            const auto point = Point(x, y);
            ogc::NgioCastRequest request{};
            request.shape = shape;
            request.start = { x, y, point[2] + 16.0F };
            request.end = { x, y, point[2] - 16.0F };
            request.verticalSpan = 32.0F;
            if (shape == ogc::NgioCastShape::capsule) {
                request.capsuleRadius = 8.0F;
                request.halfExtents = { 8.0F, 8.0F, 16.0F };
            }
            const auto result = shape == ogc::NgioCastShape::ray ?
                provider.QueryRay(identity, request) : provider.QueryPhantom(identity, request);
            errors += result.status != ogc::NgioProviderStatus::ready && result.status != ogc::NgioProviderStatus::noHit;
            misses += result.status == ogc::NgioProviderStatus::noHit;
            hits += result.hits.size();
            candidates += result.narrowPhaseCandidateCount.value_or(0u);
            for (const auto& hit : result.hits) checksum += hit.bodyId;
        }
        const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        std::cout << "shape=" << (shape == ogc::NgioCastShape::ray ? "ray" : "capsule")
                  << " queries=" << count << " hits=" << hits << " misses=" << misses
                  << " errors=" << errors << " candidate_triangles=";
        if (shape == ogc::NgioCastShape::capsule) std::cout << candidates;
        else std::cout << "not-reported";
        std::cout << " body_checksum=" << checksum << " seconds=" << seconds
                  << " ns_per_query=" << seconds * 1.0e9 / count << '\n';
        failed = failed || errors != 0u || misses != 0u;
    }
    return failed ? 1 : 0;
}
