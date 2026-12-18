#include "ogc/NormalizedCollisionSceneProvider.h"

#include "../src/CollisionCapsuleFilter.h"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace
{
    // Sixteen words for one triangle, or forty-three for four triangles.
    // Each word is hexadecimal binary32; no paths or game assets are accepted.
    template <std::size_t N>
    [[nodiscard]] bool Parse(const std::string& line, std::array<float, N>& values)
    {
        if (line.size() != N * 9u - 1u) return false;
        for (std::size_t index = 0u; index < values.size(); ++index) {
            const char* begin = line.data() + index * 9u;
            std::uint32_t bits = 0u;
            const auto parsed = std::from_chars(begin, begin + 8u, bits, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != begin + 8u ||
                (index + 1u != N && begin[8] != ' ')) return false;
            values[index] = std::bit_cast<float>(bits);
            if (!std::isfinite(values[index])) return false;
        }
        return true;
    }

    template <std::size_t N>
    [[nodiscard]] ogc::CollisionTriangle MakeTriangle(
        const std::array<float, N>& values,
        std::size_t offset,
        ogc::CollisionTriangleKey key)
    {
        ogc::CollisionTriangle triangle{};
        triangle.key = key;
        for (std::size_t vertex = 0u; vertex < 3u; ++vertex) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                triangle.vertices[vertex][axis] =
                    values[offset + vertex * 3u + axis];
            }
        }
        triangle.bounds.minimum = triangle.bounds.maximum = triangle.vertices[0];
        for (const auto& vertex : triangle.vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                triangle.bounds.minimum[axis] = std::min(
                    triangle.bounds.minimum[axis], vertex[axis]);
                triangle.bounds.maximum[axis] = std::max(
                    triangle.bounds.maximum[axis], vertex[axis]);
            }
        }
        return triangle;
    }

    template <std::size_t N>
    [[nodiscard]] ogc::NgioCastRequest MakeRequest(const std::array<float, N>& values)
    {
        ogc::NgioCastRequest request{};
        request.shape = ogc::NgioCastShape::capsule;
        request.start = { values[0], values[1], values[2] };
        request.end = { values[3], values[4], values[5] };
        request.capsuleRadius = values[6];
        const double zSpan = std::abs(static_cast<double>(values[2]) - values[5]);
        // These fields are redundant under the endpoint-authoritative provider
        // contract. A positive finite span keeps horizontal/tiny queries valid.
        request.verticalSpan = static_cast<float>(std::max(1.0, zSpan));
        request.halfExtents = { values[6], values[6], request.verticalSpan * 0.5F };
        return request;
    }
}

