// The distant trees of Fallout 3 and New Vegas. See docs/experiments/E-fnv-tree-lod.md.
#include "ogc/gamebryo/LandTexture.h"
#include "ogc/gamebryo/ObjectLod.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <numbers>
#include <set>
#include <stdexcept>
#include <tuple>

namespace ogc::gamebryo
{
    namespace
    {
        constexpr float kCell = 4096.0f;
        constexpr int kTile = 8;        // cells
        constexpr int kLargest = 512;   // pixels of one picture
        constexpr int kGap = 8;         // between two pictures
        constexpr float kFallen = 30.0f * std::numbers::pi_v<float> / 180;  // pictures only stand upright

        struct Billboard
        {
            Picture picture;
            float width{}, height{}, scale{ 1 };
            std::array<float, 3> shift{};
            int x{}, y{};
        };

        std::string Stem(const std::string& model)
        {
            const auto start = model.find_last_of("/\\") + 1;
            return model.substr(start, model.rfind('.') - start);
        }

        // "Width=140.0" and the like, as TES5LODGen and xLODGen read them.
        void ReadSizes(std::span<const std::byte> file, Billboard& board)
        {
            std::string text(reinterpret_cast<const char*>(file.data()), file.size());
            for (auto& c : text) {
                if (c >= 'A' && c <= 'Z') c = char(c + 32);
            }
            const auto read = [&](const std::string& name, float& value, bool zero) {
                const auto at = ("\n" + text).find("\n" + name + "=");
                if (at == std::string::npos) return;
                const auto start = at + name.size() + 1;
                float number = 0;
                const auto done = std::from_chars(text.data() + start, text.data() + text.size(), number);
                if (done.ec == std::errc{} && std::isfinite(number) && (zero || number > 0)) value = number;
            };
            read("width", board.width, false);
            read("height", board.height, false);
            read("scale", board.scale, false);
            read("shiftx", board.shift[0], true);
            read("shifty", board.shift[1], true);
            read("shiftz", board.shift[2], true);
        }

        template <class T>
        void Add(std::string& data, T value)
        {
            data.append(reinterpret_cast<const char*>(&value), sizeof value);
        }

        void Write(const std::filesystem::path& path, const std::string& bytes)
        {
            std::filesystem::create_directories(path.parent_path());
            std::ofstream out(path, std::ios::binary);
            out.write(bytes.data(), std::streamsize(bytes.size()));
            if (!out.flush()) throw std::runtime_error("cannot write " + path.string());
        }
    }

