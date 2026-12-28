// The distant view: materials, and what is read of a model.
#include "ogc/fallout4/DistantWater.h"
#include "ogc/fallout4/LandLod.h"
#include "ogc/fallout4/LodModel.h"
#include "ogc/fallout4/Material.h"
#include "ogc/fallout4/ObjectLod.h"
#include "ogc/gamebryo/DrawOrder.h"
#include "ogc/gamebryo/LandTexture.h"
#include "ogc/gamebryo/LodParts.h"
#include "ogc/grass/Half.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>

using namespace ogc;

namespace
{
    int failures = 0;

    void Check(bool good, const char* what)
    {
        if (!good) {
            std::cerr << "FAILED: " << what << "\n";
            ++failures;
        }
    }

    template <class T>
    void Put(std::string& bytes, T value)
    {
        bytes.append(reinterpret_cast<const char*>(&value), sizeof value);
    }

    std::span<const std::byte> Bytes(const std::string& text) { return std::as_bytes(std::span(text)); }

    std::string MaterialFile(std::uint32_t version, float row, bool lamp = false)
    {
        std::string out = "BGSM";
        const auto flags = [&](std::initializer_list<int> list) { for (const int flag : list) Put(out, std::uint8_t(flag)); };
        const auto floats = [&](std::initializer_list<float> list) { for (const float value : list) Put(out, value); };
        const auto path = [&](const std::string& text) {
            Put(out, std::uint32_t(text.size() + 1));
            out += text + '\0';
        };
        Put(out, version);
        Put(out, std::uint32_t(3));
        floats({ 0.25f, 0, 2, 1, 1 });
        flags({ 0 });
        Put(out, std::uint64_t(0));
        flags({ 128, 1, 1, 1, 0, 0, 0, 1 });  // limit, tested, depth twice, reflections twice, decal, both sides
        flags({ 0, 0, 0, 0 });
        floats({ 0 });
        flags({ 0 });
        floats({ 1 });
        flags({ 1 });  // a palette
        for (const char* name : { "Props/Barrel_d.DDS", "props\\barrel_n.dds", "props\\barrel_s.dds", "props\\colors.dds", "", "", "", "", "" }) path(name);
        flags({ 0, 0 });
        floats({ 2, 0 });
        flags({ 0 });
        floats({ 0 });
        flags({ 1 });
        floats({ 1, 1, 1, 0.5f, 0.75f });
        floats({ 5, -1, -1, -1, -1, -1, -1 });
        path("");
        flags({ 0, lamp });
        if (lamp) floats({ 1, 0.5f, 0 });
        floats({ lamp ? 6.0f : 1.0f });
        flags({ 0, 0, 0, 0, 0, 0, 0, 0 });
        flags({ 0, 0, 0, 0 });
        floats({ 0, 0, 0 });
        flags({ 0, 0, 0, 0 });
        floats({ 0, 0, 0, 0, 0 });
        floats({ row });
        flags({ 0 });
        return out;
    }

    std::string Picture(int width, int height, const std::vector<std::uint8_t>& pixels)
    {
        std::string out(128, '\0');
        const auto put = [&](std::size_t at, std::uint32_t value) { std::memcpy(out.data() + at, &value, 4); };
        put(0, 0x20534444);
        put(4, 124);
        put(8, 0x100F);
        put(12, std::uint32_t(height));
        put(16, std::uint32_t(width));
        put(76, 32);
        put(80, 0x41);
        put(88, 32);
        put(92, 0xFF);
        put(96, 0xFF00);
        put(100, 0xFF0000);
        put(104, 0xFF000000);
        out.append(reinterpret_cast<const char*>(pixels.data()), pixels.size());
        return out;
    }

