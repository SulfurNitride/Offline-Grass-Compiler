#include "ogc/CollisionCapsule.h"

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

// Test-only batch protocol: sixteen binary32 words per line (start, end,
// radius, three vertices). No paths or game inputs are accepted. The Python
// reference supplies exact bits and validates every returned row.
int main(int argc, char** argv)
{
    if (argc == 3 && std::string_view{ argv[1] } == "--rounding") {
        const std::string_view mode{ argv[2] };
        const int rounding = mode == "nearest" ? FE_TONEAREST :
            mode == "downward" ? FE_DOWNWARD : mode == "upward" ? FE_UPWARD :
            mode == "towardzero" ? FE_TOWARDZERO : -1;
        if (rounding == -1 || std::fesetround(rounding) != 0) return 2;
    } else if (argc != 1) {
        return 2;
    }
    std::string line;
    std::size_t index = 0u;
    while (std::getline(std::cin, line)) {
        if (line.size() != 143u || index >= 1000000u) {
            std::cerr << "capsule-probe-input-refused\n";
            return 2;
        }
        std::array<float, 16> values{};
        for (std::size_t word = 0u; word < values.size(); ++word) {
            const char* begin = line.data() + word * 9u;
            std::uint32_t bits = 0u;
            const auto parsed = std::from_chars(begin, begin + 8u, bits, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != begin + 8u ||
                (word != 15u && begin[8] != ' ')) {
                std::cerr << "capsule-probe-word-refused\n";
                return 2;
            }
            values[word] = std::bit_cast<float>(bits);
        }
        const ogc::CollisionCapsule capsule{
            { values[0], values[1], values[2] },
            { values[3], values[4], values[5] }, values[6] };
        ogc::CollisionTriangle triangle{};
        for (std::size_t vertex = 0u; vertex < 3u; ++vertex) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                triangle.vertices[vertex][axis] = values[7u + vertex * 3u + axis];
            }
        }
        triangle.bounds.minimum = triangle.bounds.maximum = triangle.vertices[0];
        for (const auto& vertex : triangle.vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                triangle.bounds.minimum[axis] = (std::min)(triangle.bounds.minimum[axis], vertex[axis]);
                triangle.bounds.maximum[axis] = (std::max)(triangle.bounds.maximum[axis], vertex[axis]);
            }
        }
        const auto result = ogc::QueryNormalizedCapsuleTriangleOverlap(capsule, triangle);
        const auto classification = ogc::ClassifyNormalizedCapsuleTriangleOverlap(capsule, triangle);
        std::cout << index++ << ' ' << static_cast<unsigned>(result.status) << ' '
                  << static_cast<unsigned>(classification.status) << ' '
                  << std::hex << std::setfill('0') << std::setw(16)
                  << std::bit_cast<std::uint64_t>(result.minimumDistanceSquared)
                  << std::dec << '\n';
    }
    return std::cin.bad() || index == 0u ? 2 : 0;
}
