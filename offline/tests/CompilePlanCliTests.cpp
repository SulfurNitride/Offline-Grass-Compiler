#include "ogc/CompilePlanCli.h"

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
                Contains(helpText, "--collision-scene-preflight") &&
                Contains(helpText, "--collision-ray-placement-preflight") &&
                Contains(helpText, "--collision-cgid-assembly-preflight") &&
                Contains(helpText, "--grass-control-ini") &&
                Contains(helpText, "--collision-ray-depth") &&
                Contains(helpText, "--collision-layer-mask") &&
                Contains(helpText, "--resume-identical") &&
                Contains(helpText, "--max-grass-types-per-texture") &&
                Contains(helpText, "--max-grass-types-per-texure") &&
                Contains(helpText, "iMaxGrassTypesPerTexure") &&
                Contains(helpText, "all winning primary-LAND jobs") &&
                Contains(helpText, "worldspace filters and the direct task grid") &&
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

        const auto noPlugin = Parse({ "--compile-base-land" });
        Require(
            noPlugin.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noPlugin.error, "plugin input"),
            "control options without a plugin fail closed");

        const auto boundary = Parse({
            "--compile-base-land",
            "first.esm",
            "--help",
            "--asset-source",
        });
        Require(
            static_cast<bool>(boundary) &&
                boundary.options.compileBaseLand &&
                boundary.options.pluginPaths.size() == 3u &&
                boundary.options.pluginPaths[1] == "--help" &&
                boundary.options.pluginPaths[2] == "--asset-source",
            "the first non-option fixes the plugin boundary");
    }

    void TestAllExecutionOptions()
    {
        const auto parsed = Parse({
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/highest/Data",
            "--asset-source", "bsa=/lower/archive.bsa",
            "--replace-existing",
            "--allow-unverified-empty-cgid",
            "--allow-unverified-no-grass-worldspace",
            "--allow-unverified-missing-ltex",
            "--settings-ini", "/explicit/settings.ini",
            "--min-grass-size", "-7",
            "--max-grass-types-per-texture", "11",
            "--texture-pct-threshold", "0.75",
            "first.esm", "later.esp",
        });
        Require(static_cast<bool>(parsed), "all execution options parse");
        Require(
            parsed.options.compileBaseLand && parsed.options.generateGrass &&
                parsed.options.replaceExisting &&
                parsed.options.allowUnverifiedEmptyCgid &&
                parsed.options.allowUnverifiedNoGrassWorldspace &&
                parsed.options.allowUnverifiedMissingLtex,
            "generation implies base-LAND and retains policy flags");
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
        const auto corrected = Parse({
            "--max-grass-types-per-texture", "4", "plugin.esm",
        });
        Require(
            static_cast<bool>(corrected) &&
                corrected.options.settingsOverrides.maxGrassTypesPerTexure->value == 4 &&
                corrected.options.settingsOverrides.maxGrassTypesPerTexure->source ==
                    "--max-grass-types-per-texture",
            "corrected max-grass alias retains exact provenance");

        const auto compatibility = Parse({
            "--max-grass-types-per-texure", "5", "plugin.esm",
        });
        Require(
            static_cast<bool>(compatibility) &&
                compatibility.options.settingsOverrides.maxGrassTypesPerTexure->value == 5 &&
                compatibility.options.settingsOverrides.maxGrassTypesPerTexure->source ==
                    "--max-grass-types-per-texure",
            "historical max-grass alias retains exact provenance");

        const auto ordered = Parse({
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
        const auto sourceWithoutGeneration = Parse({
            "--asset-source", "loose=/Data", "plugin.esm",
        });
        const auto replaceWithoutGeneration = Parse({
            "--replace-existing", "plugin.esm",
        });
        const auto emptyPolicyWithoutGeneration = Parse({
            "--allow-unverified-empty-cgid", "plugin.esm",
        });
        const auto noGrassPolicyWithoutGeneration = Parse({
            "--allow-unverified-no-grass-worldspace", "plugin.esm",
        });
        const auto missingLtexPolicyWithoutGeneration = Parse({
            "--allow-unverified-missing-ltex", "plugin.esm",
        });
        for (const auto* result : {
                 &sourceWithoutGeneration,
                 &replaceWithoutGeneration,
                 &emptyPolicyWithoutGeneration,
                 &noGrassPolicyWithoutGeneration,
                 &missingLtexPolicyWithoutGeneration,
             }) {
            Require(
                result->status == ogc::CompilePlanCliStatus::invalidInput &&
                    Contains(result->error, "require --generate-grass"),
                "generation-only policy is rejected without generation");
        }

        const auto noSource = Parse({
            "--generate-grass", "/absolute/output/Grass", "plugin.esm",
        });
        Require(
            noSource.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noSource.error, "at least one --asset-source"),
            "generation requires an explicit asset source");

        const auto noPlugin = Parse({
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/Data",
        });
        Require(
            noPlugin.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noPlugin.error, "plugin input"),
            "generation still requires an explicit plugin load order");
    }

    void TestCollisionScenePreflightConstraints()
    {
        const auto ready = Parse({
            "--collision-scene-preflight",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            static_cast<bool>(ready) &&
                ready.options.collisionScenePreflight &&
                ready.options.compileBaseLand &&
                !ready.options.generateGrass,
            "collision scene preflight implies base-LAND without generation");

        const auto noSource = Parse({
            "--collision-scene-preflight", "plugin.esm",
        });
        Require(
            noSource.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(noSource.error, "requires at least one --asset-source"),
            "collision scene preflight requires explicit asset sources");

        const auto publication = Parse({
            "--collision-scene-preflight",
            "--asset-source", "loose=/Data",
            "--generate-grass", "/output",
            "plugin.esm",
        });
        Require(
            publication.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(publication.error, "cannot be combined"),
            "collision scene preflight rejects CGID publication");

        const auto policy = Parse({
            "--collision-scene-preflight",
            "--asset-source", "loose=/Data",
            "--resume-identical", "plugin.esm",
        });
        Require(
            policy.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(policy.error, "publication policy"),
            "collision scene preflight rejects publication-only policy");

        const auto rayReady = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--collision-ray-depth", "5",
            "--collision-ray-height", "7.5",
            "--collision-layer-mask", "3",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            static_cast<bool>(rayReady) &&
                rayReady.options.collisionRayPlacementPreflight &&
                rayReady.options.collisionRayDepth == 5.0F &&
                rayReady.options.collisionRayHeight == 7.5F &&
                rayReady.options.collisionLayerMask == 3u,
            "collision ray placement accepts explicit typed settings");

        const auto configReady = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--grass-control-ini", "/explicit/GrassControl.ini",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            static_cast<bool>(configReady) &&
                configReady.options.grassControlIniPath ==
                    std::filesystem::path("/explicit/GrassControl.ini") &&
                !configReady.options.collisionRayDepth,
            "collision ray placement accepts one explicit GrassControl path");

        const auto repeatedConfig = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--grass-control-ini", "one.ini",
            "--grass-control-ini", "two.ini",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            repeatedConfig.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(repeatedConfig.error, "must not be repeated"),
            "GrassControl path is nonrepeatable");

        const auto configManualConflict = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--grass-control-ini", "GrassControl.ini",
            "--collision-ray-depth", "5",
            "--collision-ray-height", "7.5",
            "--collision-layer-mask", "3",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            configManualConflict.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(configManualConflict.error, "mutually exclusive"),
            "GrassControl path conflicts with manual ray settings");

        const auto configWithoutRay = Parse({
            "--collision-scene-preflight",
            "--grass-control-ini", "GrassControl.ini",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            configWithoutRay.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(configWithoutRay.error,
                    "requires --collision-ray-placement-preflight"),
            "GrassControl path requires the collision ray mode");

        const auto assemblyReady = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--collision-cgid-assembly-preflight",
            "--collision-ray-depth", "5",
            "--collision-ray-height", "7.5",
            "--collision-layer-mask", "3",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            static_cast<bool>(assemblyReady) &&
                assemblyReady.options.collisionCgidAssemblyPreflight,
            "collision CGID assembly accepts its complete dependency chain");

        const auto assemblyWithoutRay = Parse({
            "--collision-scene-preflight",
            "--collision-cgid-assembly-preflight",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            assemblyWithoutRay.status ==
                    ogc::CompilePlanCliStatus::invalidInput &&
                Contains(
                    assemblyWithoutRay.error,
                    "requires --collision-ray-placement-preflight"),
            "collision CGID assembly requires explicit ray placement");

        const auto duplicateAssembly = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--collision-cgid-assembly-preflight",
            "--collision-cgid-assembly-preflight",
            "--collision-ray-depth", "5",
            "--collision-ray-height", "7.5",
            "--collision-layer-mask", "3",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            duplicateAssembly.status ==
                    ogc::CompilePlanCliStatus::invalidInput &&
                Contains(duplicateAssembly.error, "must not be repeated"),
            "collision CGID assembly rejects repetition");

        const auto assemblyPublication = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--collision-cgid-assembly-preflight",
            "--collision-ray-depth", "5",
            "--collision-ray-height", "7.5",
            "--collision-layer-mask", "3",
            "--asset-source", "loose=/Data",
            "--generate-grass", "/output",
            "plugin.esm",
        });
        Require(
            assemblyPublication.status ==
                    ogc::CompilePlanCliStatus::invalidInput &&
                Contains(assemblyPublication.error, "cannot be combined"),
            "collision CGID assembly remains incompatible with publication");

        const auto missingRaySetting = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--collision-ray-depth", "5",
            "--collision-ray-height", "7.5",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            missingRaySetting.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(missingRaySetting.error, "requires explicit"),
            "collision ray placement requires all explicit settings");

        const auto withoutScene = Parse({
            "--collision-ray-placement-preflight",
            "--collision-ray-depth", "5",
            "--collision-ray-height", "7.5",
            "--collision-layer-mask", "3",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            withoutScene.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(withoutScene.error, "requires --collision-scene-preflight"),
            "collision ray placement requires the scene preflight mode");

        const auto duplicate = Parse({
            "--collision-scene-preflight",
            "--collision-ray-placement-preflight",
            "--collision-ray-depth", "5",
            "--collision-ray-depth", "6",
            "--collision-ray-height", "7.5",
            "--collision-layer-mask", "3",
            "--asset-source", "loose=/Data",
            "plugin.esm",
        });
        Require(
            duplicate.status == ogc::CompilePlanCliStatus::invalidInput &&
                Contains(duplicate.error, "must not be repeated"),
            "collision ray settings reject duplicate values");

        for (const auto invalid : {
                 Parse({
                     "--collision-scene-preflight",
                     "--collision-ray-placement-preflight",
                     "--collision-ray-depth", "-1",
                     "--collision-ray-height", "7.5",
                     "--collision-layer-mask", "3",
                     "--asset-source", "loose=/Data", "plugin.esm" }),
                 Parse({
                     "--collision-scene-preflight",
                     "--collision-ray-placement-preflight",
                     "--collision-ray-depth", "5",
                     "--collision-ray-height", "nan",
                     "--collision-layer-mask", "3",
                     "--asset-source", "loose=/Data", "plugin.esm" }),
                 Parse({
                     "--collision-scene-preflight",
                     "--collision-ray-placement-preflight",
                     "--collision-ray-depth", "5",
                     "--collision-ray-height", "7.5",
                     "--collision-layer-mask", "0",
                     "--asset-source", "loose=/Data", "plugin.esm" }),
             }) {
            Require(
                invalid.status == ogc::CompilePlanCliStatus::invalidInput,
                "collision ray settings reject nonfinite, out-of-range, and zero values");
        }
    }

    void TestResumePolicy()
    {
        const auto resume = Parse({
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/Data",
            "--resume-identical", "plugin.esm",
        });
        Require(
            static_cast<bool>(resume) && resume.options.generateGrass &&
                resume.options.resumeIdentical &&
                !resume.options.replaceExisting,
            "resume-identical is a generation-only execution policy");

        const auto withoutGeneration = Parse({
            "--resume-identical", "plugin.esm",
        });
        Require(
            withoutGeneration.status ==
                    ogc::CompilePlanCliStatus::invalidInput &&
                Contains(withoutGeneration.error, "require --generate-grass"),
            "resume-identical is rejected without generation");

        const auto mutuallyExclusive = Parse({
            "--generate-grass", "/absolute/output/Grass",
            "--asset-source", "loose=/Data",
            "--resume-identical", "--replace-existing", "plugin.esm",
        });
        Require(
            mutuallyExclusive.status ==
                    ogc::CompilePlanCliStatus::invalidInput &&
                Contains(mutuallyExclusive.error, "mutually exclusive"),
            "resume-identical and replacement are mutually exclusive");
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
                !parsed.options.ngioCapsuleRadius &&
                parsed.options.ngioRestartsAfter.size() == 2u,
            "object-aware takes restart centres and derives the radius");
        const auto& first = parsed.options.ngioRestartsAfter[0];
        const auto& second = parsed.options.ngioRestartsAfter[1];
        Require(first.worldspace == "Tamriel" && first.x == -16 && first.y == -36 &&
                second.worldspace == "Dragon:World" && second.x == 14 && second.y == -36,
            "restart centres keep world, x and y (last colon splits)");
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
    TestCollisionScenePreflightConstraints();
    TestResumePolicy();
    TestObjectAwareOptions();
    return EXIT_SUCCESS;
}
