#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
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
        // How many times each loaded cell was generated. With
        // bGenerateGrassDataFiles the engine appends one CGID document per
        // generation, so this is the document count of the leaf.
        std::map<std::array<std::int32_t, 2>, std::size_t> generations;
        // The load centre of each cell's first generation: the engine has
        // the uGridsToLoad square around it attached while it generates.
        std::map<std::array<std::int32_t, 2>, std::array<std::int32_t, 2>>
            firstLoadCenter;
    };

    // Reproduces GidFileWorldGenerateTask::FindBestTodo/RunOne
    // (cae68b6 src/GidFileCache.cpp:515-600). The greedy choice is the first
    // remaining coordinate, x-major then y, whose uGridsToLoad square holds
    // the most remaining coordinates. A coordinate with no cell lookup result
    // (`existingCells` excludes it) is removed alone; otherwise its whole
    // square is marked done. Verified against the logged centers of all
    // five-master worldspaces in experiments/engine-reference-sweep.md.
    //
    // A Fixed Dimensions world (WRLD DATA 0x40) always loads the uGridsToLoad
    // square around its WCTR cell, wherever the player is moved, and every
    // visit generates that whole square again. Pass `fixedCenterCell` for
    // such worlds. Confirmed on all 13 five-master 0x40 worlds with grass.
    [[nodiscard]] NgioWorldTaskSchedule SimulateNgioWorldTaskSchedule(
        const std::set<std::array<std::int32_t, 2>>& existingCells,
        std::int32_t gridsToLoad,
        std::optional<std::array<std::int32_t, 2>> fixedCenterCell =
            std::nullopt);
}