int main(int argc, char** argv)
{
    const bool multi = argc >= 2 && std::string_view{ argv[1] } == "--multi";
    const int firstOption = multi ? 2 : 1;
    if (argc == firstOption + 2 &&
        std::string_view{ argv[firstOption] } == "--rounding") {
        const std::string_view mode{ argv[firstOption + 1] };
        const int rounding = mode == "nearest" ? FE_TONEAREST :
            mode == "downward" ? FE_DOWNWARD : mode == "upward" ? FE_UPWARD :
            mode == "towardzero" ? FE_TOWARDZERO : -1;
        if (rounding == -1 || std::fesetround(rounding) != 0) return 2;
    } else if (argc != firstOption) {
        return 2;
    }
    const ogc::GrassSceneCellIdentity identity{
        { "MixedProbe.esm", 1u }, { "MixedProbe.esm", 2u }, { 0, 0 } };
    const std::array bodies{ ogc::NgioBodyMetadata{ 1u, 0u, std::nullopt, std::nullopt } };
    std::string line;
    std::size_t index = 0u;
    while (std::getline(std::cin, line)) {
        if (multi) {
            std::array<float, 43> values{};
            if (index >= 10000u || !Parse(line, values)) {
                std::cerr << "mixed-scene-probe-input-refused\n";
                return 2;
            }
            const std::array triangles{
                MakeTriangle(values, 7u, { 1u, 1u }),
                MakeTriangle(values, 16u, { 1u, 2u }),
                MakeTriangle(values, 25u, { 2u, 1u }),
                MakeTriangle(values, 34u, { 3u, 1u }) };
            const std::array bodies{
                ogc::NgioBodyMetadata{ 1u, 0u, std::nullopt, std::nullopt },
                ogc::NgioBodyMetadata{ 2u, 0u, std::nullopt, std::nullopt },
                ogc::NgioBodyMetadata{ 3u, 0u, std::nullopt, std::nullopt } };
            const std::array definitions{
                ogc::NormalizedCollisionSceneDefinition{
                    identity, triangles, bodies } };
            ogc::NormalizedCollisionSceneProvider provider;
            const auto build = provider.Build(definitions);
            int queryStatus = -1;
            std::size_t candidates = 0u;
            std::string hitBodies = "-";
            if (build) {
                const auto request = MakeRequest(values);
                if (!std::isfinite(request.verticalSpan) ||
                    !std::isfinite(request.halfExtents[2])) {
                    queryStatus = -2;
                } else {
                    const auto result = provider.QueryPhantom(identity, request);
                    queryStatus = static_cast<int>(result.status);
                    candidates = result.narrowPhaseCandidateCount.value_or(0u);
                    if (!result.hits.empty()) {
                        hitBodies.clear();
                        for (const auto& hit : result.hits) {
                            if (!hitBodies.empty()) hitBodies += ',';
                            hitBodies += std::to_string(hit.bodyId);
                        }
                    }
                }
            }
            std::cout << index++ << ' ' << static_cast<int>(build.status)
                      << ' ' << queryStatus << ' ' << candidates << ' '
                      << hitBodies << '\n';
            continue;
        }
        std::array<float, 16> values{};
        if (index >= 10000u || !Parse(line, values)) {
            std::cerr << "mixed-scene-probe-input-refused\n";
            return 2;
        }
        const auto triangle = MakeTriangle(values, 7u, { 1u, 1u });
        const ogc::CollisionCapsule capsule{
            { values[0], values[1], values[2] },
            { values[3], values[4], values[5] }, values[6] };
        const auto direct = ogc::ClassifyNormalizedCapsuleTriangleOverlap(capsule, triangle);
        char filter = 'N';
        if (direct.status == ogc::CollisionCapsuleOverlapStatus::overlap ||
            direct.status == ogc::CollisionCapsuleOverlapStatus::noOverlap) {
            filter = ogc::detail::CollisionCapsuleFilter(capsule, triangle).Evaluate() ?
                'C' : 'E';
        }
        const std::array triangles{ triangle };
        const std::array definitions{
            ogc::NormalizedCollisionSceneDefinition{ identity, triangles, bodies } };
        ogc::NormalizedCollisionSceneProvider provider;
        const auto build = provider.Build(definitions);
        int queryStatus = -1;
        std::size_t candidates = 0u;
        std::size_t hits = 0u;
        std::uint64_t bodyId = 0u;
        if (build) {
            const auto request = MakeRequest(values);
            if (!std::isfinite(request.verticalSpan) ||
                !std::isfinite(request.halfExtents[2])) {
                queryStatus = -2;
            } else {
                const auto result = provider.QueryPhantom(identity, request);
                queryStatus = static_cast<int>(result.status);
                candidates = result.narrowPhaseCandidateCount.value_or(0u);
                hits = result.hits.size();
                if (hits == 1u) bodyId = result.hits[0].bodyId;
            }
        }
        std::cout << index++ << ' ' << static_cast<int>(direct.status) << ' '
                  << filter << ' ' << static_cast<int>(build.status) << ' '
                  << queryStatus << ' ' << candidates << ' ' << hits << ' '
                  << bodyId << '\n';
    }
    return std::cin.bad() || index == 0u ? 2 : 0;
}
