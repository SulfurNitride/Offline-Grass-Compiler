#pragma once

#include "ogc/GrassSettings.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    enum class CompilePlanCliStatus
    {
        ready,
        help,
        version,
        invalidInput,
        allocationFailure,
    };

    struct CompilePlanCliOptions
    {
        bool compileBaseLand{};
        bool collisionScenePreflight{};
        bool collisionRayPlacementPreflight{};
        bool collisionCgidAssemblyPreflight{};
        std::optional<std::filesystem::path> grassControlIniPath;
        // Research oracle: engine ray-cast rejections to replay.
        std::optional<std::filesystem::path> replayNgioRejectionsPath;
        // --mode object-aware: engine-matching plus NGIO's capsule check
        // against the Match NGIO collision scene.
        bool objectAware{};
        // Capsule radius for the whole run; derived when absent.
        std::optional<float> ngioCapsuleRadius;
        // Load centres after which NGIO's game process restarted (crashed and
        // resumed): each new process derives its own first-check radius.
        struct NgioRestart
        {
            std::string worldspace;
            std::int32_t x{};
            std::int32_t y{};
        };
        std::vector<NgioRestart> ngioRestartsAfter;
        // NGIO's [RayCastConfig] values, as GrassControl.ini gives them
        // (object-aware only). Absent: NGIO's defaults.
        std::optional<double> ngioRayHeight;
        std::optional<double> ngioRayDepth;
        std::optional<double> ngioRayWidth;
        std::optional<double> ngioRayWidthMultiplier;
        std::optional<std::string> ngioCollisionLayers;
        std::optional<std::string> ngioIgnoreForms;
        std::optional<std::string> ngioIgnoreGrassForms;
        // Grass-cliffs-enabled and Grass-cliffs-forms (default: NGIO's list).
        bool ngioGrassCliffs{};
        // --improved: Improved object avoidance on top of Match NGIO (ADR 0125).
        bool improved{};
        // --improved-footprint F: share of the grass width checked (0..1).
        std::optional<double> improvedFootprint;
        // --improved-no-trunks: leave tree trunks (layer 9) out.
        bool improvedNoTrunks{};
        // --improved-no-visual: leave visual meshes out.
        bool improvedNoVisual{};
        // --skip-unreadable-grass-models: skip a grass model whose NIF the
        // compiler cannot read, like a missing one, instead of stopping.
        bool skipUnreadableGrassModels{};
        std::optional<std::string> ngioGrassCliffForms;
        // Research: predict labelled NGIO checks with the Match NGIO scene.
        std::optional<std::filesystem::path> ngioCheckEvalPath;
        std::optional<float> collisionRayDepth;
        std::optional<float> collisionRayHeight;
        std::optional<std::uint64_t> collisionLayerMask;
        bool generateGrass{};
        bool replaceExisting{};
        bool resumeIdentical{};
        bool allowUnverifiedEmptyCgid{};
        bool allowUnverifiedNoGrassWorldspace{};
        bool allowUnverifiedMissingLtex{};
        bool skipDuplicateDestinations{};
        bool ngioExtendGrassCount{};
        bool ngioTaskGrid{};
        bool ngioAppendRegenerations{};
        bool duplicateLandLastLoaded{};
        std::int32_t ngioGridsToLoad{ 5 };
        // Worker threads for per-cell work; 0 means one per hardware thread.
        std::uint32_t threads{};
        // Recompute placement and assembly in every stage and compare, as
        // earlier versions always did.
        bool selfCheck{};
        std::filesystem::path outputGrassDirectory;
        std::vector<std::string> assetSourceTexts;
        std::vector<std::filesystem::path> settingsPaths;
        GrassSettingsOverrides settingsOverrides;
        std::vector<std::filesystem::path> pluginPaths;
    };

    struct CompilePlanCliParseResult
    {
        CompilePlanCliStatus status{
            CompilePlanCliStatus::invalidInput
        };
        CompilePlanCliOptions options;
        std::string error;
        std::size_t errorArgumentIndex{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CompilePlanCliStatus::ready;
        }
    };

    // Parses only command-line control input. It does not inspect plugins,
    // settings, asset sources, or output directories.
    [[nodiscard]] CompilePlanCliParseResult ParseCompilePlanCliArguments(
        std::span<const std::string_view> arguments);

    // Convenience entry point for the executable's argv. argv[0] is the
    // executable name and is ignored by the parser.
    [[nodiscard]] CompilePlanCliParseResult ParseCompilePlanCliArguments(
        int argc,
        char* const* argv);

    [[nodiscard]] std::string CompilePlanCliHelpText();
    [[nodiscard]] std::string CompilePlanCliVersionText();
}