    std::size_t WriteNestedTreeLod(const std::filesystem::path& data, const World& world,
        const std::vector<ogc::AssetSourcePtr>& assets, std::once_flag& once, unsigned threads,
        std::map<std::string, std::size_t>& notes)
    {
        const auto southWest = NestedLodCorner(world, assets);
        if (!southWest) return 0;

        // A pack's picture for xLODGen, or else the game's own.
        std::map<std::uint32_t, Billboard> boards;
        for (const auto& [id, tree] : world.distantTrees) {
            Billboard board{ {}, tree.width, tree.height, 1, {}, 0, 0 };
            char number[16];
            std::snprintf(number, sizeof number, "_%08X", unsigned(tree.localId));
            const auto pack = "Textures\\Terrain\\LODGen\\" + tree.plugin + "\\" + Stem(tree.model) + number;
            std::optional<Picture> picture;
            // An object with a model for afar is among the objects.
            if (tree.width == 0 && tree.model.size() > 4 &&
                ogc::ResolveGrassModelAsset(tree.model.substr(0, tree.model.size() - 4) + "_lod.nif", assets)) continue;
            if (const auto file = ogc::ResolveDataAsset(pack + ".dds", assets)) {
                picture = DecodeDds(file.bytes);
                if (const auto sizes = ogc::ResolveDataAsset(pack + ".txt", assets)) ReadSizes(sizes.bytes, board);
            } else if (const auto own = ogc::ResolveDataAsset("Textures\\Trees\\Billboards\\" + Stem(tree.model) + ".dds", assets)) {
                picture = DecodeDds(own.bytes);
            }
            if (!picture || !(board.width > 0) || !(board.height > 0)) {
                continue;
            }
            int width = 4, height = 4;
            while (width * 2 <= std::min(picture->width, kLargest)) width *= 2;
            while (height * 2 <= std::min(picture->height, kLargest)) height *= 2;
            board.picture = Resized(*picture, width, height);
            boards.emplace(id, std::move(board));
        }

        std::map<std::pair<int, int>, std::map<std::uint32_t, std::vector<const Object*>>> tiles;
        std::map<std::uint32_t, std::uint32_t> types;
        for (const auto& [id, board] : boards) types.emplace(id, std::uint32_t(types.size()));
        std::set<std::uint32_t> used;
        std::size_t count = 0;
        const auto savedId = [](const Object& object) {
            // TESForm::GetFormIDAsSaved, 0x485B60: by this the game finds the picture to hide.
            // The plugin that last changed the reference counts, not the one that has it first.
            return (object.formId & 0xFFFFFFu) | (object.mastered ? 0x01000000u : 0u);
        };
        for (const auto& object : world.objects) {
            if (object.parented) continue;
            if (!types.contains(object.base)) {
                constexpr std::uint32_t tree = 0x45455254;  // TREE
                if (object.baseType == tree) {
                    ++notes[world.distantTrees.contains(object.base) ? "tree not shown from afar: no picture of it" :
                        "tree not shown from afar: no plugin marks it as \"Has Tree LOD\""];
                }
                continue;
            }
            const auto tilts = [](float angle) { return std::abs(std::remainder(angle, 2 * std::numbers::pi_v<float>)) > kFallen; };
            if (tilts(object.angles[0]) || tilts(object.angles[1])) continue;
            const int x = int(std::floor(object.position[0] / kCell)) - (*southWest)[0];
            const int y = int(std::floor(object.position[1] / kCell)) - (*southWest)[1];
            if (x < 0 || y < 0 || !used.insert(savedId(object)).second) continue;
            tiles[{ y / kTile, x / kTile }][types.at(object.base)].push_back(&object);
            ++count;
        }

        // One atlas: highest first, in rows.
        std::vector<Billboard*> list;
        for (auto& [id, board] : boards) list.push_back(&board);
        std::stable_sort(list.begin(), list.end(), [](const auto* a, const auto* b) { return a->picture.height > b->picture.height; });
        int side = 512;
        for (bool fits = false; !fits; side *= fits ? 1 : 2) {
            if (side > 8192) throw std::runtime_error("too many pictures of distant trees");
            int x = 0, y = 0, row = 0;
            fits = true;
            for (auto* board : list) {
                if (x + board->picture.width > side) {
                    y += row + kGap;
                    x = row = 0;
                }
                fits &= x + board->picture.width <= side && y + board->picture.height <= side;
                board->x = x;
                board->y = y;
                x += board->picture.width + kGap;
                row = std::max(row, board->picture.height);
            }
        }
        if (!boards.empty()) {
            std::call_once(once, [&] {
                Picture atlas{ side, side, std::vector<std::uint8_t>(std::size_t(side) * std::size_t(side) * 4) };
                for (const auto* board : list) {
                    const auto& picture = board->picture;
                    for (int y = 0; y < picture.height; ++y) {
                        std::memcpy(&atlas.pixels[(std::size_t(board->y + y) * std::size_t(side) + std::size_t(board->x)) * 4],
                            &picture.pixels[std::size_t(y) * std::size_t(picture.width) * 4], std::size_t(picture.width) * 4);
                    }
                }
                Write(data / "Textures" / "landscape" / "Trees" / "TreeDeadLod.dds", EncodeDds(std::move(atlas), true, threads));
            });
        }
        if (tiles.empty()) return 0;

        const auto folder = data / "Meshes" / "landscape" / "LOD" / world.name / "Trees";
        std::string text;
        Add(text, std::uint32_t(types.size()));
        std::vector<const Billboard*> byType(types.size());
        for (const auto& [id, type] : types) byType[type] = &boards.at(id);
        for (std::uint32_t type = 0; type < byType.size(); ++type) {
            const auto& board = *byType[type];
            Add(text, type);
            Add(text, board.width);
            Add(text, board.height);
            Add(text, float(board.x) / float(side));
            Add(text, float(board.y) / float(side));
            Add(text, float(board.x + board.picture.width) / float(side));
            Add(text, float(board.y + board.picture.height) / float(side));
            Add(text, std::uint32_t(0));
        }
        Write(folder / "TreeTypes.lst", text);
        for (const auto& [tile, groups] : tiles) {
            std::string file;
            Add(file, std::uint32_t(groups.size()));
            for (const auto& [type, trees] : groups) {
                const auto& board = *byType[type];
                Add(file, type);
                Add(file, std::uint32_t(trees.size()));
                for (const auto* tree : trees) {
                    for (std::size_t i = 0; i < 3; ++i) Add(file, tree->position[i] + board.shift[i]);
                    Add(file, tree->angles[2]);
                    Add(file, tree->scale * board.scale);
                    Add(file, savedId(*tree));
                    Add(file, std::uint64_t(0));
                }
            }
            Write(folder / (world.name + ".Level8.X" + std::to_string((*southWest)[0] + tile.second * kTile) + ".Y" +
                std::to_string((*southWest)[1] + tile.first * kTile) + ".dtl"), file);
        }
        return count;
    }
}
