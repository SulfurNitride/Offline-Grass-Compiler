// The textures of distant land: colours and normals. See
// docs/experiments/E-oblivion-land-lod.md and E-fnv-land-lod.md.
#pragma once

#include "ogc/gamebryo/Placement.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc::gamebryo
{
    using Color = std::array<float, 3>;  // 0 to 255

    struct Picture
    {
        int width{}, height{};
        std::vector<std::uint8_t> pixels;  // red, green, blue, alpha; from the top
    };

    // The largest level of a DXT1, DXT3, DXT5 or uncompressed file.
    std::optional<Picture> DecodeDds(std::span<const std::byte> file);

    // A DXT1 file with all smaller levels. The side must be a power of two.
    std::string EncodeDds(std::vector<Color> pixels, int side);

    Picture Resized(const Picture& from, int width, int height);
    // The same, where as much of the picture stays above the game's alpha test as before.
    Picture ResizedWithHoles(const Picture& from, int width, int height);
    // And what stays is solid and the rest gone, so that thin lines keep their width.
    Picture ResizedSharply(const Picture& from, int width, int height);

    // A file with all smaller levels: DXT5 with transparency, or DXT1 without, half the
    // size. Both sides must be powers of two.
    // `normals`: the smaller levels keep length 1, and alpha does not weigh.
    // `twoChannels`: only red and green, each as good as DXT5's alpha (BC5, for Fallout 4).
    // `sharp`: of the smaller levels, as in ResizedSharply.
    std::string EncodeDds(Picture picture, bool transparent, unsigned threads, bool normals = false, bool twoChannels = false,
        bool sharp = false);

    // Makes each of a picture of normals have length 1 again, as after Resized.
    void MakeUnit(Picture& normals);

    // Some mods for Fallout 4 leave blue empty, as that game works it out of red and green.
    void FillBlue(Picture& normals);

    // What the grass of one type looks like from afar.
    struct GrassLook
    {
        Color color{};
        float area{};  // the ground a plant of scale 1 hides, square units
    };

    struct LandLook
    {
        std::map<std::uint32_t, Color> textures;  // by LTEX; 0: land without one
        // What the pattern of a texture adds to its colour: squares of 64, 32, ... 2 pixels
        // for one repeat, from the south-west. Only where the game says how often it repeats.
        std::map<std::uint32_t, std::vector<std::vector<Color>>> patterns;
        float repeat{};  // units
        std::map<std::uint32_t, GrassLook> grasses;
        float noise{ 1 };  // how much the noise darkens distant land on average
        std::map<std::string, std::size_t> notes;  // what could not be read
    };

    // The grain the game lays over all distant land, 20 times along a quad:
    // color * (0.5 + 0.5 * noise). Its own has hard black dots. Ours is soft, and
    // repeats without a seam. The side must be a power of two.
    std::vector<Color> LandNoise(int side);

    LandLook LoadLandLook(const Game& game, const World& world,
        const std::vector<ogc::AssetSourcePtr>& assets);

    // Colours of the quad of size x size cells whose south-west cell is x, y, from the
    // south-west.
    std::vector<Color> LandColors(const World& world, const LandLook& look,
        const std::map<CellCoordinates, const PlacedCell*>& placed, int x, int y, int side, int size = 32);

    // Its normals, in the world's axes, as colours.
    std::vector<Color> LandNormals(const World& world, int x, int y, int side, int size = 32);
}
