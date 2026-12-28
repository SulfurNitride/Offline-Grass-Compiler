// Fewer triangles, for the distant objects of all games.
#include "ogc/gamebryo/DrawOrder.h"
#include "ogc/gamebryo/ObjectLod.h"

#include <meshoptimizer.h>

#include <algorithm>
#include <cmath>
#include <map>

namespace ogc::gamebryo
{
    Simplified Simplify(const std::vector<ModelShape>& shapes, float error, std::size_t fewest, bool dropSmall)
    {
        // One point for all that are at one place, or each part would keep its own edges.
        Simplified out;
        std::map<std::array<float, 3>, std::uint32_t> known;
        for (const auto& shape : shapes) {
            for (const auto& triangle : shape.triangles) {
                std::array<unsigned, 3> corner{};
                bool good = true;
                for (std::size_t k = 0; k < 3; ++k) {
                    const auto& vertex = shape.vertices[triangle[k]];
                    for (const float value : vertex.position) good &= std::isfinite(value);
                    if (!good) break;
                    const auto [found, added] = known.try_emplace(vertex.position, std::uint32_t(out.positions.size()));
                    if (added) {
                        out.positions.push_back(vertex.position);
                        out.originals.emplace_back();
                    }
                    corner[k] = found->second;
                    out.originals[corner[k]].push_back(&vertex);
                }
                if (!good || corner[0] == corner[1] || corner[1] == corner[2] || corner[0] == corner[2]) continue;
                out.indices.insert(out.indices.end(), corner.begin(), corner.end());
            }
        }
        if (out.indices.empty()) return out;
        const unsigned options = meshopt_SimplifyErrorAbsolute | (dropSmall ? meshopt_SimplifyPrune : 0);
        out.indices.resize(meshopt_simplify(out.indices.data(), out.indices.data(), out.indices.size(), out.positions[0].data(),
            out.positions.size(), sizeof out.positions[0], std::min(fewest * 3, out.indices.size()), error, options, nullptr));
        return out;
    }
}

namespace ogc::gamebryo
{
    std::vector<std::uint32_t> DrawOrder(std::vector<std::uint32_t>& indices, std::size_t points)
    {
        std::vector<std::uint32_t> places(points, 0xFFFFFFFF);
        if (indices.empty()) return places;
        std::vector<std::uint32_t> ordered(indices.size());
        meshopt_optimizeVertexCache(ordered.data(), indices.data(), indices.size(), points);
        indices = std::move(ordered);
        meshopt_optimizeVertexFetchRemap(places.data(), indices.data(), indices.size(), points);
        return places;
    }
}
