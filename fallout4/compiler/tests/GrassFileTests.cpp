#include "ogc/fallout4/GrassFile.h"

#include "ogc/cgid/Cgid.h"

#include <cstdio>
#include <set>

using namespace ogc;

namespace
{
    int failures = 0;

    void Check(bool good, const char* what)
    {
        if (!good) {
            std::fprintf(stderr, "FAILED: %s\n", what);
            ++failures;
        }
    }

    // One cell of flat land with one grass type under the FormID `id`.
    gamebryo::World Meadow(std::uint32_t id)
    {
        gamebryo::World world;
        world.name = "Test";
        LandscapeRecord record;
        record.normals.emplace();
        for (std::size_t i = 2; i < record.normals->size(); i += 3) {
            (*record.normals)[i] = 127;
        }
        for (std::uint8_t quadrant = 0; quadrant < 4; ++quadrant) {
            LandscapeLayer layer;
            layer.quadrant = quadrant;
            layer.textureFormId = 5;
            record.layers.push_back(layer);
        }
        gamebryo::Land land;
        land.heights.fill(100.0F);
        land.record = std::make_shared<const LandscapeRecord>(std::move(record));
        land.water = -1000.0F;
        world.lands.emplace(gamebryo::CellCoordinates{ 2, -3 }, std::move(land));
        world.textureGrasses[5] = { id };
        gamebryo::Grass grass;
        grass.key = 1234;
        grass.record.model = "grass.nif";
        auto& data = grass.record.data;
        data.density = 50;
        data.maximumSlopeDegrees = 90;
        data.positionRange = 30.0F;
        world.grasses[id] = grass;
        return world;
    }

    std::set<std::vector<std::uint16_t>> Plants(const fallout4::GrassFile& file)
    {
        std::set<std::vector<std::uint16_t>> result;
        const auto read = DecodeCgid(*file.bytes);
        Check(bool(read), "the file can be read");
        for (const auto& type : read.value.grassTypes) {
            for (const auto& patch : type.patches) {
                for (std::size_t at = 0; at < patch.packedWords.size(); at += 16) {
                    result.emplace(patch.packedWords.begin() + std::ptrdiff_t(at),
                        patch.packedWords.begin() + std::ptrdiff_t(at + 16));
                }
            }
        }
        return result;
    }
}

int main()
{
    const gamebryo::CellCoordinates cell{ 2, -3 };
    const fallout4::Tables tables;
    const fallout4::GrassModels models{ { 7, { 12, 20, {} } }, { 9, { 12, 20, {} } } };
    const auto world = Meadow(7);
    const auto build = [&](const gamebryo::World& in, const fallout4::GrassModels& with,
                           const fallout4::Allowed& allowed) {
        return fallout4::BuildGrassFile(in, cell, {}, with, tables, allowed);
    };
    const auto all = build(world, models, {});
    Check(all.bytes && all.plants > 100, "grass on a meadow");
    Check(all.bytes == build(world, models, {}).bytes, "the same file every time");
    const auto plants = Plants(all);
    Check(plants == Plants(build(Meadow(9), models, {})), "the load order moves no plant");

    // Half of the cell is taken: the plants of the other half stay as they are.
    const auto half = build(world, models,
        [](std::uint32_t, const std::array<float, 3>& position, const auto&) { return position[0] < -10240.0F; });
    const auto left = Plants(half);
    Check(half.blocked > 0 && half.plants > 0 && half.plants + half.blocked == all.plants, "every plant is counted");
    std::size_t same = 0;
    for (const auto& plant : left) {
        same += plants.contains(plant);
    }
    Check(same == left.size(), "a plant in an object moves no other");

    const auto none = build(world, models, [](auto, const auto&, const auto&) { return false; });
    Check(none.bytes && none.plants == 0 && none.bytes->size() == 4, "a file without plants, so the game makes none");
    Check(build(world, {}, {}).plants == 0, "a grass without a model is left out");
    auto bare = Meadow(7);
    bare.textureGrasses.clear();
    Check(!build(bare, models, {}).bytes, "no file where nothing grows");
    Check(fallout4::GrassFileName("Commonwealth", { 21, -20 }) == "Commonwealthx-020y0021.gid", "file name");
    return failures != 0;
}
