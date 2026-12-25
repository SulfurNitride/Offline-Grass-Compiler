// What Oblivion does differently from New Vegas, on made-up land and files.
#include "../src/Oblivion.h"

#include "ogc/gamebryo/LandLod.h"
#include "ogc/gamebryo/ObjectLod.h"
#include "ogc/gamebryo/LandTexture.h"
#include "ogc/gamebryo/Objects.h"
#include "ogc/gamebryo/Placement.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <optional>
#include <thread>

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
            ogc::GrassData data;
            data.heightRange = 0.5f;
            auto largest = Largest(*bounds, data);
            Check(largest.minimum[0] == -10 && largest.maximum[2] == 60, "the tallest plant");
            data.flags = ogc::kGrassUniformScale;
            largest = Largest(*bounds, data);
            Check(largest.minimum[0] == -15 && largest.maximum[1] == 8 && largest.maximum[2] == 60,
                "the widest plant");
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

    // Heart of the Dead's archive declares more bytes of folder names than it has.
    void TestArchiveHeader()
    {
        const auto open = [](std::uint32_t declared, std::uint32_t shift) {
            const std::string folder("meshes\0", 7), name("good.nif\0", 9);
            constexpr std::uint32_t kEnd = 36 + 16 + 8 + 16 + 9;
            Bytes archive;
            archive.data.assign("BSA\0", 4);
            for (const std::uint32_t value : { 103u, 36u, 3u, 1u, 1u, declared, 9u, 1u }) archive.Add(value);
            archive.Add(std::uint64_t(1)).Add(std::uint32_t(1)).Add(std::uint32_t(36 + 16 + 9));
            archive.Add(std::uint8_t(7));
            archive.data += folder;
            archive.Add(std::uint64_t(1)).Add(std::uint32_t(40)).Add(kEnd + shift);
            archive.data += name + std::string(40, 'x');
            const auto path = std::filesystem::temp_directory_path() / "ogc-oblivion-header.bsa";
            std::ofstream(path, std::ios::binary) << archive.data;
            const auto created = ogc::CreateOblivionBsaAssetSource("test", path, 1024, false);
            const bool read = created && created.source->Read("meshes/good.nif").bytes.size() == 40;
            std::filesystem::remove(path);
            return read;
        };
        Check(open(7, 0), "an archive");
        Check(open(27, 0), "too many declared folder-name bytes");
        Check(!open(6, 0), "too few declared folder-name bytes");
        Check(!open(7, 1), "a file that ends after the archive");
        Check(!open(27, std::uint32_t(-1)), "a file that starts in the names");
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

    void TestObjectLod()
    {
        // A box of 1000 units, its corners shared by three sides.
        ModelShape box;
        for (int i = 0; i < 8; ++i) {
            box.vertices.push_back({ { i & 1 ? 1000.0f : 0.0f, i & 2 ? 1000.0f : 0.0f, i & 4 ? 1000.0f : 0.0f }, {}, { 200, 100, 50 } });
        }
        box.triangles = { { 0, 2, 1 }, { 1, 2, 3 }, { 4, 5, 6 }, { 5, 7, 6 }, { 0, 1, 4 }, { 1, 5, 4 },
            { 2, 6, 3 }, { 3, 6, 7 }, { 0, 4, 2 }, { 2, 4, 6 }, { 1, 3, 5 }, { 3, 7, 5 } };
        const auto mesh = SimplifyModel({ box }, 100);
        Check(mesh.triangles.size() == 12 && mesh.vertices.size() == 24, "a box keeps its sides and sharp edges");
        bool straight = true, colored = true;
        for (const auto& v : mesh.vertices) {
            const float most = std::max({ std::abs(v.normal[0]), std::abs(v.normal[1]), std::abs(v.normal[2]) });
            straight &= std::abs(most - 1) < 1e-5f;
            colored &= std::abs(v.color[0] - 200) < 0.1f && std::abs(v.color[2] - 50) < 0.1f;
        }
        Check(straight && colored, "with their normals and colours");
        Check(SimplifyModel({ box }, 5000).triangles.empty(), "nothing is left of what is smaller than the detail");

        auto slab = box;
        for (auto& v : slab.vertices) v.position[2] *= 0.03f;
        const auto thin = SimplifyModel({ slab }, 10);
        Check(std::count_if(thin.vertices.begin(), thin.vertices.end(),
            [](const auto& v) { return v.position[2] == 30 && v.normal[2] == 1; }) == 4, "a pavement keeps its top");

        // A hill of 32 by 32 squares that the model shades smoothly.
        ModelShape hill;
        for (int y = 0; y <= 32; ++y) {
            for (int x = 0; x <= 32; ++x) {
                const float a = float(x - 16) / 16, b = float(y - 16) / 16, length = std::sqrt(a * a + b * b + 1);
                hill.vertices.push_back({ { a * 1000, b * 1000, -500 * (a * a + b * b) }, {}, { float(x), float(y), 0 }, { a / length, b / length, 1 / length } });
                if (x == 32 || y == 32) continue;
                const auto i = std::uint32_t(y * 33 + x);
                hill.triangles.push_back({ i, i + 1, i + 33 });
                hill.triangles.push_back({ i + 1, i + 34, i + 33 });
            }
        }
        const auto smooth = SimplifyModel({ hill }, 10);
        bool same = true;
        for (const auto& v : smooth.vertices) {
            const auto& own = hill.vertices[std::size_t(std::lround(v.position[1] / 62.5f + 16) * 33 + std::lround(v.position[0] / 62.5f + 16))];
            for (std::size_t i = 0; i < 3; ++i) same &= std::abs(v.normal[i] - own.normal[i]) < 1e-5f && std::abs(v.color[i] - own.color[i]) < 8 && v.position[i] == own.position[i];
        }
        Check(same && smooth.triangles.size() > 20 && smooth.triangles.size() < 400, "fewer triangles, whose corners are as in the model");

        const auto file = FarNif(mesh);
        const auto bytes = std::as_bytes(std::span(file));
        Check(IsOurFarNif(bytes) && !IsOurFarNif(bytes.subspan(200)), "knows its own files");
        const auto shapes = ReadModelShapes(Oblivion(), bytes);
        Check(shapes.size() == 1 && shapes[0].triangles.size() == 12 && shapes[0].vertices.size() == 24 &&
            shapes[0].vertices[5].position == mesh.vertices[5].position && shapes[0].vertices[5].uv == mesh.vertices[5].uv &&
            !shapes[0].blended && shapes[0].texture.ends_with("objects.dds"), "reads what it wrote");
        bool refused = false;
        try {
            ReadModelShapes(Oblivion(), bytes.first(bytes.size() - 9));
        } catch (const std::runtime_error&) {
            refused = true;
        }
        Check(refused, "refuses a damaged model");

        // A rock and a hall, in two worldspaces, one after the other.
        const auto memory = [](const std::string& text) {
            const auto view = std::as_bytes(std::span(text));
            return std::vector<std::byte>(view.begin(), view.end());
        };
        auto foreign = file;
        foreign.replace(foreign.find("Offline"), 7, "Someone");
        const auto marked = MarkNif(std::as_bytes(std::span(foreign)));
        Check(!IsOurFarNif(std::as_bytes(std::span(foreign))) && IsOurFarNif(std::as_bytes(std::span(marked))) &&
            ReadModelShapes(Oblivion(), std::as_bytes(std::span(marked))).size() == 1, "marks a copy");
        const auto assets = ogc::CreateInMemoryAssetSource("test", { { "meshes/rock.nif", memory(foreign) },
            { "meshes/spoon_far.nif", memory(foreign) },
            { "textures/landscapelod/objects.dds", memory(EncodeDds(std::vector<Color>(16, { 90, 90, 90 }), 4)) } });
        Check(bool(assets), "assets");
        World world;
        constexpr std::uint32_t stat = 0x54415453;
        world.lands[{ 0, 0 }].heights.fill(-5000);
        world.objects = { { 1, stat, "rock.nif", { 100, 100, 0 }, {}, 1, 50, true },
            { 2, stat, "rock.nif", { 5000, 100, 0 }, {}, 4, 50, false }, { 3, stat, "rock.nif", { 5000, 100, 0 }, {}, 4, 50, false },
            { 4, stat, "rock.nif", { 100, 100, 0 }, {}, 0.1f, 50, false } };
        world.standIns = { { 10, "spoon.nif" }, { 11, "cup.nif" }, { 12, "rock.nif" }, { 13, "a\\fork.nif" }, { 14, "plate.nif" } };
        const auto folder = std::filesystem::temp_directory_path() / "ogc-object-lod-test";
        std::filesystem::remove_all(folder);
        std::optional<StandIns> used(std::in_place);
        std::map<std::string, std::size_t> notes;
        for (const char* name : { "One", "Two" }) {
            world.name = name;
            const auto count = WriteObjectLod(folder, Oblivion(), world, { assets.source }, {}, *used, std::size_t(name[0] == 'T'), 2, notes);
            Check(count.meshes == 2 && count.merged == 1 && count.listed == 2, "merges the rock, keeps the hall");
        }
        Check(notes.empty() && used->used == 5, "a base object for every mesh, but not one with a distant mesh");
        const auto entry = [&](const char* list) {
            std::ifstream in(folder / "DistantLOD" / list, std::ios::binary);
            std::array<std::uint32_t, 3> head{};
            in.read(reinterpret_cast<char*>(head.data()), sizeof head);
            return head;
        };
        Check(entry("One_1_0.lod") == std::array<std::uint32_t, 3>{ 1, 11, 2 } &&
            entry("One_0_0.lod") == std::array<std::uint32_t, 3>{ 1, 12, 1 } &&
            entry("Two_1_0.lod") == std::array<std::uint32_t, 3>{ 1, 13, 2 } &&
            entry("Two_0_0.lod") == std::array<std::uint32_t, 3>{ 1, 14, 1 }, "worldspaces share no mesh");
        Check(std::filesystem::exists(folder / "Meshes" / "a" / "fork_far.nif") &&
            !std::filesystem::exists(folder / "Meshes" / "spoon_far.nif") &&
            std::filesystem::file_size(folder / "DistantLOD" / "One.cmp") == 12, "and are where the game looks");

        // Built at the same time, the later one waits for its turn.
        for (int round = 0; round < 4; ++round) {
            StandIns order;
            const auto make = [&](const char* name, std::size_t turn) {
                auto copy = world;
                copy.name = name;
                std::map<std::string, std::size_t> none;
                WriteObjectLod(folder, Oblivion(), copy, { assets.source }, {}, order, turn, 2, none);
            };
            std::thread second([&] { make("Four", 2); });
            std::thread first([&] { make("Three", 0); });
            order.Done(1);  // needs none
            first.join();
            second.join();
            Check(entry("Three_1_0.lod")[1] == 11 && entry("Four_1_0.lod")[1] == 13, "in the same order every time");
        }

        // Only trees, or only the rest: what is left out is the game's own.
        {
            const auto treeWorld = [&] {
                auto copy = world;
                copy.name = "Old";
                copy.treeSizes[20] = 900;
                copy.objects.push_back({ 5, 0x45455254, "oak.spt", { 200, 200, 0 }, {}, 1, 20, true });
                return copy;
            }();
            const auto words = [&](const std::string& list) {
                std::ifstream in(folder / "DistantLOD" / list, std::ios::binary);
                std::vector<std::uint32_t> all;
                for (std::uint32_t word; in.read(reinterpret_cast<char*>(&word), 4);) all.push_back(word);
                return all;
            };
            // One rock (7) and one tree (20) of the game's own, at 1 and 2.
            std::string old;
            const auto add = [&](std::uint32_t value) { old.append(reinterpret_cast<const char*>(&value), 4); };
            add(2);
            for (const std::uint32_t base : { 7u, 20u }) {
                add(base);
                add(1);
                for (int i = 0; i < 7; ++i) add(base == 7 ? 1 : 2);
            }
            const auto has = [&](std::string list) {
                return ogc::CreateInMemoryAssetSource("old", { { "meshes/rock.nif", memory(foreign) },
                    { "distantlod/old_0_0.lod", memory(list) },
                    { "textures/landscapelod/objects.dds", memory(EncodeDds(std::vector<Color>(16, { 90, 90, 90 }), 4)) } }).source;
            };
            used.emplace();
            auto count = WriteObjectLod(folder, Oblivion(), treeWorld, { has(old) }, { false, true }, *used, 0, 2, notes);
            auto list = words("Old_0_0.lod");
            Check(count.trees == 1 && count.meshes == 0 && used->used == 0 && list.size() == 19 && list[0] == 2 && list[1] == 7 &&
                list[3] == 1 && list[10] == 20 && list[12] != 2, "new trees, the game's own rocks");
            count = WriteObjectLod(folder, Oblivion(), treeWorld, { has(old) }, { true, false }, *used, 0, 2, notes);
            list = words("Old_0_0.lod");
            Check(count.trees == 0 && count.merged == 1 && list.size() == 19 && list[1] != 7 && list[10] == 20 && list[12] == 2,
                "new rocks, the game's own trees");
            Check(notes.empty(), "both lists are read");
            old.pop_back();
            WriteObjectLod(folder, Oblivion(), treeWorld, { has(old) }, { true, false }, *used, 0, 2, notes);
            Check(notes.size() == 1, "a damaged list is reported");
            notes.clear();
        }

        // A city on the same land.
        const auto house = memory(foreign);
        const auto town = ogc::CreateInMemoryAssetSource("town", { { "meshes/plain.nif", house }, { "meshes/house.nif", house },
            { "meshes/a/wall.nif", house }, { "meshes/a/uopwall.nif", house }, { "meshes/effects/smoke.nif", house },
            { "textures/landscapelod/objects.dds", memory(EncodeDds(std::vector<Color>(16, { 90, 90, 90 }), 4)) } });
        const auto shown = [&](std::vector<Object> objects, std::map<std::uint32_t, std::vector<Object>> cities) {
            world.objects = std::move(objects);
            world.cities = std::move(cities);
            used.emplace();
            return WriteObjectLod(folder, Oblivion(), world, { town.source }, {}, *used, 0, 2, notes).merged;
        };
        const Object plain{ 1, stat, "plain.nif", { 100, 100, 0 }, {}, 1, 50, true };
        const Object wall{ 2, stat, "a\\wall.nif", { 20000, 100, 0 }, {}, 1, 51, true };
        const Object real{ 3, stat, "house.nif", { 250, 100, 0 }, {}, 1, 52, false };
        const Object kerb{ 4, stat, "house.nif", { 9000, 100, 0 }, {}, 0.25f, 52, false };
        Check(shown({ plain, wall }, {}) == 2, "a worldspace without a city");
        Check(shown({ plain, wall }, { { 100, { real } } }) == 2, "a real house takes the place of a plain one");
        Check(shown({ plain, wall }, { { 100, { real, kerb } } }) == 3, "smaller things count in a city");
        Check(shown({ plain, wall, kerb }, {}) == 2, "and not elsewhere");
        auto moved = wall, inside = wall, smoke = kerb;
        moved.model = "a\\uopwall.nif";
        moved.position[0] += 520;
        moved.scale = 1.03f;
        inside.model = "house.nif";
        smoke.model = "effects\\smoke.nif";
        Check(shown({ wall }, { { 100, { moved, inside, smoke } } }) == 1, "nothing stands there twice, and no effects");
        Check(shown({ wall }, { { 100, { real, kerb } }, { 200, { real, kerb, plain } } }) == 3, "of two versions of a city the first");
        Check(notes.empty(), "nothing left out");
        auto sunken = real;
        sunken.position[2] = -3000;
        sunken.distant = true;
        Check(shown({ sunken }, {}) == 0 && notes.size() == 1, "nothing under water");
        std::filesystem::remove_all(folder);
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
        auto town = world;
        town.cities[9] = { { 1, 0x54415453, "house.nif", { 5 * 128, 6 * 128, 0 }, {}, 1, 1, false } };
        const auto built = LandOfQuad(town, {}, {}, 0, 0);
        Check(std::count(built.grass.begin(), built.grass.end(), 1) == 81 && built.grass[at(9, 10)] == 1,
            "land stays under a city as under grass");
        for (auto& [cell2, land] : town.lands) land.heights.fill(100);
        town.cities[9][0].position = { 3 * 4096 + 640, 2 * 4096 + 640, 0 };
        const auto low = LandOfQuad(town, {}, {}, 0, 0);
        for (auto& [cell2, land] : town.lands) land.heights.fill(20);
        Check(low.heights[at(101, 69)] == 60 && low.heights[at(110, 69)] == 100 &&
            LandOfQuad(town, {}, {}, 0, 0).heights[at(101, 69)] == 8, "and is lower there, but not under water");
        auto sea = world;
        for (auto& [cell2, land] : sea.lands) land.heights.fill(-3);
        Check(LandOfQuad(sea, {}, {}, 0, 0).heights[at(3 * 32 + 5, 2 * 32 + 6)] == -131, "the sea bed is well below the water");
        Check(LandOfQuad(world, {}, {}, 0, kLodCells).heights[at(5, 5)] == -2048, "no land is far down");

        const auto a = SimplifyLand(left), b = SimplifyLand(right);
        Check(a.triangles.size() <= 65535 && a.triangles.size() > 60000, "fills the mesh");
        bool inside = true;
        for (const auto& t : a.triangles) {
            for (const std::size_t axis : { 0u, 1u }) {
                const auto range = std::minmax({ a.vertices[t[0]][axis], a.vertices[t[1]][axis], a.vertices[t[2]][axis] });
                inside &= range.second <= (std::floor(range.first / 4096) + 1) * 4096;
            }
        }
        Check(inside, "no triangle crosses the border of a cell");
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
        Check(plain.triangles.size() == 4096 && plain.vertices[0][2] == 64, "flat land is four triangles a cell");
        const auto nif = LodNif(a, -131072, 0);
        const auto directory = ogc::DecodeOblivionNifBlockDirectory(std::as_bytes(std::span(nif)));
        Check(bool(directory) && directory.directory.Blocks().size() == 2, "a file that can be read");
    }

    void TestLandTexture()
    {
        // Blocks of one colour, and a slow change, survive the file.
        std::vector<Color> pixels(64 * 64);
        for (std::size_t i = 0; i < pixels.size(); ++i) {
            pixels[i] = i % 64 < 32 ? Color{ 200, 100, 50 } : Color{ float(i / 64) * 4, 128, 255 - float(i / 64) * 4 };
        }
        const auto file = EncodeDds(pixels, 64);
        Check(file.size() == 128 + (256 + 64 + 16 + 4 + 1 + 1 + 1) * 8, "all levels of a texture");
        const auto picture = DecodeDds(std::as_bytes(std::span(file)));
        Check(picture && picture->width == 64 && picture->height == 64, "a texture that can be read");
        float worst = 0;
        for (std::size_t i = 0; picture && i < pixels.size(); ++i) {
            for (std::size_t c = 0; c < 3; ++c) worst = std::max(worst, std::abs(float(picture->pixels[i * 4 + c]) - pixels[i][c]));
        }
        Check(worst <= 8, "colours are kept");
        Check(!DecodeDds(std::as_bytes(std::span(file)).first(200)), "a short texture is refused");

        const auto noise = LandNoise(256);
        const auto [dark, light] = std::minmax_element(noise.begin(), noise.end());
        Check((*dark)[0] > 100 && (*light)[0] < 255 && (*light)[0] - (*dark)[0] > 40, "soft noise");

        // Half of a cell has another texture; grass covers one place.
        World world;
        Land land;
        land.colors.fill(255);
        for (std::size_t i = 0; i < land.normals.size(); i += 3) land.normals[i] = land.normals[i + 2] = 90;
        land.base = { 1, 2, 1, 2 };
        world.lands[{ 0, 0 }] = land;
        LandLook look;
        look.textures = { { 0, { 1, 1, 1 } }, { 1, { 40, 80, 120 } }, { 2, { 100, 20, 60 } } };
        look.grasses[7] = { { 200, 200, 0 }, 1e9f };
        look.noise = 0.5f;
        PlacedCell cell;
        cell.chunks.push_back({ 0, 7, { Plant{ 32, 32, 0, {}, 255 } } });
        const auto colors = LandColors(world, look, { { { 0, 0 }, &cell } }, 0, 0, 2048);
        const auto near = [](const Color& a, const Color& b) {
            return std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]) + std::abs(a[2] - b[2]) < 1;
        };
        Check(near(colors[20 * 2048 + 10], { 80, 160, 240 }) && near(colors[20 * 2048 + 50], { 200, 40, 120 }),
            "the ground has its textures' colours, lighter by the noise");
        Check(near(colors[0], { 255, 255, 0 }), "grass hides the ground");
        Check(near(colors[100 * 2048], { 2, 2, 2 }), "no land has the plain colour");
        const auto normals = LandNormals(world, 0, 0, 1024);
        Check(near(normals[5], { 217.7f, 127.5f, 217.7f }) && near(normals[500], { 127.5f, 127.5f, 255 }), "normals");
    }
}

int main()
{
    TestNif();
    TestPlugin();
    TestArchiveHeader();
    TestPlacement();
    TestLandLod();
    TestLandTexture();
    TestObjectLod();
    if (failures == 0) std::puts("ok");
    return failures;
}
