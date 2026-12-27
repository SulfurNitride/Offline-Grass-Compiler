// The distant land of Fallout 3 and New Vegas. The game's own files are kept but for
// the land in them: they also hold the distant water and name the textures.
#include "ogc/gamebryo/LandLod.h"
#include "ogc/gamebryo/LandTexture.h"
#include "ogc/gamebryo/Objects.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <mutex>
#include <optional>
#include <stdexcept>

namespace ogc::gamebryo
{
    namespace
    {
        struct Level
        {
            int cells;
            std::size_t triangles;       // at most, with high detail
            double flatEnough;           // units, the same
            int normalSide;              // pixels
        };
        // The farther away, the rougher. The points on the edges do not depend on the
        // level: tiles of different levels meet without a crack.
        constexpr Level kLevels[] = {
            { 4, 16384, 8, 256 },
            { 8, 24576, 16, 256 },
            { 16, 32768, 32, 512 },
            { 32, 49152, 64, 512 },
        };

        struct Tile
        {
            const Level* level;
            int x, y;
            std::string name;  // "WastelandNV.%sLevel4.X-20.Y-4" without the %s
        };

        std::string TileName(const World& world, const Level& level, int x, int y, const char* kind)
        {
            return world.name + "." + kind + "Level" + std::to_string(level.cells) + ".X" + std::to_string(x) +
                ".Y" + std::to_string(y);
        }

        std::string MeshPath(const World& world, const std::string& name)
        {
            return "Landscape\\LOD\\" + world.name + "\\" + name + ".nif";
        }

        // Calls use(tile) for every tile that has land and that the game has a mesh for,
        // until it returns false. Where a grid of tiles begins differs by worldspace.
        template <class Use>
        void ForTiles(const World& world, const std::vector<ogc::AssetSourcePtr>& assets, const Use& use)
        {
            if (world.lands.empty()) return;
            int x0 = world.lands.begin()->first.second, x1 = x0;
            for (const auto& [cell, land] : world.lands) {
                x0 = std::min(x0, cell.second);
                x1 = std::max(x1, cell.second);
            }
            const int y0 = world.lands.begin()->first.first, y1 = world.lands.rbegin()->first.first;
            for (const auto& level : kLevels) {
                for (int y = y0 - level.cells + 1; y <= y1; ++y) {
                    for (int x = x0 - level.cells + 1; x <= x1; ++x) {
                        const auto name = TileName(world, level, x, y, "");
                        if (!ogc::ResolveGrassModelAsset(MeshPath(world, name), assets)) continue;
                        bool land = false;
                        for (int cy = 0; cy < level.cells && !land; ++cy) {
                            const auto next = world.lands.lower_bound({ y + cy, x });
                            land = next != world.lands.end() && next->first.first == y + cy &&
                                next->first.second < x + level.cells;
                        }
                        if (land && !use(Tile{ &level, x, y, name })) return;
                    }
                }
            }
        }

        template <class T>
        void Add(std::string& data, T value)
        {
            data.append(reinterpret_cast<const char*>(&value), sizeof value);
        }

        std::string Geometry(const LodMesh& mesh, float width, std::int32_t heights, float low, float high)
        {
            std::string data;
            Add(data, std::uint32_t(0));  // group
            Add(data, std::uint16_t(mesh.vertices.size()));
            Add(data, std::uint16_t(0));  // keep and compress flags
            Add(data, std::uint8_t(1));
            for (const auto& vertex : mesh.vertices) {
                for (const float value : vertex) Add(data, value);
            }
            Add(data, std::uint16_t(1));  // one set of texture coordinates
            Add(data, std::uint8_t(0));   // no normals: they are in a texture
            const float middle = (low + high) / 2, up = high - middle;
            Add(data, width / 2);
            Add(data, width / 2);
            Add(data, middle);
            Add(data, std::sqrt(width * width / 2 + up * up) + 1.0f);
            Add(data, std::uint8_t(0));  // colors
            for (const auto& vertex : mesh.vertices) {
                Add(data, 1 - vertex[0] / width);  // the texture's first column is the east
                Add(data, vertex[1] / width);
            }
            Add(data, std::uint16_t(0));  // consistency
            Add(data, heights);
            Add(data, std::uint16_t(mesh.triangles.size()));
            Add(data, std::uint32_t(mesh.triangles.size() * 3));
            Add(data, std::uint8_t(1));
            for (const auto& triangle : mesh.triangles) {
                for (const auto index : triangle) Add(data, index);
            }
            Add(data, std::uint16_t(0));  // match groups
            return data;
        }

