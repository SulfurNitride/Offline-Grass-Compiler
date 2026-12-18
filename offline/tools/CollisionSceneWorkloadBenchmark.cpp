#include "ogc/NormalizedCollisionSceneProvider.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

namespace
{
    constexpr std::uint32_t kSide = 32u;
    constexpr std::uint32_t kCells = kSide * kSide;
    constexpr std::uint32_t kCellWidth = 128u;
    constexpr std::uint32_t kSeed = 284290u;

    enum class Workload { interiorHit, triangleBoundsMiss, aboveScene, outsideScene };

    constexpr std::array kWorkloads{
        Workload::interiorHit, Workload::triangleBoundsMiss,
        Workload::aboveScene, Workload::outsideScene };

    [[nodiscard]] std::string_view WorkloadName(Workload workload)
    {
        switch (workload) {
        case Workload::interiorHit: return "interior-hit";
        case Workload::triangleBoundsMiss: return "triangle-bounds-miss";
        case Workload::aboveScene: return "above-scene";
        case Workload::outsideScene: return "outside-scene";
        }
        return "invalid";
    }

    [[nodiscard]] std::string_view ShapeName(ogc::NgioCastShape shape)
    {
        return shape == ogc::NgioCastShape::ray ? "ray" : "capsule";
    }

    [[nodiscard]] bool ParseCount(const char* text, std::uint32_t maximum,
        std::uint32_t& value)
    {
        const std::string_view input{ text };
        const auto parsed = std::from_chars(input.data(), input.data() + input.size(), value);
        return parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() &&
            value > 0u && value <= maximum;
    }

    [[nodiscard]] ogc::CollisionTriangle Triangle(std::uint64_t body,
        float x, float y, float z)
    {
        ogc::CollisionTriangle triangle{};
        triangle.key = { body, 1u };
        triangle.vertices = {
            ogc::CollisionVec3{ x, y, z },
            ogc::CollisionVec3{ x + 128.0F, y, z },
            ogc::CollisionVec3{ x, y + 128.0F, z } };
        triangle.bounds = { { x, y, z }, { x + 128.0F, y + 128.0F, z } };
        return triangle;
    }

    struct QueryFixture
    {
        ogc::NgioCastRequest request{};
        std::uint32_t cell{};
    };

    [[nodiscard]] QueryFixture MakeQuery(Workload workload,
        ogc::NgioCastShape shape, std::uint32_t& random)
    {
        random = random * 1664525u + 1013904223u;
        const std::uint32_t cell = random & (kCells - 1u);
        const float left = static_cast<float>((cell % kSide) * kCellWidth);
        const float bottom = static_cast<float>((cell / kSide) * kCellWidth);
        const float local = workload == Workload::triangleBoundsMiss ? 100.0F : 40.0F;
        const float x = workload == Workload::outsideScene ? -256.0F : left + local;
        const float y = workload == Workload::outsideScene ? -256.0F : bottom + local;
        const float start = workload == Workload::aboveScene ? 256.0F : 80.0F;
        const float end = workload == Workload::aboveScene ? 128.0F : -16.0F;
        ogc::NgioCastRequest request{};
        request.shape = shape;
        request.start = { x, y, start };
        request.end = { x, y, end };
        request.verticalSpan = start - end;
        if (shape == ogc::NgioCastShape::capsule) {
            request.capsuleRadius = 8.0F;
            request.halfExtents = { 8.0F, 8.0F, request.verticalSpan * 0.5F };
        }
        return { request, cell };
    }

    struct Totals
    {
        std::uint64_t hits{};
        std::uint64_t misses{};
        std::uint64_t errors{};
        std::uint64_t candidates{};
        std::uint64_t bodyChecksum{};

        [[nodiscard]] bool operator==(const Totals&) const = default;
    };

