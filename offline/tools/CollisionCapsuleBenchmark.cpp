#include "ogc/CollisionCapsule.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <utility>

// Synthetic query timing, with no game data or native performance claim.
int main(int argc, char** argv)
{
    std::uint32_t count = 100000u;
    if (argc > 2) return 2;
    if (argc == 2) {
        const std::string_view argument{ argv[1] };
        const auto parsed = std::from_chars(argument.data(), argument.data() + argument.size(), count);
        if (parsed.ec != std::errc{} || parsed.ptr != argument.data() + argument.size() ||
            count == 0u || count > 10000000u) {
            std::cerr << "query count must be between 1 and 10000000\n";
            return 2;
        }
    }
    ogc::CollisionTriangle triangle{};
    triangle.vertices = { ogc::CollisionVec3{ 0, 0, 0 },
        ogc::CollisionVec3{ 2, 0, 0 }, ogc::CollisionVec3{ 0, 2, 0 } };
    triangle.bounds = { { 0, 0, 0 }, { 2, 2, 0 } };
    const auto run = [&](std::string_view name, auto query) {
        std::uint32_t hits = 0u;
        std::uint32_t errors = 0u;
        const auto start = std::chrono::steady_clock::now();
        for (std::uint32_t index = 0u; index < count; ++index) {
            const float x = static_cast<float>(index % 1024u) * 0.00390625F;
            const float y = static_cast<float>((index / 1024u) % 8u) * 0.125F;
            const ogc::CollisionCapsule capsule{ { x, y, -1 }, { x, y, 2 }, 0.125F };
            const auto result = query(capsule, triangle);
            hits += result.status == ogc::CollisionCapsuleOverlapStatus::overlap;
            errors += result.status != ogc::CollisionCapsuleOverlapStatus::overlap &&
                result.status != ogc::CollisionCapsuleOverlapStatus::noOverlap;
        }
        const auto seconds = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start).count();
        std::cout << "mode=" << name << " queries=" << count << " overlaps=" << hits
                  << " errors=" << errors << " seconds=" << seconds
                  << " ns_per_query=" << seconds * 1.0e9 / count << '\n';
        return std::pair{ hits, errors };
    };
    const auto exact = run("exact-distance", ogc::QueryNormalizedCapsuleTriangleOverlap);
    const auto filtered = run("filtered-classification", ogc::ClassifyNormalizedCapsuleTriangleOverlap);
    return exact == filtered && exact.second == 0u ? 0 : 1;
}
