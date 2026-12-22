#include "ogc/collision/NgioTaskSchedule.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace ogc
{
    NgioWorldTaskSchedule SimulateNgioWorldTaskSchedule(
        const std::set<std::array<std::int32_t, 2>>& existingCells,
        std::int32_t gridsToLoad,
        std::optional<std::array<std::int32_t, 2>> fixedCenterCell)
    {
        constexpr std::int32_t side =
            kNgioTaskGridMaximum - kNgioTaskGridMinimum + 1;
        constexpr std::size_t count =
            static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
        const std::int32_t half = std::max(gridsToLoad, 1) / 2;
        const std::int32_t full = (2 * half + 1) * (2 * half + 1);

        std::vector<bool> todo(count, true);
        std::vector<std::int32_t> windowCounts(count, 0);
        const auto index = [](std::int32_t x, std::int32_t y) {
            return static_cast<std::size_t>(x) * side +
                static_cast<std::size_t>(y);
        };
        for (std::int32_t x = 0; x < side; ++x) {
            for (std::int32_t y = 0; y < side; ++y) {
                const auto minX = std::max(x - half, 0);
                const auto maxX = std::min(x + half, side - 1);
                const auto minY = std::max(y - half, 0);
                const auto maxY = std::min(y + half, side - 1);
                windowCounts[index(x, y)] =
                    (maxX - minX + 1) * (maxY - minY + 1);
            }
        }
        const auto remove = [&](std::int32_t x, std::int32_t y) {
            todo[index(x, y)] = false;
            for (auto i = std::max(x - half, 0);
                 i <= std::min(x + half, side - 1);
                 ++i) {
                for (auto j = std::max(y - half, 0);
                     j <= std::min(y + half, side - 1);
                     ++j) {
                    --windowCounts[index(i, j)];
                }
            }
        };

        NgioWorldTaskSchedule result;
        std::size_t remaining = count;
        std::size_t scanStart = 0;
        while (remaining != 0) {
            while (scanStart < count && !todo[scanStart]) {
                ++scanStart;
            }
            std::size_t best = count;
            std::int32_t bestCount = 0;
            for (std::size_t position = scanStart; position < count; ++position) {
                if (!todo[position]) {
                    continue;
                }
                const auto current = windowCounts[position];
                if (best == count || current > bestCount) {
                    best = position;
                    bestCount = current;
                    if (bestCount >= full) {
                        break;
                    }
                }
            }
            const auto bestX = static_cast<std::int32_t>(best / side);
            const auto bestY = static_cast<std::int32_t>(best % side);
            const std::array<std::int32_t, 2> cell{
                bestX + kNgioTaskGridMinimum,
                bestY + kNgioTaskGridMinimum,
            };
            // In a Fixed Dimensions world, once the first visit has loaded the
            // grid around WCTR, the cell lookup (ID 20460) also returns those
            // grid cells that have no CELL record. Before the first visit it
            // does not. Confirmed by the logged centre order of every
            // five-master 0x40 world.
            const bool inFixedGrid = fixedCenterCell &&
                !result.centers.empty() &&
                std::abs(cell[0] - (*fixedCenterCell)[0]) <= half &&
                std::abs(cell[1] - (*fixedCenterCell)[1]) <= half;
            if (!existingCells.contains(cell) && !inFixedGrid) {
                remove(bestX, bestY);
                --remaining;
                continue;
            }
            result.centers.push_back(cell);
            const auto loadedCenter = fixedCenterCell.value_or(cell);
            for (auto dx = -half; dx <= half; ++dx) {
                for (auto dy = -half; dy <= half; ++dy) {
                    const std::array<std::int32_t, 2> loaded{
                        loadedCenter[0] + dx,
                        loadedCenter[1] + dy,
                    };
                    result.loadedCells.insert(loaded);
                    ++result.generations[loaded];
                    result.firstLoadCenter.emplace(loaded, loadedCenter);
                    const auto x = bestX + dx;
                    const auto y = bestY + dy;
                    if (x < 0 || x >= side || y < 0 || y >= side ||
                        !todo[index(x, y)]) {
                        continue;
                    }
                    remove(x, y);
                    --remaining;
                }
            }
        }
        return result;
    }
}
