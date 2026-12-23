// Placement rules and the cache file, on a small made-up world.
#include "ogc/gamebryo/CacheWriter.h"
#include "ogc/gamebryo/LandLod.h"
#include "ogc/gamebryo/LandTexture.h"
#include "ogc/gamebryo/Objects.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

#include "../src/NewVegas.h"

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

namespace
{
    // The game's file for a tile: land, water that must stay as it is, and a box.
    std::string LandTile(const std::string& water)
    {
        std::string nif = "Gamebryo File Format, Version 20.2.0.7\n";
        const auto add = [&](auto value) { nif.append(reinterpret_cast<const char*>(&value), sizeof value); };
        const std::vector<std::string> types{ "NiTriShapeData", "NiAdditionalGeometryData", "Water", "BSMultiBoundAABB" };
        std::string box;
        for (const float value : { 8192.0f, 8192.0f, 0.0f, 8192.0f, 8192.0f, 5000.0f }) {
            box.append(reinterpret_cast<const char*>(&value), sizeof value);
        }
        const std::vector<std::string> blocks{ "old land", "old heights", water, box };
        add(std::uint32_t(0x14020007));
        add(std::uint8_t(1));
        add(std::uint32_t(11));
        add(std::uint32_t(blocks.size()));
        add(std::uint32_t(34));
        for (int i = 0; i < 3; ++i) {
            add(std::uint8_t(1));
            add(std::uint8_t(0));
        }
        add(std::uint16_t(types.size()));
        for (const auto& type : types) {
            add(std::uint32_t(type.size()));
            nif += type;
        }
        for (std::uint16_t i = 0; i < types.size(); ++i) add(i);
        for (const auto& block : blocks) add(std::uint32_t(block.size()));
        add(std::uint32_t(1));  // strings
        add(std::uint32_t(4));
        add(std::uint32_t(4));
        nif += "name";
        add(std::uint32_t(0));  // groups
        for (const auto& block : blocks) nif += block;
        add(std::uint32_t(1));  // roots
        add(std::uint32_t(0));
        return nif;
    }

