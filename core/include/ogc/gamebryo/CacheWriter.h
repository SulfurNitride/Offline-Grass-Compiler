#pragma once

#include "ogc/gamebryo/Placement.h"

namespace ogc::gamebryo
{
    // Writes a cache file (CacheFormat.h) beside `path` and then renames
    // it. Returns its size. Cells in file order.
    std::size_t WriteCache(const std::filesystem::path& path, std::uint32_t magic,
        const World& world,
        const std::vector<CellCoordinates>& cells, const std::vector<PlacedCell>& placed);
}
