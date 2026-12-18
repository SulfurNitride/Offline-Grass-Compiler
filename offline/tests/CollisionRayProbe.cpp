#include "ogc/CollisionBvh.h"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cfenv>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <string_view>

// Test-only binary32 batch protocol: ray endpoints followed by three vertices.
int main(int argc, char** argv)
{
    if (argc == 5 && std::string_view{ argv[3] } == "--rounding") {
        const std::string_view mode{ argv[4] };
        const int rounding = mode == "nearest" ? FE_TONEAREST :
            mode == "downward" ? FE_DOWNWARD : mode == "upward" ? FE_UPWARD :
            mode == "towardzero" ? FE_TOWARDZERO : -1;
        if (rounding == -1 || std::fesetround(rounding) != 0) return 2;
    } else if (argc != 3) {
        return 2;
    }
    std::array<unsigned, 2> policies{};
    for (std::size_t index = 0u; index < policies.size(); ++index) {
        const std::string_view argument{ argv[index + 1u] };
        const auto parsed = std::from_chars(argument.data(), argument.data() + argument.size(), policies[index]);
        if (parsed.ec != std::errc{} || parsed.ptr != argument.data() + argument.size() ||
            policies[index] > (index == 0u ? 3u : 1u)) return 2;
    }
    const ogc::CollisionRayQueryOptions options{
        static_cast<ogc::CollisionEndpointPolicy>(policies[0]),
        static_cast<ogc::CollisionBackfacePolicy>(policies[1]) };
    std::string line;
    std::size_t index = 0u;
    while (std::getline(std::cin, line)) {
        if (line.size() != 134u || index >= 1000000u) return 2;
        std::array<float, 15> values{};
        for (std::size_t word = 0u; word < values.size(); ++word) {
            const char* begin = line.data() + word * 9u;
            std::uint32_t bits = 0u;
            const auto parsed = std::from_chars(begin, begin + 8u, bits, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != begin + 8u ||
                (word != 14u && begin[8] != ' ')) return 2;
            values[word] = std::bit_cast<float>(bits);
        }
        const ogc::CollisionRay ray{ { values[0], values[1], values[2] },
            { values[3], values[4], values[5] } };
        ogc::CollisionTriangle triangle{};
        triangle.key = { 1u, 1u };
        for (std::size_t vertex = 0u; vertex < 3u; ++vertex) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                triangle.vertices[vertex][axis] = values[6u + 3u * vertex + axis];
            }
        }
        triangle.bounds.minimum = triangle.bounds.maximum = triangle.vertices[0];
        for (const auto& vertex : triangle.vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                triangle.bounds.minimum[axis] = (std::min)(triangle.bounds.minimum[axis], vertex[axis]);
                triangle.bounds.maximum[axis] = (std::max)(triangle.bounds.maximum[axis], vertex[axis]);
            }
        }
        const std::array triangles{ triangle };
        std::array<ogc::CollisionHit, 1> bruteHits{}, acceleratedHits{};
        const auto validation = ogc::ValidateCollisionTriangle(triangle);
        const auto brute = ogc::QueryCollisionTrianglesBruteForce(triangles, ray, bruteHits, options);
        ogc::CollisionBvh bvh;
        const auto built = bvh.Build(triangles);
        const auto accelerated = bvh.Query(ray, acceleratedHits, options);
        std::cout << index++ << ' ' << static_cast<unsigned>(validation.status) << ' '
                  << static_cast<unsigned>(brute.status) << ' ' << static_cast<unsigned>(built.status) << ' '
                  << static_cast<unsigned>(accelerated.status) << ' ' << std::hex << std::setfill('0')
                  << std::setw(8) << std::bit_cast<std::uint32_t>(bruteHits[0].fraction) << ' '
                  << std::setw(8) << std::bit_cast<std::uint32_t>(acceleratedHits[0].fraction) << std::dec << '\n';
    }
    return std::cin.bad() || index == 0u ? 2 : 0;
}
