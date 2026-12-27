// Writes the grass files of Fallout 4, one for each cell.
#include "ogc/fallout4/Fallout4.h"
#include "ogc/fallout4/GrassFile.h"
#include "ogc/fallout4/LandLod.h"
#include "ogc/fallout4/ObjectLod.h"
#include "ogc/fallout4/Settlement.h"
#include "ogc/gamebryo/Objects.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace ogc;

namespace
{
    constexpr const char* kUsage =
        "usage: fo4_grass_compiler --out DATA_FOLDER [options] PLUGIN...\n"
        "                          [--loose DATA_FOLDER | --ba2 FILE]...\n"
        "  Plugins in load order; asset sources with the winning one first.\n"
        "  Writes DATA_FOLDER/Grass/*.gid. The game reads them with bAllowLoadGrass=1.\n"
        "  --worldspace NAME       only this one\n"
        "  --arguments FILE        more arguments, one per line\n"
        "  --texture-threshold N   fTexturePctThreshold (0.005)\n"
        "  --grasses-per-texture N iMaxGrassTypesPerTexure (2)\n"
        "  --min-grass-size N      iMinGrassSize (20)\n"
        "  --center X Y --radius N only cells this near\n"
        "  --keep-in-objects       do not check objects\n"
        "  --list-missing FILE     objects without collision, by model\n"
        "  --lod                   the distant view in place of the grass, below DATA_FOLDER\n"
        "  --lod-detail DETAIL     high, medium or low (default medium)\n"
        "  --threads N\n";

    struct Usage : std::runtime_error
    {
        using runtime_error::runtime_error;
    };

    struct Options
    {
        fallout4::Settings settings;
        std::filesystem::path out;
        std::string worldspace, missing;
        std::vector<std::filesystem::path> plugins;
        std::vector<AssetSourcePtr> assets;
        int centerX{}, centerY{}, radius{ -1 };
        bool checkObjects{ true }, lod{};
        gamebryo::LodDetail detail{ gamebryo::LodDetail::medium };
        unsigned threads{ std::max(1u, std::thread::hardware_concurrency()) };
    };

    // "skipped [FILE] WHAT: WHY": the Mod Organizer window reads these lines.
    void Skip(const std::string& file, const std::string& what, const std::string& why)
    {
        std::printf("skipped [%s] %s: %s\n", file.c_str(), what.c_str(), why.c_str());
        std::fflush(stdout);
    }

    Options Parse(std::vector<std::string> arguments, const gamebryo::Game& game)
    {
        Options options;
        // The files of the assets are listed as they are named: this has to be known before.
        const bool lod = std::find(arguments.begin(), arguments.end(), "--lod") != arguments.end();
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
            const auto source = [&](const std::string& path, AssetSourceCreateResult created) {
                if (created) {
                    options.assets.push_back(created.source);
                } else {
                    Skip(std::filesystem::path(path).filename().string(), "meshes", created.error);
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
            } else if (name == "--out") {
                options.out = text();
            } else if (name == "--worldspace") {
                options.worldspace = text();
            } else if (name == "--texture-threshold") {
                options.settings.textureThreshold = float(number(0, 1));
            } else if (name == "--grasses-per-texture") {
                options.settings.grassesPerTexture = int(number(0, 16));
            } else if (name == "--min-grass-size") {
                options.settings.minimumGrassSize = int(number(1, 512));
            } else if (name == "--center") {
                options.centerX = int(number(-1000, 1000));
                options.centerY = int(number(-1000, 1000));
            } else if (name == "--radius") {
                options.radius = int(number(0, 1000));
            } else if (name == "--threads") {
                options.threads = unsigned(number(1, 1024));
            } else if (name == "--lod") {
                options.lod = true;
            } else if (name == "--lod-detail") {
                const auto value = text();
                if (value != "high" && value != "medium" && value != "low") throw Usage(name + ": bad value " + value);
                options.detail = value == "high" ? gamebryo::LodDetail::high : value == "low" ? gamebryo::LodDetail::low : gamebryo::LodDetail::medium;
            } else if (name == "--keep-in-objects") {
                options.checkObjects = false;
            } else if (name == "--list-missing") {
                options.missing = text();
            } else if (name == "--loose") {
                const auto path = text();
                source(path, CreateLooseDirectoryAssetSource(path, path, lod));
            } else if (name == "--ba2") {
                const auto path = text();
                source(path, game.openArchive(path, path, 256u * 1024u * 1024u, lod));
            } else if (name.starts_with("--")) {
                throw Usage("unknown option " + name);
            } else {
                options.plugins.emplace_back(name);
            }
        }
        if (options.out.empty() || options.plugins.empty()) throw Usage("--out and plugins are required");
        return options;
    }

    class Compiler
    {
    public:
        Compiler(const gamebryo::Game& game, const Options& options) :
            game_(game), options_(options), folder_(options.out / "Grass")
        {}

