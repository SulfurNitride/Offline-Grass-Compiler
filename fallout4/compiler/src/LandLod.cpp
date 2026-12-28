// The game's own files are kept but for the land in them, as in New Vegas: they also hold the
// distant water and name the textures.
#include "ogc/fallout4/DistantWater.h"
#include "ogc/fallout4/LandLod.h"
#include "ogc/fallout4/Material.h"
#include "ogc/gamebryo/DrawOrder.h"
#include "ogc/gamebryo/LandTexture.h"
#include "ogc/gamebryo/Objects.h"
#include "ogc/grass/Half.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <mutex>
#include <optional>
#include <stdexcept>

namespace ogc::fallout4
{
    namespace
    {
        using namespace gamebryo;

        struct Level
        {
            int cells;
            std::size_t triangles;  // at most, with high detail
            double flatEnough;      // units, the same
            int colorSide, normalSide;  // pixels, with medium detail
        };
        constexpr Level kLevels[] = {
            { 4, 16384, 8, 512, 256 },
            { 8, 24576, 16, 512, 256 },
            { 16, 32768, 32, 512, 512 },
            { 32, 49152, 64, 512, 512 },
        };

        struct Tile
        {
            const Level* level;
            int x, y;
            std::string name;  // "Commonwealth.4.-8.12"
        };

        std::string MeshPath(const World& world, const std::string& name)
        {
            return "Terrain\\" + world.name + "\\" + name + ".btr";
        }

        std::vector<Tile> Tiles(const World& world, const std::vector<AssetSourcePtr>& assets, const std::vector<int>& area)
        {
            std::vector<Tile> tiles;
            if (world.lands.empty()) return tiles;
            int x0 = world.lands.begin()->first.second, x1 = x0;
            for (const auto& [cell, land] : world.lands) {
                x0 = std::min(x0, cell.second);
                x1 = std::max(x1, cell.second);
            }
            int y0 = world.lands.begin()->first.first, y1 = world.lands.rbegin()->first.first;
            if (!area.empty()) {
                x0 = std::max(x0, area[0]);
                y0 = std::max(y0, area[1]);
                x1 = std::min(x1, area[2]);
                y1 = std::min(y1, area[3]);
            }
            for (const auto& level : kLevels) {
                for (int y = y0 - level.cells + 1; y <= y1; ++y) {
                    for (int x = x0 - level.cells + 1; x <= x1; ++x) {
                        auto name = world.name + "." + std::to_string(level.cells) + "." + std::to_string(x) + "." + std::to_string(y);
                        if (!ResolveGrassModelAsset(MeshPath(world, name), assets)) continue;
                        bool land = false;
                        for (int cy = 0; cy < level.cells && !land; ++cy) {
                            const auto next = world.lands.lower_bound({ y + cy, x });
                            land = next != world.lands.end() && next->first.first == y + cy && next->first.second < x + level.cells;
                        }
                        if (land) tiles.push_back({ &level, x, y, std::move(name) });
                    }
                }
            }
            return tiles;
        }

        template <class T>
        void Add(std::string& data, T value)
        {
            data.append(reinterpret_cast<const char*>(&value), sizeof value);
        }

        template <class T>
        T At(std::span<const std::byte> bytes, std::size_t offset)
        {
            if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) throw std::runtime_error("a block is too short");
            T value;
            std::memcpy(&value, bytes.data() + offset, sizeof value);
            return value;
        }

        // Land that names a material has the textures of that.
        void ResolveMaterials(World& world, const std::vector<AssetSourcePtr>& assets, std::map<std::string, std::size_t>& notes)
        {
            for (auto& [id, path] : world.texturePaths) {
                if (!path.ends_with(".bgsm")) continue;
                const auto name = MaterialPath(path);
                const auto full = NormalizeDataVirtualPath("materials\\" + name);
                std::string color;
                for (const auto& source : assets) {
                    const auto file = source->Read(full.path);
                    if (file.status == AssetReadStatus::notFound) continue;
                    try {
                        if (file) color = ReadMaterial(file.bytes).color;
                    } catch (const std::runtime_error&) {
                    }
                    break;
                }
                if (color.empty()) ++notes["material of land not read: " + name];
                path = color;
            }
        }

