// What the distant objects of Fallout 3, New Vegas and Fallout 4 have in common: simpler
// models, painted anew, and their textures in one picture.
#pragma once

#include "ogc/gamebryo/BakeModel.h"

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ogc::gamebryo::lod
{
    constexpr float kSmallest = 400.0f;       // units; smaller objects need a model of their own
    // Triangles a model we make may always have: thin things go first.
    constexpr std::size_t kFewest = 256;
    constexpr std::size_t kFewestFar = 64;
    constexpr std::size_t kMostOfModel = 150'000;  // triangles of all copies of a model we make, on one map
    constexpr float kPlainFar = 2500.0f;  // units: larger ones keep their painted texture there, some 100 pixels high
    // A model for afar lacks what it has nothing within so many units of, or this part of its size.
    constexpr float kBesideReal = 150.0f, kPartOfReal = 0.04f;
    constexpr double kMostLacking = 0.15;  // of what one sees; more: we make one
    constexpr double kFewHoles = 0.03, kMostHoles = 0.5;  // fences and masts keep their own
    constexpr char kPainted[] = "?painted\\";
    constexpr char kWhite[] = "?white";       // of models with coloured vertices

    struct Detail
    {
        // Objects of this size are also shown in the far range, the High files, which begin
        // some 30,000 units away: there 1,000 units are 40 pixels on a 1440p screen.
        float landmark;
        // Of a model we make: units it may be off. 4 are a pixel at 4K where distant objects begin.
        float error;
        // The same in the far range, where 12 are a pixel at 4K.
        float farError;
        // Of a model painted anew: units to a pixel, and the largest picture for one.
        float paint;
        int largestPaint;
        // In the near range a tree has branches: triangles for each unit of its size, of the
        // crown, and units the trunk may be off. 0: it stays crossed pictures.
        float crown, trunk;
        std::size_t mostBranches;  // triangles of branches in one file; its largest trees have them
        // Points loaded at once. The game has 4 GB of addresses, where Direct3D keeps all meshes, 72
        // bytes a point, and crashes when they are full: docs/experiments/E-ttw.md.
        std::size_t mostPoints;
        int largestTexture;
        std::size_t mostSolid;  // atlases
        float reach{ 16 };      // painting looks for the real surface this part of the model's size away
        float beside{ kBesideReal };  // units: what is nearer to the model than this is not missing from it
        bool fillPaint{};  // finer where a picture has room left
    };

    constexpr Detail DetailOf(LodDetail detail)
    {
        switch (detail) {
        case LodDetail::high: return { 700, 2, 12, 4, 1024, 0.6f, 6, 40'000, 8'000'000, 1024, 4 };
        case LodDetail::low: return { 1000, 8, 32, 16, 256, 0, 12, 0, 6'000'000, 512, 1 };
        default: return { 1000, 4, 16, 8, 512, 0.3f, 12, 20'000, 7'000'000, 1024, 2 };
        }
    }

    // A texture as a shape uses it. Whether one can see through it is up to the shape:
    // solid ones may keep something else in their alpha, but LOD Fixes tests it for all.
    // See HasHoles for the exception.
    using Skin = std::pair<std::string, bool>;  // path, see-through

    struct Place
    {
        int x{}, y{}, width{}, height{};
    };

    // The textures of many models in one picture, and their normals in another of
    // half the size.
    struct Atlas
    {
        int width{}, height{};
        bool transparent{};
        std::map<Skin, Place> places;
    };

    struct Model
    {
        std::vector<ModelShape> shapes;
        std::vector<ModelShape> tree;  // a tree with branches, for the near range
        std::vector<ModelShape> far;   // coarser, with coloured points; none: as near
        bool made{};  // by us, from the model seen from near
        bool pavement{};
        std::optional<Picture> painted, paintedBumps, paintedGloss;  // for the shape with the texture kPainted + path
        std::string error;
        std::map<std::string, std::size_t> notes;
    };

    int PowerOfTwo(int side);

    // Atlases for all, each as small as it can be; none when they need more than `most`.
    std::vector<Atlas> Packed(std::vector<std::pair<Skin, Place>> list, int largest, std::size_t most, bool transparent);

    // Textures repeat, an atlas cannot: cuts the triangles where a repeat begins.
    void CutRepeats(ModelShape& shape);

    // For shapes whose model has none: from the triangles and their texture.
    void AddDirections(ModelShape& shape);

    // Some models have a texture with holes and no setting for it. Alpha that
    // is nearly all on or off is holes; anything between is shine or the like.
    bool HasHoles(const Picture& picture);

    // The part of the faces, 0 to 1, that one can see through. The texture is repeated.
    double ClearPart(const ModelShape& shape, const Picture& picture);

    // Gives the solid shapes one new texture, with the look of the real model.
    void PaintAnew(Model& model, const std::string& path, std::vector<ModelShape> real, float scale, Skins& skins, const Detail& detail);

    // How far the colours of the solid shapes are from those of the real model: Baked::unlike.
    // Nothing when they cannot be painted.
    std::optional<double> Unlike(const Model& model, const std::vector<ModelShape>& real, float scale, Skins& skins, const Detail& detail);

    // Our own model: fewer triangles, with the colours of its textures at the points. As
    // many go as leave it within `error` units of the real one, but not below kFewest.
    std::vector<ModelShape> SimplifiedModel(const std::vector<ModelShape>& shapes, float error, std::size_t fewest = kFewest,
        bool dropSmall = false);

    std::vector<ModelShape> SimplifiedForMany(const std::vector<ModelShape>& shapes, float scale, std::size_t copies, const Detail& detail);

    // A tree with the textures it has: `trunk` triangles or some more for its trunk and branches, off by at
    // most `error` units. Of its loose cards, made flat, evenly some: `crown` triangles, but no less than the part `fewest`.
    // They are larger, to be as dense as all were. Nothing when all are more than 14 times `crown`, as
    // of groups of shrubs: then PictureOfTree shows more for less.
    std::vector<ModelShape> ThinnedTree(std::vector<ModelShape> real, std::size_t trunk, std::size_t crown, float error, double fewest = 0.5);

    // The same shapes and textures with fewer triangles, down to `most` in all, where that leaves them within
    // `error` units. Where a texture has a seam, the seam stays.
    void Thin(std::vector<ModelShape>& shapes, std::size_t most, float error);

    // Some models for afar lack a wing or the roofs of the real one: then ours is better, if it has more.
    void MakeWhole(Model& model, const std::vector<ModelShape>& real, float scale, std::size_t copies, Skins& skins,
        const std::vector<ogc::AssetSourcePtr>& assets, const Detail& detail);

    // Ruined walls and pillars can be crossed pictures too. Paths have small letters.
    bool IsPlant(const std::string& path);
}
