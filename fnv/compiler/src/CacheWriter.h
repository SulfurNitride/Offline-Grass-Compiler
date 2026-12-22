#pragma once

#include "Placement.h"

namespace fnvgrass
{
    // Writes a cache file (shared/CacheFormat.h) beside `path` and then renames
    // it. Returns its size. Cells in file order.
    std::size_t WriteCache(const std::filesystem::path& path, const World& world,
        const std::vector<CellCoordinates>& cells, const std::vector<PlacedCell>& placed);
}
