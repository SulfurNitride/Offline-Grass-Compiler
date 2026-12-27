// What the plugins say about one worldspace: land, grass types and objects.
#pragma once

#include "ogc/gamebryo/Game.h"
#include "ogc/records/GrassRecords.h"
#include "ogc/records/LandscapeRecords.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ogc::gamebryo
{
    using CellCoordinates = std::pair<int, int>;  // y, x: file order

    constexpr int kSide = 17;    // vertices along a quadrant
    constexpr int kLayers = 8;   // the most texture layers over the base texture

    struct Land
    {
        std::array<float, ogc::kLandscapeVertexCount> heights{};
        std::array<std::uint8_t, ogc::kLandscapeVertexCount * 3> normals{};
        std::array<std::uint8_t, ogc::kLandscapeVertexCount * 3> colors{};
        std::array<std::uint32_t, 4> base{};                         // LTEX per quadrant
        std::array<std::array<std::uint32_t, kLayers>, 4> layer{};   // LTEX per layer
        // Of each quadrant, by point; empty: no layers there, as in most of the Commonwealth's 36,864 cells.
        std::array<std::vector<std::array<float, kLayers>>, 4> opacity;
        std::shared_ptr<const ogc::LandscapeRecord> record;  // its FormIDs are those of the running game
        float water{};
        std::uint8_t hiddenQuadrants{};  // CELL XCLC, as bits: no land is drawn there
        std::string plugin;  // that last changed the land

        const std::array<float, kLayers>& OpacityAt(std::size_t quadrant, std::size_t point) const
        {
            static constexpr std::array<float, kLayers> none{};
            return opacity[quadrant].empty() ? none : opacity[quadrant][point];
        }
    };

    struct Grass
    {
        ogc::GrassRecord record;
        std::uint64_t key{};  // from plugin name and local id: not the load order
    };

    struct Object
    {
        std::uint32_t formId{};
        std::uint32_t baseType{};
        std::string model;
        std::array<float, 3> position{}, angles{};
        float scale{ 1 };
        std::uint32_t base{};
        bool distant{};  // "visible when distant"
        bool important{};  // Fallout: "high priority LOD"
        bool parented{};   // has an enable parent: it can come and go
        bool mastered{};   // the plugin that last changed it has masters
        std::array<float, 3> squeeze{ 1, 1, 1 };  // east, north and up, after all else
        // With Rules::distantModels:
        std::uint32_t materials{};  // the swapped materials it names itself, in DistantRecords::swaps
        std::uint32_t toggle{};     // its distant model is there only while this reference is enabled
        std::uint32_t group{};      // base object that stands for a group it is in, from afar
    };

    // Fallout 4: what a base object says about how it looks, and how it looks from afar.
    struct DistantBase
    {
        struct Part  // of merged objects (SCOL)
        {
            std::uint32_t base{};
            std::vector<std::array<float, 7>> places;  // position, rotation in radians, scale
        };
        std::uint32_t type{};
        std::string name;                   // editor id
        std::string model;
        std::array<std::string, 4> models;  // for tiles of 4, 8, 16 and 32 cells
        std::uint32_t materials{};
        std::optional<float> palette;       // which row of a palette of colours
        bool distant{}, marker{};
        std::vector<Part> parts;
    };

    struct MaterialSwap
    {
        std::string from, to;
        std::optional<float> palette;
    };

    struct DistantRecords
    {
        std::map<std::uint32_t, DistantBase> bases;
        std::map<std::uint32_t, std::vector<MaterialSwap>> swaps;
    };

    struct DistantTree
    {
        std::string model, plugin;  // plugin: which first has it
        std::uint32_t localId{};    // its FormID there
        float width{}, height{};    // of its picture; 0 unless it is a TREE
    };

    struct World
    {
        std::uint32_t formId{};
        std::string name;  // editor id
        std::uint8_t flags{};  // WRLD DATA
        bool ownLand{ true };  // false: it is on the land of its parent
        float noLand{ -2048 };  // the height of distant land in cells without land
        Rules rules;
        std::map<CellCoordinates, Land> lands;
        std::map<std::uint32_t, std::vector<std::uint32_t>> textureGrasses;
        std::map<std::uint32_t, std::string> texturePaths;  // below Textures
        std::map<std::uint32_t, Grass> grasses;
        std::map<std::uint32_t, float> treeSizes;  // of the picture of a distant TREE
        // Fallout: base objects marked "Has Tree LOD", by FormID. Only of these does the
        // game hide the distant picture when it loads the real tree.
        std::map<std::uint32_t, DistantTree> distantTrees;
        // Base objects of the game itself that are never seen from afar, by FormID,
        // and their models: one each. Distant meshes can use them.
        std::vector<std::pair<std::uint32_t, std::string>> standIns;
        std::map<std::uint32_t, std::string> buildables;  // what players can build, and its model
        std::shared_ptr<const DistantRecords> distant;  // Rules::distantModels
        // Fallout: the colours of placed water (PWAT), by FormID.
        std::map<std::uint32_t, std::array<std::uint8_t, 3>> waterColors;
        // Fallout: those of cells whose water has a height of its own.
        std::map<CellCoordinates, std::array<std::uint8_t, 3>> lakeColors;
        std::vector<Object> objects;  // enabled at the start of a game
        // The objects of the worldspaces that are a part of this one, by FormID: its cities.
        // Oblivion's are on its land; Fallout's have places of their own.
        std::map<std::uint32_t, std::vector<Object>> cities;
        std::map<std::uint32_t, std::string> cityNames;  // editor ids
        // Fallout, with cities: the triangles of the navigation meshes, where one can walk.
        std::vector<std::array<std::array<float, 2>, 3>> walkable;
        std::map<std::string, std::size_t> notes;  // what was skipped, and why
    };

    // Told about everything left out because its data is damaged: the plugin it
    // is from, what it is, and what is wrong.
    using Skip = std::function<void(const std::string& plugin, const std::string& what,
        const std::string& why)>;

    // Hands the worldspace of that name to `use`, or with an empty name every
    // one, by name. A damaged record is skipped; a plugin that cannot be read at
    // all throws std::runtime_error. FormIDs are those of the running game.
    void LoadWorlds(const Game& game, const std::vector<std::filesystem::path>& plugins,
        const std::string& worldspace, const std::function<void(World)>& use, const Skip& skip);
    World LoadWorld(const Game& game, const std::vector<std::filesystem::path>& plugins,
        const std::string& worldspace, const Skip& skip = {});
}