    void TestMaterial()
    {
        const auto file = MaterialFile(2, 1);
        const auto material = fallout4::ReadMaterial(Bytes(file));
        Check(material.color == "props\\barrel_d.dds" && material.shine == "props\\barrel_s.dds" && material.palette == "props\\colors.dds",
            "the textures of a material");
        Check(material.tested && material.bothSides && !material.decal && !material.effect && !material.blended && !material.tree, "its settings");
        Check(material.usesPalette && material.paletteRow == 1 && material.uvOffset[0] == 0.25f && material.uvScale[0] == 2, "its numbers");
        Check(material.shineScale == 0.5f && material.smoothness == 0.75f && material.glows == std::array<float, 3>{}, "its shine");
        const auto lamp = fallout4::ReadMaterial(Bytes(MaterialFile(2, 1, true)));
        Check(lamp.lit && lamp.glows == std::array<float, 3>{ 6, 3, 0 } && !material.lit, "a lamp glows, other things do not");
        for (std::size_t size = 0; size + 1 < file.size(); size += 7) {
            bool refused = false;
            try {
                (void)fallout4::ReadMaterial(Bytes(file).first(size));
            } catch (const std::runtime_error&) {
                refused = true;
            }
            Check(refused, "a cut material is refused");
        }
        Check(fallout4::MaterialPath("C:\\Projects\\Build\\PC\\Data\\Materials\\LOD/Deco.BGSM") == "lod\\deco.bgsm" &&
            fallout4::MaterialPath("Props\\A.bgsm") == "props\\a.bgsm", "the path of a material");
    }

    void TestLooks()
    {
        std::vector<MemoryAssetEntry> files;
        const auto add = [&](const std::string& path, const std::string& bytes) {
            files.push_back({ path, { Bytes(bytes).begin(), Bytes(bytes).end() } });
        };
        // Green says how far along the palette: here its ends. The lower row is that of 1.
        add("textures/props/barrel_d.dds", Picture(2, 1, { 9, 0, 9, 255, 9, 255, 9, 0 }));
        add("textures/props/barrel_s.dds", Picture(1, 1, { 200, 100, 50, 255 }));
        add("textures/props/colors.dds", Picture(2, 2, { 1, 1, 1, 255, 2, 2, 2, 255, 10, 20, 30, 255, 40, 50, 60, 255 }));
        std::string cube(148, '\0');  // six faces of a pixel: half of them red 100, half of them red 200
        const auto put = [&](std::size_t at, std::uint32_t value) { std::memcpy(cube.data() + at, &value, 4); };
        put(0, 0x20534444);
        put(12, 1);
        put(16, 1);
        put(80, 4);
        put(84, 0x30315844);
        put(128, 28);
        for (int face = 0; face < 6; ++face) cube += { char(face % 2 ? 200 : 100), 0, 0, 0 };
        add("textures/cube.dds", cube);
        std::string old(128, '\0');  // the same as mods save it: a shorter header, and 32 bits a pixel by masks
        const auto set = [&](std::size_t at, std::uint32_t value) { std::memcpy(old.data() + at, &value, 4); };
        set(0, 0x20534444);
        set(4, 124);
        set(12, 1);
        set(16, 1);
        set(76, 32);
        set(80, 0x41);
        set(88, 32);
        for (std::size_t c = 0; c < 4; ++c) set(92 + c * 4, 0xFFu << (c * 8));
        for (int face = 0; face < 6; ++face) old += { char(face % 2 ? 200 : 100), 0, 0, 0 };
        add("textures/old.dds", old);
        const auto made = CreateInMemoryAssetSource("test", std::move(files));
        const auto assets = fallout4::AddLooks({ made.source });
        const auto look = [&](const std::string& path) {
            const auto file = ResolveTextureAsset(path, assets);
            return file ? gamebryo::DecodeDds(file.bytes) : std::nullopt;
        };
        auto material = fallout4::ReadMaterial(Bytes(MaterialFile(2, 1)));
        auto colors = look(fallout4::ColorLook(material));
        Check(colors && colors->pixels == std::vector<std::uint8_t>{ 10, 20, 30, 255, 40, 50, 60, 0 }, "colours of a palette, and its holes");
        material.paletteRow = 0;
        colors = look(fallout4::ColorLook(material));
        Check(colors && colors->pixels[0] == 1, "another row of it");
        auto thin = material;
        thin.tested = true;
        thin.limit = 255;
        colors = look(fallout4::ColorLook(thin));
        Check(colors && colors->pixels[3] == 128, "a palette with another limit for holes");
        const auto shine = look(fallout4::ShineLook(material));
        Check(shine && shine->pixels[0] == 100 && shine->pixels[1] == 75, "shine as the material scales it");
        auto gold = material;
        gold.mirror = "cube.dds";
        fallout4::AddMirrored(gold, assets);
        Check(!gold.mirrors, "a mirror that is switched off");
        gold.mirrorScale = 2;
        fallout4::AddMirrored(gold, assets);
        const auto where = look(gold.glow);
        Check(gold.mirrors && std::abs(gold.glows[0] - 2 * 25000.0f / 65025) < 1e-4f && gold.glows[1] == 0, "the mean light of what it mirrors");
        Check(where && where->pixels == std::vector<std::uint8_t>{ 200, 200, 200, 255 }, "it mirrors where it shines");
        auto silver = material;
        silver.mirror = "old.dds";
        silver.mirrorScale = 2;
        fallout4::AddMirrored(silver, assets);
        Check(silver.mirrors && silver.glows == gold.glows, "the same from a file with the older header");
        material.usesPalette = false;
        Check(fallout4::ColorLook(material) == material.color, "without a palette it is the texture");
        material.limit = 64;
        material.color = "props\\barrel_s.dds";
        colors = look(fallout4::ColorLook(material));
        Check(colors && colors->pixels == std::vector<std::uint8_t>{ 200, 100, 50, 255 }, "another limit for holes leaves what is solid");
    }

