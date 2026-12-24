#include "CompileRun.h"

#include "Events.h"
#include "ParallelFor.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>
#include <system_error>

namespace ogc
{
    namespace
    {
        std::string_view GrassSettingSourceKindText(
            GrassSettingSourceKind kind)
        {
            switch (kind) {
            case GrassSettingSourceKind::compiledDefault:
                return "compiled-default";
            case GrassSettingSourceKind::settingsFile:
                return "settings-file";
            case GrassSettingSourceKind::commandLine:
                return "command-line";
            }
            return "unknown";
        }

        bool ReadFile(const std::filesystem::path& path, std::vector<std::byte>& bytes)
        {
            std::ifstream stream(path, std::ios::binary | std::ios::ate);
            if (!stream) {
                return false;
            }
            const auto end = stream.tellg();
            if (end < 0) {
                return false;
            }
            bytes.resize(static_cast<std::size_t>(end));
            stream.seekg(0, std::ios::beg);
            stream.read(
                reinterpret_cast<char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
            return static_cast<bool>(stream) || bytes.empty();
        }
    }

    bool CompileRun::ReadSettings()
    {
        const auto outputError =
            ValidateCgidOutputRunPath(cli.outputGrassDirectory);
        if (!outputError.empty()) {
            EmitError("output Grass directory: " + outputError);
            return false;
        }
        std::vector<std::string_view> sourceViews;
        sourceViews.reserve(cli.assetSourceTexts.size());
        for (const auto& source : cli.assetSourceTexts) {
            sourceViews.push_back(source);
        }
        const auto parsedSources =
            ParseExplicitAssetSourceSpecs(sourceViews);
        if (!parsedSources) {
            EmitError(
                "asset source " +
                std::to_string(parsedSources.errorInputIndex.value_or(0u)) +
                ": " + parsedSources.error);
            return false;
        }
        assetSources = CreateExplicitAssetSources(
            parsedSources.specifications);
        if (!assetSources) {
            EmitError(
                "asset source " +
                std::to_string(assetSources.errorInputIndex.value_or(0u)) +
                ": " + assetSources.error);
            return false;
        }

        const auto loaded =
            LoadExplicitGrassSettingsFiles(cli.settingsPaths);
        if (!loaded) {
            std::ostringstream message;
            message << "settings error";
            if (!loaded.errorPath.empty()) {
                message << " in " << loaded.errorPath;
            }
            if (loaded.errorLine) {
                message << ':' << *loaded.errorLine;
            }
            message << ": " << loaded.error;
            EmitError(message.str());
            return false;
        }
        const auto resolvedSettings = ApplyGrassSettingsOverrides(
            loaded.value.settings,
            cli.settingsOverrides);
        if (!resolvedSettings) {
            EmitError("settings error: " + resolvedSettings.error);
            return false;
        }
        if (grassSettings.minGrassSize.effective < 1 ||
            grassSettings.minGrassSize.effective > 256 ||
            grassSettings.maxGrassTypesPerTexure.effective < 0) {
            EmitError(
                "settings error: base-LAND mode requires iMinGrassSize 1..256 "
                "and nonnegative iMaxGrassTypesPerTexure");
            return false;
        }
        settingsInputs = loaded.value.inputs;
        grassSettings = resolvedSettings.value;
        compileSettings.minGrassSize =
            grassSettings.minGrassSize.effective;
        compileSettings.maxGrassTypesPerTexture =
            grassSettings.maxGrassTypesPerTexure.effective;
        compileSettings.textureThreshold =
            grassSettings.texturePctThreshold.effective;

        return true;
    }

