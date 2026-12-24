#include "ogc/app/CompilePlanCli.h"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    ogc::CompilePlanCliParseResult Parse(
        std::initializer_list<std::string_view> arguments)
    {
        const std::vector<std::string_view> values(arguments);
        return ogc::ParseCompilePlanCliArguments(values);
    }

    // The options every build needs, before the ones under test.
    ogc::CompilePlanCliParseResult ParseBuild(
        std::initializer_list<std::string_view> arguments)
    {
        std::vector<std::string_view> values{
            "--mode", "engine-matching",
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/Data",
        };
        values.insert(values.end(), arguments);
        return ogc::ParseCompilePlanCliArguments(values);
    }

    bool Contains(std::string_view value, std::string_view needle)
    {
        return value.find(needle) != std::string_view::npos;
    }

    void TestControlOutput()
    {
        const auto help = Parse({ "--help", "/does/not/exist.esm" });
        Require(
            help.status == ogc::CompilePlanCliStatus::help,
            "--help is a successful control result without plugin I/O");
        const auto helpText = ogc::CompilePlanCliHelpText();
        Require(
            Contains(helpText, "OfflineGrassCore " OGC_VERSION) &&
                Contains(helpText, "-h, --help") &&
                Contains(helpText, "--version") &&
                Contains(helpText, "--mode object-aware") &&
                Contains(helpText, "--max-grass-types-per-texture") &&
                Contains(helpText, "--max-grass-types-per-texure") &&
                Contains(helpText, "iMaxGrassTypesPerTexure") &&
                Contains(helpText, "All winning primary-LAND jobs") &&
                Contains(helpText, "--skip-worldspaces LIST") &&
                Contains(helpText, "schema-1 NDJSON"),
            "help text contains stable control essentials");

        const auto shortHelp = Parse({ "-h" });
        Require(
            shortHelp.status == ogc::CompilePlanCliStatus::help,
            "-h is an equivalent successful control result");

        const auto version = Parse({ "--version", "/does/not/exist.esm" });
        Require(
            version.status == ogc::CompilePlanCliStatus::version,
            "--version is a successful control result without plugin I/O");
        Require(
            ogc::CompilePlanCliVersionText() ==
                std::string("OfflineGrassCore ") + OGC_VERSION + '\n',
            "version output uses the configured project version");
    }

    void TestRequiredPluginsAndBoundaries()
    {
        const auto noArguments = Parse({});
        Require(
            noArguments.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noArguments.error, "plugin input"),
            "empty execution input requires a plugin");

        const auto noPlugin = Parse({ "--self-check" });
        Require(
            noPlugin.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noPlugin.error, "plugin input"),
            "control options without a plugin fail closed");

        const auto boundary = ParseBuild({
            "first.esm",
            "--help",
            "--asset-source",
        });
        Require(
            static_cast<bool>(boundary) &&
                boundary.options.pluginPaths.size() == 3u &&
                boundary.options.pluginPaths[1] == "--help" &&
                boundary.options.pluginPaths[2] == "--asset-source",
            "the first non-option fixes the plugin boundary");
    }

    void TestAllExecutionOptions()
    {
        const auto parsed = Parse({
            "--mode", "engine-matching",
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/highest/Data",
            "--asset-source", "bsa=/lower/archive.bsa",
            "--replace-existing",
            "--settings-ini", "/explicit/settings.ini",
            "--min-grass-size", "-7",
            "--max-grass-types-per-texture", "11",
            "--texture-pct-threshold", "0.75",
            "first.esm", "later.esp",
        });
        Require(static_cast<bool>(parsed), "all execution options parse");
        Require(
            parsed.options.replaceExisting && !parsed.options.objectAware,
            "the mode and replacement are retained");
        Require(
            parsed.options.outputGrassDirectory == "/absolute/output/Grass" &&
                parsed.options.assetSourceTexts.size() == 2u &&
                parsed.options.settingsPaths.size() == 1u &&
                parsed.options.pluginPaths.size() == 2u,
            "path and repeatable option ordering is retained");
        Require(
            parsed.options.settingsOverrides.minGrassSize->value == -7 &&
                parsed.options.settingsOverrides.maxGrassTypesPerTexure->value == 11 &&
                parsed.options.settingsOverrides.texturePctThreshold->value == 0.75F,
            "typed settings values are retained exactly");
    }

    void TestAliasProvenance()
    {
        const auto corrected = ParseBuild({
            "--max-grass-types-per-texture", "4", "plugin.esm",
        });
        Require(
            static_cast<bool>(corrected) &&
                corrected.options.settingsOverrides.maxGrassTypesPerTexure->value == 4 &&
                corrected.options.settingsOverrides.maxGrassTypesPerTexure->source ==
                    "--max-grass-types-per-texture",
            "corrected max-grass alias retains exact provenance");

        const auto compatibility = ParseBuild({
            "--max-grass-types-per-texure", "5", "plugin.esm",
        });
        Require(
            static_cast<bool>(compatibility) &&
                compatibility.options.settingsOverrides.maxGrassTypesPerTexure->value == 5 &&
                compatibility.options.settingsOverrides.maxGrassTypesPerTexure->source ==
                    "--max-grass-types-per-texure",
            "historical max-grass alias retains exact provenance");

        const auto ordered = ParseBuild({
            "--max-grass-types-per-texure", "2",
            "--max-grass-types-per-texture", "3", "plugin.esm",
        });
        Require(
            static_cast<bool>(ordered) &&
                ordered.options.settingsOverrides.maxGrassTypesPerTexure->value == 3 &&
                ordered.options.settingsOverrides.maxGrassTypesPerTexure->source ==
                    "--max-grass-types-per-texture",
            "last repeated setting flag wins while preserving spelling");
    }

    void TestValidationFailures()
    {
        const std::array missingValueOptions{
            std::string_view("--generate-grass"),
            std::string_view("--asset-source"),
            std::string_view("--settings-ini"),
            std::string_view("--min-grass-size"),
            std::string_view("--max-grass-types-per-texture"),
            std::string_view("--max-grass-types-per-texure"),
            std::string_view("--texture-pct-threshold"),
        };
        for (const auto option : missingValueOptions) {
            const auto result = Parse({ option });
            Require(
                result.status == ogc::CompilePlanCliStatus::invalidInput,
                "missing option value fails as invalid input");
        }

        const std::array<std::pair<std::string_view, std::string_view>, 6u>
            invalidNumbers{
            std::pair<std::string_view, std::string_view>{
                "--min-grass-size", "1x" },
            std::pair<std::string_view, std::string_view>{
                "--max-grass-types-per-texture", "2147483648" },
            std::pair<std::string_view, std::string_view>{
                "--texture-pct-threshold", "nan" },
            std::pair<std::string_view, std::string_view>{
                "--texture-pct-threshold", "inf" },
            std::pair<std::string_view, std::string_view>{
                "--texture-pct-threshold", "-inf" },
            std::pair<std::string_view, std::string_view>{
                "--texture-pct-threshold", "0.5junk" },
        };
        for (const auto [option, value] : invalidNumbers) {
            const auto result = Parse({
                option,
                value,
                std::string_view("plugin.esm"),
            });
            Require(
                result.status == ogc::CompilePlanCliStatus::invalidInput,
                "invalid typed option value fails closed");
        }

        const auto unknown = Parse({ "--not-an-option", "plugin.esm" });
        Require(
            unknown.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(unknown.error, "unknown or incomplete option"),
            "unknown option is a deterministic parse error");
    }

    void TestGenerationConstraints()
    {
        const auto noOutput = Parse({
            "--mode", "engine-matching", "--asset-source", "loose=/Data", "plugin.esm",
        });
        Require(noOutput.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noOutput.error, "--generate-grass is required"),
            "the output directory is required");
        const auto noSource = Parse({
            "--mode", "engine-matching",
            "--generate-grass", "/absolute/output/Grass", "plugin.esm",
        });
        Require(noSource.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noSource.error, "at least one --asset-source"),
            "an asset source is required");
        const auto noMode = Parse({
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/Data", "plugin.esm",
        });
        Require(noMode.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noMode.error, "--mode is required"),
            "the mode is required");
        const auto noPlugin = ParseBuild({});
        Require(noPlugin.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noPlugin.error, "plugin input"),
            "a plugin load order is required");
    }

    void TestWorldspaceOptions()
    {
        const auto filtered = ParseBuild({
            "--only-worldspaces", "", "--skip-worldspaces", "A;b", "plugin.esm",
        });
        Require(static_cast<bool>(filtered) && filtered.options.onlyWorldspaces.empty() &&
                filtered.options.skipWorldspaces == "A;b" && !filtered.options.listWorldspaces,
            "worldspace lists are kept as given and may be empty");
        const auto list = Parse({ "--list-worldspaces", "--only-worldspaces", "A", "plugin.esm" });
        Require(static_cast<bool>(list) && list.options.listWorldspaces &&
                list.options.onlyWorldspaces == "A",
            "the list needs no mode, output or asset source");
        Require(Parse({ "--list-worldspaces" }).status ==
                ogc::CompilePlanCliStatus::invalidInput,
            "the list needs a plugin");
    }

    void TestObjectAwareOptions()
    {
        const auto parsed = Parse({
            "--mode", "object-aware",
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/Data",
            "--ngio-restart-after", "Tamriel:-16,-36",
            "--ngio-restart-after", "Dragon:World:14,-36",
            "plugin.esm",
        });
        Require(static_cast<bool>(parsed) && parsed.options.objectAware &&
                parsed.options.ngioRestartsAfter.size() == 2u,
            "object-aware takes restart centres");
        const auto& first = parsed.options.ngioRestartsAfter[0];
        const auto& second = parsed.options.ngioRestartsAfter[1];
        Require(first.worldspace == "Tamriel" && first.x == -16 && first.y == -36 &&
                second.worldspace == "Dragon:World" && second.x == 14 && second.y == -36,
            "restart centres keep world, x and y (last colon splits)");
        const auto audit = Parse({
            "--mode", "object-aware", "--improved", "--improved-audit", "audit.json",
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/Data", "plugin.esm",
        });
        Require(static_cast<bool>(audit) && audit.options.improvedAudit == "audit.json",
            "--improved-audit takes a file");
        const auto auditWithoutImproved = Parse({
            "--mode", "object-aware", "--improved-audit", "audit.json",
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/Data", "plugin.esm",
        });
        Require(auditWithoutImproved.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(auditWithoutImproved.error, "require --improved"),
            "--improved-audit needs --improved");
        for (const auto bad : { "Tamriel", "Tamriel:1", ":1,2", "Tamriel:a,2", "Tamriel:1,2x" }) {
            const auto rejected = Parse({
                "--mode", "object-aware",
                "--generate-grass", "/absolute/output/Grass",
                "--asset-source", "loose=/Data",
                "--ngio-restart-after", bad, "plugin.esm",
            });
            Require(rejected.status == ogc::CompilePlanCliStatus::invalidInput &&
                    Contains(rejected.error, "--ngio-restart-after"),
                "malformed restart centres are rejected");
        }
    }
}

int main()
{
    TestControlOutput();
    TestRequiredPluginsAndBoundaries();
    TestAllExecutionOptions();
    TestAliasProvenance();
    TestValidationFailures();
    TestGenerationConstraints();
    TestWorldspaceOptions();
    TestObjectAwareOptions();
    return EXIT_SUCCESS;
}