    void TestTile()
    {
        // Two triangles in the first cell of a tile. The second has holes, colours and a toggle.
        fallout4::TileShape plain;
        for (const auto& position : { std::array<float, 3>{ 100, 200, 300 }, { 1100, 200, 300 }, { 100, 1200, 300 } }) {
            auto& vertex = plain.vertices.emplace_back();
            vertex.position = position;
            vertex.uv = { position[0] / 2200, position[1] / 2400 };
            vertex.normal = { 0, 0, 1 };
            vertex.tangent = { 0, 1, 0 };
            vertex.bitangent = { 1, 0, 0 };
        }
        plain.triangles = { { 0, 1, 2 } };
        for (std::size_t i = 1; i < plain.cells.size(); ++i) plain.cells[i] = 1;
        plain.textures = { "Data\\Textures\\Terrain\\A.dds", "Data\\Textures\\Terrain\\A_n.dds", "Data\\Textures\\Terrain\\A_s.dds" };
        auto other = plain;
        other.holes = other.bothSides = other.colored = true;
        other.toggle = 0x1234;
        other.light = { 6, 3, 0.125f };
        other.vertices[0].color = { 255, 128, 0 };
        const auto file = fallout4::TileNif({ plain, other }, 4, { -8192, 4096 });

        const auto made = CreateInMemoryAssetSource("test", {});
        const std::vector<AssetSourcePtr> assets{ made.source };
        fallout4::Materials materials(assets);
        const auto shapes = fallout4::ReadLodShapes(Bytes(file), materials, {}, {}, false);
        Check(shapes.size() == 2, "the shapes of a tile read back");
        if (shapes.size() != 2) return;
        const auto& a = shapes[0];
        Check(a.vertices[1].position == std::array<float, 3>{ -8192 + 1100, 4096 + 200, 300 }, "points stand where they are in the world");
        Check(std::abs(a.vertices[1].uv[0] - 0.5f) < 1e-3f && a.vertices[1].normal[2] > 0.99f && a.vertices[1].tangent[1] > 0.99f &&
            a.vertices[1].bitangent[0] > 0.99f, "texture and directions");
        Check(a.texture == "terrain\\a.dds" && a.normals == "terrain\\a_n.dds" && !a.alpha && !a.bothSides, "textures of a tile");
        Check(shapes[1].tested && shapes[1].bothSides && shapes[1].vertices[0].color[1] == 128, "holes and colours");
        Check(file.find("ToggleRefID") != std::string::npos, "what comes and goes with a reference");
        std::string light;
        for (const float number : { 6.0f, 3.0f, 0.125f, 1.0f }) Put(light, number);
        Check(file.find(light) != std::string::npos, "a lamp's own light");
        // After the triangle: the number of triangles, twice 16, and the first cell.
        std::string parts;
        for (const std::uint32_t number : { 1u, 16u, 16u, 0u, 1u, 0xFFFFFFFFu, 0u, 0u, 0u }) Put(parts, number);
        Check(file.find(parts) != std::string::npos, "the triangles of each cell");
    }