        void Build(const gamebryo::World& world)
        {
            std::vector<gamebryo::CellCoordinates> cells;
            for (const auto& [cell, land] : world.lands) {
                if (options_.radius < 0 || std::max(std::abs(cell.second - options_.centerX),
                        std::abs(cell.first - options_.centerY)) <= options_.radius) {
                    cells.push_back(cell);
                }
            }
            Report(world.name + ": " + std::to_string(cells.size()) + " cells with land, " +
                std::to_string(world.objects.size()) + " objects");
            Notes(world.notes);
            const auto models = Models(world);
            for (const auto& [id, model] : models) {
                sizes_[id] = gamebryo::Largest(model.bounds, world.grasses.at(id).record.data);
            }
            if (buildables_.empty()) buildables_ = world.buildables;

            gamebryo::ObjectWorld objects;
            fallout4::Allowed allowed;
            if (options_.checkObjects && !models.empty()) {
                objects = gamebryo::LoadObjects(game_, world, options_.assets, options_.threads);
                Report("objects loaded");
                Notes(objects.notes);
                for (const auto& [model, count] : objects.missing) missing_[model] += count;
                allowed = Check(world, models, *objects.collision);
            }

            std::vector<std::string> errors(cells.size());
            std::atomic<std::size_t> files{}, plants{}, blocked{}, dropped{};
            gamebryo::Parallel(cells.size(), options_.threads, [&](std::size_t i) {
                const auto path = folder_ / fallout4::GrassFileName(world.name, cells[i]);
                fallout4::GrassFile file;
                try {
                    file = fallout4::BuildGrassFile(world, cells[i], options_.settings, models, tables_, allowed);
                } catch (const std::exception& error) {
                    errors[i] = std::string("not placed: ") + error.what();
                }
                if (!file.bytes) {
                    std::filesystem::remove(path);  // of an earlier build
                    return;
                }
                std::ofstream stream(path, std::ios::binary);
                stream.write(reinterpret_cast<const char*>(file.bytes->data()), std::streamsize(file.bytes->size()));
                stream.close();
                if (!stream) throw std::runtime_error("cannot write " + path.string());
                ++files;
                plants += file.plants;
                blocked += file.blocked;
                dropped += file.dropped;
            });
            // The game makes the grass of a cell without a file.
            for (std::size_t i = 0; i < cells.size(); ++i) {
                if (errors[i].empty()) continue;
                Skip(world.lands.at(cells[i]).plugin, world.name + " cell " + std::to_string(cells[i].second) +
                    " " + std::to_string(cells[i].first), errors[i]);
            }
            files_ += files;
            Report(std::to_string(plants) + " plants in " + std::to_string(files) + " files; left out: " +
                std::to_string(blocked) + " in objects, " + std::to_string(dropped) + " over the game's limit");
        }

        void BuildLod(gamebryo::World& world)
        {
            // Maps without this file have no distant view.
            const auto settings = NormalizeDataVirtualPath("lodsettings\\" + world.name + ".lod");
            if (std::none_of(options_.assets.begin(), options_.assets.end(),
                    [&](const auto& source) { return bool(source->Read(settings.path)); })) return;
            Report(world.name + ": " + std::to_string(world.objects.size()) + " objects");
            std::vector<int> area;
            if (options_.radius >= 0) {
                area = { options_.centerX - options_.radius, options_.centerY - options_.radius,
                    options_.centerX + options_.radius, options_.centerY + options_.radius };
            }
            std::map<std::string, std::size_t> notes;
            const auto count = fallout4::WriteObjectLod(options_.out, world, options_.assets, options_.detail, area, options_.threads, notes);
            Notes(notes);
            Report(std::to_string(count.models) + " distant models, " + std::to_string(count.made) + " of them our own; " +
                std::to_string(int(count.pixels / 1e6)) + " million pixels");
            for (std::size_t i = 0; i < count.files.size(); ++i) {
                Report("tiles of " + std::to_string(4 << i) + " cells: " + std::to_string(count.files[i]) + " files, " +
                    std::to_string(count.objects[i]) + " objects, " + std::to_string(count.triangles[i]) + " triangles");
                files_ += count.files[i];
            }
            notes.clear();
            const auto land = fallout4::WriteLandLod(options_.out, game_, world, options_.assets, options_.detail, area, options_.threads, notes);
            Notes(notes);
            if (land > 0) Report("tiles of land: " + std::to_string(land));
            files_ += land * 3;
        }

        void Finish()
        {
            if (options_.checkObjects && !buildables_.empty()) WriteBuildables();
            if (!options_.missing.empty()) {
                std::ofstream list(options_.missing);
                for (const auto& [model, count] : missing_) list << count << "\t" << model << "\n";
            }
            Report(std::to_string(files_) + " files written");
        }

    private:
        void Report(const std::string& line)
        {
            const std::chrono::duration<double> seconds = std::chrono::steady_clock::now() - start_;
            std::printf("[%5.1f s] %s\n", seconds.count(), line.c_str());
            std::fflush(stdout);
        }

