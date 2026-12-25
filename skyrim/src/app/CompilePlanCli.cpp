#include "ogc/app/CompilePlanCli.h"

#include "ogc/records/InstalledGame.h"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <limits>
#include <new>
#include <string>
#include <string_view>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::string_view kUsage =
            "Usage: offline_compile_plan [OPTIONS] --game FOLDER\n"
            "       offline_compile_plan [OPTIONS] PLUGIN...\n"
            "\n"
            "Options:\n"
            "  -h, --help                         Show this help and exit.\n"
            "      --version                      Show the compiler version and exit.\n"
            "      --game FOLDER                   The installed game: use its active plugins,\n"
            "                                      archives, loose files and INI files.\n"
            "      --plugins-txt FILE              With --game: the game's plugins.txt, when it is\n"
            "                                      not found.\n"
            "      --ini-folder FOLDER             With --game: the folder with Skyrim.ini, when it\n"
            "                                      is not found.\n"
            "      --mode engine-matching          Required (or object-aware). Reproduce the\n"
            "                                      stock engine's grass caches as NGIO's\n"
            "                                      PrecacheGrass sweep writes them.\n"
            "      --mode object-aware             As engine-matching, plus NGIO's ray-cast check\n"
            "                                      against a collision scene built from the load\n"
            "                                      order (Match NGIO).\n"
            "      --improved                      With --mode object-aware: Improved object\n"
            "                                      avoidance instead of NGIO's check (keeps grass\n"
            "                                      with room under overhangs, removes grass inside\n"
            "                                      solids, sees every object). Not with\n"
            "                                      --ngio-grass-cliffs.\n"
            "      --improved-footprint F          With --improved: check this share of each\n"
            "                                      grass's width (0 to 1). Default 0.25, a\n"
            "                                      quarter; 0 checks NGIO's radius only.\n"
            "      --improved-no-trunks            With --improved: leave tree trunks (layer 9)\n"
            "                                      out of the check.\n"
            "      --improved-no-visual            With --improved: leave out the visual meshes of\n"
            "                                      objects without collision.\n"
            "      --improved-audit FILE           With --improved: write why grass was kept or\n"
            "                                      removed compared with Match NGIO, and which\n"
            "                                      objects decided it (JSON; an existing file is\n"
            "                                      replaced). The grass is unchanged.\n"
            "      --skip-unreadable-grass-models  Skip a grass model the compiler cannot read, as\n"
            "                                      a missing model is skipped (reported as\n"
            "                                      unreadable-grass-model). Default: stop.\n"
            "      --ngio-restart-after WORLD:X,Y  NGIO's game restarted after generating the load\n"
            "                                      centre X,Y of WORLD; the next process takes its\n"
            "                                      own first-check radius. Repeatable.\n"
            "      --ngio-ray-height F             NGIO Ray-cast-height (default 150).\n"
            "      --ngio-ray-depth F              NGIO Ray-cast-depth (default 5).\n"
            "      --ngio-ray-width F              NGIO Ray-cast-width; above 0 fixes the capsule\n"
            "                                      radius at half of it (default 0).\n"
            "      --ngio-ray-width-multiplier F   NGIO Ray-cast-width-multiplier (default 0.3).\n"
            "      --ngio-collision-layers TEXT    NGIO Ray-cast-collision-layers (default\n"
            "                                      \"1 2 13 20 31\").\n"
            "      --ngio-ignore-forms LIST        NGIO Ray-cast-ignore-forms: objects whose\n"
            "                                      collision is ignored (ID:Plugin;...).\n"
            "      --ngio-ignore-grass-forms LIST  NGIO Ray-cast-ignore-grass-forms: grass placed\n"
            "                                      without a check (ID:Plugin;...).\n"
            "      --ngio-grass-cliffs             NGIO Grass-cliffs-enabled: grass under a cliff\n"
            "                                      form moves up onto it (research; unverified).\n"
            "      --ngio-grass-cliff-forms LIST   NGIO Grass-cliffs-forms (default: NGIO's list).\n"
            "      --only-worldspaces LIST         NGIO Only-pregenerate-world-spaces: build only\n"
            "                                      these worldspaces (EditorID;EditorID;...).\n"
            "      --skip-worldspaces LIST         NGIO Skip-pregenerate-world-spaces: build all\n"
            "                                      but these. Ignored with --only-worldspaces.\n"
            "      --list-worldspaces              List the worldspaces (worldspace-choice events,\n"
            "                                      last), and which of them the two options above\n"
            "                                      select. Writes nothing; needs only plugins.\n"
            "  @FILE                              Read more arguments from FILE, one per line.\n"
            "      --threads N                     Worker threads for per-cell work (default:\n"
            "                                      one per hardware thread; 1 runs serially).\n"
            "      --self-check                    Recompute each cell's placement and assembly in\n"
            "                                      every stage and require identical bytes.\n"
            "      --generate-grass OUTPUT_GRASS_DIR\n"
            "                                      Required. Write the CGID files here.\n"
            "      --asset-source SPEC              Required without --game. loose=DIR or bsa=ARCHIVE source;\n"
            "                                      repeat in highest-to-lowest priority order.\n"
            "      --replace-existing              Permit replacement of exact planned leaves.\n"
            "      --ngio-extend-grass-count       Emulate NGIO Extend-grass-count=true: open a\n"
            "                                      duplicate type at 128 KiB staging. Default is\n"
            "                                      the stock engine (one type per shape).\n"
            "      --settings-ini FILE             Read an explicit settings file; repeatable.\n"
            "      --min-grass-size N              Override iMinGrassSize with int32 N.\n"
            "      --max-grass-types-per-texture N Override the grass-type limit with int32 N.\n"
            "                                      Compatibility alias: --max-grass-types-per-texure\n"
            "                                      (engine key: iMaxGrassTypesPerTexure).\n"
            "      --texture-pct-threshold F       Override fTexturePctThreshold with finite float F.\n"
            "\n"
            "Options must precede the explicit plugin load order (at least one plugin,\n"
            "without --game).\n"
            "All winning primary-LAND jobs that NGIO's schedule loads are built, in every\n"
            "worldspace unless --only-worldspaces or --skip-worldspaces is given.\n"
            "Successful help/version output is human-readable control\n"
            "output; schema-1 NDJSON applies to execution and execution-error runs.\n";

        template <class T>
        bool ParseStrictNumber(std::string_view text, T& value)
        {
            if (text.empty()) {
                return false;
            }
            const auto parsed = std::from_chars(
                text.data(), text.data() + text.size(), value);
            return parsed.ec == std::errc{} &&
                parsed.ptr == text.data() + text.size();
        }

        // An installed game's inputs, in the order of the Mod Organizer plugin
        // (mo2-plugin/offline_grass_compiler/inputs.py).
        std::vector<std::string> InstalledArguments(const InstalledGame& game)
        {
            std::vector<std::string> arguments;
            arguments.insert(arguments.end(), { "--asset-source", "loose=" + game.data.string() });
            std::set<std::filesystem::path> listed;
            const auto archive = [&](const std::string& name) {
                const auto* path = game.File(name);
                if (path && listed.insert(*path).second) {
                    arguments.insert(arguments.end(), { "--asset-source", "bsa=" + path->string() });
                }
            };
            const auto stem = [](const std::string& plugin) {
                return plugin.substr(0, plugin.rfind('.'));
            };
            for (auto plugin = game.order.rbegin(); plugin != game.order.rend(); ++plugin) {
                archive(stem(*plugin) + ".bsa");
                archive(stem(*plugin) + " - Textures.bsa");
            }
            std::vector<std::string> own;
            for (const auto* key : { "sResourceArchiveList", "sResourceArchiveList2" }) {
                const auto list = game.Setting("Archive", key).value_or("");
                for (std::size_t at = 0; at < list.size();) {
                    const auto end = std::min(list.find(',', at), list.size());
                    const auto first = list.find_first_not_of(" \t", at);
                    const auto last = list.find_last_not_of(" \t,", end);
                    if (first < end) own.push_back(list.substr(first, last - first + 1));
                    at = end + 1;
                }
            }
            for (auto name = own.rbegin(); name != own.rend(); ++name) archive(*name);
            for (const auto& ini : game.inis) {
                arguments.insert(arguments.end(), { "--settings-ini", ini.string() });
            }
            for (const auto& plugin : game.order) {
                if (const auto* ini = game.File(stem(plugin) + ".ini")) {
                    arguments.insert(arguments.end(), { "--settings-ini", ini->string() });
                }
            }
            for (const auto& plugin : game.plugins) arguments.push_back(plugin.string());
            return arguments;
        }

        CompilePlanCliParseResult Failure(
            CompilePlanCliStatus status,
            std::size_t argumentIndex,
            std::string message)
        {
            CompilePlanCliParseResult result;
            result.status = status;
            result.errorArgumentIndex = argumentIndex;
            result.error = std::move(message);
            return result;
        }

        CompilePlanCliParseResult Invalid(
            std::size_t argumentIndex,
            std::string message)
        {
            return Failure(
                CompilePlanCliStatus::invalidInput,
                argumentIndex,
                std::move(message));
        }

        CompilePlanCliParseResult AllocationFailure()
        {
            return Failure(
                CompilePlanCliStatus::allocationFailure,
                0,
                "command-line parsing allocation failure");
        }

        bool IsValueMissing(
            std::span<const std::string_view> arguments,
            std::size_t index)
        {
            return index + 1u >= arguments.size() ||
                arguments[index + 1u].empty();
        }
    }

    CompilePlanCliParseResult ParseCompilePlanCliArguments(
        std::span<const std::string_view> arguments)
    {
        try {
            CompilePlanCliParseResult result;
            result.status = CompilePlanCliStatus::ready;
            auto& options = result.options;
            bool modeGiven = false;

            std::size_t index = 0;
            while (index < arguments.size()) {
                const auto option = arguments[index];
                if (option == "-h" || option == "--help") {
                    result.status = CompilePlanCliStatus::help;
                    return result;
                }
                if (option == "--version") {
                    result.status = CompilePlanCliStatus::version;
                    return result;
                }
                if (option == "--ngio-restart-after") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(index, "option --ngio-restart-after requires WORLD:X,Y");
                    }
                    const std::string text(arguments[index + 1u]);
                    const auto colon = text.rfind(':');
                    const auto comma = text.find(',', colon == std::string::npos ? 0 : colon);
                    CompilePlanCliOptions::NgioRestart restart;
                    char* end{};
                    bool valid = colon != std::string::npos && colon > 0 &&
                        comma != std::string::npos;
                    if (valid) {
                        restart.worldspace = text.substr(0, colon);
                        const std::string xs = text.substr(colon + 1, comma - colon - 1);
                        const std::string ys = text.substr(comma + 1);
                        const long x = std::strtol(xs.c_str(), &end, 10);
                        valid = !xs.empty() && *end == '\0';
                        const long y = std::strtol(ys.c_str(), &end, 10);
                        valid = valid && !ys.empty() && *end == '\0' &&
                            x >= -100000 && x <= 100000 && y >= -100000 && y <= 100000;
                        restart.x = static_cast<std::int32_t>(x);
                        restart.y = static_cast<std::int32_t>(y);
                    }
                    if (!valid) {
                        return Invalid(index, "option --ngio-restart-after requires WORLD:X,Y");
                    }
                    options.ngioRestartsAfter.push_back(std::move(restart));
                    index += 2u;
                    continue;
                }
                {
                    // NGIO [RayCastConfig] numbers (SimpleIni GetDoubleValue).
                    std::optional<double>* number = option == "--ngio-ray-height" ?
                        &options.ngioRayHeight : option == "--ngio-ray-depth" ?
                        &options.ngioRayDepth : option == "--ngio-ray-width" ?
                        &options.ngioRayWidth : option == "--ngio-ray-width-multiplier" ?
                        &options.ngioRayWidthMultiplier : nullptr;
                    if (number) {
                        if (IsValueMissing(arguments, index)) {
                            return Invalid(index, "option " + std::string(option) + " requires a value");
                        }
                        const std::string text(arguments[index + 1u]);
                        char* end{};
                        const double value = std::strtod(text.c_str(), &end);
                        if (end == text.c_str() || *end != '\0' || !std::isfinite(value) ||
                            value < 0.0 || value > 1000000.0) {
                            return Invalid(index, "option " + std::string(option) +
                                " requires a number from 0 to 1000000");
                        }
                        *number = value;
                        index += 2u;
                        continue;
                    }
                    // NGIO [RayCastConfig] strings; may be empty.
                    std::optional<std::string>* text = option == "--ngio-collision-layers" ?
                        &options.ngioCollisionLayers : option == "--ngio-ignore-forms" ?
                        &options.ngioIgnoreForms : option == "--ngio-ignore-grass-forms" ?
                        &options.ngioIgnoreGrassForms : option == "--ngio-grass-cliff-forms" ?
                        &options.ngioGrassCliffForms : nullptr;
                    if (text) {
                        if (index + 1u >= arguments.size()) {
                            return Invalid(index, "option " + std::string(option) + " requires a value");
                        }
                        *text = std::string(arguments[index + 1u]);
                        index += 2u;
                        continue;
                    }
                }
                if (option == "--only-worldspaces" || option == "--skip-worldspaces") {
                    // May be empty, as in NGIO's settings.
                    if (index + 1u >= arguments.size()) {
                        return Invalid(index, "option " + std::string(option) + " requires a value");
                    }
                    (option == "--only-worldspaces" ? options.onlyWorldspaces :
                        options.skipWorldspaces) = arguments[index + 1u];
                    index += 2u;
                    continue;
                }
                if (option == "--list-worldspaces") {
                    options.listWorldspaces = true;
                    ++index;
                    continue;
                }
                if (option == "--improved") {
                    options.improved = true;
                    ++index;
                    continue;
                }
                if (option == "--improved-no-trunks") {
                    options.improvedNoTrunks = true;
                    ++index;
                    continue;
                }
                if (option == "--improved-no-visual") {
                    options.improvedNoVisual = true;
                    ++index;
                    continue;
                }
                if (option == "--skip-unreadable-grass-models") {
                    options.skipUnreadableGrassModels = true;
                    ++index;
                    continue;
                }
                if (option == "--improved-audit") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(index, "option --improved-audit requires a value");
                    }
                    options.improvedAudit = std::filesystem::path(arguments[index + 1u]);
                    index += 2u;
                    continue;
                }
                if (option == "--improved-footprint") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(index, "option --improved-footprint requires a value");
                    }
                    const std::string text(arguments[index + 1u]);
                    char* end{};
                    const double value = std::strtod(text.c_str(), &end);
                    if (end == text.c_str() || *end != '\0' || !std::isfinite(value) ||
                        value < 0.0 || value > 1.0) {
                        return Invalid(index, "option --improved-footprint requires a number from 0 to 1");
                    }
                    options.improvedFootprint = value;
                    index += 2u;
                    continue;
                }
                if (option == "--ngio-grass-cliffs") {
                    options.ngioGrassCliffs = true;
                    ++index;
                    continue;
                }
                if (option == "--generate-grass") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(
                            index,
                            "option --generate-grass requires a non-empty output directory");
                    }
                    options.outputGrassDirectory = arguments[index + 1u];
                    index += 2u;
                    continue;
                }
                if (option == "--asset-source") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(
                            index,
                            "option --asset-source requires a non-empty source specification");
                    }
                    options.assetSourceTexts.emplace_back(arguments[index + 1u]);
                    index += 2u;
                    continue;
                }
                if (option == "--replace-existing") {
                    options.replaceExisting = true;
                    ++index;
                    continue;
                }
                if (option == "--mode") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(index, "option --mode requires a value");
                    }
                    const std::string_view mode = arguments[index + 1u];
                    if (mode != "engine-matching" && mode != "object-aware") {
                        return Invalid(
                            index,
                            "unknown --mode value (supported: engine-matching, object-aware)");
                    }
                    options.objectAware = mode == "object-aware";
                    modeGiven = true;
                    index += 2u;
                    continue;
                }
                if (option == "--threads") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(index, "option --threads requires a value");
                    }
                    std::uint32_t threads{};
                    if (!ParseStrictNumber(arguments[index + 1u], threads) ||
                        threads > 1024u) {
                        return Invalid(
                            index,
                            "option --threads requires an integer from 0 to 1024");
                    }
                    options.threads = threads;
                    index += 2u;
                    continue;
                }
                if (option == "--self-check") {
                    options.selfCheck = true;
                    ++index;
                    continue;
                }
                if (option == "--ngio-extend-grass-count") {
                    options.ngioExtendGrassCount = true;
                    ++index;
                    continue;
                }
                if (option == "--settings-ini") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(
                            index,
                            "option --settings-ini requires a non-empty file path");
                    }
                    options.settingsPaths.emplace_back(arguments[index + 1u]);
                    index += 2u;
                    continue;
                }
                if (option == "--min-grass-size") {
                    if (index + 1u >= arguments.size()) {
                        return Invalid(
                            index,
                            "option --min-grass-size requires an int32 value");
                    }
                    std::int32_t value{};
                    if (!ParseStrictNumber(arguments[index + 1u], value)) {
                        return Invalid(index, "invalid --min-grass-size int32");
                    }
                    options.settingsOverrides.minGrassSize = {
                        value,
                        "--min-grass-size",
                    };
                    index += 2u;
                    continue;
                }
                if (option == "--max-grass-types-per-texture" ||
                    option == "--max-grass-types-per-texure") {
                    if (index + 1u >= arguments.size()) {
                        return Invalid(
                            index,
                            "option " + std::string(option) +
                                " requires an int32 value");
                    }
                    std::int32_t value{};
                    if (!ParseStrictNumber(arguments[index + 1u], value)) {
                        return Invalid(
                            index,
                            "invalid " + std::string(option) + " int32");
                    }
                    options.settingsOverrides.maxGrassTypesPerTexure = {
                        value,
                        std::string(option),
                    };
                    index += 2u;
                    continue;
                }
                if (option == "--texture-pct-threshold") {
                    if (index + 1u >= arguments.size()) {
                        return Invalid(
                            index,
                            "option --texture-pct-threshold requires a finite float value");
                    }
                    float value{};
                    if (!ParseStrictNumber(arguments[index + 1u], value) ||
                        !std::isfinite(value)) {
                        return Invalid(
                            index,
                            "invalid --texture-pct-threshold float");
                    }
                    options.settingsOverrides.texturePctThreshold = {
                        value,
                        "--texture-pct-threshold",
                    };
                    index += 2u;
                    continue;
                }
                if (option.starts_with("--")) {
                    return Invalid(
                        index,
                        "unknown or incomplete option: " +
                            std::string(option));
                }

                // The first non-option starts the explicit plugin load order.
                // Preserve every remaining token as a plugin path, including
                // option-looking names.
                for (; index < arguments.size(); ++index) {
                    if (arguments[index].empty()) {
                        return Invalid(index, "plugin path must not be empty");
                    }
                    options.pluginPaths.emplace_back(arguments[index]);
                }
                break;
            }

            if (options.pluginPaths.empty()) {
                return Invalid(
                    arguments.size(),
                    "at least one plugin input is required");
            }
            if (options.listWorldspaces) {
                options.improvedAudit.reset();  // nothing is written
                return result;
            }
            if (options.outputGrassDirectory.empty()) {
                return Invalid(arguments.size(), "--generate-grass is required");
            }
            if (options.assetSourceTexts.empty()) {
                return Invalid(arguments.size(), "at least one --asset-source is required");
            }
            if (!modeGiven) {
                return Invalid(arguments.size(),
                    "--mode is required (engine-matching or object-aware)");
            }
            if (!options.objectAware &&
                (options.ngioRayHeight || options.ngioRayDepth || options.ngioRayWidth ||
                    options.ngioRayWidthMultiplier || options.ngioCollisionLayers ||
                    options.ngioIgnoreForms || options.ngioIgnoreGrassForms ||
                    options.ngioGrassCliffs || options.ngioGrassCliffForms)) {
                return Invalid(
                    arguments.size(),
                    "NGIO ray-cast settings require --mode object-aware");
            }
            if (options.improved && !options.objectAware) {
                return Invalid(arguments.size(), "--improved requires --mode object-aware");
            }
            if ((options.improvedFootprint || options.improvedNoTrunks ||
                    options.improvedNoVisual || options.improvedAudit) && !options.improved) {
                return Invalid(arguments.size(),
                    "--improved-footprint, --improved-no-trunks, --improved-no-visual and "
                    "--improved-audit require --improved");
            }
            if (options.improved && options.ngioGrassCliffs) {
                return Invalid(arguments.size(),
                    "--improved does not support --ngio-grass-cliffs yet");
            }
            return result;
        } catch (const std::bad_alloc&) {
            return AllocationFailure();
        }
    }

    CompilePlanCliParseResult ParseCompilePlanCliArguments(
        int argc,
        char* const* argv)
    {
        if (argc < 0 || (argc > 0 && argv == nullptr)) {
            return Invalid(0, "invalid argv input");
        }
        try {
            if (argc <= 1) {
                return ParseCompilePlanCliArguments(
                    std::span<const std::string_view>{});
            }
            // "@FILE" expands to FILE's lines, one argument per line (UTF-8;
            // a leading BOM, CR line ends and empty lines are ignored). Windows
            // limits a command line to 32,767 characters, which a large load
            // order exceeds.
            std::vector<std::string> storage;
            for (int index = 1; index < argc; ++index) {
                if (argv[index] == nullptr) {
                    return Invalid(
                        static_cast<std::size_t>(index),
                        "invalid null argv entry");
                }
                const std::string_view argument = argv[index];
                if (argument.size() < 2u || argument.front() != '@') {
                    storage.emplace_back(argument);
                    continue;
                }
                std::ifstream file(
                    std::filesystem::path(argument.substr(1)),
                    std::ios::binary);
                if (!file) {
                    return Invalid(
                        static_cast<std::size_t>(index),
                        "could not read response file " +
                            std::string(argument.substr(1)));
                }
                std::string line;
                bool first = true;
                while (std::getline(file, line)) {
                    if (first && line.starts_with("\xEF\xBB\xBF")) {
                        line.erase(0, 3);
                    }
                    first = false;
                    if (!line.empty() && line.back() == '\r') {
                        line.pop_back();
                    }
                    if (!line.empty()) {
                        storage.push_back(std::move(line));
                    }
                }
            }
            const auto installed = TakeInstalledGame(InstalledSkyrim(), storage);
            if (installed) {
                const auto more = InstalledArguments(*installed);
                storage.insert(storage.end(), more.begin(), more.end());
                for (const auto& note : installed->notes) {
                    std::cerr << "note: " << note << "\n";
                }
            }
            std::vector<std::string_view> arguments(
                storage.begin(), storage.end());
            return ParseCompilePlanCliArguments(arguments);
        } catch (const std::bad_alloc&) {
            return AllocationFailure();
        } catch (const std::exception& error) {  // of --game
            return Invalid(0, error.what());
        }
    }

    std::string CompilePlanCliHelpText()
    {
        return "OfflineGrassCore " + std::string(OGC_VERSION) + "\n\n" +
            std::string(kUsage);
    }

    std::string CompilePlanCliVersionText()
    {
        return "OfflineGrassCore " + std::string(OGC_VERSION) + "\n";
    }
}