    void TestSwaps()
    {
        const auto file = MaterialFile(2, 1);
        std::vector<MemoryAssetEntry> files;
        files.push_back({ "materials/new/wall.bgsm", { Bytes(file).begin(), Bytes(file).end() } });
        const auto made = CreateInMemoryAssetSource("test", std::move(files));
        const std::vector<AssetSourcePtr> assets{ made.source };
        fallout4::Materials materials(assets);
        std::optional<float> row;
        const auto swapped = [&](const std::string& from, const std::string& to) {
            return fallout4::SwappedMaterial("old\\wall.bgsm", { { from, to, 0.25f } }, materials, row);
        };
        Check(swapped("*", "test\\TempArtShader01.bgsm") == "old\\wall.bgsm" && !row, "a material that does not exist changes nothing");
        Check(swapped("old\\*.bgsm", "new\\*.bgsm") == "new\\wall.bgsm" && row == 0.25f, "one that exists does");
    }

    // A file with these blocks, in the game's format.
    std::string Nif(const std::vector<std::pair<std::string, std::string>>& blocks)
    {
        std::string out = "Gamebryo File Format, Version 20.2.0.7\n";
        const auto text = [&](const std::string& value) {
            Put(out, std::uint32_t(value.size()));
            out += value;
        };
        Put(out, 0x14020007u);
        out += '\1';
        for (const auto number : { 12u, unsigned(blocks.size()), 130u }) Put(out, number);
        for (int i = 0; i < 4; ++i) out.append("\1\0", 2);
        Put(out, std::uint16_t(blocks.size()));
        for (const auto& [type, bytes] : blocks) text(type);
        for (std::size_t i = 0; i < blocks.size(); ++i) Put(out, std::uint16_t(i));
        for (const auto& [type, bytes] : blocks) Put(out, std::uint32_t(bytes.size()));
        for (const auto number : { 1u, 5u }) Put(out, number);
        text("chunk");
        Put(out, 0u);
        for (const auto& [type, bytes] : blocks) out += bytes;
        for (const auto number : { 1u, 0u }) Put(out, number);
        return out;
    }

