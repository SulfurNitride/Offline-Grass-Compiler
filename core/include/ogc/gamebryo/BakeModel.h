// Paints a model for afar with the look of the real one, which mods may have changed since
// the model for afar was made. See docs/experiments/E-fnv-object-lod.md, "Painted anew".
#pragma once

#include "ogc/gamebryo/ObjectLod.h"

#include <memory>

namespace ogc::gamebryo
{
    // The textures of real models, each read once and with its smaller levels.
    class Skins
    {
    public:
        struct Levels
        {
            std::vector<Picture> levels;  // each half the one before
            bool holes{};
        };

        // `fillsBlue`: FillBlue for bumps, for Fallout 4.
        explicit Skins(const std::vector<ogc::AssetSourcePtr>& assets, bool fillsBlue = false) : assets_(assets), fillsBlue_(fillsBlue) {}

        // Null when it cannot be read.
        std::shared_ptr<const Levels> Get(const std::string& path, bool bumps = false);

        // When no more are needed.
        void Clear();

    private:
        struct Entry
        {
            std::once_flag once;
            std::shared_ptr<const Levels> levels;
            std::size_t bytes{}, used{};  // and when: the number of the call
        };
        const std::vector<ogc::AssetSourcePtr>& assets_;
        bool fillsBlue_;
        std::mutex lock_;
        std::map<std::string, std::shared_ptr<Entry>> entries_;
        std::size_t bytes_{}, calls_{};
    };

    struct Baked
    {
        ModelShape shape;  // all of `far`, with its place in the pictures
        Picture picture;
        Picture bumps;     // the way the real surface looks, and in alpha how it shines
        Picture gloss;     // Fallout 4: ModelShape::gloss of the real one. Else empty
        double unlike{};   // how far the colours of `far` are from these, 0 to 255, patch by patch
    };

    // Where the real one has nothing, the texture of `far` stays. Shapes with `holes` keep
    // theirs. The picture is at most `largest` wide, or twice
    // that if it would lose more than half the detail.
    // The real surface may be 1/`reach` of the size of `far` away.
    // Nothing when `far` has too many separate faces, or nothing of `real` is near them.
    std::optional<Baked> BakeModel(const std::vector<ModelShape>& far, const std::vector<char>& holes,
        const std::vector<ModelShape>& real, Skins& skins, float unitsPerPixel, int largest, float reach = 16, bool fill = false);

    // How much of what one sees of `real` from around it and above, 0 to 1, has nothing of `far`
    // within `near` units.
    double Lacking(const std::vector<ModelShape>& far, const std::vector<ModelShape>& real, Skins& skins, float near);

    // A tree as two upright pictures which stand across each other where its trunk is, each of
    // at most `side` pixels. The colours and the holes are those of the real one.
    std::optional<Baked> PictureOfTree(const std::vector<ModelShape>& real, Skins& skins, int side);
}
