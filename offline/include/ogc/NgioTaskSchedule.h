#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <vector>

namespace ogc
{
    // NGIO-NG visits coordinates in [-64, 64] on both axes
    // (pinned cae68b6 src/GidFileCache.cpp:487-517).
    inline constexpr std::int32_t kNgioTaskGridMinimum = -64;
    inline constexpr std::int32_t kNgioTaskGridMaximum = 64;

    struct NgioWorldTaskSchedule
    {
        // Cells NGIO moved the player to, in visit order.
        std::vector<std::array<std::int32_t, 2>> centers;
        // Every cell inside a uGridsToLoad square around a center.
        std::set<std::array<std::int32_t, 2>> loadedCells;
    };

    // Reproduces GidFileWorldGenerateTask::FindBestTodo/RunOne
    // (cae68b6 src/GidFileCache.cpp:515-600). The greedy choice is the first
    // remaining coordinate, x-major then y, whose uGridsToLoad square holds
    // the most remaining coordinates. A coordinate with no cell lookup result
    // (`existingCells` excludes it) is removed alone; otherwise its whole
    // square is marked done. Verified against the logged centers of all
    // five-master worldspaces in experiments/engine-reference-sweep.md.
    [[nodiscard]] NgioWorldTaskSchedule SimulateNgioWorldTaskSchedule(
        const std::set<std::array<std::int32_t, 2>>& existingCells,
        std::int32_t gridsToLoad);
}