    void Accumulate(Totals& totals, const ogc::NgioHitBatchResult& result)
    {
        totals.hits += result.hits.size();
        totals.misses += result.status == ogc::NgioProviderStatus::noHit;
        totals.errors += result.status != ogc::NgioProviderStatus::noHit &&
            result.status != ogc::NgioProviderStatus::ready;
        totals.candidates += result.narrowPhaseCandidateCount.value_or(0u);
        for (const auto& hit : result.hits) totals.bodyChecksum += hit.bodyId;
    }

    [[nodiscard]] bool Validate(const ogc::NgioHitBatchResult& result,
        Workload workload, ogc::NgioCastShape shape, std::uint32_t layers,
        std::uint32_t cell, const ogc::GrassSceneCellIdentity& identity)
    {
        const bool expectedHit = workload == Workload::interiorHit;
        if (result.status != (expectedHit ? ogc::NgioProviderStatus::ready :
                ogc::NgioProviderStatus::noHit) || result.reportedIdentity == nullptr ||
            *result.reportedIdentity != identity || !result.error.empty() ||
            result.hits.size() != (expectedHit ? layers : 0u) ||
            result.bodies.size() != (expectedHit ? layers * kCells : 0u)) {
            return false;
        }
        if (shape == ogc::NgioCastShape::capsule) {
            const std::size_t expectedCandidates =
                (workload == Workload::interiorHit ||
                 workload == Workload::triangleBoundsMiss) ? layers : 0u;
            if (result.narrowPhaseCandidateCount != expectedCandidates) return false;
        } else if (result.narrowPhaseCandidateCount) {
            return false;
        }
        std::array<bool, 16> seen{};
        for (std::size_t index = 0u; index < result.hits.size(); ++index) {
            const auto& hit = result.hits[index];
            if (hit.bodyId == 0u || hit.collectorOrder != index + 1u ||
                hit.geometryKind != (shape == ogc::NgioCastShape::ray ?
                    ogc::NgioHitGeometryKind::rayContact :
                    ogc::NgioHitGeometryKind::phantomBodyPair)) {
                return false;
            }
            const auto layer = static_cast<std::size_t>((hit.bodyId - 1u) / kCells);
            const auto bodyCell = static_cast<std::uint32_t>((hit.bodyId - 1u) % kCells);
            if (layer >= layers || bodyCell != cell || seen[layer]) return false;
            seen[layer] = true;
        }
        for (std::uint32_t layer = 0u; layer < layers; ++layer) {
            if (seen[layer] != expectedHit) return false;
        }
        return true;
    }

    [[nodiscard]] ogc::NgioHitBatchResult Query(
        ogc::NormalizedCollisionSceneProvider& provider,
        const ogc::GrassSceneCellIdentity& identity,
        const ogc::NgioCastRequest& request)
    {
        return request.shape == ogc::NgioCastShape::ray ?
            provider.QueryRay(identity, request) : provider.QueryPhantom(identity, request);
    }
}

