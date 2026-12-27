// What differs between the games that make their grass while playing: Oblivion,
// Fallout 3 and New Vegas. The compiler is the same for all of them.
#pragma once

#include "ogc/assets/AssetProvider.h"
#include "ogc/collision/NgioCollisionWorld.h"
#include "ogc/nif/NifBlockDirectory.h"
#include "ogc/records/InstalledGame.h"
#include "ogc/records/PluginScanner.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>

namespace ogc::gamebryo
{
    // How the engine reads the land and places grass. The defaults are New Vegas'.
    struct Rules
    {
        int textureLayers{ 6 };          // over the base texture
        bool clampTextureLayers{};       // a higher one counts as the last; else it is left out
        bool keepDensityWhenCapped{};    // iMinGrassSize lowers the tries, not the plants
        bool normalOfFixedCorner{};      // of the land square; else of the nearest vertex
        bool fitToSlope{};               // grass with that flag uses the triangle's own normal
        bool waterOnlyOverLand{};        // height of the cell or 0, only where land is lower
        bool landOfParent{};             // a worldspace with a parent has the parent's land
        bool keepLandRecord{};           // Land::record instead of Land::opacity
        bool settlements{};              // players build items: World::buildables
        bool distantModels{};            // World::distant, for Fallout 4
        bool armorModelIsForm{};         // the MODL of an ARMO is a FormID, not a path
        float worldWaterFrom{ 3.4028235e38f };  // a cell's water height from here on: the world's
    };

    // How a game shows the land beyond the loaded cells.
    enum class LandLod
    {
        none,     // or not in a way we can make
        one,      // Oblivion: one mesh for each 32 x 32 cells
        nested,   // Fallout 3, New Vegas: tiles of 4, 8, 16 and 32 cells, finer near the player
    };

    struct Game
    {
        std::string program;    // "fnv_grass_compiler"
        std::optional<InstalledGameLayout> installed;  // for --game
        std::string archives;   // how the names of the game's own archives start, in lower case
        std::string extension;  // of a cache file
        std::uint32_t magic{};  // of a cache file
        Rules rules;
        LandLod landLod{};
        std::string defaultLandTexture{ "landscape\\default.dds" };  // of land without one
        float landTextureRepeat{};  // units; 0: distant land has only their mean colours
        float textureThreshold{};  // the default of fTexturePctThreshold
        // Collision layers that stop grass, as bits.
        std::uint64_t collisionLayers{};
        PluginFormat plugins{ PluginFormat::tes5 };
        AssetSourceCreateResult (*openArchive)(std::string name,
            const std::filesystem::path& path, std::size_t maximumAssetBytes, bool textures){};
        NgioModelCollision (*collision)(std::span<const std::byte> nif){};
        NifBlockDirectoryResult (*blocks)(std::span<const std::byte> nif){};
    };

    // The command line program.
    int RunCompiler(const Game& game, int argc, char** argv);
}