    bool CompileRun::ReportStart()
    {
        started = std::chrono::steady_clock::now();
        for (const auto& pluginPath : cli.pluginPaths) {
            std::error_code error;
            const auto size = std::filesystem::file_size(pluginPath, error);
            if (error || size > (std::numeric_limits<std::size_t>::max)() - totalBytes) {
                EmitError(std::string("could not inspect ") + pluginPath.string());
                return false;
            }
            totalBytes += static_cast<std::size_t>(size);
        }
        Emit(
            "\"event\":\"start\",\"compiler_version\":" +
            JsonString(OGC_VERSION) + ",\"plugins_total\":" +
            std::to_string(cli.pluginPaths.size()) + ",\"input_bytes_total\":" +
            std::to_string(totalBytes) +
            ",\"placement_mode\":\"base-land-cgid\""
            // Fixed fields of schema 1, from the removed collision preflights.
            ",\"collision_scene_mode\":\"not-requested\""
            ",\"collision_scene_native_complete\":null"
            ",\"scene_query_mode\":\"primary-terrain-only\""
            ",\"collision_ray_placement_enabled\":false"
            ",\"estimated_output_bytes\":null,"
            "\"estimate_status\":\"waiting-for-logical-placement\","
            "\"grass_anchor_model\":\"captured-inset-1-half-extent-128\","
            "\"max_grass_types_per_texture\":" +
            std::to_string(
                grassSettings.maxGrassTypesPerTexure.effective) +
            ",\"max_grass_params_per_anchor\":" +
            std::to_string(kMaximumGrassParamsPerAnchor) +
            ","
            "\"scheduling_policy\":\"deterministic-offline-worldspace-y-x\","
            "\"worldspace_scope\":\"all-winning-primary-land-jobs\","
            "\"ngio_worldspace_filter_status\":" +
            JsonString(cli.onlyWorldspaces.empty() && cli.skipWorldspaces.empty() ?
                "not-applied" : "applied") +
            ",\"ngio_direct_task_grid_status\":\"applied\"");
        for (const auto& source : assetSources.specifications) {
            Emit(
                "\"event\":\"asset-source\",\"index\":" +
                std::to_string(source.inputIndex) +
                ",\"kind\":" + JsonString(
                    source.kind ==
                        ExplicitAssetSourceKind::looseDataDirectory ?
                        "loose" : "bsa") +
                ",\"path\":" + JsonString(source.path.string()) +
                ",\"priority\":\"explicit-highest-to-lowest\"");
        }
        for (std::size_t index = 0;
             index < settingsInputs.size();
             ++index) {
            const auto& input = settingsInputs[index];
            Emit(
                "\"event\":\"settings-input\",\"index\":" +
                std::to_string(index) + ",\"path\":" +
                JsonString(input.sourcePath) + ",\"bytes\":" +
                std::to_string(input.bytes) + ",\"sha256\":" +
                JsonString(input.sha256) +
                ",\"precedence\":\"explicit-cli-order\"");
        }
        const auto settingJson = [&](std::string_view key,
                                 const auto& setting) {
            return "\"event\":\"setting\",\"section\":\"Grass\",\"key\":" +
                JsonString(key) + ",\"raw\":" +
                JsonNumber(setting.raw) + ",\"effective\":" +
                JsonNumber(setting.effective) + ",\"source_kind\":" +
                JsonString(GrassSettingSourceKindText(setting.provenance.kind)) +
                ",\"source\":" + JsonString(setting.provenance.source) +
                ",\"source_input_index\":" +
                (setting.provenance.inputIndex ?
                    std::to_string(*setting.provenance.inputIndex) : "null") +
                ",\"source_line\":" +
                (setting.provenance.line ?
                    std::to_string(*setting.provenance.line) : "null") +
                ",\"precedence\":\"explicit-cli-order\","
                "\"native_ini_precedence_status\":\"unverified\"";
        };
        Emit(settingJson(
            kMinGrassSizeSettingKey,
            grassSettings.minGrassSize));
        Emit(settingJson(
            kMaxGrassTypesPerTexureSettingKey,
            grassSettings.maxGrassTypesPerTexure));
        Emit(settingJson(
            kTexturePctThresholdSettingKey,
            grassSettings.texturePctThreshold));

        // Opened before the long work, so a bad path fails at once.
        if (cli.improvedAudit) {
            improvedAuditFile.open(*cli.improvedAudit, std::ios::binary | std::ios::trunc);
            if (!improvedAuditFile) {
                EmitError("cannot write the --improved-audit file " + cli.improvedAudit->string());
                return false;
            }
        }

        return true;
    }

