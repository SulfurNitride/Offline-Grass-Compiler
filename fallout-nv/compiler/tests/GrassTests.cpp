// Placement rules and the cache file, on a small made-up world.
#include "ogc/gamebryo/BakeModel.h"

#include "ogc/gamebryo/CacheWriter.h"
#include "ogc/gamebryo/LandLod.h"
#include "ogc/gamebryo/LandTexture.h"
#include "ogc/gamebryo/ObjectLod.h"
#include "ogc/gamebryo/Objects.h"

#include <mutex>
#include <bit>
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

    // A NIF of one upright square, 512 wide and from 512 below its origin to 512
    // above; its texture repeats `repeat` times across. `lift`: of its outermost node.
    std::string Square(float repeat, const std::string& texture, float lift = 0)
    {
        std::string file = "Gamebryo File Format, Version 20.2.0.7\n";
        const auto add = [](std::string& to, auto value) { to.append(reinterpret_cast<const char*>(&value), sizeof value); };
        std::string shape, shader, textures, data;
        for (const int value : { -1, 0, -1, 14 }) add(shape, value);
        for (const float value : { 0.0f, 0.0f, lift, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f }) add(shape, value);
        for (const int value : { 1, 1, -1, 3, -1, 0, 0 }) add(shape, value);
        add(shape, std::uint8_t(0));
        for (const int value : { -1, 0, -1 }) add(shader, value);
        add(shader, std::uint16_t(1));
        for (const int value : { 1, 0, 0 }) add(shader, value);
        add(shader, 1.0f);
        for (const int value : { 3, 2, 0, 0, 0, 0 }) add(shader, value);
        add(textures, 1);
        add(textures, std::uint32_t(texture.size()));
        textures += texture;
        add(data, 0);
        add(data, std::uint16_t(4));
        add(data, std::uint16_t(0));
        add(data, std::uint8_t(1));
        for (const float value : { 0, 0, -512, 512, 0, -512, 512, 0, 512, 0, 0, 512 }) add(data, value);
        add(data, std::uint16_t(1));
        add(data, std::uint8_t(0));
        for (int i = 0; i < 4; ++i) add(data, 0.0f);
        add(data, std::uint8_t(0));
        for (const float value : { 0.0f, 1.0f, repeat, 1.0f, repeat, 0.0f, 0.0f, 0.0f }) add(data, value);
        add(data, std::uint16_t(0));
        add(data, -1);
        add(data, std::uint16_t(2));
        add(data, 6);
        add(data, std::uint8_t(1));
        for (const std::uint16_t value : { 0, 1, 2, 0, 2, 3, 0 }) add(data, value);
        const std::vector<std::pair<std::string, std::string>> blocks{ { "NiTriShape", shape },
            { "BSShaderPPLightingProperty", shader }, { "BSShaderTextureSet", textures }, { "NiTriShapeData", data } };
        add(file, std::uint32_t(0x14020007));
        add(file, std::uint8_t(1));
        for (const int value : { 11, 4, 34 }) add(file, value);
        for (int i = 0; i < 3; ++i) file += std::string("\1\0", 2);
        add(file, std::uint16_t(4));
        for (const auto& [type, block] : blocks) {
            add(file, std::uint32_t(type.size()));
            file += type;
        }
        for (std::uint16_t i = 0; i < 4; ++i) add(file, i);
        for (const auto& [type, block] : blocks) add(file, std::uint32_t(block.size()));
        for (int i = 0; i < 3; ++i) add(file, 0);
        for (const auto& [type, block] : blocks) file += block;
        add(file, 1);
        add(file, 0);
        return file;
    }

    // Some mods for Fallout 4 leave blue empty: then it follows from red and green.
    void TestPaintedBumps(std::uint8_t blueOfBumps)
    {
        const auto bytes = [](const std::string& text) {
            const auto view = std::as_bytes(std::span(text));
            return std::vector<std::byte>(view.begin(), view.end());
        };
        const auto plain = [](std::array<std::uint8_t, 4> color) {
            Picture picture{ 64, 64, {} };
            for (int i = 0; i < 64 * 64; ++i) picture.pixels.insert(picture.pixels.end(), color.begin(), color.end());
            return picture;
        };
        // Bumps that look to where u and v grow: here to the right and down.
        const std::vector<ogc::AssetSourcePtr> assets{ ogc::CreateInMemoryAssetSource("test", {
            { "textures/wall.dds", bytes(EncodeDds(plain({ 100, 100, 100, 255 }), true, 1)) },
            { "textures/wall_n.dds", bytes(EncodeDds(plain({ 189, 204, blueOfBumps, 96 }), true, 1, true)) } }).source };
        ModelShape wall;
        const std::array<std::array<float, 4>, 4> corners{ { { 0, 0, 0, 1 }, { 512, 0, 1, 1 }, { 512, 512, 1, 0 }, { 0, 512, 0, 0 } } };
        for (const auto& [x, z, u, v] : corners) {
            auto& vertex = wall.vertices.emplace_back();
            vertex.position = { x, 0, z };
            vertex.uv = { u, v };
            vertex.normal = { 0, -1, 0 };
            vertex.tangent = { 0, 0, -1 };
            vertex.bitangent = { 1, 0, 0 };
        }
        wall.triangles = { { 0, 1, 2 }, { 0, 2, 3 } };
        wall.texture = "textures\\wall.dds";
        wall.normals = "textures\\wall_n.dds";
        wall.shiny = true;
        Skins skins(assets, blueOfBumps == 0);
        const auto baked = BakeModel({ wall }, { 0 }, { wall }, skins, 8, 512);
        Check(baked.has_value(), "a wall is painted");
        if (!baked) return;
        const auto& bumps = baked->bumps;
        for (const auto& vertex : baked->shape.vertices) {
            const auto at = (std::size_t(vertex.uv[1] * float(bumps.height - 1)) * std::size_t(bumps.width) +
                std::size_t(vertex.uv[0] * float(bumps.width - 1))) * 4;
            const auto part = [&](std::size_t c) { return float(bumps.pixels[at + c]) / 127.5f - 1; };
            std::array<float, 3> way{};
            for (std::size_t i = 0; i < 3; ++i) way[i] = part(0) * vertex.bitangent[i] + part(1) * vertex.tangent[i] + part(2) * vertex.normal[i];
            Check(std::abs(way[0] - 0.48f) < 0.05f && std::abs(way[1] + 0.63f) < 0.05f && std::abs(way[2] + 0.6f) < 0.05f,
                "painted bumps look the same way as the real ones");
            Check(std::abs(int(bumps.pixels[at + 3]) - 96) < 4, "and shine as much");
        }
        const auto picture = [](float x, float y) {
            ModelShape shape;
            shape.alpha = true;
            for (const auto& [side, up] : { std::pair{ -1.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 300.0f }, { -1.0f, 300.0f } }) {
                shape.vertices.emplace_back().position = { side * x, side * y, up };
            }
            shape.triangles = { { 0, 1, 2 }, { 0, 2, 3 } };
            return shape;
        };
        Check(IsCrossed({ picture(100, 0), picture(0, 100) }), "crossed pictures are a tree");
        Check(!IsCrossed({ picture(100, 0), picture(100, 0) }), "a fence is not");
        // A leaf 100 wide and 200 high, that looks along y and leans a little.
        ModelShape leaf;
        leaf.texture = wall.texture;
        leaf.bothSides = true;
        for (const auto& [u, v] : { std::pair{ 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } }) {
            auto& corner = leaf.vertices.emplace_back();
            corner.position = { u * 100 - 50, v * 20, v * 200 };
            corner.uv = { u, v };
            corner.normal = { 0, 1, 0 };
            corner.tangent = { 0, 0, 1 };
            corner.bitangent = { 1, 0, 0 };
            corner.color = { 255, 255, 255 };
        }
        leaf.triangles = { { 0, 1, 2 }, { 0, 2, 3 } };
        const auto photo = PictureOfTree({ leaf }, skins, 64);
        Check(photo && photo->picture.width == 128 && photo->picture.height == 64, "a tree becomes two pictures");
        if (photo) {
            const auto pixel = [&](int x, int y) { return &photo->picture.pixels[std::size_t(y * 128 + x) * 4]; };
            Check(pixel(16, 32)[3] == 255 && std::abs(pixel(16, 32)[0] - 100) < 5, "with its colour");
            Check(pixel(50, 32)[3] == 0 && pixel(50, 32)[0] == pixel(16, 32)[0], "and holes where nothing is");
            Check(IsCrossed({ photo->shape }), "they stand across each other");
            for (const auto& t : photo->shape.triangles) {
                const auto &a = photo->shape.vertices[t[0]], &b = photo->shape.vertices[t[1]], &c = photo->shape.vertices[t[2]];
                std::array<float, 3> e{}, f{};
                for (std::size_t i = 0; i < 3; ++i) e[i] = b.position[i] - a.position[i], f[i] = c.position[i] - a.position[i];
                const float x = e[1] * f[2] - e[2] * f[1], y = e[2] * f[0] - e[0] * f[2];
                Check(x * a.normal[0] + y * a.normal[1] >= 0, "and look where their normals do");
            }
        }
        ModelShape crown;
        crown.alpha = crown.tested = true;
        crown.texture = "leaf.dds";
        for (int i = 0; i < 100; ++i) {
            for (const auto& [u, v] : { std::pair{ 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } }) {
                auto& corner = crown.vertices.emplace_back();
                corner.position = { float(i) * 100 + u * 20, 0, v * 20 };
                corner.uv = { u, v };
            }
            const auto at = std::uint32_t(i) * 4;
            crown.triangles.push_back({ at, at + 1, at + 2 });
            crown.triangles.push_back({ at, at + 2, at + 3 });
        }
        std::map<std::string, std::size_t> notes;
        const auto tree = MakeTree({ crown }, 60, 4, {}, notes);
        Check(tree.size() == 1 && tree[0].triangles.size() == 60, "a tree keeps a share of its leaves");
        if (tree.size() == 1 && tree[0].vertices.size() == 120) {
            const auto& points = tree[0].vertices;
            Check(points[0].position[0] < 500 && points[119].position[0] > 9500, "from the whole crown");
            Check(std::abs(points[1].position[0] - points[0].position[0] - 20 * std::sqrt(100 / 30.0f)) < 0.1f, "and larger ones");
        }
        crown.vertices[0].uv[0] = 5;
        Check(MakeTree({ crown }, 60, 4, {}, notes).empty(), "leaves that repeat their texture are not cards");
        auto lit = wall;
        lit.glow = wall.texture;
        lit.glows = { 0, 0.5f, 2 };
        const auto sign = BakeModel({ wall }, { 0 }, { lit }, skins, 8, 512);
        Check(sign.has_value(), "a sign is painted");
        if (!sign) return;
        const auto* middle = &sign->picture.pixels[(std::size_t(sign->picture.height / 2) * std::size_t(sign->picture.width) + std::size_t(sign->picture.width / 2)) * 4];
        Check(std::abs(middle[0] - 100) < 5 && std::abs(middle[1] - 150) < 6 && middle[2] == 255, "with the light it gives");

        // Half look sideways and shine, half look up and do not: alpha does not weigh.
        Picture half{ 4, 4, std::vector<std::uint8_t>(4 * 4 * 4, 128) };
        for (std::size_t i = 0; i < half.pixels.size(); i += 4) {
            const bool sideways = i / 4 % 2 == 0;
            half.pixels[i + (sideways ? 0 : 2)] = 255;
            half.pixels[i + 3] = sideways ? 255 : 0;
        }
        const auto file = EncodeDds(half, true, 1, true);
        const auto* end = reinterpret_cast<const std::uint8_t*>(file.data()) + file.size() - 8;
        const int red = end[1] >> 3, blue = end[0] & 31;  // of 31
        Check(std::abs(red - 26) < 2 && std::abs(blue - 26) < 2, "smaller levels of bumps are the middle, with length 1");
        const auto black = DecodeDds(bytes(EncodeDds(plain({ 0, 0, 0, 255 }), false, 1)));
        Check(black && black->pixels[3] == 255, "black is not transparent");

        // Fallout 4 has files with the format as a number.
        const auto numbered = [&](std::uint32_t format, const std::array<std::uint8_t, 16>& block) {
            std::string whole(148, '\0');
            const auto put = [&](std::size_t at, std::uint32_t value) { std::memcpy(whole.data() + at, &value, 4); };
            put(0, 0x20534444);
            put(4, 124);
            put(12, 4);
            put(16, 4);
            put(28, 1);
            put(80, 4);
            put(84, 0x30315844);
            put(128, format);
            whole.append(reinterpret_cast<const char*>(block.data()), block.size());
            return DecodeDds(bytes(whole));
        };
        // Mode 6: red, blue and alpha have all bits, green only the last.
        const auto seven = numbered(98, { 0xC0, 0xFF, 0x1F, 0, 0xF8, 0xFF, 0xFF, 0xFF, 1 });
        Check(seven && seven->pixels[0] == 255 && seven->pixels[1] == 1 && seven->pixels[2] == 255 && seven->pixels[3] == 255, "BC7");
        const auto five = numbered(83, { 204, 204, 0, 0, 0, 0, 0, 0, 128, 128 });
        Check(five && five->pixels[0] == 204 && five->pixels[1] == 128 && std::abs(five->pixels[2] - 229) < 3, "BC5, with the third way made up");
        Check(!numbered(2, {}), "a format we do not know is refused");

        // A mast of thin bars, beside a wall: an eighth of its pixels, at any size.
        Picture bars{ 256, 256, std::vector<std::uint8_t>(256 * 256 * 4, 255) };
        for (std::size_t i = 0; i < 256 * 256; ++i) if (i % 256 < 128 && i % 8 != 0) bars.pixels[i * 4 + 3] = 0;
        const auto shown = [](const Picture& picture, int left, int right) {
            int count = 0;
            for (int y = 0; y < picture.height; ++y) {
                for (int x = left; x < right; ++x) count += picture.pixels[std::size_t(y * picture.width + x) * 4 + 3] > 128;
            }
            return double(count) / ((right - left) * picture.height);
        };
        const auto level = [&] {  // of 64 pixels, as a file of its own
            auto whole = EncodeDds(bars, true, 2);
            whole[12] = whole[16] = 64;
            whole[13] = whole[17] = 0;
            return DecodeDds(bytes(whole.erase(128, 256 * 256 + 128 * 128)));
        }();
        for (const auto& picture : { *level, ResizedWithHoles(bars, 64, 64) }) {
            Check(picture.width == 64 && std::abs(shown(picture, 0, 32) - 0.125) < 0.02, "thin bars show in a smaller picture");
            Check(shown(picture, 32, 64) == 1, "and what is solid stays so");
        }
        Check(shown(Resized(bars, 64, 64), 0, 32) == 0, "which halving alone loses");
    }

    void TestObjectLod()
    {
        const auto bytes = [](const std::string& text) {
            const auto view = std::as_bytes(std::span(text));
            return std::vector<std::byte>(view.begin(), view.end());
        };
        std::string settings;
        const auto add = [&](auto value) { settings.append(reinterpret_cast<const char*>(&value), sizeof value); };
        for (const int value : { 4, 4, 16 }) add(value);
        for (const int value : { -4, -4, 3, 3 }) add(std::int16_t(value));
        add(4);
        Picture red{ 64, 64, std::vector<std::uint8_t>(64 * 64 * 4, 255) };
        for (std::size_t i = 0; i < red.pixels.size(); i += 4) {
            red.pixels[i] = 120;
            red.pixels[i + 1] = red.pixels[i + 2] = 0;
        }
        const auto dds = EncodeDds(red, true, 1);
        for (std::size_t i = 0; i < red.pixels.size(); i += 4) {
            red.pixels[i] = 0;
            red.pixels[i + 2] = 180;
        }
        const auto source = ogc::CreateInMemoryAssetSource("test", {
            { "meshes/house.nif", bytes(Square(3, "textures\\blue.dds")) },  // red from afar, until now
            { "textures/blue.dds", bytes(EncodeDds(red, true, 1)) },
            { "lodsettings/test.dlodsettings", bytes(settings) },
            { "meshes/house_lod.nif", bytes(Square(3, "Data\\textures\\red.dds")) },
            { "meshes/big.nif", bytes(Square(1, "textures\\red.dds")) },
            { "meshes/big_imposter.nif", bytes(Square(1, "textures\\red.dds")) },
            { "textures/red.dds", bytes(dds) } });
        Check(bool(source), "test files");
        if (!source) return;

        World world;
        world.name = "Test";
        for (int y = -4; y < 4; ++y) {
            for (int x = -4; x < 4; ++x) {
                auto& land = world.lands[{ y, x }];
                land.water = -1e30f;
                land.heights.fill(1000);
            }
        }
        const auto place = [&](const char* model, float x, float y, float z) -> Object& {
            Object object;
            object.baseType = 0x54415453;  // STAT
            object.model = model;
            object.position = { x, y, z };
            world.objects.push_back(object);
            return world.objects.back();
        };
        place("house.nif", 4096 * 2 + 100, 4096 + 100, 1000);  // the tile at 0, 0: x 2, y 1
        place("house.nif", 4096 * 2 + 100, 4096 + 900, 5000).important = true;
        place("house.nif", 100, 100, 5000).parented = true;
        place("house.nif", 100, 100, -5000);  // all of it below the land
        place("big.nif", -100, -100, 5000).scale = 2;
        place("big.nif", -100, -100, 5000).scale = 0.3f;  // too small
        place("big_imposter.nif", 100, 100, 5000).scale = 9;

        const auto folder = std::filesystem::temp_directory_path() / ("fnv-object-test-" + std::to_string(std::rand()));
        const auto build = [&](const char* name, unsigned threads, LodDetail detail = LodDetail::medium) {
            std::map<std::string, std::size_t> notes;
            const auto count = WriteNestedObjectLod(folder / name, NewVegas(), world, { source.source }, threads, notes, detail);
            Check(notes.empty(), "nothing to note about distant objects");
            std::map<std::string, std::string> files;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(folder / name)) {
                if (!entry.is_regular_file()) continue;
                std::ifstream in(entry.path(), std::ios::binary);
                files[entry.path().filename().string()] = { std::istreambuf_iterator<char>(in), {} };
            }
            return std::pair(count, files);
        };
        const auto [count, files] = build("one", 1);
        const auto many = build("many", 7).second;
        Check(build("low", 1, LodDetail::low).second != files && build("high", 1, LodDetail::high).second != files, "detail changes distant objects");
        std::filesystem::remove_all(folder);
        Check(files == many, "distant objects do not depend on the number of threads");
        Check(count.merged == 4 && count.listed == 1, "which objects are seen from afar");
        Check(files.size() == 6 && files.contains("Test.Level4.X0.Y0.nif") && files.contains("Test.Level4.High.X0.Y0.nif") &&
            files.contains("Test.Level4.High.X-4.Y-4.nif") &&
            files.contains("Test.Level4.X-4.Y-4.nif") && files.contains("Test.Buildings.dds") && files.contains("Test.Buildings_n.dds"),
            "files of distant objects");
        if (files.size() != 6) return;
        const auto atlas = DecodeDds(std::as_bytes(std::span(files.at("Test.Buildings.dds"))));
        Check(bool(atlas), "the atlas can be read");
        if (!atlas) return;
        std::size_t blue = 0, reds = 0;
        for (std::size_t i = 0; i + 3 < atlas->pixels.size(); i += 4) {
            blue += atlas->pixels[i + 2] > 160 && atlas->pixels[i] < 20;
            reds += atlas->pixels[i] > 100 && atlas->pixels[i + 2] < 20;
        }
        Check(blue > 1000 && reds > 100, "a model for afar gets the look of the real object");
        const auto& tile = files.at("Test.Level4.X0.Y0.nif");
        const auto shapes = ReadModelShapes(NewVegas(), std::as_bytes(std::span(tile)));
        const auto nif = ogc::DecodeFalloutNifBlockDirectory(std::as_bytes(std::span(tile)));
        Check(bool(nif) && shapes.size() == 1 && shapes[0].texture == "Textures\\Landscape\\LOD\\Test\\Blocks\\Test.Buildings.dds",
            "a tile is one shape with the atlas");
        if (!nif || shapes.size() != 1) return;
        bool inAtlas = true;
        float area = 0;
        for (const auto& vertex : shapes[0].vertices) {
            for (const float value : vertex.uv) inAtlas &= value > 0 && value < 1;
        }
        for (const auto& t : shapes[0].triangles) {
            const auto &a = shapes[0].vertices[t[0]].position, &b = shapes[0].vertices[t[1]].position, &c = shapes[0].vertices[t[2]].position;
            area += std::abs((b[0] - a[0]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[0] - a[0])) / 2;
        }
        Check(inAtlas && shapes[0].triangles.size() == 19, "a repeated texture is cut into parts of the atlas");
        // But for one corner, 512 / 3 wide and 1024 / 3 high, that is under the land.
        Check(std::abs(area - (2 * 512 * 1024 - 512.0f * 1024 / 18)) < 10, "only what is under the land is gone");
        const auto node = nif.directory.Block(1)->bytes;
        std::uint32_t segment[2];
        std::memcpy(segment, node.data() + node.size() - 16 * 9 + (1 + 2 * 4) * 9 + 1, sizeof segment);
        Check(segment[0] == 0 && segment[1] == 19, "the triangles belong to the segment of their cell");
    }

    // A city with coordinates of its own is shown at its place in the worldspace; ponds are shown.
    std::array<float, 3> LowestOf(const std::string& file)
    {
        std::array<float, 3> low{ 1e9f, 1e9f, 1e9f };
        for (const auto& shape : ReadModelShapes(NewVegas(), std::as_bytes(std::span(file)))) {
            for (const auto& vertex : shape.vertices) {
                for (std::size_t i = 0; i < 3; ++i) low[i] = std::min(low[i], vertex.position[i]);
            }
        }
        return low;
    }

    void TestCityLod()
    {
        const auto bytes = [](const std::string& text) {
            const auto view = std::as_bytes(std::span(text));
            return std::vector<std::byte>(view.begin(), view.end());
        };
        std::string settings;
        const auto add = [&](auto value) { settings.append(reinterpret_cast<const char*>(&value), sizeof value); };
        for (const int value : { 4, 4, 16 }) add(value);
        for (const int value : { -8, -8, 31, 31 }) add(std::int16_t(value));
        add(4);
        const auto source = ogc::CreateInMemoryAssetSource("test", {
            { "lodsettings/test.dlodsettings", bytes(settings) },
            { "meshes/tent.nif", bytes(Square(1, "textures\\gray.dds", 3000)) },  // the game drops the 3000
            { "meshes/pond.nif", bytes(Square(1, "textures\\gray.dds")) },
            { "textures/gray.dds", bytes(EncodeDds(Picture{ 64, 64, std::vector<std::uint8_t>(64 * 64 * 4, 255) }, true, 1)) } });
        Check(bool(source), "test files");
        if (!source) return;

        const auto build = [&](int common, bool walkable = false, const std::string& name = "City", const std::string& variant = {}, bool lake = false) {
            World world;
            world.name = "Test";
            for (int y = -4; y < 4; ++y) {
                for (int x = -4; x < 4; ++x) {
                    auto& land = world.lands[{ y, x }];
                    land.water = -1e30f;
                    land.heights.fill(1000);
                }
            }
            const auto place = [](std::vector<Object>& to, const std::string& model, float x, float y, float z) -> Object& {
                Object object;
                object.baseType = 0x54415453;  // STAT
                object.model = model;
                object.position = { x, y, z };
                to.push_back(object);
                return to.back();
            };
            auto& city = world.cities[0x99];
            for (int i = 0; i < common; ++i) {
                const float x = float(i) * 200, y = float(i * i) * 50;
                place(world.objects, "thing" + std::to_string(i) + "_wl.nif", x, y, 2000);
                place(city, "thing" + std::to_string(i) + ".nif", x + 50000, y - 90000, 700);
            }
            for (int i = 0; i < 60; ++i) place(city, "crate.nif", 50000 + float(i) * 40, -89000, 700);
            place(city, "tent.nif", 51000, -89000, 1500);
            place(city, "tent.nif", 1000, 1000, 5700);  // only the Strip is known without common things
            world.cityNames[0x99] = name;
            if (!variant.empty()) place(world.objects, variant, 1100, 1000, 2700);
            if (lake) {
                auto& land = world.lands[{ 0, 0 }];
                land.heights[16 * 33 + 16] = 100;
                land.water = 900;
                world.lakeColors[{ 0, 0 }] = { 40, 50, 20 };
            }
            if (walkable) world.walkable.push_back({ { { 0, 0 }, { 4000, 0 }, { 0, 4000 } } });
            auto& pond = place(world.objects, "pond.nif", 2000, 3000, 7000);
            pond.baseType = 0x54415750;  // PWAT
            pond.base = 0x77;
            world.waterColors[0x77] = { 40, 50, 20 };

            const auto folder = std::filesystem::temp_directory_path() / ("fnv-city-test-" + std::to_string(std::rand()));
            std::map<std::string, std::size_t> notes;
            const auto count = WriteNestedObjectLod(folder, NewVegas(), world, { source.source }, 2, notes);
            Check(notes.empty(), "nothing to note about a city");
            std::string tile;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
                if (entry.path().filename() != "Test.Level4.X0.Y0.nif") continue;
                std::ifstream in(entry.path(), std::ios::binary);
                tile = { std::istreambuf_iterator<char>(in), {} };
            }
            std::filesystem::remove_all(folder);
            return std::pair(count.merged, tile);
        };
        Check(build(5).first == 1, "a city of which the place is not known is left out");
        Check(build(5, false, "TheStripWorldNew").first == 2, "the Strip is made to fit its gap");
        Check(build(12, true).first == 1, "nothing of a city where one can walk outside it");
        Check(build(12, false, "City", "tent02b.nif").first == 1, "not where the worldspace has another variant of it");
        Check(build(12, false, "City", {}, true).first == 3, "a small lake has water of its own");
        Check(LowestOf(build(0, false, "City", {}, true).second)[2] == 868, "just under the game's, also where its corners are in the ground");
        const auto [merged, tile] = build(12);
        Check(merged == 2, "a city's tent and a pond are seen from afar");
        if (merged != 2) return;
        // A 17th part, which starts where the first 16 end.
        std::string head(9, '\0');
        head[0] = 17;
        Check(tile.find(head) != std::string::npos, "a city's things have a part of their own");
        const auto low = LowestOf(tile);
        // The tent: at 1000, 1000, 2800, and down to 512 below.
        Check(std::abs(low[0] - 1000) < 2 && std::abs(low[1] - 1000) < 2 && std::abs(low[2] - 2288) < 2, "a city's things are at their place");
    }

    void TestTreeLod()
    {
        const auto bytes = [](const std::string& text) {
            const auto view = std::as_bytes(std::span(text));
            return std::vector<std::byte>(view.begin(), view.end());
        };
        std::string settings;
        const auto add = [&](auto value) { settings.append(reinterpret_cast<const char*>(&value), sizeof value); };
        for (const int value : { 4, 4, 16 }) add(value);
        for (const int value : { -4, -4, 11, 11 }) add(std::int16_t(value));
        add(4);
        const auto dds = EncodeDds(Picture{ 64, 32, std::vector<std::uint8_t>(64 * 32 * 4, 255) }, true, 1);
        const auto source = ogc::CreateInMemoryAssetSource("test", {
            { "lodsettings/test.dlodsettings", bytes(settings) },
            { "meshes/yucca_lod.nif", bytes("a model for afar") },
            { "textures/trees/billboards/shrub.dds", bytes(dds) },
            { "textures/terrain/lodgen/pack.esm/elm_00000012.dds", bytes(dds) },
            { "textures/terrain/lodgen/pack.esm/elm_00000012.txt", bytes("[LOD]\r\nWidth=140.5\r\nHeight=0\r\nShiftZ=-3\r\n") } });
        Check(bool(source), "test files");
        if (!source) return;

        World world;
        world.name = "Test";
        world.distantTrees[0x10] = { "landscape\\shrub.spt", "game.esm", 0x10, 175, 170 };
        world.distantTrees[0x01000012] = { "elm.spt", "pack.esm", 0x12, 300, 200 };
        world.distantTrees[0x13] = { "yucca.nif", "game.esm", 0x13, 0, 0 };
        world.distantTrees[0x14] = { "bare.spt", "game.esm", 0x14, 10, 10 };
        const auto place = [&](std::uint32_t id, std::uint32_t base, float x, float y) -> Object& {
            Object object;
            object.formId = id;
            object.base = base;
            object.baseType = 0x45455254;  // TREE
            object.position = { x, y, 7 };
            world.objects.push_back(object);
            return world.objects.back();
        };
        place(0x100, 0x10, 100, 100);                 // the block at -4, -4: up to cell 3
        place(0x101, 0x10, 200, 100).mastered = true;  // changed by a later plugin
        place(0x05000102, 0x01000012, 4096 * 4, 100).mastered = true;  // the block at 4, -4
        place(0x103, 0x13, 100, 100);
        place(0x104, 0x10, 100, 100).angles[0] = 1;
        place(0x105, 0x10, 100, 100).parented = true;
        place(0x106, 0x14, 100, 100);
        place(0x107, 0x15, 100, 100);

        const auto folder = std::filesystem::temp_directory_path() / ("fnv-tree-test-" + std::to_string(std::rand()));
        std::map<std::string, std::size_t> notes;
        std::once_flag once;
        const auto count = WriteNestedTreeLod(folder, world, { source.source }, once, 1, notes);
        const auto read = [&](const std::string& name) {
            std::ifstream in(folder / name, std::ios::binary);
            return std::string{ std::istreambuf_iterator<char>(in), {} };
        };
        const std::string trees = "Meshes/landscape/LOD/Test/Trees/";
        const auto types = read(trees + "TreeTypes.lst");
        const auto west = read(trees + "Test.Level8.X-4.Y-4.dtl"), east = read(trees + "Test.Level8.X4.Y-4.dtl");
        const auto atlas = read("Textures/landscape/Trees/TreeDeadLod.dds");
        std::filesystem::remove_all(folder);
        const auto number = [](const std::string& data, std::size_t at) {
            std::uint32_t value = 0;
            if (at + 4 <= data.size()) std::memcpy(&value, data.data() + at, 4);
            return value;
        };
        const auto real = [&](const std::string& data, std::size_t at) { return std::bit_cast<float>(number(data, at)); };
        Check(count == 3 && notes.size() == 2, "which trees are seen from afar");
        Check(!atlas.empty() && types.size() == 4 + 2 * 32 && number(types, 0) == 2, "two kinds of trees and their atlas");
        Check(real(types, 8) == 175 && real(types, 12) == 170, "the game's own picture has the size of its tree");
        Check(real(types, 40) == 140.5f && real(types, 44) == 200, "a pack's picture has its own size where it gives one");
        Check(west.size() == 12 + 2 * 32 && number(west, 8) == 2, "trees by block of 8 cells");
        Check(number(west, 12 + 20) == 0x100 && number(west, 44 + 20) == 0x01000101, "the FormID by which the game hides a picture");
        Check(east.size() == 12 + 32 && number(east, 12 + 20) == 0x01000102 && real(east, 12 + 8) == 4, "a pack's shift");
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
        // The game multiplies distant land by 0.55 + 0.8 * noise. White noise: 1.35, the game's own: 1.079.
        const auto white = EncodeDds(Picture{ 4, 4, std::vector<std::uint8_t>(64, 255) }, false, 1);
        const auto noise = ogc::CreateInMemoryAssetSource("noise", { { "textures\\effects\\noisemap.dds",
            { std::as_bytes(std::span(white)).begin(), std::as_bytes(std::span(white)).end() } } });
        const std::string warning = "noise over distant land not read: textures\\effects\\noisemap.dds";
        const auto warned = notes[warning];
        WriteLandLod(folder, NewVegas(), world, {}, {}, { noise.source, assets.source }, 2, notes);
        std::ifstream again(folder / "Textures/landscape/LOD/Test/Diffuse/Test.n.Level4.X0.Y0.dds", std::ios::binary);
        const std::string darker{ std::istreambuf_iterator<char>(again), {} };
        again.close();
        const auto under = DecodeDds(std::as_bytes(std::span(darker)));
        Check(warned == 1 && notes[warning] == 1 && picture && under &&
            std::abs(float(under->pixels[0]) * 1.35f - float(picture->pixels[0]) * 1.079f) < 10, "as bright as the ground under the player's own noise");
        Check(std::filesystem::exists(folder / "Meshes/landscape/LOD/Test/Test.Level4.X0.Y0.nif") &&
            std::filesystem::exists(folder / "Textures/landscape/LOD/Test/Normals/Test.n.Level4.X0.Y0.dds"), "its files");
        std::filesystem::remove_all(folder);
    }
}

int main()
{
    TestLandLod();
    TestPaintedBumps(208);
    TestPaintedBumps(0);
    TestObjectLod();
    TestCityLod();
    TestTreeLod();
    TestSealedIn();
    auto world = Flat();
    const CellCoordinates cell{ 0, 0 };
    auto& land = world.lands.at(cell);

    // The game's limit of 2 types per texture lets three through.
    Check(GrassOfChunk(world, land, 0, 0, {}).size() == 3, "three grasses per texture");
    // A layer that hides the base texture at one of the nine vertices.
    land.layer[0][0] = 2;
    land.opacity[0].resize(kSide * kSide);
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