        // North is at the top of a file.
        std::vector<Color> FromTheTop(std::vector<Color> pixels, int side)
        {
            for (int y = 0; y < side / 2; ++y) {
                std::swap_ranges(pixels.begin() + y * side, pixels.begin() + (y + 1) * side, pixels.begin() + (side - 1 - y) * side);
            }
            return pixels;
        }
    }

    std::string ReplaceLand(std::span<const std::byte> btr, const LodMesh& mesh, int cells)
    {
        const auto read = DecodeFallout4NifBlockDirectory(btr);
        if (!read) throw std::runtime_error(read.error);
        const auto& directory = read.directory;
        const auto count = directory.Blocks().size();
        const auto block = [&](std::size_t i, const char* type) {
            if (i >= count || directory.Block(i)->type != type) throw std::runtime_error("not a file of distant land");
            return directory.Block(i)->bytes;
        };
        const auto root = block(0, "BSMultiBoundNode"), shape = block(1, "BSTriShape");
        if (root.size() < 8) throw std::runtime_error("not a file of distant land");
        const auto bound = At<std::uint32_t>(root, root.size() - 8);
        const auto box = std::size_t(At<std::uint32_t>(block(bound, "BSMultiBound"), 0));
        if (block(box, "BSMultiBoundAABB").size() != 24) throw std::runtime_error("not a file of distant land");

        float low = mesh.vertices.front()[2], high = low;
        for (const auto& vertex : mesh.vertices) {
            low = std::min(low, vertex[2]);
            high = std::max(high, vertex[2]);
        }
        // A box around all of it: its middle, and half its size. Water stays inside.
        std::array<float, 6> bounds;
        std::memcpy(bounds.data(), block(box, "BSMultiBoundAABB").data(), sizeof bounds);
        const float bottom = std::min(low, bounds[2] - bounds[5]), top = std::max(high, bounds[2] + bounds[5]);
        bounds[2] = (bottom + top) / 2;
        bounds[5] = (top - bottom) / 2;

        // Name, extra data, controller, flags, place, turn, scale and collision stay.
        const std::size_t sphere = 4 + 4 + 4 * std::size_t(At<std::uint32_t>(shape, 4)) + 4 + 4 + 12 + 36 + 4 + 4;
        constexpr std::size_t kReferences = 12;
        constexpr std::uint64_t kLayout = 0x300000000203;  // place and texture place, half floats
        if (At<std::uint64_t>(shape, sphere + 16 + kReferences) != kLayout) throw std::runtime_error("distant land of an unknown layout");
        const float scale = float(cells);
        std::string data(reinterpret_cast<const char*>(shape.data()), sphere);
        const float up = (high - low) / 2 / scale;
        for (const float value : { 2048.0f, 2048.0f, (low + high) / 2 / scale, std::sqrt(2 * 2048.0f * 2048.0f + up * up) + 1 }) Add(data, value);
        data.append(reinterpret_cast<const char*>(shape.data()) + sphere + 16, kReferences + 8);
        Add(data, std::uint32_t(mesh.triangles.size()));
        Add(data, std::uint16_t(mesh.vertices.size()));
        Add(data, std::uint32_t(mesh.vertices.size() * 12 + mesh.triangles.size() * 6));
        for (const auto& vertex : mesh.vertices) {
            for (const float value : vertex) Add(data, EncodeBinary16(value / scale));
            Add(data, std::uint16_t(0));
            Add(data, EncodeBinary16(vertex[0] / scale / 4096));
            Add(data, EncodeBinary16(1 - vertex[1] / scale / 4096));
        }
        for (const auto& triangle : mesh.triangles) {
            for (const auto index : triangle) Add(data, index);
        }
        return WithBlocks(btr, directory, { { 1, data },
            { box, std::string(reinterpret_cast<const char*>(bounds.data()), sizeof bounds) } });
    }

    std::size_t WriteLandLod(const std::filesystem::path& data, const Game& game, World& world,
        const std::vector<AssetSourcePtr>& assets, LodDetail detail, const std::vector<int>& area,
        unsigned threads, std::map<std::string, std::size_t>& notes)
    {
        auto tiles = Tiles(world, assets, area);
        if (tiles.empty()) return 0;
        const auto meshes = data / "Meshes" / "Terrain" / world.name, textures = data / "Textures" / "Terrain" / world.name;
        std::filesystem::create_directories(meshes);
        std::filesystem::create_directories(textures);
        const auto write = [](const std::filesystem::path& path, const std::string& bytes) {
            std::ofstream out(path, std::ios::binary);
            out.write(bytes.data(), std::streamsize(bytes.size()));
            if (!out.flush()) throw std::runtime_error("cannot write " + path.string());
        };
        const std::size_t fewer = detail == LodDetail::high ? 1 : detail == LodDetail::medium ? 2 : 4;
        const double rougher = detail == LodDetail::high ? 1.0 : detail == LodDetail::medium ? 1.5 : 2.0;
        ResolveMaterials(world, assets, notes);
        const auto look = LoadLandLook(game, world, assets);
        for (const auto& [note, times] : look.notes) notes[note] += times;
        const auto water = WaterOf(world);
        // The big ones first: none is left for one thread at the end.
        std::reverse(tiles.begin(), tiles.end());
        std::mutex lock;
        std::size_t written = 0;
        std::vector<std::string> errors(tiles.size());
        Parallel(tiles.size(), threads, [&](std::size_t i) {
            const auto& tile = tiles[i];
            const auto& level = *tile.level;
            const auto old = ResolveGrassModelAsset(MeshPath(world, tile.name), assets);
            auto land = LandOfQuad(world, {}, {}, tile.x, tile.y, level.cells);
            SinkUnder(water, land, tile.x, tile.y);
            auto mesh = SimplifyLand(land, level.triangles / fewer, level.flatEnough * rougher);
            OrderForDrawing(mesh.vertices, mesh.triangles);
            std::string btr;
            try {
                btr = AddWater(ReplaceLand(old.bytes, mesh, level.cells), water, tile.x, tile.y, level.cells);
            } catch (const std::runtime_error& error) {
                const std::scoped_lock hold(lock);
                ++notes["distant land left as it is: " + tile.name + ": " + error.what()];
                return;
            }
            try {
                write(meshes / (tile.name + ".btr"), btr);
                const int side = detail == LodDetail::high ? level.colorSide * 2 : detail == LodDetail::low ? level.colorSide / 2 : level.colorSide;
                write(textures / (tile.name + ".dds"), EncodeDds(FromTheTop(LandColors(world, look, {}, tile.x, tile.y, side, level.cells), side), side));
                auto normals = LandNormals(world, tile.x, tile.y, level.normalSide, level.cells);
                for (auto& normal : normals) std::swap(normal[1], normal[2]);  // east, up, north
                write(textures / (tile.name + "_msn.dds"), EncodeDds(FromTheTop(std::move(normals), level.normalSide), level.normalSide));
            } catch (const std::exception& error) {
                errors[i] = tile.name + ": " + error.what();
            }
            const std::scoped_lock hold(lock);
            ++written;
        });
        for (const auto& error : errors) {
            if (!error.empty()) throw std::runtime_error(error);
        }
        return written;
    }
}