    bool CompileRun::ScanPlugins()
    {
        phases.Mark("scan");
        inputs.reserve(cli.pluginPaths.size());
        std::size_t scannedBytes = 0;
        // Read, index and hash the plugins in parallel; report them in load
        // order, stopping at the first failure as before.
        std::vector<PluginSnapshotResult> scans(cli.pluginPaths.size());
        std::vector<char> readFailed(cli.pluginPaths.size());
        std::vector<float> scanSeconds(cli.pluginPaths.size(), -1.0F);
        ParallelFor(cli.pluginPaths.size(), cli.threads, [&](std::size_t index) {
            const ItemTimer timer{ scanSeconds[index] };
            std::vector<std::byte> bytes;
            if (!ReadFile(cli.pluginPaths[index], bytes)) {
                readFailed[index] = 1;
                return;
            }
            scans[index] = ScanPluginSnapshot(
                std::move(bytes), cli.pluginPaths[index].filename().string());
        });
        phases.Items("scan", scanSeconds, [&](std::size_t index) {
            return cli.pluginPaths[index].filename().string();
        });
        for (std::size_t scanIndex = 0; scanIndex < cli.pluginPaths.size(); ++scanIndex) {
            const auto& pluginPath = cli.pluginPaths[scanIndex];
            if (readFailed[scanIndex] != 0) {
                EmitError("could not read " + pluginPath.string());
                return false;
            }
            auto& snapshot = scans[scanIndex];
            if (!snapshot) {
                EmitError(
                    pluginPath.string() + ": scan failed at byte " +
                    std::to_string(snapshot.errorOffset) + ": " + snapshot.error);
                return false;
            }
            const auto& scanned = *snapshot.value;
            Emit(
                "\"event\":\"plugin-input\",\"index\":" +
                std::to_string(inputs.size()) +
                ",\"path\":" + JsonString(pluginPath.string()) +
                ",\"plugin\":" + JsonString(scanned.Header().name) +
                ",\"bytes\":" + std::to_string(scanned.Bytes().size()) +
                ",\"sha256\":" +
                JsonString(scanned.Sha256()) +
                ",\"precedence\":\"explicit-load-order\"");
            scannedBytes += scanned.Bytes().size();
            const auto elapsed = SecondsSince(started);
            Emit(
                "\"event\":\"progress\",\"stage\":\"scan\","
                "\"plugin\":" + JsonString(scanned.Header().name) +
                ",\"completed\":" + std::to_string(scannedBytes) +
                ",\"total\":" + std::to_string(totalBytes) +
                ",\"eta_seconds\":" + std::to_string(EstimateRemaining(
                    elapsed, scannedBytes, totalBytes)));
            inputs.push_back(PluginInput{ pluginPath, std::move(*snapshot.value) });
        }

        return true;
    }

    void CompileRun::StartObjectScene()
    {
        std::vector<const ScannedPluginSnapshot*> snapshots;
        for (const auto& input : inputs) {
            snapshots.push_back(&input.snapshot);
        }
        NgioWorldBuildOptions buildOptions;
        buildOptions.threads = cli.threads;
        buildOptions.visualMeshes = cli.improved && !cli.improvedNoVisual;
        objectSceneBuild = std::async(std::launch::async,
            [this, snapshots = std::move(snapshots), buildOptions] {
                const auto buildStarted = std::chrono::steady_clock::now();
                auto result = BuildNgioCollisionWorld(
                    snapshots, assetSources.sources, buildOptions);
                objectSceneBuildSeconds = SecondsSince(buildStarted);
                return result;
            });
    }

    bool CompileRun::ResolveLoadOrder()
    {
        phases.Mark("resolve");
        std::vector<PluginHeader> headers;
        std::vector<PluginIndex> indexes;
        headers.reserve(inputs.size());
        indexes.reserve(inputs.size());
        for (const auto& input : inputs) {
            headers.push_back(input.snapshot.Header());
            indexes.push_back(input.snapshot.Index());
        }
        auto resolved = ResolveWinningRecords(headers, indexes);
        if (!resolved) {
            EmitError("load-order resolution failed: " + resolved.error);
            return false;
        }
        winners = std::move(resolved.value);
        auto created = FormIdResolver::Create(headers);
        if (!created) {
            EmitError("FormID resolver creation failed: " + created.error);
            return false;
        }
        resolver = std::move(created.value);
        Emit(
            "\"event\":\"resolution\",\"winning_records\":" +
            std::to_string(winners.size()));

        return true;
    }
}
