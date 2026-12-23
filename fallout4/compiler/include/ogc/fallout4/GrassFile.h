// The grass of one cell as the game's own file, Data\Grass\*.gid.
#pragma once

#include "ogc/fallout4/Cell.h"
#include "ogc/fallout4/GrassModel.h"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ogc::fallout4
{
    using GrassModels = std::map<std::uint32_t, GrassModel>;  // by the FormID of the grass

    // Whether this grass may stand there.
    using Allowed = std::function<bool(std::uint32_t grass, const std::array<float, 3>& position,
        const std::array<float, 3>& normal)>;

    struct Tables
    {
        RandomTable random = BuildRandomTable();
        GrassSlopeTable slopes = BuildGrassSlopeTable();
    };

    struct GrassFile
    {
        // Without a value the game has no grass types here and needs no file. A file
        // can be without plants: with none at all, the game would make its own.
        std::optional<std::vector<std::byte>> bytes;
        std::size_t plants{}, blocked{}, dropped{};
    };

    // Whether a plant appears is drawn by place and grass, so the result does not
    // depend on the load order, nor on the other cells. A type without a model is
    // left out. Throws std::runtime_error when the land is damaged.
    [[nodiscard]] GrassFile BuildGrassFile(const gamebryo::World& world, gamebryo::CellCoordinates cell,
        const Settings& settings, const GrassModels& models, const Tables& tables, const Allowed& allowed);

    // "Commonwealthx-020y0021.gid"
    [[nodiscard]] std::string GrassFileName(const std::string& worldspace, gamebryo::CellCoordinates cell);
}
