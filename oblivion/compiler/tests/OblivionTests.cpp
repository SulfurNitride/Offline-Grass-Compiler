// What Oblivion does differently from New Vegas, on made-up land and files.
#include "../src/Oblivion.h"

#include "ogc/gamebryo/Objects.h"
#include "ogc/gamebryo/Placement.h"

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
}

int main()
{
    TestNif();
    TestPlugin();
    TestPlacement();
    if (failures == 0) std::puts("ok");
    return failures;
}