    void TestLand()
    {
        std::string root(84, '\0'), shape(4 + 4 + 4 + 4 + 12 + 36 + 4 + 4, '\0'), bound, box;
        Put(root, 2u);
        Put(root, 1u);
        shape.append(16 + 12, '\0');
        Put(shape, std::uint64_t(0x300000000203));
        shape.append(4 + 2 + 4 + 4, '\0');
        Put(bound, 3u);
        for (const float value : { 8192.0f, 8192.0f, 0.0f, 8192.0f, 8192.0f, 100.0f }) Put(box, value);
        const auto file = Nif({ { "BSMultiBoundNode", root }, { "BSTriShape", shape }, { "BSMultiBound", bound }, { "BSMultiBoundAABB", box } });
        gamebryo::LodMesh mesh;
        mesh.vertices = { { 0, 0, 400 }, { 16384, 0, 800 }, { 0, 16384, 1200 } };
        mesh.triangles = { { 0, 1, 2 } };
        const auto made = fallout4::ReplaceLand(Bytes(file), mesh, 4);
        const auto read = DecodeFallout4NifBlockDirectory(Bytes(made));
        Check(bool(read), "distant land with other land in it reads back");
        if (!read) return;
        const auto land = read.directory.Block(1)->bytes, around = read.directory.Block(3)->bytes;
        Check(land.size() == 72 + 16 + 12 + 8 + 4 + 2 + 4 + 3 * 12 + 6, "size of the land");
        std::uint16_t second[6];
        std::memcpy(second, land.data() + 72 + 16 + 12 + 18 + 12, sizeof second);
        Check(DecodeBinary16(second[0]) == 4096 && DecodeBinary16(second[2]) == 200 && DecodeBinary16(second[4]) == 1 &&
            DecodeBinary16(second[5]) == 1, "a point: a quarter of its place, and south at the lower edge of the texture");
        float bounds[6];
        std::memcpy(bounds, around.data(), sizeof bounds);
        Check(bounds[2] - bounds[5] == -100 && bounds[2] + bounds[5] == 1200, "the box holds the old land and the new");

        shape[72 + 16 + 12] = 0;
        bool refused = false;
        try {
            (void)fallout4::ReplaceLand(Bytes(Nif({ { "BSMultiBoundNode", root }, { "BSTriShape", shape }, { "BSMultiBound", bound }, { "BSMultiBoundAABB", box } })), mesh, 4);
        } catch (const std::runtime_error&) {
            refused = true;
        }
        Check(refused, "land of another layout is refused");
    }

    void TestPonds()
    {
        // A square over the border of two cells, 400 up.
        const std::vector<fallout4::PlacedWater> water{ { { 3584, 512, 400 }, { 4608, 512, 400 }, { 4608, 1536, 400 }, { 3584, 1536, 400 } } };
        gamebryo::LodLand land;
        land.cells = 4;
        land.heights.assign(129 * 129, 300);
        land.heights[8 * 129 + 30] = 500;  // an island
        fallout4::SinkUnder(water, land, 0, 0);
        Check(land.heights[8 * 129 + 29] == 172 && land.heights[8 * 129 + 30] == 500 && land.heights[8 * 129 + 20] == 300, "only the land under a pond sinks");

        std::string root(72, '\0'), shape(100, '\0'), bound, box;
        for (const auto number : { 0u, 2u, 1u }) Put(root, number);
        Put(bound, 3u);
        for (const float value : { 8192.0f, 8192.0f, 0.0f, 8192.0f, 8192.0f, 100.0f }) Put(box, value);
        const auto file = Nif({ { "BSMultiBoundNode", root }, { "BSTriShape", shape }, { "BSMultiBound", bound }, { "BSMultiBoundAABB", box } });
        Check(fallout4::AddWater(file, water, 40, 40, 4) == file, "a tile without ponds stays");
        const auto one = fallout4::AddWater(file, water, 0, 0, 4), two = fallout4::AddWater(one, water, 0, 0, 4);
        const auto first = DecodeFallout4NifBlockDirectory(Bytes(one)), second = DecodeFallout4NifBlockDirectory(Bytes(two));
        Check(first && second, "tiles with ponds read back");
        if (!first || !second) return;
        const auto nodes = [](const NifBlockDirectory& directory) {
            std::size_t count = 0;
            for (std::size_t i = 0; i < directory.Blocks().size(); ++i) count += directory.Block(i)->type == "BSMultiBoundNode";
            return count;
        };
        Check(first.directory.Blocks().size() == 9 && second.directory.Blocks().size() == 11 && nodes(second.directory) == 2, "all water is in one node");
        float bounds[6];
        std::memcpy(bounds, first.directory.Block(3)->bytes.data(), sizeof bounds);
        Check(bounds[2] + bounds[5] == 400, "the box holds the pond");
        const auto pond = first.directory.Block(5)->bytes;
        std::uint32_t parts[8];
        std::memcpy(parts, pond.data() + pond.size() - 16 * 16, 16);
        std::memcpy(parts + 4, pond.data() + pond.size() - 16 * 12, 16);
        Check(parts[1] == 2 && parts[4] == 6 && parts[5] == 2, "each cell has its part");
    }