        // Where each point goes when the level changes. The game's own do not move.
        std::string Heights(const LodMesh& mesh)
        {
            const auto count = std::int32_t(mesh.vertices.size());
            std::string data;
            Add(data, std::uint16_t(count));
            Add(data, std::uint32_t(1));
            for (const std::int32_t value : { 1, 4, count * 4, 4, 0, 0 }) Add(data, value);
            Add(data, std::uint8_t(2));
            Add(data, std::int32_t(1));
            Add(data, std::uint8_t(1));
            for (const std::int32_t value : { count * 4, 1, 0, 1, 4 }) Add(data, value);
            for (const auto& vertex : mesh.vertices) Add(data, vertex[2]);
            return data;
        }

        // The game multiplies distant land by 0.55 + 0.8 * the red of a noise, which mods
        // replace. The ground near the player has none (E-fnv-land-lod.md).
        float NoiseOnLand(const std::vector<ogc::AssetSourcePtr>& assets, std::map<std::string, std::size_t>& notes)
        {
            constexpr float kGames = 1.079f;  // with the file of the base game
            const auto path = ogc::NormalizeDataVirtualPath("textures\\effects\\noisemap.dds");
            for (const auto& source : assets) {
                const auto file = source->Read(path.path);
                if (file.status == ogc::AssetReadStatus::notFound) continue;
                const auto picture = file ? DecodeDds(file.bytes) : std::nullopt;
                if (!picture) break;
                std::uint64_t sum = 0;
                for (std::size_t i = 0; i < picture->pixels.size(); i += 4) sum += picture->pixels[i];
                return float(0.55 + 0.8 * double(sum) / (255.0 * double(picture->pixels.size() / 4)));
            }
            ++notes["noise over distant land not read: textures\\effects\\noisemap.dds"];
            return kGames;
        }

        std::vector<Color> Mirrored(std::vector<Color> pixels, int side)
        {
            for (auto row = pixels.begin(); row != pixels.end(); row += side) std::reverse(row, row + side);
            return pixels;
        }
    }

    std::string ReplaceLand(std::span<const std::byte> nif, const LodMesh& mesh, float width)
    {
        const auto read = ogc::DecodeFalloutNifBlockDirectory(nif);
        if (!read) throw std::runtime_error(read.error);
        const auto& directory = read.directory;
        const auto count = directory.Blocks().size();
        std::size_t land = count, heights = count, box = count;
        for (std::size_t i = count; i-- > 0;) {
            const auto type = directory.Block(i)->type;
            if (type == "NiTriShapeData") land = i;
            if (type == "NiAdditionalGeometryData") heights = i;
            if (type == "BSMultiBoundAABB") box = i;
        }
        if (land == count || heights == count || box == count || directory.Block(box)->bytes.size() != 24) {
            throw std::runtime_error("not a mesh of distant land");
        }
        float low = mesh.vertices.front()[2], high = low;
        for (const auto& vertex : mesh.vertices) {
            low = std::min(low, vertex[2]);
            high = std::max(high, vertex[2]);
        }
        // A box around all of it: its middle, and half its size. Water stays inside.
        std::array<float, 6> bounds;
        std::memcpy(bounds.data(), directory.Block(box)->bytes.data(), sizeof bounds);
        const float bottom = std::min(low, bounds[2] - bounds[5]), top = std::max(high, bounds[2] + bounds[5]);
        bounds[2] = (bottom + top) / 2;
        bounds[5] = (top - bottom) / 2;

        const auto box6 = std::string(reinterpret_cast<const char*>(bounds.data()), sizeof bounds);
        return WithBlocks(nif, directory, { { land, Geometry(mesh, width, std::int32_t(heights), low, high) },
            { heights, Heights(mesh) }, { box, box6 } });
    }

