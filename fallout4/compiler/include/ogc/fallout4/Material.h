// Fallout 4 keeps how a surface looks in files of their own (BGSM, BGEM). See
// docs/research/fo4-lod.md.
#pragma once

#include "ogc/assets/AssetProvider.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc::fallout4
{
    struct Material
    {
        // Below Textures, in lower case.
        std::string color, normals, shine, palette, glow;
        std::array<float, 2> uvOffset{}, uvScale{ 1, 1 };
        bool effect{};  // BGEM: light, smoke, glass
        bool blended{}, tested{}, decal{}, bothSides{}, tree{};
        bool usesPalette{};  // the colours are places in `palette`
        float paletteRow{ 1 };
        int limit{ 128 };  // of the alpha: what has less is a hole, if `tested`
        float shineScale{ 1 }, smoothness{ 1 };
        std::array<float, 3> glows{};  // what `glow` is multiplied with; all 0: it does not
        bool lit{};                    // all of it does, in its own colours: lamps and signs
        std::string mirror;      // a picture of surroundings it mirrors, whatever is there: six faces
        float mirrorScale{};
        bool mirrors{};          // `glow` and `glows` are by AddMirrored
    };

    // Binary files of version 1 and 2. Throws std::runtime_error for others.
    [[nodiscard]] Material ReadMaterial(std::span<const std::byte> file);

    // The path below Materials of what a model or a record names, in lower case: they also
    // have it with "Data\Materials" or a whole path of the makers' disk in front.
    [[nodiscard]] std::string MaterialPath(std::string name);

    // How the colours or the shine of a material look with its settings applied, as the path of
    // a picture. Holes are where alpha is under 128. `AddLooks` makes such paths readable.
    [[nodiscard]] std::string ColorLook(const Material& material);
    [[nodiscard]] std::string ShineLook(const Material& material);

    // What it mirrors as something it adds to its light: gold is dark paint that mirrors bronze.
    // `glow` is then where it does and `glows` the mean light, the square of a colour. Glowing things stay as they are.
    void AddMirrored(Material& material, const std::vector<AssetSourcePtr>& assets);

    // The sources, and one more for the paths above.
    [[nodiscard]] std::vector<AssetSourcePtr> AddLooks(const std::vector<AssetSourcePtr>& assets);
}
