// The command line program of the compilers for games without grass files.
#include "ogc/assets/BsaWriter.h"
#include "ogc/gamebryo/CacheWriter.h"
#include "ogc/gamebryo/LandLod.h"
#include "ogc/gamebryo/ObjectLod.h"
#include "ogc/gamebryo/Objects.h"
#include "ogc/gamebryo/Placement.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace ogc::gamebryo
{
namespace
{
    constexpr const char* kUsage =
        " --out FOLDER [options] --game FOLDER\n"
        "   or: --out FOLDER [options] PLUGIN...\n"
        "                          [--loose DATA_FOLDER | --bsa FILE]...\n"
        "  Plugins in load order; asset sources with the winning one first.\n"
        "  --game FOLDER           the installed game: its active plugins, archives, files and [Grass] settings\n"
        "  --plugins-txt FILE      with --game: the list of active plugins, when it is not found\n"
        "  --ini-folder FOLDER     with --game: the folder of the game's INI files, when it is not found\n"
        "  --help                  this text\n"
        "  --worldspace NAME       only this one, and --out names a file\n"
        "  --arguments FILE        more arguments, one per line\n"
        "  --density N             plants per area, 1 = as the game (default 1)\n"
        "  --texture-threshold N   fTexturePctThreshold (New Vegas 0, Oblivion 0.3)\n"
        "  --grasses-per-texture N iMaxGrassTypesPerTexure (2)\n"
        "  --min-grass-size N      iMinGrassSize (80)\n"
        "  --center X Y --radius N only cells this near\n"
        "  --lod DATA_FOLDER       also make what is seen in the distance (not Fallout 4)\n"
        "  --lod-archive PATH      pack it into PATH - Meshes.bsa and PATH - Textures.bsa. The game plugin loads\n"
        "                          them from Data\\Grass (New Vegas). What a --loose folder has too stays in the --lod\n"
        "                          folder: loose files win over archives\n"
        "  --lod-parts LIST        of it: land,objects,trees (default: all)\n"
        "  --lod-detail DETAIL     distant land and objects: high, medium or low (default medium; Fallout)\n"
        "  --lod-textures SIZE     colours of distant land: 512, 1024 or 2048 pixels (default 1024, low detail 512; Fallout)\n"
        "  --keep-in-objects       do not check objects\n"
        "  --list-missing FILE     objects without collision, by model\n"
        "  --threads N\n";

    struct Usage : std::runtime_error
    {
        using runtime_error::runtime_error;
    };

    // What an installed game loads, in the order of the Mod Organizer window
    // (mo2-plugin/offline_grass_compiler/cache_window.py).
    std::vector<std::string> InstalledArguments(const Game& game, const InstalledGame& installed)
    {
        std::vector<std::string> arguments;
        for (const auto& [option, key] : { std::pair{ "--texture-threshold", "fTexturePctThreshold" },
                 std::pair{ "--grasses-per-texture", "iMaxGrassTypesPerTexure" },  // the game's spelling
                 std::pair{ "--min-grass-size", "iMinGrassSize" } }) {
            if (const auto value = installed.Setting("Grass", key); value && !value->empty()) {
                arguments.insert(arguments.end(), { option, *value });
            }
        }
        for (const auto& plugin : installed.plugins) arguments.push_back(plugin.string());
        arguments.insert(arguments.end(), { "--loose", installed.data.string() });
        // A plugin's archives start with its name, and a later plugin wins. The
        // game's own come last.
        std::vector<std::string> archives;
        const auto add = [&](const std::string& start) {
            for (const auto& [name, path] : installed.files) {
                if (name.ends_with(".bsa") && !name.ends_with(" - invalidation.bsa") && name.starts_with(start) &&
                    std::find(archives.begin(), archives.end(), path.string()) == archives.end()) {
                    archives.push_back(path.string());
                }
            }
        };
        for (auto plugin = installed.plugins.rbegin(); plugin != installed.plugins.rend(); ++plugin) {
            auto name = plugin->stem().string();
            std::transform(name.begin(), name.end(), name.begin(),
                [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; });
            add(name);
        }
        add(game.archives);
        add("update.bsa");
        for (const auto& path : archives) arguments.insert(arguments.end(), { "--bsa", path });
        for (const auto& note : installed.notes) std::puts(("note: " + note).c_str());
        std::puts((std::to_string(installed.plugins.size()) + " plugins from " + installed.pluginsTxt.string() + ", " +
            std::to_string(archives.size()) + " archives, " + installed.data.string()).c_str());
        return arguments;
    }
}

int RunCompiler(const Game& game, int argc, char** argv)
try {
    std::vector<std::string> arguments(argv + 1, argv + argc);
    if (std::find(arguments.begin(), arguments.end(), "--help") != arguments.end()) {
        std::cout << "usage: " << game.program << kUsage;
        return 0;
    }
    if (game.installed) {
        if (const auto installed = TakeInstalledGame(*game.installed, arguments)) {
            const auto more = InstalledArguments(game, *installed);
            // First, so that what the user gives wins.
            arguments.insert(arguments.begin(), more.begin(), more.end());
        }
    }
    Settings settings;
    settings.textureThreshold = game.textureThreshold;
    std::string worldspace, out, missing, lod, lodArchive;
    bool lodLand = true;
    ObjectLodParts lodParts;
    int lodTextures = 0;  // 0: as the detail has it
    auto lodDetail = LodDetail::medium;
        std::vector<std::filesystem::path> plugins;
    std::vector<ogc::AssetSourcePtr> assets, loose;  // `loose` are some of `assets`
    // "skipped [FILE] WHAT: WHY": the Mod Organizer window reads these lines.
    const auto skipped = [](const std::string& file, const std::string& what, const std::string& why) {
        return "skipped [" + file + "] " + what + ": " + why;
    };
    const auto skip = [&](const std::string& file, const std::string& what, const std::string& why) {
        std::puts(skipped(file, what, why).c_str());
        std::fflush(stdout);
    };
    int centerX = 0, centerY = 0, radius = -1;
    bool checkObjects = true;
    unsigned threads = std::max(1u, std::thread::hardware_concurrency());
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const auto name = arguments[i];
        const auto text = [&]() -> const std::string& {
            if (++i >= arguments.size()) throw Usage(name + " needs a value");
            return arguments[i];
        };
        const auto number = [&](double low, double high) {
            const auto value = text();
            char* end;
            const double result = std::strtod(value.c_str(), &end);
            if (value.empty() || *end || !(result >= low && result <= high)) {
                throw Usage(name + ": bad value " + value);
            }
            return result;
        };
        const auto source = [&](ogc::AssetSourceCreateResult created, const std::string& path) {
            if (created) {
                assets.push_back(created.source);
            } else {
                skip(std::filesystem::path(path).filename().string(), "meshes", created.error);
            }
        };
        if (name == "--arguments") {
            const auto path = text();
            std::ifstream file(path);
            if (!file) throw std::runtime_error("cannot open " + path);
            std::vector<std::string> more;
            for (std::string line; std::getline(file, line);) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (!line.empty()) more.push_back(line);
            }
            arguments.insert(arguments.begin() + std::ptrdiff_t(i) + 1, more.begin(), more.end());
        } else if (name == "--worldspace") {
            worldspace = text();
        } else if (name == "--out") {
            out = text();
        } else if (name == "--density") {
            settings.density = number(0.01, 100);
        } else if (name == "--texture-threshold") {
            settings.textureThreshold = float(number(0, 1));
        } else if (name == "--grasses-per-texture") {
            settings.grassesPerTexture = int(number(0, 16));
        } else if (name == "--min-grass-size") {
            settings.minGrassSize = int(number(1, 512));
        } else if (name == "--center") {
            centerX = int(number(-1000, 1000));
            centerY = int(number(-1000, 1000));
        } else if (name == "--radius") {
            radius = int(number(0, 1000));
        } else if (name == "--threads") {
            threads = unsigned(number(1, 1024));
        } else if (name == "--keep-in-objects") {
            checkObjects = false;
        } else if (name == "--list-missing") {
            missing = text();
        } else if (name == "--lod") {
            if (game.landLod == LandLod::none) throw Usage("--lod is not for this game");
            lod = text();
        } else if (name == "--lod-archive") {
            if (game.landLod != LandLod::nested) throw Usage("--lod-archive is for Fallout only");
            lodArchive = text();
        } else if (name == "--lod-parts") {
            const auto list = text();
            lodLand = false;
            lodParts = { false, false };
            for (std::size_t at = 0; at <= list.size();) {
                const auto end = std::min(list.find(',', at), list.size());
                const auto part = list.substr(at, end - at);
                if (part == "land") {
                    lodLand = true;
                } else if (part == "objects") {
                    lodParts.objects = true;
                } else if (part == "trees") {
                    lodParts.trees = true;
                } else {
                    throw Usage("--lod-parts: bad value " + list);
                }
                at = end + 1;
            }
        } else if (name == "--lod-textures") {
            lodTextures = int(number(512, 2048));
            if (game.landLod != LandLod::nested || (lodTextures & (lodTextures - 1)) != 0) {
                throw Usage("--lod-textures: 512, 1024 or 2048, for Fallout only");
            }
        } else if (name == "--lod-detail") {
            const auto detail = text();
            if (game.landLod != LandLod::nested || (detail != "high" && detail != "medium" && detail != "low")) {
                throw Usage("--lod-detail: high, medium or low, for Fallout only");
            }
            lodDetail = detail == "high" ? LodDetail::high : detail == "medium" ? LodDetail::medium : LodDetail::low;
        } else if (name == "--loose") {
            const auto path = text();
            const auto created = ogc::CreateLooseDirectoryAssetSource(path, path, game.landLod != LandLod::none);
            if (created) loose.push_back(created.source);
            source(created, path);
        } else if (name == "--bsa") {
            const auto path = text();
            source(game.openArchive(path, path, 256u * 1024u * 1024u, game.landLod != LandLod::none), path);
        } else if (name.starts_with("--")) {
            throw Usage("unknown option " + name);
        } else {
            plugins.emplace_back(name);
        }
    }
    if (out.empty() || plugins.empty()) {
        throw Usage("--out and plugins are required");
    }
    if (!lodArchive.empty() && lod.empty()) throw Usage("--lod-archive needs --lod");
    for (const char* folder : { "Meshes", "Textures" }) {
        // All in them is packed and deleted.
        if (!lodArchive.empty() && std::filesystem::exists(std::filesystem::path(lod) / folder)) {
            throw Usage("--lod-archive: the --lod folder already has " + std::string(folder) + ". Delete it or choose another folder");
        }
    }
    if (!lod.empty() && radius >= 0) throw Usage("--lod needs every cell, not --radius");

    const auto start = std::chrono::steady_clock::now();
    const auto stamp = [&] {
        const std::chrono::duration<double> seconds = std::chrono::steady_clock::now() - start;
        char text[32];
        std::snprintf(text, sizeof text, "[%5.1f s] ", seconds.count());
        return std::string(text);
    };
    if (worldspace.empty()) std::filesystem::create_directories(out);
    // What the worldspaces share while several are built at once.
    std::mutex lock;
    std::size_t files = 0;
    bool anyLand = false, anyObjects = false;
    std::map<std::string, std::size_t> allMissing;
    StandIns standIns;
    std::once_flag treeAtlas;
    // `live`: print at once, and not all lines together when it is done.
    const auto build = [&](const World& world, std::size_t turn, unsigned threads, bool live) {
        std::string text;
        const auto print = [&](const std::string& line) {
            text += line + "\n";
            if (!live) return;
            const std::scoped_lock hold(lock);
            std::fputs(text.c_str(), stdout);
            std::fflush(stdout);
            text.clear();
        };
        const auto report = [&](const std::string& line) { print(stamp() + line); };
        const auto notes = [&](const std::map<std::string, std::size_t>& list) {
            for (const auto& [note, count] : list) print("    " + std::to_string(count) + " " + note);
        };
        report(world.name + ": " + std::to_string(world.lands.size()) + " cells with land, " +
            std::to_string(world.objects.size()) + " objects");
        notes(world.notes);

        std::vector<CellCoordinates> cells;
        for (const auto& [cell, land] : world.lands) {
            if (radius < 0 || std::max(std::abs(cell.second - centerX),
                    std::abs(cell.first - centerY)) <= radius) {
                cells.push_back(cell);
            }
        }

        ObjectWorld objects;
        std::map<std::uint32_t, std::optional<ogc::GrassObjectBounds>> bounds;
        Allowed allowed;
        if (checkObjects) {
            objects = LoadObjects(game, world, assets, threads);
            report("objects loaded");
            notes(objects.notes);
            if (!missing.empty()) {
                const std::scoped_lock hold(lock);
                for (const auto& [model, count] : objects.missing) allMissing[model] += count;
            }
            for (const auto& [id, grass] : world.grasses) {
                const auto asset = ogc::ResolveGrassModelAsset(grass.record.model, assets);
                bounds[id] = asset ? GrassBounds(game, asset.bytes) : std::nullopt;
                if (bounds[id]) bounds[id] = Largest(*bounds[id], grass.record.data);
                if (!bounds[id]) {
                    print("    no size for grass " + grass.record.model + "; checked as a point");
                }
            }
            ogc::NgioCapsuleSettings capsule;
            capsule.improved = true;
            // Half its width: less, and it leans through walls; more, and there is a
            // bare strip around everything (E-oblivion-grass-cache.md).
            capsule.improvedFootprint = 0.5f;
            capsule.layerMask = game.collisionLayers;
            allowed = [&, capsule](std::uint32_t grass, const std::array<float, 3>& position,
                          const std::array<float, 3>& normal) {
                const ogc::NgioWorldSceneQuery query(*objects.collision, 0u, capsule, {});
                ogc::GrassSceneCandidate candidate;
                candidate.runtimeGrassFormId = grass;
                candidate.terrainPosition = position;
                candidate.terrainNormal = normal;
                candidate.objectBounds = bounds.at(grass);
                return query.Evaluate(candidate).status == ogc::GrassSceneQueryStatus::accepted &&
                    !SealedIn(*objects.collision, position, capsule.layerMask);
            };
        }

        std::vector<PlacedCell> placed(cells.size());
        std::vector<Counts> counts(cells.size());
        std::vector<std::string> errors(cells.size());
        Parallel(cells.size(), threads, [&](std::size_t i) {
            try {
                placed[i] = PlaceCell(world, cells[i], settings, allowed, counts[i]);
            } catch (const std::exception& error) {
                errors[i] = std::string("not placed: ") + error.what();
            }
        });
        // The game makes the grass of a cell that is not in the cache.
        std::size_t kept = 0;
        for (std::size_t i = 0; i < cells.size(); ++i) {
            if (!errors[i].empty()) {
                print(skipped(world.lands.at(cells[i]).plugin, world.name + " cell " +
                    std::to_string(cells[i].second) + " " + std::to_string(cells[i].first), errors[i]));
                continue;
            }
            if (kept != i) {
                cells[kept] = cells[i];
                placed[kept] = std::move(placed[i]);
                counts[kept] = counts[i];
            }
            ++kept;
        }
        cells.resize(kept);
        placed.resize(kept);
        counts.resize(kept);
        Counts total;
        for (const auto& count : counts) {
            total.tried += count.tried;
            total.water += count.water;
            total.slope += count.slope;
            total.noLand += count.noLand;
            total.blocked += count.blocked;
            total.placed += count.placed;
        }
        report(std::to_string(total.placed) + " plants in " + std::to_string(cells.size()) +
            " cells; not placed: " + std::to_string(total.blocked) + " in objects, " +
            std::to_string(total.slope) + " slope, " + std::to_string(total.water) + " water, " +
            std::to_string(total.noLand) + " no land");
        if (!lod.empty() && world.ownLand && HasLandLod(game, world, assets)) {
            std::map<std::string, std::size_t> unread;
            if (lodLand) {
                const auto count = WriteLandLod(lod, game, world, cells, placed, assets, threads, unread,
                    lodTextures != 0 ? lodTextures : lodDetail == LodDetail::low ? 512 : 1024, lodDetail);
                {
                    const std::scoped_lock hold(lock);
                    anyLand = true;
                }
                report("distant land: " + std::to_string(count) + " meshes and their textures");
            }
            if (game.landLod == LandLod::nested && lodParts.trees) {
                const auto trees = WriteNestedTreeLod(lod, world, assets, treeAtlas, threads, unread);
                report("distant trees: " + std::to_string(trees));
            }
            if (game.landLod == LandLod::nested) {
                const auto far = lodParts.objects ? WriteNestedObjectLod(lod, game, world, assets, threads, unread, lodDetail) : ObjectLodCount{};
                if (lodParts.objects) report("distant objects: " + std::to_string(far.merged) + " in " + std::to_string(far.meshes) +
                    " files, " + std::to_string(far.listed) + " of them with a model we made");
            } else if (lodParts.objects || lodParts.trees) {
                const auto far = WriteObjectLod(lod, game, world, assets, lodParts, standIns, turn, threads, unread);
                {
                    const std::scoped_lock hold(lock);
                    anyObjects |= lodParts.objects;
                }
                report("distant objects: " + std::to_string(far.merged) + " in " + std::to_string(far.meshes) +
                    " new meshes, " + std::to_string(far.listed) + " with their own, " + std::to_string(far.trees) + " trees");
            }
            notes(unread);
        }
        standIns.Done(turn);
        const auto file = worldspace.empty() ?
            std::filesystem::path(out) / (world.name + game.extension) : std::filesystem::path(out);
        if (total.tried == 0) {
            std::filesystem::remove(file);  // of an earlier build
            report("no grass there: no file");
            return text;
        }
        const auto bytes = WriteCache(file, game.magic, world, cells, placed);
        {
            const std::scoped_lock hold(lock);
            ++files;
        }
        report("wrote " + file.string() + ", " + std::to_string(bytes) + " bytes");
        return text;
    };

    std::vector<World> worlds;
    LoadWorlds(game, plugins, worldspace, [&](World world) {
        if (!world.lands.empty()) worlds.push_back(std::move(world));
    }, skip);
    // One small worldspace cannot keep all threads busy: several at once. Then the big
    // ones, one after the other, each with all threads.
    constexpr std::size_t kBigCells = 3000;
    constexpr unsigned kAtOnce = 4;
    const auto big = std::stable_partition(worlds.begin(), worlds.end(),
        [](const World& world) { return world.lands.size() < kBigCells; });
    std::stable_sort(big, worlds.end(), [](const World& a, const World& b) { return a.lands.size() < b.lands.size(); });
    const auto small = std::size_t(big - worlds.begin());
    Parallel(small, std::min(kAtOnce, threads), [&](std::size_t i) {
        std::string text;
        try {
            text = build(worlds[i], i, (threads + kAtOnce - 1) / kAtOnce, false);
        } catch (...) {
            standIns.Done(i);  // others may wait for it
            throw;
        }
        worlds[i] = {};
        const std::scoped_lock hold(lock);
        std::fputs(text.c_str(), stdout);
        std::fflush(stdout);
    });
    for (auto i = small; i < worlds.size(); ++i) {
        build(worlds[i], i, threads, true);
        worlds[i] = {};
    }
    if (anyLand && game.landLod == LandLod::one) WriteLandNoise(lod);
    if (anyObjects) WriteObjectTextures(lod);
    if (!lodArchive.empty()) {
        std::filesystem::create_directories(lod);
        std::size_t kept = 0;
        const auto isLoose = [&](const std::string& name) {
            const auto path = ogc::NormalizeDataVirtualPath(name);
            const bool found = std::any_of(loose.begin(), loose.end(), [&](const auto& source) {
                return source->Read(path.path).status != ogc::AssetReadStatus::notFound;
            });
            kept += found;
            return found;
        };
        for (const auto& path : ogc::PackBsa(lod, lodArchive, 104, threads, isLoose)) {
            std::puts((stamp() + "wrote " + path.string() + ", " + std::to_string(std::filesystem::file_size(path)) + " bytes").c_str());
        }
        if (kept > 0) std::puts((stamp() + std::to_string(kept) + " distant files not packed: other mods have them as loose files, which win").c_str());
    }
    if (!missing.empty()) {
        std::ofstream list(missing);
        for (const auto& [model, count] : allMissing) list << count << "\t" << model << "\n";
    }
    std::puts((stamp() + std::to_string(files) + " files written").c_str());
    return 0;
} catch (const Usage& error) {
    std::cerr << "error: " << error.what() << "\nusage: " << game.program << kUsage;
    return 2;
} catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << "\n";
    return 1;
}
}
