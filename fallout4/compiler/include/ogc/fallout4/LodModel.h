// What is seen of a model of Fallout 4, for the distant objects.
#pragma once

#include "ogc/fallout4/Material.h"
#include "ogc/gamebryo/ObjectLod.h"

#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace ogc::fallout4
{
    // Each material, read once.
    class Materials
    {
    public:
        explicit Materials(const std::vector<AssetSourcePtr>& assets) : assets_(assets) {}

        // By its path below Materials. Null when it cannot be read; see `Missing`.
        const Material* Get(const std::string& path);
        std::set<std::string> Missing() const { return missing_; }

    private:
        const std::vector<AssetSourcePtr>& assets_;
        std::mutex lock_;
        std::map<std::string, std::optional<Material>> known_;
        std::set<std::string> missing_;
    };

    // The materials a record exchanges in a model.
    using Swaps = std::vector<gamebryo::MaterialSwap>;

    // The materials it names, by path.
    [[nodiscard]] std::set<std::string> MaterialsOf(std::span<const std::byte> nif);

    // The material that stands for `path`, and the row of its palette if the swap has one. The game's plugins name some that do
    // not exist, for thousands of objects: those stay as they are.
    std::string SwappedMaterial(const std::string& path, const Swaps& swaps, Materials& materials, std::optional<float>& row);

    // Throws std::runtime_error when the model cannot be read. Without what is hidden, and
    // without effects one looks through.
    // `asPlaced`: without the place and turn of the outermost node, which the game replaces.
    // `palette`: the row of the palette, instead of the one of the material.
    [[nodiscard]] std::vector<gamebryo::ModelShape> ReadLodShapes(std::span<const std::byte> nif, Materials& materials,
        const Swaps& swaps, std::optional<float> palette, bool asPlaced);
}
