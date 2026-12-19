#include "ogc/SceneRejectionReplay.h"

#include <algorithm>
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <sstream>
#include <vector>

namespace ogc
{
    namespace
    {
        bool ParseFloat(const std::string& text, float& value)
        {
            if (text.empty()) {
                return false;
            }
            char* end = nullptr;
            errno = 0;
            value = std::strtof(text.c_str(), &end);
            return errno == 0 && end == text.c_str() + text.size() &&
                std::isfinite(value);
        }

        void AtomicMax(std::atomic<std::uint32_t>& target, std::uint32_t value)
        {
            auto current = target.load(std::memory_order_relaxed);
            while (current < value &&
                   !target.compare_exchange_weak(
                       current, value, std::memory_order_relaxed)) {
            }
        }
    }

    std::unique_ptr<SceneRejectionReplay> SceneRejectionReplay::Load(
        const std::filesystem::path& path,
        std::string& error)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            error = "could not read scene rejection replay " + path.string();
            return nullptr;
        }
        auto replay = std::make_unique<SceneRejectionReplay>();
        std::string line;
        std::size_t lineNumber = 0;
        while (std::getline(file, line)) {
            ++lineNumber;
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line.empty() || line.front() == '#') {
                continue;
            }
            std::vector<std::string> parts;
            {
                std::istringstream fields(line);
                std::string part;
                while (std::getline(fields, part, '\t')) {
                    parts.push_back(part);
                }
            }
            if (parts.size() != 4 && parts.size() != 5) {
                error = "scene rejection replay line " +
                    std::to_string(lineNumber) +
                    " does not have four or five fields";
                return nullptr;
            }
            const std::string world = parts.size() == 5 ? parts[0] : "";
            const std::size_t first = parts.size() - 4;
            const std::string& cellText = parts[first];
            char* end = nullptr;
            errno = 0;
            const auto cell = std::strtoul(cellText.c_str(), &end, 16);
            float x{};
            float y{};
            float z{};
            if (cellText.empty() || errno != 0 ||
                end != cellText.c_str() + cellText.size() ||
                cell > 0xFFFFFFFFul || !ParseFloat(parts[first + 1], x) ||
                !ParseFloat(parts[first + 2], y) ||
                !ParseFloat(parts[first + 3], z)) {
                error = "scene rejection replay line " +
                    std::to_string(lineNumber) + " is malformed";
                return nullptr;
            }
            auto& sequence = replay->cells_[{
                world,
                static_cast<std::uint32_t>(cell),
            }];
            if (!sequence) {
                sequence = std::make_unique<CellSequence>();
            }
            sequence->rejections.push_back(Key{
                std::bit_cast<std::uint32_t>(x),
                std::bit_cast<std::uint32_t>(y),
                std::bit_cast<std::uint32_t>(z),
            });
            ++replay->rejections_;
        }
        for (const auto& [key, sequence] : replay->cells_) {
            if (key.first.empty() || sequence->rejections.empty()) {
                continue;
            }
            const auto& first = sequence->rejections.front();
            const auto cellX = static_cast<std::int32_t>(std::floor(
                static_cast<double>(std::bit_cast<float>(first.x)) / 4096.0));
            const auto cellY = static_cast<std::int32_t>(std::floor(
                static_cast<double>(std::bit_cast<float>(first.y)) / 4096.0));
            // Two sequences at the same coordinates: keep neither.
            const auto [slot, inserted] = replay->byCoordinates_.emplace(
                std::make_tuple(key.first, cellX, cellY), sequence.get());
            if (!inserted) {
                slot->second = nullptr;
            }
        }
        return replay;
    }

    const SceneRejectionReplay::CellSequence* SceneRejectionReplay::Find(
        const std::string& worldspaceEditorId,
        std::uint32_t runtimeCellFormId,
        const std::array<std::int32_t, 2>& coordinates) const noexcept
    {
        auto position = cells_.find({ worldspaceEditorId, runtimeCellFormId });
        if (position == cells_.end()) {
            position = cells_.find({ std::string(), runtimeCellFormId });
        }
        if (position != cells_.end()) {
            return position->second.get();
        }
        const auto byCoordinates = byCoordinates_.find(
            { worldspaceEditorId, coordinates[0], coordinates[1] });
        return byCoordinates == byCoordinates_.end() ?
            nullptr : byCoordinates->second;
    }

    SceneRejectionReplay::Summary SceneRejectionReplay::Summarize()
        const noexcept
    {
        Summary summary;
        summary.cells = cells_.size();
        summary.rejections = rejections_;
        for (const auto& [key, sequence] : cells_) {
            const auto consumed =
                sequence->consumed.load(std::memory_order_relaxed);
            summary.consumedRejections += consumed;
            if (sequence->placements.load(std::memory_order_relaxed) != 0) {
                ++summary.placedCells;
                if (consumed == sequence->rejections.size()) {
                    ++summary.completeCells;
                }
            }
        }
        return summary;
    }

    std::vector<std::array<std::uint32_t, 3>>
    SceneRejectionReplay::IncompleteCells(std::size_t limit) const
    {
        std::vector<std::array<std::uint32_t, 3>> result;
        for (const auto& [key, sequence] : cells_) {
            const auto cell = key.second;
            const auto consumed =
                sequence->consumed.load(std::memory_order_relaxed);
            if (sequence->placements.load(std::memory_order_relaxed) != 0 &&
                consumed != sequence->rejections.size()) {
                result.push_back({
                    cell,
                    consumed,
                    static_cast<std::uint32_t>(sequence->rejections.size()),
                });
            }
        }
        std::ranges::sort(result);
        if (result.size() > limit) {
            result.resize(limit);
        }
        return result;
    }

    SceneRejectionReplayQuery::SceneRejectionReplayQuery(
        const SceneRejectionReplay& replay,
        const GrassSceneCellIdentity& identity,
        const std::string& worldspaceEditorId,
        std::uint32_t runtimeCellFormId) noexcept :
        sequence_(replay.Find(
            worldspaceEditorId, runtimeCellFormId, identity.coordinates)),
        identity_(identity),
        worldspaceEditorId_(worldspaceEditorId),
        runtimeCell_(runtimeCellFormId)
    {
        if (sequence_ != nullptr) {
            sequence_->placements.fetch_add(1u, std::memory_order_relaxed);
        }
    }

    SceneRejectionReplayQuery::~SceneRejectionReplayQuery()
    {
        if (sequence_ != nullptr) {
            AtomicMax(sequence_->consumed, cursor_);
        }
        if (!checks_.empty()) {
            static std::mutex mutex;
            static std::FILE* file = []() -> std::FILE* {
                const char* path = std::getenv("OGC_REPLAY_CHECKS_FILE");
                return path ? std::fopen(path, "wb") : nullptr;
            }();
            const std::scoped_lock lock(mutex);
            if (file != nullptr) {
                // One header line per placement, so repeated placements of
                // the same cell stay separable.
                std::fprintf(
                    file,
                    "#\t%s\t%08X\t%d\t%d\t%u\t%zu\n",
                    worldspaceEditorId_.c_str(),
                    runtimeCell_,
                    identity_.coordinates[0],
                    identity_.coordinates[1],
                    cursor_,
                    sequence_ ? sequence_->rejections.size() : 0u);
                std::fwrite(checks_.data(), 1, checks_.size(), file);
                std::fflush(file);
            }
        }
    }

    const GrassSceneCellIdentity& SceneRejectionReplayQuery::CellIdentity()
        const noexcept
    {
        return identity_;
    }

    GrassSceneQueryResult SceneRejectionReplayQuery::Evaluate(
        const GrassSceneCandidate& candidate) const
    {
        GrassSceneQueryResult result;
        const SceneRejectionReplay::Key key{
            std::bit_cast<std::uint32_t>(candidate.terrainPosition[0]),
            std::bit_cast<std::uint32_t>(candidate.terrainPosition[1]),
            std::bit_cast<std::uint32_t>(candidate.terrainPosition[2]),
        };
        static const auto dumpCell = []() -> std::uint32_t {
            const char* text = std::getenv("OGC_REPLAY_DUMP_CELL");
            return text ? static_cast<std::uint32_t>(
                std::strtoul(text, nullptr, 16)) : 0u;
        }();
        const bool rejected = sequence_ != nullptr &&
            cursor_ < sequence_->rejections.size() &&
            sequence_->rejections[cursor_] == key;
        if (dumpCell != 0u &&
            (dumpCell == runtimeCell_ ||
             (dumpCell == 0xFFFFFFFFu && sequence_ != nullptr))) {
            std::fprintf(
                stderr,
                "replay-query %08X %.9g %.9g %.9g %u %c\n",
                runtimeCell_,
                static_cast<double>(candidate.terrainPosition[0]),
                static_cast<double>(candidate.terrainPosition[1]),
                static_cast<double>(candidate.terrainPosition[2]),
                cursor_,
                rejected ? 'R' : 'A');
        }
        static const bool dumpChecks =
            std::getenv("OGC_REPLAY_CHECKS_FILE") != nullptr;
        if (dumpChecks) {
            char line[192];
            const auto bounds = candidate.objectBounds.value_or(
                GrassObjectBounds{});
            std::snprintf(
                line,
                sizeof(line),
                "%.9g\t%.9g\t%.9g\t%08X\t%d\t%d\t%d\t%d\t%u\t%c\n",
                static_cast<double>(candidate.terrainPosition[0]),
                static_cast<double>(candidate.terrainPosition[1]),
                static_cast<double>(candidate.terrainPosition[2]),
                candidate.runtimeGrassFormId,
                bounds.minimum[0],
                bounds.maximum[0],
                bounds.minimum[1],
                bounds.maximum[1],
                cursor_,
                rejected ? 'R' : 'A');
            checks_ += line;
        }
        if (rejected) {
            ++cursor_;
        }
        result.status = rejected ?
            GrassSceneQueryStatus::rejected :
            GrassSceneQueryStatus::accepted;
        return result;
    }
}
