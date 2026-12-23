// The command line program of the compilers for games without grass files.
#include "ogc/gamebryo/CacheWriter.h"
#include "ogc/gamebryo/LandLod.h"
#include "ogc/gamebryo/ObjectLod.h"
#include "ogc/gamebryo/Objects.h"
#include "ogc/gamebryo/Placement.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace ogc::gamebryo
{
namespace
{
    constexpr const char* kUsage =
        " --out FOLDER [options] PLUGIN...\n"
        "                          [--loose DATA_FOLDER | --bsa FILE]...\n"
        "  Plugins in load order; asset sources with the winning one first.\n"
        "  --worldspace NAME       only this one, and --out names a file\n"
        "  --arguments FILE        more arguments, one per line\n"
        "  --density N             plants per area, 1 = as the game (default 1)\n"
        "  --texture-threshold N   fTexturePctThreshold (New Vegas 0, Oblivion 0.3)\n"
        "  --grasses-per-texture N iMaxGrassTypesPerTexure (2)\n"
        "  --min-grass-size N      iMinGrassSize (80)\n"
        "  --center X Y --radius N only cells this near\n"
        "  --lod DATA_FOLDER       also make what is seen in the distance (Oblivion)\n"
        "  --lod-parts LIST        of it: land,objects,trees (default: all)\n"
        "  --keep-in-objects       do not check objects\n"
        "  --list-missing FILE     objects without collision, by model\n"
        "  --threads N\n";

    struct Usage : std::runtime_error
    {
        using runtime_error::runtime_error;
    };
}

int RunCompiler(const Game& game, int argc, char** argv)
try {
    std::vector<std::string> arguments(argv + 1, argv + argc);
    Settings settings;
    settings.textureThreshold = game.textureThreshold;
    std::string worldspace, out, missing, lod;
    bool lodLand = true;
    ObjectLodParts lodParts;
    std::vector<std::filesystem::path> plugins;
    std::vector<ogc::AssetSourcePtr> assets;
    // "skipped [FILE] WHAT: WHY": the Mod Organizer window reads these lines.
    const auto skip = [](const std::string& file, const std::string& what, const std::string& why) {
        std::printf("skipped [%s] %s: %s\n", file.c_str(), what.c_str(), why.c_str());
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
            if (!game.landLod) throw Usage("--lod is not for this game");
            lod = text();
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
        } else if (name == "--loose") {
            const auto path = text();
            source(ogc::CreateLooseDirectoryAssetSource(path, path, game.landLod), path);
        } else if (name == "--bsa") {
            const auto path = text();
            source(game.openArchive(path, path, 256u * 1024u * 1024u, game.landLod), path);
        } else if (name.starts_with("--")) {
            throw Usage("unknown option " + name);
        } else {
            plugins.emplace_back(name);
        }
    }
    if (out.empty() || plugins.empty()) {
        throw Usage("--out and plugins are required");
    }
    if (!lod.empty() && radius >= 0) throw Usage("--lod needs every cell, not --radius");

    const auto start = std::chrono::steady_clock::now();
    const auto report = [&](const std::string& text) {
        const std::chrono::duration<double> seconds = std::chrono::steady_clock::now() - start;
        std::printf("[%5.1f s] %s\n", seconds.count(), text.c_str());
        std::fflush(stdout);
    };
    const auto notes = [](const std::map<std::string, std::size_t>& list) {
        for (const auto& [note, count] : list) std::printf("    %zu %s\n", count, note.c_str());
    };
    if (worldspace.empty()) std::filesystem::create_directories(out);
    std::size_t files = 0, standIns = 0;
    LoadWorlds(game, plugins, worldspace, [&](const World& world) {
        if (world.lands.empty()) return;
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
                std::ofstream list(missing);
                for (const auto& [model, count] : objects.missing) list << count << "\t" << model << "\n";
            }
            for (const auto& [id, grass] : world.grasses) {
                const auto asset = ogc::ResolveGrassModelAsset(grass.record.model, assets);
                bounds[id] = asset ? GrassBounds(game, asset.bytes) : std::nullopt;
                if (!bounds[id]) {
                    std::printf("    no size for grass %s; checked as a point\n",
                        grass.record.model.c_str());
                }
            }
            ogc::NgioCapsuleSettings capsule;
            capsule.improved = true;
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
                skip(world.lands.at(cells[i]).plugin, world.name + " cell " +
                    std::to_string(cells[i].second) + " " + std::to_string(cells[i].first), errors[i]);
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
        if (!lod.empty() && world.ownLand && HasLandLod(world, assets)) {
            std::map<std::string, std::size_t> unread;
            if (lodLand) {
                const auto count = WriteLandLod(lod, game, world, cells, placed, assets, threads, unread);
                report("distant land: " + std::to_string(count) + " meshes and their textures");
            }
            if (lodParts.objects || lodParts.trees) {
                const auto far = WriteObjectLod(lod, game, world, assets, lodParts, standIns, threads, unread);
                report("distant objects: " + std::to_string(far.merged) + " in " + std::to_string(far.meshes) +
                    " new meshes, " + std::to_string(far.listed) + " with their own, " + std::to_string(far.trees) + " trees");
            }
            notes(unread);
        }
        const auto file = worldspace.empty() ?
            std::filesystem::path(out) / (world.name + game.extension) : std::filesystem::path(out);
        if (total.tried == 0) {
            std::filesystem::remove(file);  // of an earlier build
            report("no grass there: no file");
            return;
        }
        const auto bytes = WriteCache(file, game.magic, world, cells, placed);
        ++files;
        report("wrote " + file.string() + ", " + std::to_string(bytes) + " bytes");
    }, skip);
    report(std::to_string(files) + " files written");
    return 0;
} catch (const Usage& error) {
    std::cerr << "error: " << error.what() << "\nusage: " << game.program << kUsage;
    return 2;
} catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << "\n";
    return 1;
}
}
