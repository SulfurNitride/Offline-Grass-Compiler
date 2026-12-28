// The order of triangles and points that a graphics card draws fastest. It keeps the last few points it
// worked out: triangles that share points should follow each other. The picture stays the same.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace ogc::gamebryo
{
    // Orders `indices`, three for each triangle, and returns the new number of each of the `points`;
    // 0xFFFFFFFF: no triangle has it.
    std::vector<std::uint32_t> DrawOrder(std::vector<std::uint32_t>& indices, std::size_t points);

    // Points no triangle has go.
    template <class Point, class Index>
    void OrderForDrawing(std::vector<Point>& points, std::vector<std::array<Index, 3>>& triangles)
    {
        std::vector<std::uint32_t> indices;
        indices.reserve(triangles.size() * 3);
        for (const auto& triangle : triangles) indices.insert(indices.end(), triangle.begin(), triangle.end());
        const auto places = DrawOrder(indices, points.size());
        std::size_t used = 0;
        for (const auto place : places) used += place != 0xFFFFFFFF;
        std::vector<Point> ordered(used);
        for (std::size_t i = 0; i < points.size(); ++i) if (places[i] != 0xFFFFFFFF) ordered[places[i]] = std::move(points[i]);
        points = std::move(ordered);
        for (std::size_t i = 0; i < indices.size(); ++i) triangles[i / 3][i % 3] = Index(places[indices[i]]);
    }
}