// A correctness-gated synthetic workload study. Timings include request
// construction and result consumption, but exclude fixture verification.
int main(int argc, char** argv)
{
    std::uint32_t count = 2000u;
    std::uint32_t repetitions = 3u;
    if (argc > 3 || (argc >= 2 && !ParseCount(argv[1], 10000u, count)) ||
        (argc == 3 && !ParseCount(argv[2], 9u, repetitions))) {
        std::cerr << "usage: offline_collision_scene_workload_benchmark [count=2000 (1..10000)] [repetitions=3 (1..9)]\n";
        return 2;
    }
    const ogc::GrassSceneCellIdentity identity{
        { "Benchmark.esm", 1u }, { "Benchmark.esm", 2u }, { 0, 0 } };
    for (const std::uint32_t layers : { 1u, 4u, 16u }) {
        std::vector<ogc::CollisionTriangle> triangles;
        std::vector<ogc::NgioBodyMetadata> bodies;
        triangles.reserve(layers * kCells);
        bodies.reserve(layers * kCells);
        for (std::uint32_t layer = 0u; layer < layers; ++layer) {
            for (std::uint32_t cell = 0u; cell < kCells; ++cell) {
                const auto body = static_cast<std::uint64_t>(layer * kCells + cell + 1u);
                const float x = static_cast<float>((cell % kSide) * kCellWidth);
                const float y = static_cast<float>((cell / kSide) * kCellWidth);
                triangles.push_back(Triangle(body, x, y, static_cast<float>(layer * 4u)));
                bodies.push_back({ body, 0u, std::nullopt, std::nullopt });
            }
        }
        ogc::NormalizedCollisionProviderLimits limits{};
        limits.maximumReturnedBodies = 16u * kCells;
        limits.maximumQueryHits = 64u;
        const std::array definitions{
            ogc::NormalizedCollisionSceneDefinition{ identity, triangles, bodies } };
        ogc::NormalizedCollisionSceneProvider provider;
        const auto buildStart = std::chrono::steady_clock::now();
        const auto built = provider.Build(definitions, limits);
        const double buildSeconds = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - buildStart).count();
        if (!built) {
            std::cerr << "scene build failed at layers=" << layers << ": " << built.error << '\n';
            return 1;
        }
        std::cout << "layers=" << layers << " triangles=" << triangles.size()
                  << " bodies=" << bodies.size() << " build_seconds=" << buildSeconds << '\n';
        for (const auto shape : { ogc::NgioCastShape::ray, ogc::NgioCastShape::capsule }) {
            for (const Workload workload : kWorkloads) {
                Totals expected{};
                std::uint32_t random = kSeed;
                for (std::uint32_t index = 0u; index < count; ++index) {
                    const auto fixture = MakeQuery(workload, shape, random);
                    const auto result = Query(provider, identity, fixture.request);
                    if (!Validate(result, workload, shape, layers, fixture.cell, identity)) {
                        std::cerr << "fixture refused: layers=" << layers << " shape="
                                  << ShapeName(shape) << " workload=" << WorkloadName(workload)
                                  << " index=" << index << " status=" << static_cast<unsigned>(result.status)
                                  << " hits=" << result.hits.size() << " candidates="
                                  << result.narrowPhaseCandidateCount.value_or(0u) << '\n';
                        return 1;
                    }
                    Accumulate(expected, result);
                }
                std::vector<double> durations;
                durations.reserve(repetitions);
                for (std::uint32_t repetition = 0u; repetition < repetitions; ++repetition) {
                    Totals actual{};
                    random = kSeed;
                    const auto begin = std::chrono::steady_clock::now();
                    for (std::uint32_t index = 0u; index < count; ++index) {
                        const auto fixture = MakeQuery(workload, shape, random);
                        const auto result = Query(provider, identity, fixture.request);
                        Accumulate(actual, result);
                    }
                    durations.push_back(std::chrono::duration<double>(
                        std::chrono::steady_clock::now() - begin).count());
                    if (actual != expected) {
                        std::cerr << "timed result changed: layers=" << layers << " shape="
                                  << ShapeName(shape) << " workload=" << WorkloadName(workload) << '\n';
                        return 1;
                    }
                }
                std::sort(durations.begin(), durations.end());
                const auto medianSeconds = durations[durations.size() / 2u];
                std::cout << "layers=" << layers << " shape=" << ShapeName(shape)
                          << " workload=" << WorkloadName(workload) << " queries=" << count
                          << " repetitions=" << repetitions << " hits=" << expected.hits
                          << " misses=" << expected.misses << " errors=" << expected.errors
                          << " candidate_triangles=";
                if (shape == ogc::NgioCastShape::capsule) std::cout << expected.candidates;
                else std::cout << "not-reported";
                std::cout << " body_checksum=" << expected.bodyChecksum
                          << " min_ns_per_query=" << durations.front() * 1.0e9 / count
                          << " median_ns_per_query=" << medianSeconds * 1.0e9 / count
                          << " max_ns_per_query=" << durations.back() * 1.0e9 / count << '\n';
            }
        }
    }
    return 0;
}
