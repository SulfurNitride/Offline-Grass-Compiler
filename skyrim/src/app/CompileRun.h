#pragma once

#include "CellJob.h"
#include "PhaseClock.h"

#include "ogc/app/CompilePlanCli.h"
#include "ogc/assets/AssetSourceConfig.h"
#include "ogc/cgid/CgidOutputRun.h"
#include "ogc/cgid/LogicalCgidAssembler.h"
#include "ogc/collision/NgioCollisionWorld.h"
#include "ogc/collision/NgioFormList.h"
#include "ogc/collision/NgioTaskSchedule.h"
#include "ogc/grass/BaseLandCompiler.h"
#include "ogc/records/GrassRecords.h"
#include "ogc/records/LoadOrder.h"
#include "ogc/records/PluginScanner.h"
#include "ogc/settings/GrassSettings.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace ogc
{
    inline constexpr std::int32_t kGridsToLoad = 5;  // the engine's uGridsToLoad

    struct PluginInput
    {
        std::filesystem::path path;
        ScannedPluginSnapshot snapshot;
    };

    [[nodiscard]] std::string FoldAsciiCase(std::string_view value);

    // The Soul Cairn LANDs the engine initializes itself: the context that
    // identifies one, or nothing for any other LAND.
    [[nodiscard]] std::optional<SoulCairnRuntimeInitializationContext>
        BuildSoulCairnInitializationContext(
            const FormKey& landscapeKey,
            const LandscapeRecord& landscapeRecord,
            std::size_t landscapePluginIndex,
            std::size_t landscapeRecordIndex,
            std::string_view landscapeSourcePlugin,
            const FormKey& worldspaceKey,
            const WorldspaceDefinition& worldspace,
            const FormKey& cellKey,
            const CellDefinition& cell,
            const std::array<std::int32_t, 2>& coordinates,
            std::size_t layerCount);

    // One build. Generate runs the stages in order; each reads what earlier
    // ones left in the members below and adds its own. A stage that returns
    // false has already reported the error. One source file per group:
    //   Inputs    settings, plugins, load order
    //   Records   the winning records grass depends on
    //   Plan      one job per cell with land
    //   Schedule  the cells NGIO loads, and in which order
    //   Objects   the collision scene and NGIO's settings (object-aware)
    //   Place     grass positions
    //   Assemble  cache files in memory
    //   Write     which files to write, then writing them
    //   Summary   the report at the end
    class CompileRun
    {
    public:
        explicit CompileRun(CompilePlanCliOptions options);
        CompileRun(const CompileRun&) = delete;
        CompileRun& operator=(const CompileRun&) = delete;

        [[nodiscard]] bool Generate();
        // --list-worldspaces: reports each worldspace instead of building.
        [[nodiscard]] bool ListWorldspaces();
        // The closing report. False if any cell failed.
        [[nodiscard]] bool Summarize();

    private:
        // NGIO loading the square around one centre, in one game process.
        struct NgioVisit
        {
            Key world;
            std::size_t schedule;
            std::array<std::int32_t, 2> centre;
            std::size_t launch;
        };

        struct ObjectSettingsReport
        {
            std::size_t ignoredForms{};
            std::size_t ignoredInstances{};
            std::size_t cliffForms{};
            std::size_t cliffInstances{};
            std::string warnings;  // JSON strings, comma-separated
        };

        // Decoded neighbour LANDs. Holds positions in `jobs`: Reset it
        // whenever `jobs` is reordered or replaced.
        struct NeighborCache
        {
            std::mutex mutex;
            bool indexed{};
            std::map<std::tuple<std::string, std::int32_t, std::int32_t>, std::size_t>
                jobByCell;
            std::map<std::size_t, std::unique_ptr<LandscapeRecord>> decoded;

            void Reset()
            {
                const std::scoped_lock lock(mutex);
                indexed = false;
                jobByCell.clear();
                decoded.clear();
            }
        };

        // Inputs
        [[nodiscard]] bool ReadSettings();
        [[nodiscard]] bool ReportStart();
        [[nodiscard]] bool ScanPlugins();
        void StartObjectScene();
        [[nodiscard]] bool ResolveLoadOrder();

        // Records
        [[nodiscard]] bool IndexWorldspaces();
        [[nodiscard]] bool IndexRecords();
        [[nodiscard]] bool SelectWorldspaces();
        [[nodiscard]] bool SkipGrassModel(
            const FormKey& formKey, const std::string& model) const;
        [[nodiscard]] bool IndexGrasses();
        void IndexWorldspaceWater();
        [[nodiscard]] bool IndexLandscapeTextures();
        [[nodiscard]] bool IndexCells();

        // Plan
        [[nodiscard]] bool PlanCells();
        [[nodiscard]] bool LandNeeded(const ResolvedRecord& winner) const;
        [[nodiscard]] bool PlanLandscape(const ResolvedRecord& winner);
        void ReportBadLandscape(
            const ResolvedRecord& winner,
            std::string_view status,
            std::string_view error,
            const std::optional<FormKey>& cell = {}) const;
        [[nodiscard]] bool ResolveTextureLinks(
            const ResolvedRecord& winner,
            const EffectiveLandscapeTextureLayout& textures,
            CellJob& job);
        [[nodiscard]] bool SelectAnchorLinks(
            const ResolvedRecord& winner,
            const std::array<std::uint8_t, kLandscapeAlphaPlaneSize>& alphaPlane,
            CellJob& job);
        void InitializeSoulCairn(
            const WorldspaceDefinition& worldspace,
            const CellDefinition& cell,
            LandscapeRecord& landscape,
            CellJob& job);
        void InitializeMissingHeights(LandscapeRecord& landscape, CellJob& job);
        [[nodiscard]] std::optional<float> DefaultLandHeight(
            const FormKey& start) const;

        // Schedule
        void IndexExistingCells();
        void SimulateSchedules();
        [[nodiscard]] std::optional<Key> LandOwner(const Key& start) const;
        [[nodiscard]] CellJob ChildWorldJob(
            const CellJob& parent,
            const Key& worldKey,
            const WorldspaceDefinition& definition,
            const std::array<std::int32_t, 2>& cell) const;
        void ApplySchedule();

        // Objects
        [[nodiscard]] bool PrepareObjectScene();
        [[nodiscard]] bool FormExists(const FormKey& key) const;
        void ReadNgioFormLists(ObjectSettingsReport& report);
        void ReportObjectSettings(const ObjectSettingsReport& report) const;
        void OrderNgioWorlds();
        void ReportObjectScene() const;
        [[nodiscard]] std::vector<NgioVisit> PlanNgioVisits(
            std::size_t& launches) const;
        void DeriveCheckRadii();

        // Place
        [[nodiscard]] const LandscapeRecord* NeighborLandscape(
            const CellJob& owner, const std::array<std::int32_t, 2>& cell);
        [[nodiscard]] std::optional<float> LaunchRadius(const CellJob& job) const;
        [[nodiscard]] BaseLandCompileResult PlaceCell(
            const CellJob& job,
            const LandscapeRecord& landscapeRecord,
            std::optional<float>* firstRadius = nullptr);
        [[nodiscard]] std::optional<LandscapeRecord> PlannedLandscape(
            const CellJob& job, std::string& error) const;
        [[nodiscard]] bool PlaceCells();

        // Assemble
        [[nodiscard]] bool ResolveGeometry();
        [[nodiscard]] LogicalCgidAssemblyResult AssembleJob(const CellJob& job);
        void AssembleCells();

        // Write
        void OmitSupersededLands();
        void ChooseLeaves();
        [[nodiscard]] bool ListCgidLeaves(
            std::map<std::string, std::filesystem::path>& leaves) const;
        [[nodiscard]] bool CheckExistingOutput();
        void SettleLeaves();
        void ReportPreflight() const;
        void RepeatAndPublish(CellJob& job);
        void ReportWriteProgress(std::size_t index, double elapsed) const;
        [[nodiscard]] bool WriteFiles();

        // Summary
        [[nodiscard]] std::size_t ReportWorldspaces() const;
        void ReportNotes() const;
        void ReportFailedCells() const;
        // The records that decide a cell, each with the plugin that changed it
        // last; the first is the likely cause of its failure.
        struct RecordSource
        {
            std::string_view type;
            FormKey key;
            std::size_t pluginIndex{};
        };
        [[nodiscard]] std::vector<RecordSource> CellSources(const CellJob& job) const;
        [[nodiscard]] bool ReportObjectChecks();
        void ReportPhaseTimes();

        // --- Inputs ---
        const CompilePlanCliOptions cli;
        const CgidTypeDuplicationPolicy typeDuplicationPolicy;
        PhaseClock phases;
        std::chrono::steady_clock::time_point started;
        ExplicitAssetSourcesResult assetSources;
        std::vector<GrassSettingsInputMetadata> settingsInputs;
        GrassSettings grassSettings;
        BaseLandCompileSettings compileSettings;
        std::size_t totalBytes{};
        std::ofstream improvedAuditFile;
        std::vector<PluginInput> inputs;
        std::vector<ResolvedRecord> winners;
        FormIdResolver resolver;

        // The object scene needs only the plugins and the archives, so it is
        // built while the cells are planned. Declared after both: an early
        // return waits for it before they go away.
        std::atomic<double> objectSceneBuildSeconds{ 0.0 };
        std::future<NgioWorldBuildResult> objectSceneBuild;

        // --- Records ---
        std::map<Key, CellDefinition> cellDefinitions;
        std::map<Key, WorldspaceDefinition> worldspaceDefinitions;
        std::map<Key, GrassRecord> grassDefinitions;
        std::vector<BaseLandGrassDefinition> baseLandGrassDefinitions;
        std::map<Key, std::vector<Key>> textureGrasses;
        std::size_t unresolvedGrassLinks{};
        std::vector<Key> worldspaceNodeKeys;
        std::vector<WorldspaceWaterNode> worldspaceWaterNodes;
        std::map<Key, std::size_t> worldspaceNodeIndexes;

        // The worldspaces to build.
        std::vector<const std::pair<const Key, WorldspaceDefinition>*> worldOrder;
        // With a worldspace filter: the worlds whose LAND those use.
        std::optional<std::set<Key>> landWorlds;

        // --- Plan ---
        std::vector<CellJob> jobs;
        std::size_t landscapeCount{};
        std::size_t missingCellCoordinates{};
        std::size_t missingContextReferences{};
        std::vector<SoulCairnRuntimeInitializationContext>
            soulCairnInitializationContexts;
        std::size_t missingHeightLandCells{};
        std::size_t missingHeightLandUnresolved{};
        // World -> cells, and the height they got.
        std::map<Key, std::pair<std::size_t, float>> missingHeightLandByWorld;

        // --- Schedule ---
        std::map<Key, std::set<std::array<std::int32_t, 2>>> existingCells;
        std::map<std::tuple<Key, std::int32_t, std::int32_t>, const CellDefinition*>
            childCellAt;
        std::vector<NgioWorldTaskSchedule> schedules;  // by worldOrder

        // --- Objects (--mode object-aware: the Match NGIO scene, ADR 0126) ---
        NgioWorldBuildResult objectScene;
        // Worldspace editor id -> scene worldspace.
        std::map<std::string, std::uint32_t> objectWorldOf;
        NgioCapsuleSettings objectCapsule;
        NgioFormList objectIgnoredGrass;
        std::vector<std::uint8_t> objectIgnoredInstances;
        std::vector<std::uint8_t> objectCliffInstances;
        std::vector<Key> objectWorldVisitOrder;
        // Per NGIO process (split by --ngio-restart-after): the derived
        // radius, and each visit's process.
        std::vector<float> objectLaunchRadius;
        std::map<std::tuple<Key, std::int32_t, std::int32_t>, std::size_t>
            objectVisitLaunch;
        std::map<Key, std::size_t> objectWorldFirstLaunch;
        std::map<Key, std::size_t> objectScheduleOf;
        std::atomic<std::uint64_t> objectChecks{ 0 };
        std::atomic<std::uint64_t> objectRejections{ 0 };
        std::atomic<std::uint64_t> objectCliffRelocations{ 0 };

        // --- Place, Assemble ---
        NeighborCache neighborCache;
        std::vector<GrassGeometryMetadata> resolvedGeometry;

        // --- Write ---
        // Case-folded file name -> position in `jobs`.
        std::map<std::string, std::size_t> destinations;
        std::vector<std::size_t> skippedDuplicatePriors;
        bool preflightReady{};
        std::size_t generationFailedCells{};
        std::size_t generationBlockedCells{};
        std::size_t generationSkippedDuplicateCells{};
        std::size_t generationSkippedFailedCells{};
        std::size_t generationSupersededLandCells{};
        std::size_t generationOmittedEmptyCells{};
        std::size_t generationOmittedNoGrassCells{};
        std::uint64_t generationEstimatedBytes{};
        bool generationEstimateComplete{};
        std::unique_ptr<CgidOutputRun> outputRun;
    };
}