    std::string WithBlocks(std::span<const std::byte> nif, const ogc::NifBlockDirectory& directory,
        const std::map<std::size_t, std::string>& others)
    {
        const auto count = directory.Blocks().size();
        const auto text = [&](std::size_t from, std::size_t to) {
            return std::string(reinterpret_cast<const char*>(nif.data()) + from, to - from);
        };
        std::vector<std::string> blocks;
        for (std::size_t i = 0; i < count; ++i) {
            const auto block = *directory.Block(i);
            const auto other = others.find(i);
            blocks.push_back(other != others.end() ? other->second : text(block.dataOffset, block.dataOffset + block.bytes.size()));
        }

        // The sizes stand before the strings and the groups; the blocks are next.
        const std::size_t first = directory.Block(0)->dataOffset;
        std::size_t strings = 8 + 4 + directory.GroupSizes().size() * 4;
        for (const auto& string : directory.Strings()) strings += 4 + string.size();
        const std::size_t sizes = first - strings - count * 4;
        for (std::size_t i = 0; i < count; ++i) {
            std::uint32_t size;
            std::memcpy(&size, nif.data() + sizes + i * 4, sizeof size);
            if (size != directory.Block(i)->bytes.size()) throw std::runtime_error("block sizes not found");
        }
        const auto& last = directory.Blocks().back();
        std::string out = text(0, sizes);
        for (const auto& block : blocks) Add(out, std::uint32_t(block.size()));
        out += text(first - strings, first);
        for (const auto& block : blocks) out += block;
        return out + text(last.dataOffset + last.dataSize, nif.size());
    }

    bool HasNestedLandLod(const World& world, const std::vector<ogc::AssetSourcePtr>& assets)
    {
        bool found = false;
        ForTiles(world, assets, [&](const Tile&) {
            found = true;
            return false;
        });
        return found;
    }

    std::size_t WriteNestedLandLod(const std::filesystem::path& data, const Game& game, const World& world,
        const std::vector<CellCoordinates>& cells, const std::vector<PlacedCell>& placed,
        const std::vector<ogc::AssetSourcePtr>& assets, unsigned threads,
        std::map<std::string, std::size_t>& notes, int colorSide, LodDetail detail)
    {
        std::vector<Tile> tiles;
        ForTiles(world, assets, [&](const Tile& tile) {
            tiles.push_back(tile);
            return true;
        });
        const auto meshes = data / "Meshes" / "landscape" / "LOD" / world.name;
        const auto textures = data / "Textures" / "landscape" / "LOD" / world.name;
        for (const auto& folder : { meshes, textures / "Diffuse", textures / "Normals" }) {
            std::filesystem::create_directories(folder);
        }
        const auto write = [](const std::filesystem::path& path, const std::string& bytes) {
            std::ofstream out(path, std::ios::binary);
            out.write(bytes.data(), std::streamsize(bytes.size()));
            if (!out.flush()) throw std::runtime_error("cannot write " + path.string());
        };
        const std::size_t fewer = detail == LodDetail::high ? 1 : detail == LodDetail::medium ? 2 : 4;
        const double rougher = detail == LodDetail::high ? 1.0 : detail == LodDetail::medium ? 1.5 : 2.0;
        auto look = LoadLandLook(game, world, assets);
        for (const auto& [note, count] : look.notes) notes[note] += count;
        look.noise = NoiseOnLand(assets, notes);
        std::map<CellCoordinates, const PlacedCell*> plants;
        for (std::size_t i = 0; i < cells.size(); ++i) plants[cells[i]] = &placed[i];
        // The big ones first: none is left for one thread at the end.
        std::reverse(tiles.begin(), tiles.end());
        std::mutex lock;
        std::size_t written = 0;
        std::vector<std::string> errors(tiles.size());
        Parallel(tiles.size(), threads, [&](std::size_t i) {
            const auto& tile = tiles[i];
            const auto& level = *tile.level;
            const auto old = ogc::ResolveGrassModelAsset(MeshPath(world, tile.name), assets);
            const auto mesh = SimplifyLand(LandOfQuad(world, cells, placed, tile.x, tile.y, level.cells),
                level.triangles / fewer, level.flatEnough * rougher);
            std::string nif;
            try {
                nif = ReplaceLand(old.bytes, mesh, float(level.cells) * 4096.0f);
            } catch (const std::exception& error) {
                const std::scoped_lock hold(lock);
                ++notes["distant land left as it is: " + tile.name + ": " + error.what()];
                return;
            }
            try {
                write(meshes / (tile.name + ".nif"), nif);
                const auto texture = TileName(world, level, tile.x, tile.y, "n.") + ".dds";
                const int side = level.cells < 16 ? colorSide : std::min(colorSide, 1024);
                write(textures / "Diffuse" / texture, EncodeDds(Mirrored(LandColors(world, look, plants,
                    tile.x, tile.y, side, level.cells), side), side));
                write(textures / "Normals" / texture, EncodeDds(Mirrored(LandNormals(world,
                    tile.x, tile.y, level.normalSide, level.cells), level.normalSide), level.normalSide));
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
