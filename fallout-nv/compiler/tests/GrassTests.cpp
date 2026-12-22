// Placement rules and the cache file, on a small made-up world.
#include "ogc/gamebryo/CacheWriter.h"
#include "ogc/gamebryo/Objects.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

using namespace ogc::gamebryo;

namespace
{
    int failures = 0;

    void Check(bool ok, const char* what)
    {
        if (!ok) {
            std::printf("FAILED: %s\n", what);
            ++failures;
        }
    }

    World Flat()
    {
        World world;
        world.formId = 0xDA726;
        for (int x = 0; x < 2; ++x) {
            Land land;
            land.heights.fill(1000.5f);
            for (std::size_t i = 0; i < land.normals.size(); i += 3) land.normals[i + 2] = 127;
            land.colors.fill(255);
            land.base = { 1, 1, 1, 1 };
            land.water = -1e30f;
            world.lands.emplace(CellCoordinates{ 0, x }, land);
        }
        for (std::uint32_t id = 10; id < 15; ++id) {
            Grass grass;
            grass.key = id * 977;
            grass.record.model = "Landscape/Grass/Test.NIF";
            grass.record.data.density = 30;
            grass.record.data.maximumSlopeDegrees = 50;
            grass.record.data.positionRange = 32;
            world.grasses.emplace(id, grass);
        }
        world.textureGrasses[1] = { 10, 11, 12, 13 };
        world.textureGrasses[2] = { 14 };
        return world;
    }
}

namespace
{
    // An empty house around the origin: a roof at 300 and walls 400 from the
    // middle, as triangles, without a floor. The east wall may miss a door.
    ogc::NgioModelCollision House(bool walls, bool roof, float door)
    {
        ogc::NgioModelCollision model;
        const auto quad = [&](std::array<float, 3> a, std::array<float, 3> b,
                              std::array<float, 3> c, std::array<float, 3> d) {
            for (const auto& points : { std::array{ a, b, c }, std::array{ a, c, d } }) {
                ogc::NgioConvexPiece piece;
                piece.firstPoint = std::uint32_t(model.points.size());
                piece.pointCount = 3;
                piece.layer = 1;
                piece.bounds = { points[0], points[0] };
                for (const auto& point : points) {
                    model.points.push_back(point);
                    for (std::size_t axis = 0; axis < 3; ++axis) {
                        piece.bounds.minimum[axis] = std::min(piece.bounds.minimum[axis], point[axis]);
                        piece.bounds.maximum[axis] = std::max(piece.bounds.maximum[axis], point[axis]);
                    }
                }
                model.pieces.push_back(piece);
            }
        };
        constexpr float w = 400, low = -100, high = 300;
        if (roof) quad({ -w, -w, high }, { w, -w, high }, { w, w, high }, { -w, w, high });
        if (walls) {
            quad({ -w, -w, low }, { w, -w, low }, { w, -w, high }, { -w, -w, high });
            quad({ -w, w, low }, { w, w, low }, { w, w, high }, { -w, w, high });
            quad({ -w, -w, low }, { -w, w, low }, { -w, w, high }, { -w, -w, high });
            quad({ w, -w, low }, { w, -door, low }, { w, -door, high }, { w, -w, high });
            quad({ w, door, low }, { w, w, low }, { w, w, high }, { w, door, high });
        }
        return model;
    }

    void TestSealedIn()
    {
        const auto sealed = [](std::vector<ogc::NgioModelCollision> models, std::array<float, 3> at) {
            ogc::NgioCollisionWorld world;
            for (auto& model : models) {
                ogc::NgioInstance object;
                object.model = world.AddModel(std::move(model));
                world.AddInstance(0, std::move(object));
            }
            return SealedIn(world, at, 1ull << 1).has_value();
        };
        const std::array<float, 3> middle{ 10, 20, 0 };
        Check(sealed({ House(true, true, 0) }, middle), "no grass in a closed house");
        Check(!sealed({ House(true, true, 0) }, { 900, 20, 0 }), "grass beside a closed house");
        Check(sealed({ House(true, true, 60) }, middle), "no grass in a house with a doorway");
        Check(!sealed({ House(true, true, 60) }, { 380, 0, 0 }), "grass in the doorway");
        Check(!sealed({ House(true, true, 400) }, middle), "grass in a shed with an open front");
        Check(!sealed({ House(true, false, 0) }, middle), "grass in a yard without a roof");
        Check(!sealed({ House(false, true, 0) }, middle), "grass under a roof without walls");
        Check(!sealed({ House(true, false, 0), House(false, true, 0) }, middle),
            "two objects do not close a place in");
    }
}