    void TestLandLod()
    {
        World world;
        world.name = "Test";
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 12; ++x) {
                auto& land = world.lands[{ y, x }];
                land.water = -1e30f;
                land.colors.fill(x < 4 ? 255 : 0);
                for (int j = 0; j < 33; ++j) {
                    for (int i = 0; i < 33; ++i) {
                        const int gx = x * 32 + i, gy = y * 32 + j;
                        land.heights[std::size_t(j * 33 + i)] = float(std::abs(gx % 90 - 45) * 30 +
                            std::abs(gy % 70 - 35) * 20 + (gx * 7919 + gy * 104729) % 31);
                    }
                }
            }
        }
        // A fine tile beside a rough one: along the cells both have, the same points.
        const auto fine = SimplifyLand(LandOfQuad(world, {}, {}, 0, 0, 4), 16384, 8);
        const auto rough = SimplifyLand(LandOfQuad(world, {}, {}, 4, 0, 8), 6000, 64);
        const auto edge = [](const LodMesh& mesh, float x) {
            std::vector<std::pair<float, float>> points;
            for (const auto& v : mesh.vertices) {
                if (v[0] == x && v[1] <= 16384) points.push_back({ v[1], v[2] });
            }
            std::sort(points.begin(), points.end());
            return points;
        };
        Check(edge(fine, 16384) == edge(rough, 0) && edge(rough, 0).size() > 8, "tiles of different levels meet");
        Check(rough.triangles.size() <= 6000 && fine.triangles.size() > rough.triangles.size(), "as many triangles as asked");
        auto lake = world;
        for (auto& [cell, land] : lake.lands) land.water = 100000;
        Check(LandOfQuad(lake, {}, {}, 0, 0, 4).heights[7] == LandOfQuad(world, {}, {}, 0, 0, 4).heights[7] - 128,
            "the bed of a lake is well below its water");

        lake.noLand = 1000;
        Check(LandOfQuad(lake, {}, {}, 0, 8, 4).heights[2000] == 1000, "without land it is as high as the map says");

        const auto old = LandTile("water, not to be touched");
        const auto text = ReplaceLand(std::as_bytes(std::span(old)), fine, 16384);
        const auto read = ogc::DecodeFalloutNifBlockDirectory(std::as_bytes(std::span(text)));
        Check(bool(read) && read.directory.Blocks().size() == 4, "a file that can be read");
        if (read) {
            const auto bytes = [&](std::size_t block) {
                const auto view = read.directory.Block(block)->bytes;
                return std::string(reinterpret_cast<const char*>(view.data()), view.size());
            };
            Check(bytes(2) == "water, not to be touched", "the water stays");
            std::array<float, 6> box;
            std::memcpy(box.data(), bytes(3).data(), sizeof box);
            Check(box[2] - box[5] == -5000 && box[2] + box[5] == 5000, "the box still holds the water");
            const auto land = bytes(0);
            std::uint16_t points;
            std::memcpy(&points, land.data() + 4, 2);
            std::array<float, 2> uv;
            const auto at = std::size_t(9 + points * 12 + 3 + 16 + 1);
            std::memcpy(uv.data(), land.data() + at, sizeof uv);
            Check(points == fine.vertices.size() && uv[0] == 1 && uv[1] == 0, "the texture begins in the south-east");
            Check(ReplaceLand(std::as_bytes(std::span(text)), fine, 16384) == text, "a second build is the same");
        }
        bool refused = false;
        try {
            ReplaceLand(std::as_bytes(std::span(old)).first(200), fine, 16384);
        } catch (const std::runtime_error&) {
            refused = true;
        }
        Check(refused, "a damaged file is refused");

        // The pattern of a texture repeats every 256 units and keeps the mean colour.
        World plain;
        plain.lands[{ 0, 0 }].colors.fill(255);
        LandLook look;
        look.textures[0] = { 100, 100, 100 };
        const auto even = LandColors(plain, look, {}, 0, 0, 1024, 4);
        look.repeat = 256;
        look.patterns[0] = { std::vector<Color>(64 * 64), std::vector<Color>(32 * 32), std::vector<Color>(16 * 16) };
        look.patterns[0][2][3] = { 32, 0, 0 };
        look.patterns[0][2][4] = { -32, 0, 0 };
        const auto grained = LandColors(plain, look, {}, 0, 0, 1024, 4);
        Check(even[3][0] == 100 && grained[3][0] == 132 && grained[16 + 3][0] == 132 && grained[16 * 1024 + 4][0] == 68 &&
            grained[5][0] == 100 && grained[1024 + 3][0] == 100, "the pattern of the ground, 16 pixels for a repeat");

        // Only tiles the game has. Their pictures are mirrored.
        const auto assets = ogc::CreateInMemoryAssetSource("test", { { "meshes\\landscape\\lod\\test\\test.level4.x0.y0.nif",
            { std::as_bytes(std::span(old)).begin(), std::as_bytes(std::span(old)).end() } } });
        Check(bool(assets), "assets");
        if (!assets) return;
        for (auto& land : world.lands) {
            for (std::size_t i = 0; i < 33 * 33; ++i) {
                if (land.first.second == 0) land.second.colors[i * 3] = 0;  // no red in the west
            }
        }
        const auto folder = std::filesystem::temp_directory_path() / ("fnv-lod-test-" + std::to_string(std::rand()));
        std::map<std::string, std::size_t> notes;
        Check(HasLandLod(NewVegas(), world, { assets.source }) &&
            WriteLandLod(folder, NewVegas(), world, {}, {}, { assets.source }, 2, notes) == 1, "one tile");
        std::ifstream file(folder / "Textures/landscape/LOD/Test/Diffuse/Test.n.Level4.X0.Y0.dds", std::ios::binary);
        const std::string dds{ std::istreambuf_iterator<char>(file), {} };
        file.close();
        const auto picture = DecodeDds(std::as_bytes(std::span(dds)));
        Check(picture && picture->width == 1024 && picture->pixels[0] > 50 && picture->pixels[1023 * 4] == 0,
            "the first column is the east");
        Check(std::filesystem::exists(folder / "Meshes/landscape/LOD/Test/Test.Level4.X0.Y0.nif") &&
            std::filesystem::exists(folder / "Textures/landscape/LOD/Test/Normals/Test.n.Level4.X0.Y0.dds"), "its files");
        std::filesystem::remove_all(folder);
    }
}

int main()
{
    TestLandLod();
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