        void WriteBuildables()
        {
            std::vector<std::pair<std::uint32_t, std::string>> list(buildables_.begin(), buildables_.end());
            std::vector<fallout4::ItemShape> shapes(list.size());
            std::vector<std::string> errors(list.size());
            gamebryo::Parallel(list.size(), options_.threads, [&](std::size_t i) {
                const auto asset = ResolveGrassModelAsset(list[i].second, options_.assets);
                if (!asset) {
                    errors[i] = asset.status == AssetReadStatus::notFound ? "file not found" : asset.error;
                    return;
                }
                auto model = game_.collision(asset.bytes);
                errors[i] = model.error;
                if (model.error.empty() && !model.Empty()) shapes[i] = fallout4::BuildItemShape(std::move(model));
                shapes[i].formId = list[i].first;
            });
            std::map<std::string, std::size_t> notes;
            for (const auto& error : errors) if (!error.empty()) ++notes["items without: " + error];
            std::erase_if(shapes, [](const auto& shape) { return shape.blocks.empty(); });
            const auto path = folder_ / fallout4::kSettlementFile;
            const auto bytes = fallout4::EncodeSettlement(sizes_, shapes);
            std::ofstream stream(path, std::ios::binary);
            stream.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
            stream.close();
            if (!stream) throw std::runtime_error("cannot write " + path.string());
            Report("shapes of " + std::to_string(shapes.size()) + " of " + std::to_string(list.size()) +
                " items players can build");
            Notes(notes);
        }

        static void Notes(const std::map<std::string, std::size_t>& list)
        {
            for (const auto& [note, count] : list) std::printf("    %zu %s\n", count, note.c_str());
        }

        fallout4::GrassModels Models(const gamebryo::World& world) const
        {
            fallout4::GrassModels models;
            for (const auto& [id, grass] : world.grasses) {
                const auto& path = grass.record.model;
                try {
                    // The game reads the path into a buffer of 260 characters.
                    if (path.size() >= 260) throw std::runtime_error("the path is too long");
                    const auto asset = ResolveGrassModelAsset(path, options_.assets);
                    if (!asset) {
                        throw std::runtime_error(
                            asset.status == AssetReadStatus::notFound ? "file not found" : asset.error);
                    }
                    models.emplace(id, fallout4::ReadGrassModel(asset.bytes));
                } catch (const std::runtime_error& error) {
                    char name[32];
                    std::snprintf(name, sizeof name, "grass %08X", static_cast<unsigned>(id));
                    Skip(path, name, error.what());
                }
            }
            return models;
        }

        fallout4::Allowed Check(const gamebryo::World& world, const fallout4::GrassModels& models,
            const NgioCollisionWorld& collision) const
        {
            std::map<std::uint32_t, GrassObjectBounds> bounds;
            for (const auto& [id, model] : models) {
                bounds[id] = gamebryo::Largest(model.bounds, world.grasses.at(id).record.data);
            }
            NgioCapsuleSettings capsule;
            capsule.improved = true;
            capsule.improvedFootprint = 0.5f;  // as in the other games
            capsule.layerMask = game_.collisionLayers;
            return [&collision, capsule, bounds = std::move(bounds)](std::uint32_t grass,
                       const std::array<float, 3>& position, const std::array<float, 3>& normal) {
                const NgioWorldSceneQuery query(collision, 0u, capsule, {});
                GrassSceneCandidate candidate;
                candidate.runtimeGrassFormId = grass;
                candidate.terrainPosition = position;
                candidate.terrainNormal = normal;
                candidate.objectBounds = bounds.at(grass);
                return query.Evaluate(candidate).status == GrassSceneQueryStatus::accepted &&
                    !gamebryo::SealedIn(collision, position, capsule.layerMask);
            };
        }

        const gamebryo::Game& game_;
        const Options& options_;
        std::filesystem::path folder_;
        fallout4::Tables tables_;
        std::map<std::string, std::size_t> missing_;
        std::map<std::uint32_t, GrassObjectBounds> sizes_;
        std::map<std::uint32_t, std::string> buildables_;
        std::size_t files_{};
        std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
    };
}

int main(int argc, char** argv)
try {
    auto game = fallout4::Fallout4();
    const auto options = Parse({ argv + 1, argv + argc }, game);
    game.rules.distantModels = options.lod;
    game.rules.keepLandRecord = !options.lod;
    std::filesystem::create_directories(options.lod ? options.out : options.out / "Grass");
    Compiler compiler(game, options);
    gamebryo::LoadWorlds(game, options.plugins, options.worldspace, [&](gamebryo::World world) {
        if (options.lod) compiler.BuildLod(world);
        else if (!world.lands.empty()) compiler.Build(world);
    }, Skip);
    compiler.Finish();
    return 0;
} catch (const Usage& error) {
    std::cerr << "error: " << error.what() << "\n" << kUsage;
    return 2;
} catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << "\n";
    return 1;
}
