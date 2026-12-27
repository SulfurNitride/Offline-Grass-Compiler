// The distant objects of Oblivion: rocks, buildings and trees beyond the loaded
// cells. See docs/experiments/E-oblivion-object-lod.md.
#pragma once

#include "ogc/gamebryo/LandTexture.h"
#include "ogc/gamebryo/LodDetail.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <condition_variable>
#include <optional>
#include <map>
#include <mutex>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace ogc::gamebryo
{
    struct ShapeVertex
    {
        std::array<float, 3> position{};
        std::array<float, 2> uv{};
        Color color{ 255, 255, 255 };
        // Zero: the model has none. In the order of the file: `tangent` is the way in which v
        // grows and `bitangent` that of u, in all of New Vegas' own models that were measured.
        std::array<float, 3> normal{}, tangent{}, bitangent{};
    };

    // What is seen of a model, in its own space.
    struct ModelShape
    {
        std::vector<ShapeVertex> vertices;
        std::vector<std::array<std::uint32_t, 3>> triangles;
        std::string texture, normals;  // as the model names them; normals only in Fallout
        std::string glow;              // Fallout: what it adds to the light, times the next
        std::array<float, 3> glows{};
        bool lit{};                    // Fallout 4: all of it glows, by day as well
        bool mirrors{};                // Fallout 4: the glow is what it mirrors, as light: the squares of colours add up
        std::string gloss;             // Fallout 4: red is how much it shines, green how smooth it is
        bool blended{};       // may be see-through
        bool tested{};        // has holes
        bool alpha{};         // has the setting for either, even if switched off
        bool bothSides{}, decal{}, shiny{};  // Fallout only
        bool ownBacks{};      // has faces for its back, though it has holes
        bool poster{};        // Fallout 4: solid, but lies flat on something else
    };

    // Throws std::runtime_error when the model cannot be read. `asPlaced`: without the place
    // and turn of the outermost node, which the game replaces by those of the object.
    std::vector<ModelShape> ReadModelShapes(const Game& game, std::span<const std::byte> nif, bool asPlaced = false);

    // What to show from afar: the objects of a worldspace and those of its cities (true),
    // without what would be there twice. No shapes, or size 0, for what is not shown.
    // What the worldspace has stays, also where a city has more: up close it is seen again.
    // `smallest`: how big an object of a city has to be.
    std::vector<std::pair<const Object*, bool>> ObjectsWithCities(const World& world,
        const std::function<const std::vector<ModelShape>*(const Object&)>& shapesOf,
        const std::function<float(const Object&)>& sizeOf, const std::function<float(const Object&)>& smallest);

    float SizeOf(const std::vector<ModelShape>& shapes);

    // A pavement or a street: only its top is seen.
    bool IsFlat(const std::vector<ModelShape>& shapes);
    // A tree for afar: a few upright pictures with holes, which stand across each other.
    bool IsCrossed(const std::vector<ModelShape>& shapes);

    // Leaves out what is under the land, which is half of most rocks, and under water.
    void DropBuried(ModelShape& shape, const World& world, const std::array<float, 3>& origin, bool anyWater = false);

    // Gives the vertices the colours of their textures. Shapes one can see through go.
    void PaintModel(std::vector<ModelShape>& shapes, const std::vector<ogc::AssetSourcePtr>& assets,
        std::map<std::string, std::size_t>& notes);

    // Three `indices` for each triangle left. `originals`: the points of the shapes at each
    // position, one for each of their triangles. They live as long as the shapes.
    struct Simplified
    {
        std::vector<std::array<float, 3>> positions;
        std::vector<std::vector<const ShapeVertex*>> originals;
        std::vector<unsigned> indices;
    };

    // Takes away triangles while the surface stays within `error` units, but none once only
    // `fewest` are left. Points stay where they were. `dropSmall`: also separate pieces that
    // are smaller than that. By meshoptimizer.
    Simplified Simplify(const std::vector<ModelShape>& shapes, float error, std::size_t fewest, bool dropSmall);

    struct FarVertex
    {
        std::array<float, 3> position{}, normal{};
        Color color{};
        std::array<float, 2> uv{};  // of the grain, along the side it faces
    };

    struct FarMesh
    {
        std::vector<FarVertex> vertices;
        std::vector<std::array<std::uint16_t, 3>> triangles;
    };

    // The model with fewer triangles, within `error` units of the real one. Its points keep their
    // normals: what was smooth stays smooth, and edges sharp. Colours are the mean of those around.
    FarMesh SimplifyModel(const std::vector<ModelShape>& shapes, float error);

    // One mesh with colours at its vertices and a grain as its texture, which is
    // the same for all: what has one texture takes one draw call.
    std::string FarNif(const FarMesh& mesh);

    // The same model with our name in its header, or nothing if there is no place
    // for one.
    std::string MarkNif(std::span<const std::byte> nif);

    // Whether we wrote this file: an earlier build may be among the assets.
    bool IsOurFarNif(std::span<const std::byte> nif);

    struct ObjectLodCount
    {
        std::size_t meshes{}, merged{}, listed{}, trees{};
    };

    // What is made anew. The game has trees and other objects in the same lists: what is
    // not made anew is copied from its own.
    struct ObjectLodParts
    {
        bool objects{ true }, trees{ true };
    };

    // Which base objects have a mesh already. Worldspaces built at the same time take
    // theirs one after the other, by turn, so that the files are always the same.
    class StandIns
    {
    public:
        std::size_t used{};

        void Wait(std::size_t turn);
        void Done(std::size_t turn);  // also of a worldspace that needs none

    private:
        std::mutex lock_;
        std::condition_variable passed_;
        std::size_t turn_{};
        std::set<std::size_t> done_;
    };

    // The grain, the same for all worldspaces.
    void WriteObjectTextures(const std::filesystem::path& data);

    // Writes the lists of distant objects of a worldspace, and one mesh for each
    // cell with big objects the game has no distant mesh for. Every mesh is that of a
    // base object which is never seen from afar, and of one only.
    ObjectLodCount WriteObjectLod(const std::filesystem::path& data, const Game& game, const World& world,
        const std::vector<ogc::AssetSourcePtr>& assets, ObjectLodParts parts, StandIns& standIns, std::size_t turn,
        unsigned threads, std::map<std::string, std::size_t>& notes);

    // A tree for the near range. Its crown is loose cards: some of them stay, about `crown`
    // triangles, evenly from the whole of it, and are larger, to be as dense as all were. The trunk
    // may be `error` units off. Nothing when a tree is made in another way.
    std::vector<ModelShape> MakeTree(const std::vector<ModelShape>& real, float crown, float error,
        const std::vector<ogc::AssetSourcePtr>& assets, std::map<std::string, std::size_t>& notes);

    // The same for Fallout 3 and New Vegas: one file for each four by four cells, and
    // one atlas for the worldspace. More than 65,535 points in a file need the plugin
    // LOD Fixes. In `merged` are the objects, in `listed` those without a model for afar.
    ObjectLodCount WriteNestedObjectLod(const std::filesystem::path& data, const Game& game, const World& world,
        const std::vector<ogc::AssetSourcePtr>& assets, unsigned threads, std::map<std::string, std::size_t>& notes,
        LodDetail detail = LodDetail::medium);

    // Fallout's distant trees: pictures that turn to the viewer. All worldspaces share one
    // atlas, so all write the same; `once` lets only the first do it.
    std::size_t WriteNestedTreeLod(const std::filesystem::path& data, const World& world,
        const std::vector<ogc::AssetSourcePtr>& assets, std::once_flag& once, unsigned threads,
        std::map<std::string, std::size_t>& notes);

    // The south-west cell of a worldspace's distant land, from its LODSettings. Nothing if it
    // is not Fallout's kind with objects in tiles of 4 cells.
    std::optional<std::array<int, 2>> NestedLodCorner(const World& world, const std::vector<ogc::AssetSourcePtr>& assets);
}
