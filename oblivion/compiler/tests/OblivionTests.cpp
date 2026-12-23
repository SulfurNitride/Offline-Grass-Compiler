// What Oblivion does differently from New Vegas, on made-up land and files.
#include "../src/Oblivion.h"

#include "ogc/gamebryo/LandLod.h"
#include "ogc/gamebryo/Objects.h"
#include "ogc/gamebryo/Placement.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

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

    bool Near(float a, float b) { return std::abs(a - b) < 1e-3f; }

    struct Bytes
    {
        std::string data;

        template <class T>
        Bytes& Add(T value)
        {
            data.append(reinterpret_cast<const char*>(&value), sizeof value);
            return *this;
        }
        Bytes& Text(const std::string& text)
        {
            Add(std::uint32_t(text.size()));
            data += text;
            return *this;
        }
        std::span<const std::byte> Span() const { return std::as_bytes(std::span(data)); }
    };

    // One node with one mesh of three vertices.
    Bytes Nif(bool old)
    {
        Bytes nif;
        nif.data = old ? "NetImmerse File Format, Version 10.0.1.2\n" :
                         "Gamebryo File Format, Version 20.0.0.4\n";
        nif.Add(std::uint32_t(old ? 0x0A000102 : 0x14000004));
        if (!old) nif.Add(std::uint8_t(1)).Add(std::uint32_t(11));
        nif.Add(std::uint32_t(3)).Add(std::uint32_t(old ? 1 : 11));
        for (int i = 0; i < 3; ++i) nif.Add(std::uint8_t(1)).Add(std::uint8_t(0));
        nif.Add(std::uint16_t(3)).Text("NiNode").Text("NiTriShape").Text("NiTriShapeData");
        for (std::uint16_t i = 0; i < 3; ++i) nif.Add(i);
        nif.Add(std::uint32_t(0));  // groups
        const auto begin = [&] {
            if (old) nif.Add(std::uint32_t(0));
        };
        const auto object = [&](const char* name) {
            begin();
            nif.Text(name).Add(std::uint32_t(0)).Add(-1).Add(std::uint16_t(0));
            for (const float value : { 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1 }) nif.Add(value);
            nif.Add(std::uint32_t(0)).Add(-1);
        };
        object("Scene");
        nif.Add(std::uint32_t(1)).Add(std::uint32_t(1)).Add(std::uint32_t(0));
        object("Leaves");
        nif.Add(std::uint32_t(2)).Add(-1).Add(std::uint8_t(0));
        begin();
        if (!old) nif.Add(std::uint32_t(0));
        nif.Add(std::uint16_t(3));
        if (!old) nif.Add(std::uint16_t(0));
        nif.Add(std::uint8_t(1));
        for (const float value : { -10.0f, 0.0f, 0.0f, 10.0f, 5.0f, 0.0f, 0.0f, 0.0f, 40.0f }) nif.Add(value);
        nif.Add(std::uint16_t(0)).Add(std::uint8_t(0));
        for (int i = 0; i < 4; ++i) nif.Add(0.0f);
        nif.Add(std::uint8_t(0)).Add(std::uint16_t(0));
        if (!old) nif.Add(-1);
        nif.Add(std::uint16_t(1)).Add(std::uint32_t(3));
        if (!old) nif.Add(std::uint8_t(1));
        nif.Add(std::uint16_t(0)).Add(std::uint16_t(1)).Add(std::uint16_t(2)).Add(std::uint16_t(0));
        nif.Add(std::uint32_t(1)).Add(std::uint32_t(0));  // the root
        return nif;
    }

    void TestNif()
    {
        for (const bool old : { false, true }) {
            auto nif = Nif(old);
            const auto directory = ogc::DecodeOblivionNifBlockDirectory(nif.Span());
            Check(bool(directory) && directory.directory.Blocks().size() == 3, "every block is found");
            const auto bounds = GrassBounds(Oblivion(), nif.Span());
            Check(bounds && bounds->minimum[0] == -10 && bounds->maximum[1] == 5 &&
                bounds->maximum[2] == 40, "size of a grass model");
            Check(ogc::ExtractOblivionModelCollision(nif.Span()).Empty(), "no collision");
            nif.data += '\0';
            Check(!ogc::DecodeOblivionNifBlockDirectory(nif.Span()), "a file that is too long");
            nif.data.resize(nif.data.size() - 6);
            Check(!ogc::DecodeOblivionNifBlockDirectory(nif.Span()), "a file that is too short");
        }
    }

    void TestPlugin()
    {
        Bytes plugin;
        const auto record = [&](const char* type, std::uint32_t id) {
            plugin.data += type;
            plugin.Add(std::uint32_t(0)).Add(std::uint32_t(0)).Add(id).Add(std::uint32_t(0));
        };
        record("TES4", 0);
        plugin.data += "GRUP";
        plugin.Add(std::uint32_t(60)).Add(0x53415247).Add(std::uint32_t(0)).Add(std::uint32_t(0));
        record("GRAS", 0x111);
        record("GRAS", 0x222);
        const auto scan = ogc::ScanPlugin(plugin.Span(), ogc::PluginFormat::tes4);
        Check(scan.index.records.size() == 3 && scan.index.records.back().formId == 0x222, "headers of 20 bytes");
    }

    void TestPlacement()
    {
        World world;
        world.rules = Oblivion().rules;
        Land land;
        // Rises to the east by 32 for each vertex, which is 128 wide.
        for (std::size_t i = 0; i < land.heights.size(); ++i) land.heights[i] = float(i % 33) * 32;
        for (std::size_t i = 0; i < land.normals.size(); i += 3) land.normals[i + 2] = 127;
        // One vertex leans, the first corner of the square at 256, 256.
        const std::size_t leaning = (2 * 33 + 2) * 3;
        land.normals[leaning] = 127;
        land.normals[leaning + 2] = 0;
        land.colors.fill(255);
        land.base = { 1, 1, 1, 1 };
        land.water = -1e30f;
        world.lands.emplace(CellCoordinates{ 0, 0 }, land);

        const auto normal = [&](float x, float y, std::uint8_t flags) {
            return SurfaceAt(world, x, y, flags)->normal;
        };
        Check(Near(normal(370, 380, 0)[0], 1), "normal of the square's first corner");
        const float slope = 32 / std::sqrt(32.0f * 32 + 128 * 128);
        const auto face = normal(1000, 1000, ogc::kGrassFitToSlope | ogc::kGrassVertexLighting);
        Check(Near(face[0], -slope) && Near(face[1], 0) && face[2] > 0, "normal of the land itself");
        const auto between = normal(1000, 1000, ogc::kGrassFitToSlope);
        Check(between[0] < 0 && between[0] > -slope, "normal between land and vertex");
        world.rules = {};
        Check(Near(normal(370, 380, 0)[0], 0), "New Vegas takes the nearest vertex");

        // iMinGrassSize spreads the plants, but does not thin them out.
        Grass grass;
        grass.key = 5;
        grass.record.data.density = 20;
        grass.record.data.maximumSlopeDegrees = 90;
        grass.record.data.positionRange = 40;
        world.grasses.emplace(10, grass);
        world.textureGrasses[1] = { 10 };
        const auto plants = [&](const Rules& rules) {
            world.rules = rules;
            Counts counts;
            PlaceCell(world, { 0, 0 }, {}, {}, counts);
            return double(counts.placed);
        };
        const double ratio = plants(Oblivion().rules) / plants({});
        Check(ratio > 1.8 && ratio < 2.2, "density is kept when the tries are capped");
    }

    // Two quads of hills side by side, as a world of cells.
    World Hills()
    {
        World world;
        world.formId = 60;
        for (int y = 0; y < kLodCells; ++y) {
            for (int x = 0; x < kLodCells * 2; ++x) {
                auto& land = world.lands[{ y, x }];
                for (int j = 0; j < 33; ++j) {
                    for (int i = 0; i < 33; ++i) {
                        const int gx = x * 32 + i, gy = y * 32 + j;
                        const int bump = (gx * 7919 + gy * 104729) % 31;
                        land.heights[std::size_t(j * 33 + i)] = float(std::abs(gx % 200 - 100) * 24 +
                            std::abs(gy % 150 - 75) * 16 + bump) - 400;
                    }
                }
            }
        }
        return world;
    }

    void TestLandLod()
    {
        const auto world = Hills();
        PlacedCell cell;
        cell.chunks.push_back({ 9, 1, { Plant{ 130, 260, 0, {}, 0 } } });
        const auto left = LandOfQuad(world, { { 2, 3 } }, { cell }, 0, 0);
        const auto right = LandOfQuad(world, {}, {}, kLodCells, 0);
        const auto at = [](int x, int y) { return std::size_t(y) * kLodSide + std::size_t(x); };
        Check(std::count(left.grass.begin(), left.grass.end(), 1) == 4 &&
            left.grass[at(3 * 32 + 5, 2 * 32 + 6)] == 1, "grass is where the plant is");
        Check(LandOfQuad(world, {}, {}, 0, kLodCells).heights[at(5, 5)] == -2048, "no land is far down");

        const auto a = SimplifyLand(left), b = SimplifyLand(right);
        Check(a.strip.size() - 2 <= 65535 && a.triangles.size() > 30000, "fills the strip");
        // The strip is the same triangles, the same way up.
        std::vector<std::array<std::uint16_t, 3>> strip, list = a.triangles;
        for (std::size_t i = 2; i < a.strip.size(); ++i) {
            std::array<std::uint16_t, 3> t{ a.strip[i - 2], a.strip[i - 1], a.strip[i] };
            if (i % 2) std::swap(t[1], t[2]);
            if (t[0] != t[1] && t[1] != t[2] && t[0] != t[2]) strip.push_back(t);
        }
        for (auto* triangles : { &strip, &list }) {
            for (auto& t : *triangles) std::rotate(t.begin(), std::min_element(t.begin(), t.end()), t.end());
            std::sort(triangles->begin(), triangles->end());
        }
        Check(strip == list, "strip and triangles agree");
        double area = 0;
        bool up = true;
        for (const auto& t : a.triangles) {
            const auto &p = a.vertices[t[0]], &q = a.vertices[t[1]], &r = a.vertices[t[2]];
            const double twice = double(q[0] - p[0]) * (r[1] - p[1]) - double(q[1] - p[1]) * (r[0] - p[0]);
            up &= twice > 0;
            area += twice / 2;
        }
        Check(up && area == 131072.0 * 131072.0, "covers the quad once");

        const auto edge = [](const LodMesh& mesh, float x) {
            std::vector<std::pair<float, float>> points;
            for (const auto& v : mesh.vertices) {
                if (v[0] == x) points.push_back({ v[1], v[2] });
            }
            std::sort(points.begin(), points.end());
            return points;
        };
        Check(edge(a, 131072) == edge(b, 0) && edge(a, 131072).size() > 20, "neighbours meet");

        LodLand flat{ std::vector<float>(left.heights.size(), 64.0f), std::vector<std::uint8_t>(left.grass.size()) };
        const auto plain = SimplifyLand(flat);
        Check(plain.triangles.size() == 2 && plain.vertices[0][2] == 64, "flat land is two triangles");
        const auto nif = LodNif(a, -131072, 0);
        const auto directory = ogc::DecodeOblivionNifBlockDirectory(std::as_bytes(std::span(nif)));
        Check(bool(directory) && directory.directory.Blocks().size() == 2, "a file that can be read");
    }
}

int main()
{
    TestNif();
    TestPlugin();
    TestPlacement();
    TestLandLod();
    if (failures == 0) std::puts("ok");
    return failures;
}