    void TestOrder()
    {
        // A field of 20 by 20 squares, its triangles in a bad order, and a point too many.
        std::vector<int> points;
        std::vector<std::array<std::uint16_t, 3>> triangles;
        for (int i = 0; i < 442; ++i) points.push_back(i);
        for (int i = 0; i < 800; ++i) {
            const int at = i * 367 % 800, corner = at / 2 % 20 + at / 40 * 21;
            if (at % 2) triangles.push_back({ std::uint16_t(corner), std::uint16_t(corner + 1), std::uint16_t(corner + 22) });
            else triangles.push_back({ std::uint16_t(corner), std::uint16_t(corner + 22), std::uint16_t(corner + 21) });
        }
        const auto same = [&] {
            std::vector<std::array<int, 3>> out;
            for (const auto& t : triangles) {
                std::array<int, 3> corners{ points[t[0]], points[t[1]], points[t[2]] };
                std::rotate(corners.begin(), std::min_element(corners.begin(), corners.end()), corners.end());
                out.push_back(corners);
            }
            std::sort(out.begin(), out.end());
            return out;
        };
        const auto worked = [&] {  // points a card with room for 16 works out
            std::vector<int> kept;
            std::size_t count = 0;
            for (const auto& t : triangles) for (const int point : t) {
                if (std::find(kept.begin(), kept.end(), point) != kept.end()) continue;
                ++count;
                kept.push_back(point);
                if (kept.size() > 16) kept.erase(kept.begin());
            }
            return count;
        };
        const auto before = same();
        const auto had = worked();
        gamebryo::OrderForDrawing(points, triangles);
        Check(points.size() == 441 && same() == before, "the same triangles, facing the same way");
        Check(worked() * 2 < had && worked() < 800, "in an order that is drawn faster");
    }

    void TestTree()
    {
        // A trunk of 32 triangles whose bark is there eight times, and 40 cards of two triangles.
        gamebryo::ModelShape tree;
        const auto point = [&](float x, float y, float z, float u, float v) {
            auto& vertex = tree.vertices.emplace_back();
            vertex.position = { x, y, z };
            vertex.uv = { u, v };
            return std::uint32_t(tree.vertices.size() - 1);
        };
        for (int i = 0; i <= 16; ++i) {
            point(0, 0, float(i) * 50, 0, float(i) / 2);
            point(30, 0, float(i) * 50, 1, float(i) / 2);
        }
        for (std::uint32_t i = 0; i < 32; ++i) tree.triangles.push_back({ i, i + 1 + i % 2, i + 2 - i % 2 });
        for (int i = 0; i < 40; ++i) {
            const float x = 100 + float(i) * 200;
            const auto a = point(x, 0, 900, 0, 0), b = point(x + 100, 0, 900, 1, 0), c = point(x + 100, 0, 1000, 1, 1), d = point(x, 0, 1000, 0, 1);
            tree.triangles.push_back({ a, b, c });
            tree.triangles.push_back({ a, c, d });
        }
        const auto thin = gamebryo::lod::ThinnedTree({ tree }, 8, 20, 10);
        Check(thin.size() == 1 && thin[0].triangles.size() >= 42 && thin[0].triangles.size() <= 52, "a tree with fewer triangles, and half its cards");
        if (thin.size() != 1) return;
        bool inside = true;
        float widest = 0;
        for (const auto& vertex : thin[0].vertices) for (const float value : vertex.uv) inside &= value >= 0 && value <= 1;
        for (const auto& t : thin[0].triangles) {
            const auto &a = thin[0].vertices[t[0]], &b = thin[0].vertices[t[1]];
            if (a.position[0] > 50) widest = std::max(widest, std::abs(a.position[0] - b.position[0]));
        }
        Check(inside, "bark that repeats is stretched");
        Check(widest > 135 && widest < 148, "the cards that are left are larger");
        Check(gamebryo::lod::ThinnedTree({ tree }, 8, 5, 10).empty(), "none of a tree with too many cards");

        // Lines one pixel wide, an eighth of a picture: as many are left, and none is faint.
        gamebryo::Picture lines{ 256, 256, std::vector<std::uint8_t>(256 * 256 * 4, 255) };
        for (std::size_t i = 0; i < 256 * 256; ++i) if (i % 8 != 0) lines.pixels[i * 4 + 3] = 0;
        const auto small = gamebryo::ResizedSharply(lines, 64, 64);
        std::size_t solid = 0, faint = 0;
        for (std::size_t i = 3; i < small.pixels.size(); i += 4) {
            solid += small.pixels[i] == 255;
            faint += small.pixels[i] != 255 && small.pixels[i] != 0;
        }
        Check(solid == 64 * 64 / 8 && faint == 0, "thin lines stay solid in a smaller picture");

        // One card of ten triangles, bent by a twentieth of its size.
        gamebryo::ModelShape twig;
        for (int i = 0; i <= 5; ++i) {
            for (int side = 0; side < 2; ++side) {
                auto& vertex = twig.vertices.emplace_back();
                vertex.position = { float(i) * 20, i % 5 == 0 ? 0.0f : 5.0f, float(side) * 100 };
                vertex.uv = { float(i) / 5, float(side) };
            }
        }
        for (std::uint32_t i = 0; i < 10; ++i) twig.triangles.push_back({ i, i + 1 + i % 2, i + 2 - i % 2 });
        const auto flat = gamebryo::lod::ThinnedTree({ twig }, 8, 20, 10);
        Check(flat.size() == 1 && flat[0].triangles.size() >= 1 && flat[0].triangles.size() <= 4, "a bent card is made flat");
    }