int main()
{
    TestSealedIn();
    auto world = Flat();
    const CellCoordinates cell{ 0, 0 };
    auto& land = world.lands.at(cell);

    // The game's limit of 2 types per texture lets three through.
    Check(GrassOfChunk(world, land, 0, 0, {}).size() == 3, "three grasses per texture");
    // A layer that hides the base texture at one of the nine vertices.
    land.layer[0][0] = 2;
    land.opacity[0][1 * kSide + 1][0] = 1.0f;
    const auto mixed = GrassOfChunk(world, land, 0, 0, {});
    Check(mixed.size() == 4 && mixed[0].density[0] == 0 && mixed[0].density[4] > 0.29f &&
        mixed[3].grass == 14 && mixed[3].density[0] > 0.29f && mixed[3].density[4] == 0,
        "layers and base texture exclude each other");

    Counts counts;
    const auto placed = PlaceCell(world, cell, {}, {}, counts);
    // 64 chunks, 3 types, 36 tries each, 30%.
    Check(counts.placed > 1850 && counts.placed < 2300, "plants per cell");
    bool sound = true;
    for (const auto& chunk : placed.chunks) {
        for (const auto& plant : chunk.plants) {
            sound &= placed.baseHeight + plant.z == 1000 && plant.normal[2] == 247 &&
                plant.light == 255 && plant.x >= -32 && plant.x < 544;
        }
    }
    Check(sound, "plants stand on the ground");
    Check(counts.noLand > 0, "no plants where there is no land");

    // Rejecting plants does not move the others.
    Counts half;
    const auto fewer = PlaceCell(world, cell, {},
        [](std::uint32_t, const auto& at, const auto&) { return at[0] < 2048; }, half);
    std::size_t same = 0, kept = 0;
    for (const auto& chunk : fewer.chunks) {
        for (const auto& other : placed.chunks) {
            if (other.chunk != chunk.chunk || other.grass != chunk.grass) continue;
            for (const auto& plant : chunk.plants) {
                ++kept;
                for (const auto& before : other.plants) {
                    if (std::memcmp(&plant, &before, sizeof plant) == 0) {
                        ++same;
                        break;
                    }
                }
            }
        }
    }
    Check(half.blocked > 0 && kept == half.placed && same == kept, "a rejection moves nothing");

    Settings dense;
    dense.density = 4;
    Counts more;
    PlaceCell(world, cell, dense, {}, more);
    Check(more.placed > 3.5 * double(counts.placed) && more.placed < 4.5 * double(counts.placed),
        "density 4 is four times the plants");

    land.water = 2000;
    Counts wet;
    PlaceCell(world, cell, {}, {}, wet);
    Check(wet.placed == 0 && wet.water > 0, "no land grass under water");

    // The file: every cell is listed, also an empty one.
    const auto path = std::filesystem::temp_directory_path() /
        ("fnv-grass-test-" + std::to_string(std::rand()) + ".fnvgrass");
    const auto size = WriteCache(path, kNewVegasMagic, world, { cell, { 0, 1 } }, { placed, {} });
    std::ifstream file(path, std::ios::binary);
    const std::string bytes{ std::istreambuf_iterator<char>(file), {} };
    file.close();
    std::filesystem::remove(path);
    Header header;
    std::memcpy(&header, bytes.data(), sizeof header);
    GrassEntry grass;
    std::memcpy(&grass, bytes.data() + sizeof header, sizeof grass);
    CellEntry cells[2];
    std::memcpy(cells, bytes.data() + sizeof header + header.grassCount * sizeof grass, sizeof cells);
    Check(bytes.size() == size && header.magic == kNewVegasMagic && header.cellCount == 2 &&
        header.grassCount == 5, "header");
    Check(std::strcmp(grass.model, "landscape\\grass\\test.nif") == 0, "model as the game writes it");
    Check(cells[0].plantCount == counts.placed && cells[1].plantCount == 0 && cells[1].x == 1 &&
        cells[1].offset == bytes.size(), "cells");
    LowestLand lowest[2];
    std::memcpy(lowest, bytes.data() + sizeof header + header.grassCount * sizeof grass + sizeof cells,
        sizeof lowest);
    float low = 1e9f;
    for (int y = 0; y <= 2; ++y) {
        for (int x = 0; x <= 2; ++x) {
            low = std::min(low, world.lands.at(cell).heights[std::size_t((2 + y) * 33 + 4 + x)]);
        }
    }
    const float written = float(lowest[0][kSquaresPerSide + 2] * kHeightStep);
    Check(written <= low && written > low - kHeightStep, "lowest land");
    if (failures == 0) std::puts("ok");
    return failures;
}
