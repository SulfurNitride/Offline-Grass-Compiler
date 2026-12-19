#pragma once

#include "ogc/GrassSceneQuery.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <tuple>
#include <map>
#include <utility>
#include <vector>

namespace ogc
{
    // Research replay of an engine run's collision decisions. Each cell has
    // the sequence of checks the engine (NGIO's ray cast) rejected, in check
    // order, keyed by the runtime FormID of the LAND's parent CELL and the
    // exact binary32 x, y, z the engine passed to the check. A replayed cell
    // rejects a check exactly when it equals the next expected rejection, and
    // accepts every other check. The same point can be checked once per grass
    // type with different results, so the order matters. This is an oracle
    // for measuring the rest of the pipeline, not a collision model.
    class SceneRejectionReplay
    {
    public:
        struct Key
        {
            std::uint32_t x{};
            std::uint32_t y{};
            std::uint32_t z{};

            [[nodiscard]] bool operator==(const Key&) const noexcept = default;
        };

        struct CellSequence
        {
            std::vector<Key> rejections;
            // Highest number of rejections any placement of this cell
            // consumed; equal to the size when the replay stayed in step.
            mutable std::atomic<std::uint32_t> consumed{};
            mutable std::atomic<std::uint32_t> placements{};
        };

        // File format: UTF-8 text, one rejected check per line, in check
        // order within each sequence:
        // "WORLD<TAB>CELL_HEX<TAB>X<TAB>Y<TAB>Z", floats in any strtof form.
        // WORLD is the editor ID of the worldspace being generated: NGIO
        // names the LAND's CELL, which for a child worldspace that uses its
        // parent's LAND is the parent's. The four-field form without WORLD
        // matches any worldspace. Lines that are empty or start with '#' are
        // ignored.
        [[nodiscard]] static std::unique_ptr<SceneRejectionReplay> Load(
            const std::filesystem::path& path,
            std::string& error);

        // Looks the sequence up by runtime cell, then by the coordinates of
        // its first rejection: that check precedes any register corruption,
        // so it lies inside the generated cell. The fallback covers cells the
        // engine creates at runtime (0xFF... FormIDs) and child-worldspace
        // cells whose logged CELL differs from the plugin's.
        [[nodiscard]] const CellSequence* Find(
            const std::string& worldspaceEditorId,
            std::uint32_t runtimeCellFormId,
            const std::array<std::int32_t, 2>& coordinates) const noexcept;

        struct Summary
        {
            std::size_t cells{};
            std::size_t rejections{};
            std::size_t placedCells{};
            std::size_t completeCells{};
            std::size_t consumedRejections{};
        };
        [[nodiscard]] Summary Summarize() const noexcept;
        // Cells that were placed but whose sequence was not consumed fully:
        // runtime cell, consumed, total.
        [[nodiscard]] std::vector<std::array<std::uint32_t, 3>>
        IncompleteCells(std::size_t limit) const;

    private:
        std::map<
            std::pair<std::string, std::uint32_t>,
            std::unique_ptr<CellSequence>>
            cells_;
        std::map<
            std::tuple<std::string, std::int32_t, std::int32_t>,
            const CellSequence*>
            byCoordinates_;
        std::size_t rejections_{};
    };

    class SceneRejectionReplayQuery final : public GrassSceneQuery
    {
    public:
        SceneRejectionReplayQuery(
            const SceneRejectionReplay& replay,
            const GrassSceneCellIdentity& identity,
            const std::string& worldspaceEditorId,
            std::uint32_t runtimeCellFormId) noexcept;
        ~SceneRejectionReplayQuery() override;

        [[nodiscard]] const GrassSceneCellIdentity& CellIdentity()
            const noexcept override;

        [[nodiscard]] GrassSceneQueryResult Evaluate(
            const GrassSceneCandidate& candidate) const override;

        // Rejections matched so far, and the cell's total (0 without one).
        [[nodiscard]] std::uint32_t Consumed() const noexcept
        {
            return cursor_;
        }
        [[nodiscard]] std::uint32_t Expected() const noexcept
        {
            return sequence_ == nullptr ? 0u :
                static_cast<std::uint32_t>(sequence_->rejections.size());
        }

    private:
        const SceneRejectionReplay::CellSequence* sequence_{};
        GrassSceneCellIdentity identity_;
        std::string worldspaceEditorId_;
        // OGC_REPLAY_CHECKS_FILE: every check of this placement, written
        // as one block on destruction.
        mutable std::string checks_;
        std::uint32_t runtimeCell_{};
        mutable std::uint32_t cursor_{};
    };
}