    // A round trunk of eight sides that bends, with a stub: few triangles, but as thick and as high.
    void TestTrunk()
    {
        gamebryo::ModelShape tree;
        const auto tube = [&](float radius, float length, float bend, float aside) {
            const auto start = std::uint32_t(tree.vertices.size());
            constexpr std::uint32_t kSides = 8, kRings = 10;
            for (std::uint32_t ring = 0; ring <= kRings; ++ring) {
                const float part = float(ring) / float(kRings);
                for (std::uint32_t k = 0; k <= kSides; ++k) {
                    auto& vertex = tree.vertices.emplace_back();
                    const float turn = float(k % kSides) / float(kSides) * 6.2831853f, wide = radius * (1 - part * 0.3f);
                    vertex.position = { aside + bend * part * part + std::cos(turn) * wide, std::sin(turn) * wide, length * part };
                    vertex.uv = { float(k) / float(kSides), part };
                }
            }
            for (std::uint32_t ring = 0; ring < kRings; ++ring) for (std::uint32_t k = 0; k < kSides; ++k) {
                const auto a = start + ring * (kSides + 1) + k;
                tree.triangles.push_back({ a, a + 1, a + kSides + 2 });
                tree.triangles.push_back({ a, a + kSides + 2, a + kSides + 1 });
            }
        };
        tube(40, 1000, 200, 0);
        const auto one = gamebryo::lod::ThinnedTree({ tree }, 12, 14, 10);
        Check(one.size() == 1 && one[0].triangles.size() <= 12, "a trunk of three sides");
        if (one.size() != 1) return;
        float low = 1e9f, high = -1e9f, left = 1e9f, right = -1e9f;
        for (const auto& vertex : one[0].vertices) {
            low = std::min(low, vertex.position[2]);
            high = std::max(high, vertex.position[2]);
            if (vertex.position[2] > 300 && vertex.position[2] < 700) left = std::min(left, vertex.position[1]), right = std::max(right, vertex.position[1]);
        }
        Check(low < 20 && high > 900, "as high as the real one");
        Check(right - left > 50 && right - left < 85, "and as thick halfway up, no spike");
        tube(30, 990, 200, 5);
        const auto inner = gamebryo::lod::ThinnedTree({ tree }, 12, 14, 10);
        Check(inner.size() == 1 && inner[0].triangles.size() == one[0].triangles.size(), "wood inside the bark is left out");
    }

