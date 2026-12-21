#include "ogc/CompilePlanCli.h"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <new>
#include <string>
#include <string_view>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr float kMaximumCollisionRaySetting = 1000000.0F;
        constexpr std::string_view kUsage =
            "Usage: offline_compile_plan [OPTIONS] PLUGIN...\n"
            "\n"
            "Options:\n"
            "  -h, --help                         Show this help and exit.\n"
            "      --version                      Show the compiler version and exit.\n"
            "      --mode engine-matching          Reproduce the stock engine's grass caches as\n"
            "                                      NGIO's PrecacheGrass sweep writes them: sets\n"
            "                                      --ngio-task-grid, --ngio-append-regenerations,\n"
            "                                      --duplicate-land-last-loaded,\n"
            "                                      --skip-duplicate-destinations and\n"
            "                                      --allow-unverified-missing-ltex. Needs\n"
            "                                      --generate-grass.\n"
            "      --mode object-aware             As engine-matching, plus NGIO's ray-cast check\n"
            "                                      against a collision scene built from the load\n"
            "                                      order (Match NGIO; research, unpublished).\n"
            "      --improved                      With --mode object-aware: Improved object\n"
            "                                      avoidance instead of NGIO's check (keeps grass\n"
            "                                      with room under overhangs, removes grass inside\n"
            "                                      solids, sees every object). Not with\n"
            "                                      --ngio-grass-cliffs (research, unpublished).\n"
            "      --improved-footprint F          With --improved: check this share of each\n"
            "                                      grass's width (0 to 1). Default 0.25, a\n"
            "                                      quarter; 0 checks NGIO's radius only.\n"
            "      --improved-no-trunks            With --improved: leave tree trunks (layer 9)\n"
            "                                      out of the check.\n"
            "      --improved-no-visual            With --improved: leave out the visual meshes of\n"
            "                                      objects without collision.\n"
            "      --skip-unreadable-grass-models  Skip a grass model the compiler cannot read, as\n"
            "                                      a missing model is skipped (reported as\n"
            "                                      unreadable-grass-model). Default: stop.\n"
            "      --ngio-capsule-radius R         Capsule radius for the whole run. Default: the\n"
            "                                      first check's, which NGIO keeps for a whole\n"
            "                                      game process (reported as object-capsule-radius).\n"            "      --ngio-restart-after WORLD:X,Y  NGIO's game restarted after generating the load\n"
            "                                      centre X,Y of WORLD; the next process takes its\n"
            "                                      own first-check radius. Repeatable.\n"
            "      --compile-base-land             Enable base-LAND placement.\n"
            "      --collision-scene-preflight    Assemble bounded normalized direct-CELL\n"
            "                                      scenes for the compile jobs (no cache or CGIDs).\n"
            "      --collision-ray-placement-preflight\n"
            "                                      Query ready normalized scenes during base-LAND\n"
            "                                      placement (requires all three ray settings below).\n"
            "      --collision-cgid-assembly-preflight\n"
            "                                      Assemble/validate collision-aware CGID bytes in memory\n"
            "                                      (requires ray placement; never writes output).\n"
            "      --grass-control-ini FILE        Read one explicit canonical GrassControl/NGIO\n"
            "                                      collision settings file (mutually exclusive with\n"
            "                                      manual collision ray settings).\n"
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
            "      --ngio-check-eval FILE          Research: predict labelled NGIO checks with the\n"
            "                                      Match NGIO collision scene and exit.\n"
            "      --replay-ngio-rejections FILE   Research: reject exactly the points an engine run's\n"
            "                                      NGIO ray cast rejected (CELL_HEX, x, y, z per line).\n"
            "      --collision-ray-depth F          Explicit finite normalized ray depth (0..1000000).\n"
            "      --collision-ray-height F         Explicit finite normalized ray height (0..1000000].\n"
            "      --collision-layer-mask N        Explicit nonzero normalized collision-layer mask.\n"
            "  @FILE                              Read more arguments from FILE, one per line.\n"
            "      --threads N                     Worker threads for per-cell work (default:\n"
            "                                      one per hardware thread; 1 runs serially).\n"
            "      --self-check                    Recompute each cell's placement and assembly in\n"
            "                                      every stage and require identical bytes.\n"
            "      --generate-grass OUTPUT_GRASS_DIR\n"
            "                                      Generate CGID files (implies base-LAND).\n"
            "      --asset-source SPEC              Explicit loose=DIR or bsa=ARCHIVE source;\n"
            "                                      repeat in highest-to-lowest priority order.\n"
            "      --replace-existing              Permit replacement of exact planned leaves.\n"
            "      --resume-identical              Reuse only exact existing canonical leaves.\n"
            "      --allow-unverified-empty-cgid   Write a four-byte leaf for empty cells. The\n"
            "                                      stock engine writes none (the default).\n"
            "      --allow-unverified-no-grass-worldspace\n"
            "                                      Write nonempty leaves in NoGrass worlds. The\n"
            "                                      stock engine writes none (the default).\n"
            "      --allow-unverified-missing-ltex  Opt into cells with unresolved LTEX links.\n"
            "      --skip-duplicate-destinations   Diagnostic: write neither LAND when two map\n"
            "                                      to one CGID leaf; publish all other cells.\n"
            "      --ngio-task-grid                Publish only cells NGIO's PrecacheGrass\n"
            "                                      scheduler loads (uGridsToLoad 5), and build\n"
            "                                      UseLandData child worlds from parent LAND.\n"
            "      --duplicate-land-last-loaded    When two LANDs map to one leaf, keep the one\n"
            "                                      from the latest-loaded plugin (Inference).\n"
            "      --ngio-append-regenerations     With --ngio-task-grid: write one document per\n"
            "                                      time the schedule generates a cell, back to\n"
            "                                      back, as the engine's appending writer does.\n"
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
            "Options must precede the explicit plugin load order. Execution requires at\n"
            "least one plugin. Generation requires --generate-grass and at least one\n"
            "--asset-source. The planner includes all winning primary-LAND jobs; NGIO\n"
            "pregeneration skip/only worldspace filters and the direct task grid\n"
            "are not applied.\n"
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
                if (option == "--compile-base-land") {
                    options.compileBaseLand = true;
                    ++index;
                    continue;
                }
                if (option == "--collision-scene-preflight") {
                    options.collisionScenePreflight = true;
                    options.compileBaseLand = true;
                    ++index;
                    continue;
                }
                if (option == "--collision-ray-placement-preflight") {
                    if (options.collisionRayPlacementPreflight) {
                        return Invalid(
                            index,
                            "option --collision-ray-placement-preflight must not be repeated");
                    }
                    options.collisionRayPlacementPreflight = true;
                    ++index;
                    continue;
                }
                if (option == "--collision-cgid-assembly-preflight") {
                    if (options.collisionCgidAssemblyPreflight) {
                        return Invalid(
                            index,
                            "option --collision-cgid-assembly-preflight must not be repeated");
                    }
                    options.collisionCgidAssemblyPreflight = true;
                    ++index;
                    continue;
                }
                if (option == "--replay-ngio-rejections") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(
                            index,
                            "option --replay-ngio-rejections requires a non-empty file path");
                    }
                    if (options.replayNgioRejectionsPath) {
                        return Invalid(
                            index,
                            "option --replay-ngio-rejections must not be repeated");
                    }
                    options.replayNgioRejectionsPath = std::filesystem::path(
                        std::string(arguments[index + 1u]));
                    index += 2u;
                    continue;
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
                if (option == "--ngio-capsule-radius") {
                    float radius{};
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(index, "option --ngio-capsule-radius requires a value");
                    }
                    const std::string text(arguments[index + 1u]);
                    char* end{};
                    radius = std::strtof(text.c_str(), &end);
                    if (end == text.c_str() || *end != '\0' || !std::isfinite(radius) ||
                        radius <= 0.0F || radius > 1000.0F) {
                        return Invalid(index, "option --ngio-capsule-radius requires a positive number");
                    }
                    options.ngioCapsuleRadius = radius;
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
                if (option == "--ngio-check-eval") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(
                            index,
                            "option --ngio-check-eval requires a non-empty file path");
                    }
                    options.ngioCheckEvalPath = std::filesystem::path(
                        std::string(arguments[index + 1u]));
                    index += 2u;
                    continue;
                }
                if (option == "--grass-control-ini") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(
                            index,
                            "option --grass-control-ini requires a non-empty file path");
                    }
                    if (options.grassControlIniPath) {
                        return Invalid(
                            index,
                            "option --grass-control-ini must not be repeated");
                    }
                    options.grassControlIniPath = std::filesystem::path(
                        std::string(arguments[index + 1u]));
                    index += 2u;
                    continue;
                }
                if (option == "--collision-ray-depth" ||
                    option == "--collision-ray-height") {
                    if (index + 1u >= arguments.size()) {
                        return Invalid(
                            index,
                            "option " + std::string(option) +
                                " requires a finite float value");
                    }
                    float value{};
                    if (!ParseStrictNumber(arguments[index + 1u], value) ||
                        !std::isfinite(value) || value < 0.0F ||
                        value > kMaximumCollisionRaySetting ||
                        (option == "--collision-ray-height" && value <= 0.0F)) {
                        return Invalid(
                            index,
                            "invalid " + std::string(option) + " value");
                    }
                    auto& destination = option == "--collision-ray-depth" ?
                        options.collisionRayDepth : options.collisionRayHeight;
                    if (destination) {
                        return Invalid(
                            index,
                            "option " + std::string(option) +
                                " must not be repeated");
                    }
                    destination = value;
                    index += 2u;
                    continue;
                }
                if (option == "--collision-layer-mask") {
                    if (index + 1u >= arguments.size()) {
                        return Invalid(
                            index,
                            "option --collision-layer-mask requires a nonzero uint64 value");
                    }
                    std::uint64_t value{};
                    if (!ParseStrictNumber(arguments[index + 1u], value) ||
                        value == 0u) {
                        return Invalid(
                            index,
                            "invalid --collision-layer-mask value");
                    }
                    if (options.collisionLayerMask) {
                        return Invalid(
                            index,
                            "option --collision-layer-mask must not be repeated");
                    }
                    options.collisionLayerMask = value;
                    index += 2u;
                    continue;
                }
                if (option == "--generate-grass") {
                    if (IsValueMissing(arguments, index)) {
                        return Invalid(
                            index,
                            "option --generate-grass requires a non-empty output directory");
                    }
                    options.generateGrass = true;
                    options.compileBaseLand = true;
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
                if (option == "--resume-identical") {
                    options.resumeIdentical = true;
                    ++index;
                    continue;
                }
                if (option == "--allow-unverified-empty-cgid") {
                    options.allowUnverifiedEmptyCgid = true;
                    ++index;
                    continue;
                }
                if (option == "--allow-unverified-no-grass-worldspace") {
                    options.allowUnverifiedNoGrassWorldspace = true;
                    ++index;
                    continue;
                }
                if (option == "--allow-unverified-missing-ltex") {
                    options.allowUnverifiedMissingLtex = true;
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
                    options.ngioTaskGrid = true;
                    options.ngioAppendRegenerations = true;
                    options.duplicateLandLastLoaded = true;
                    options.skipDuplicateDestinations = true;
                    // The engine leaves these cells empty (verified on
                    // Frostbound and vanilla), so the gate only blocked
                    // the whole run.
                    options.allowUnverifiedMissingLtex = true;
                    index += 2u;
                    continue;
                }
                if (option == "--duplicate-land-last-loaded") {
                    options.duplicateLandLastLoaded = true;
                    ++index;
                    continue;
                }
                if (option == "--ngio-append-regenerations") {
                    options.ngioAppendRegenerations = true;
                    ++index;
                    continue;
                }
                if (option == "--ngio-task-grid") {
                    options.ngioTaskGrid = true;
                    ++index;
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
                if (option == "--skip-duplicate-destinations") {
                    options.skipDuplicateDestinations = true;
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
            if (options.replaceExisting && options.resumeIdentical) {
                return Invalid(
                    arguments.size(),
                    "--resume-identical is mutually exclusive with --replace-existing");
            }
            if (options.collisionScenePreflight && options.generateGrass) {
                return Invalid(
                    arguments.size(),
                    "--collision-scene-preflight cannot be combined with --generate-grass");
            }
            const bool hasCollisionRaySetting =
                options.collisionRayDepth.has_value() ||
                options.collisionRayHeight.has_value() ||
                options.collisionLayerMask.has_value();
            const bool hasGrassControlConfig =
                options.grassControlIniPath.has_value();
            if (options.collisionRayPlacementPreflight &&
                !options.collisionScenePreflight) {
                return Invalid(
                    arguments.size(),
                    "--collision-ray-placement-preflight requires --collision-scene-preflight");
            }
            if (options.collisionCgidAssemblyPreflight &&
                !options.collisionRayPlacementPreflight) {
                return Invalid(
                    arguments.size(),
                    "--collision-cgid-assembly-preflight requires --collision-ray-placement-preflight");
            }
            if (hasGrassControlConfig &&
                !options.collisionRayPlacementPreflight) {
                return Invalid(
                    arguments.size(),
                    "--grass-control-ini requires --collision-ray-placement-preflight");
            }
            if (hasGrassControlConfig && hasCollisionRaySetting) {
                return Invalid(
                    arguments.size(),
                    "--grass-control-ini is mutually exclusive with manual collision ray settings");
            }
            if (hasCollisionRaySetting &&
                !options.collisionRayPlacementPreflight) {
                return Invalid(
                    arguments.size(),
                    "collision ray settings require --collision-ray-placement-preflight");
            }
            if (options.collisionRayPlacementPreflight &&
                !hasGrassControlConfig &&
                (!options.collisionRayDepth || !options.collisionRayHeight ||
                 !options.collisionLayerMask)) {
                return Invalid(
                    arguments.size(),
                    "collision ray placement requires explicit depth, height, and layer mask settings");
            }
            if (options.collisionScenePreflight &&
                (options.replaceExisting || options.resumeIdentical ||
                 options.allowUnverifiedEmptyCgid ||
                 options.allowUnverifiedNoGrassWorldspace ||
                 options.allowUnverifiedMissingLtex)) {
                return Invalid(
                    arguments.size(),
                    "collision-scene preflight cannot be combined with publication policy flags");
            }
            if (options.collisionScenePreflight &&
                options.assetSourceTexts.empty()) {
                return Invalid(
                    arguments.size(),
                    "--collision-scene-preflight requires at least one --asset-source");
            }
            if ((options.replaceExisting ||
                    options.resumeIdentical ||
                    options.allowUnverifiedEmptyCgid ||
                    options.allowUnverifiedNoGrassWorldspace ||
                    options.allowUnverifiedMissingLtex ||
                    options.skipDuplicateDestinations ||
                    options.duplicateLandLastLoaded ||
                    options.ngioExtendGrassCount ||
                    (!options.assetSourceTexts.empty() &&
                        !options.collisionScenePreflight)) &&
                !options.generateGrass) {
                return Invalid(
                    arguments.size(),
                    "generation policy and asset options require --generate-grass");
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
                    options.improvedNoVisual) && !options.improved) {
                return Invalid(arguments.size(),
                    "--improved-footprint, --improved-no-trunks and --improved-no-visual require --improved");
            }
            if (options.improved && options.ngioGrassCliffs) {
                return Invalid(arguments.size(),
                    "--improved does not support --ngio-grass-cliffs yet");
            }
            if (options.ngioAppendRegenerations &&
                (!options.ngioTaskGrid || options.resumeIdentical)) {
                return Invalid(
                    arguments.size(),
                    "--ngio-append-regenerations requires --ngio-task-grid and "
                    "cannot be combined with --resume-identical");
            }
            if (options.generateGrass && options.assetSourceTexts.empty()) {
                return Invalid(
                    arguments.size(),
                    "--generate-grass requires at least one --asset-source");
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
            std::vector<std::string_view> arguments(
                storage.begin(), storage.end());
            return ParseCompilePlanCliArguments(arguments);
        } catch (const std::bad_alloc&) {
            return AllocationFailure();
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