    // A flat sheet of many triangles needs few, and its texture stays where it is.
    void TestThin()
    {
        gamebryo::ModelShape sheet;
        for (int y = 0; y <= 10; ++y) for (int x = 0; x <= 10; ++x) {
            auto& vertex = sheet.vertices.emplace_back();
            vertex.position = { float(x) * 10, float(y) * 10, 0 };
            vertex.uv = { float(x) / 10, float(y) / 10 };
            vertex.normal = { 0, 0, 1 };
        }
        for (std::uint32_t y = 0; y < 10; ++y) for (std::uint32_t x = 0; x < 10; ++x) {
            const auto a = y * 11 + x;
            sheet.triangles.push_back({ a, a + 1, a + 12 });
            sheet.triangles.push_back({ a, a + 12, a + 11 });
        }
        std::vector<gamebryo::ModelShape> shapes{ sheet };
        gamebryo::lod::Thin(shapes, 10, 1);
        Check(shapes.size() == 1 && shapes[0].triangles.size() <= 10, "a sheet with fewer triangles");
        if (shapes.size() != 1) return;
        float most = 0;
        bool same = true;
        for (const auto& t : shapes[0].triangles) for (const auto k : t) {
            const auto& vertex = shapes[0].vertices[k];
            most = std::max(most, vertex.position[0] + vertex.position[1]);
            same &= std::abs(vertex.uv[0] * 100 - vertex.position[0]) < 0.01f && std::abs(vertex.uv[1] * 100 - vertex.position[1]) < 0.01f;
        }
        Check(most == 200 && same, "as large, with its texture in place");
    }

    // A model for afar is painted anew when its colours are not those of the real one.
    void TestUnlike()
    {
        std::vector<MemoryAssetEntry> files;
        const auto add = [&](const char* name, std::uint8_t light) {
            const auto file = gamebryo::EncodeDds(gamebryo::Picture{ 16, 16, std::vector<std::uint8_t>(16 * 16 * 4, light) }, false, 1);
            files.push_back({ name, { Bytes(file).begin(), Bytes(file).end() } });
        };
        add("textures/light.dds", 200);
        add("textures/dark.dds", 150);
        const auto made = CreateInMemoryAssetSource("test", std::move(files));
        const std::vector<AssetSourcePtr> assets{ made.source };
        gamebryo::ModelShape square;
        for (const auto& [x, y] : { std::pair{ 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } }) {
            auto& vertex = square.vertices.emplace_back();
            vertex.position = { x * 1000, y * 1000, 0 };
            vertex.uv = { x, y };
            vertex.normal = { 0, 0, 1 };
        }
        square.triangles = { { 0, 1, 2 }, { 0, 2, 3 } };
        square.texture = "light.dds";
        auto dark = square;
        dark.texture = "dark.dds";
        gamebryo::Skins skins(assets);
        gamebryo::lod::Model model;
        model.shapes = { square };
        gamebryo::lod::Detail detail{};
        detail.paint = 16;
        detail.largestPaint = 256;
        const auto same = gamebryo::lod::Unlike(model, { square }, 1, skins, detail), other = gamebryo::lod::Unlike(model, { dark }, 1, skins, detail);
        Check(same && *same < 3, "a model for afar with the real colours");
        Check(other && *other > 40 && *other < 60, "one that is lighter than the real one");
    }
}

int main()
{
    TestMaterial();
    TestLooks();
    TestTile();
    TestSwaps();
    TestPonds();
    TestOrder();
    TestLand();
    TestTree();
    TestTrunk();
    TestThin();
    TestUnlike();
    return failures != 0;
}
