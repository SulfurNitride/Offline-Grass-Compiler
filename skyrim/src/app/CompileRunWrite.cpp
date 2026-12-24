#include "CompileRun.h"

#include "CheckedAccumulate.h"
#include "Events.h"
#include "ParallelFor.h"

#include "ogc/cgid/GrassCacheFilename.h"
#include "ogc/settings/GrassSettings.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <map>
#include <system_error>
#include <thread>

namespace ogc
{
    void CompileRun::OmitSupersededLands()
    {
        phases.Mark("write");
        preflightReady = generationFailedCells == 0;
        // Two LAND records under one CELL map to one leaf. At Tamriel
        // (-44,37) the engine used Dawnguard's LAND 222222 over
        // Skyrim.esm's 0028DF (experiments/engine-reference-sweep.md), so
        // the LAND from the latest-loaded plugin is kept. Inference: one
        // non-empty corpus case supports the rule.
        std::map<std::string, std::vector<std::size_t>> byLeaf;
        for (std::size_t jobIndex = 0; jobIndex < jobs.size(); ++jobIndex) {
            const auto filename = BuildGrassCacheFilename(
                jobs[jobIndex].worldspaceEditorId,
                jobs[jobIndex].coordinates[0],
                jobs[jobIndex].coordinates[1]);
            if (filename) {
                byLeaf[FoldAsciiCase(filename.filename)].push_back(jobIndex);
            }
        }
        for (const auto& [leaf, indexes] : byLeaf) {
            if (indexes.size() < 2) {
                continue;
            }
            std::size_t latest = indexes.front();
            bool tied = false;
            for (const auto index : indexes) {
                if (index == latest) {
                    continue;
                }
                if (jobs[index].winningPluginIndex >
                    jobs[latest].winningPluginIndex) {
                    latest = index;
                    tied = false;
                } else if (jobs[index].winningPluginIndex ==
                    jobs[latest].winningPluginIndex) {
                    tied = true;
                }
            }
            if (tied) {
                continue;
            }
            for (const auto index : indexes) {
                if (index == latest) {
                    continue;
                }
                jobs[index].publicationStatus =
                    "omitted-native-superseded-land";
                jobs[index].publicationError =
                    "LAND " + FormKeyText(jobs[latest].landscape) +
                    " from a later plugin supplies this leaf";
                ++generationSupersededLandCells;
            }
        }
    }

    // Gives every cell one file, or the reason it has none.
    void CompileRun::ChooseLeaves()
    {
        for (std::size_t jobIndex = 0; jobIndex < jobs.size(); ++jobIndex) {
            auto& job = jobs[jobIndex];
            if (job.publicationStatus == "omitted-native-superseded-land") {
                continue;
            }
            // No grass is selected anywhere in the cell, so it has no file
            // whether or not the rest of its data is usable.
            if (job.selectedAnchorGrassLinks == 0) {
                job.publicationStatus = "omitted-native-empty";
                job.publicationError.clear();
                ++generationOmittedEmptyCells;
                continue;
            }
            // A cell that cannot be built is left out and reported
            // (ReportFailedCells); the others are still written.
            if (job.placementStatus != "ready" ||
                job.assemblyStatus != "ready") {
                job.publicationStatus = "skipped-failed-cell";
                job.publicationError = job.assemblyError.empty() ?
                    job.placementError : job.assemblyError;
                ++generationSkippedFailedCells;
                continue;
            }
            if (!CheckedAccumulate(
                    generationEstimatedBytes,
                    static_cast<std::uint64_t>(job.assemblyBytes))) {
                job.publicationStatus = "size-overflow";
                job.publicationError =
                    "exact generation byte total overflowed";
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
                continue;
            }
            const auto filename = BuildGrassCacheFilename(
                job.worldspaceEditorId,
                job.coordinates[0],
                job.coordinates[1]);
            if (!filename) {
                job.publicationStatus = "invalid-filename";
                job.publicationError = filename.error;
                generationEstimatedBytes -= job.assemblyBytes;
                ++generationSkippedFailedCells;
                continue;
            }
            const auto [existing, inserted] = destinations.emplace(
                FoldAsciiCase(filename.filename), jobIndex);
            if (!inserted) {
                // Two LANDs from one plugin: publish neither for this leaf
                // and keep every other destination. The leaf is reported,
                // never silently resolved.
                const auto priorIndex = existing->second;
                job.publicationStatus = "skipped-duplicate-destination";
                job.publicationError =
                    "LAND " + FormKeyText(job.landscape) + " and LAND " +
                    FormKeyText(jobs[priorIndex].landscape) +
                    " map to one CGID leaf; native winner unverified";
                skippedDuplicatePriors.push_back(priorIndex);
                ++generationSkippedDuplicateCells;
                continue;
            }
            if (!job.rawWorldspaceFlags) {
                job.publicationStatus = "missing-worldspace-data-flags";
                job.publicationError =
                    "winning WRLD DATA flags are missing; CGID publication policy is unknown";
                generationEstimatedBytes -= job.assemblyBytes;
                destinations.erase(FoldAsciiCase(filename.filename));
                ++generationSkippedFailedCells;
                continue;
            }
            // The stock engine reference sweep (experiments/
            // engine-reference-sweep.md) wrote no leaf for 27,333 visited
            // zero-type cells and none in NoGrass worldspaces. Those
            // leaves are therefore omitted.
            const bool omitEmpty =
                job.assemblyTypes == 0;
            const bool omitNoGrass =
                !omitEmpty &&
                job.assemblyTypes != 0 &&
                (*job.rawWorldspaceFlags & kWorldspaceNoGrass) != 0;
            if (omitEmpty || omitNoGrass) {
                job.publicationStatus = omitEmpty ?
                    "omitted-native-empty" : "omitted-native-no-grass";
                job.publicationError.clear();
                generationEstimatedBytes -= job.assemblyBytes;
                destinations.erase(FoldAsciiCase(filename.filename));
                ++(omitEmpty ? generationOmittedEmptyCells :
                    generationOmittedNoGrassCells);
                continue;
            }
        }
        // Nothing at all could be built: that is a failed run.
        if (destinations.empty() && generationSkippedFailedCells != 0) {
            generationFailedCells = generationSkippedFailedCells;
            generationEstimateComplete = false;
            preflightReady = false;
        }
    }

    bool CompileRun::ListCgidLeaves(
        std::map<std::string, std::filesystem::path>& leaves) const
    {
        std::error_code iterationError;
        std::filesystem::directory_iterator iterator(
            cli.outputGrassDirectory, iterationError);
        const std::filesystem::directory_iterator end;
        while (!iterationError && iterator != end) {
            const auto& entry = *iterator;
            const auto leaf = entry.path().filename().string();
            if (FoldAsciiCase(entry.path().extension().string()) ==
                ".cgid") {
                std::error_code statusError;
                const auto status = entry.symlink_status(statusError);
                if (statusError ||
                    !std::filesystem::is_regular_file(status)) {
                    EmitError(
                        "output contains an unsafe CGID leaf: " +
                        entry.path().string());
                    return false;
                }
                if (!leaves.emplace(
                        FoldAsciiCase(leaf), entry.path()).second) {
                    EmitError(
                        "output contains duplicate case-folded CGID leaves: " +
                        entry.path().string());
                    return false;
                }
            }
            iterator.increment(iterationError);
        }
        if (iterationError) {
            EmitError(
                "could not inspect output CGID inventory: " +
                iterationError.message());
            return false;
        }
        return true;
    }

    // Nothing already in the output folder is replaced or left stale unasked.
    bool CompileRun::CheckExistingOutput()
    {
        bool outputDirectoryExists = false;
        std::error_code directoryError;
        const auto directoryStatus = std::filesystem::symlink_status(
            cli.outputGrassDirectory, directoryError);
        if (!directoryError &&
            std::filesystem::exists(directoryStatus)) {
            if (std::filesystem::is_symlink(directoryStatus) ||
                !std::filesystem::is_directory(directoryStatus)) {
                EmitError(
                    "output Grass path exists but is not a safe directory");
                return false;
            }
            outputDirectoryExists = true;
        }
        else if (directoryError &&
            directoryError != std::errc::no_such_file_or_directory) {
            EmitError(
                "could not inspect output Grass directory: " +
                directoryError.message());
            return false;
        }
        std::map<std::string, std::filesystem::path> existingCgidLeaves;
        if (outputDirectoryExists && !ListCgidLeaves(existingCgidLeaves)) {
            return false;
        }
        for (auto& job : jobs) {
            const auto filename = BuildGrassCacheFilename(
                job.worldspaceEditorId,
                job.coordinates[0],
                job.coordinates[1]);
            const auto existing = existingCgidLeaves.find(
                FoldAsciiCase(filename.filename));
            if (existing == existingCgidLeaves.end()) {
                continue;
            }
            if (existing->second.filename().string() !=
                filename.filename) {
                job.publicationStatus = "destination-case-conflict";
                job.publicationError =
                    "existing CGID spelling differs in the Windows namespace";
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
            }
            else if (!cli.replaceExisting) {
                job.publicationStatus = "destination-exists";
                job.publicationError =
                    "create-new output already contains this CGID";
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
            }
        }
        for (const auto& [foldedLeaf, path] : existingCgidLeaves) {
            if (!destinations.contains(foldedLeaf)) {
                EmitError(
                    "output contains a stale unplanned CGID: " +
                    path.string());
                return false;
            }
        }
        return true;
    }

    // Withdraws leaves two LANDs claim, and every leaf if any cell failed.
    void CompileRun::SettleLeaves()
    {
        for (const auto priorIndex : skippedDuplicatePriors) {
            auto& prior = jobs[priorIndex];
            if (prior.publicationStatus == "skipped-duplicate-destination") {
                continue;
            }
            const auto filename = BuildGrassCacheFilename(
                prior.worldspaceEditorId,
                prior.coordinates[0],
                prior.coordinates[1]);
            if (filename) {
                destinations.erase(FoldAsciiCase(filename.filename));
            }
            prior.publicationStatus = "skipped-duplicate-destination";
            prior.publicationError =
                "LAND " + FormKeyText(prior.landscape) +
                " shares its CGID leaf with another LAND; native winner unverified";
            ++generationSkippedDuplicateCells;
        }

        if (!preflightReady) {
            for (auto& job : jobs) {
                if (job.publicationStatus == "validated") {
                    job.publicationStatus = "blocked-preflight";
                    job.publicationError =
                        "another cell or destination failed generation preflight";
                    ++generationBlockedCells;
                }
            }
        }
    }

    void CompileRun::ReportPreflight() const
    {
        Emit(
            "\"event\":\"generation-preflight\",\"cells\":" +
            std::to_string(jobs.size()) +
            ",\"unique_destinations\":" +
            std::to_string(destinations.size()) +
            ",\"skipped_duplicate_destination_cells\":" +
            std::to_string(generationSkippedDuplicateCells) +
            ",\"superseded_land_cells\":" +
            std::to_string(generationSupersededLandCells) +
            ",\"omitted_empty_cells\":" +
            std::to_string(generationOmittedEmptyCells) +
            ",\"omitted_no_grass_cells\":" +
            std::to_string(generationOmittedNoGrassCells) +
            ",\"failed_cells\":" +
            std::to_string(generationFailedCells) +
            ",\"blocked_cells\":" +
            std::to_string(generationBlockedCells) +
            // Fixed fields of schema 1, from the removed --resume-identical.
            ",\"preflight_identical_files\":0"
            ",\"preflight_missing_files\":0"
            ",\"preflight_identical_bytes\":0"
            ",\"exact_output_bytes\":" +
            (generationEstimateComplete ?
                std::to_string(generationEstimatedBytes) : "null") +
            ",\"empty_cell_policy\":\"omit-leaf-native\""
            ",\"no_grass_worldspace_policy\":\"omit-leaf-native\""
            ",\"type_duplication_policy\":" + JsonString(std::string(
                CgidTypeDuplicationPolicyText(typeDuplicationPolicy))) +
            ",\"missing_ltex_policy\":\"allow-unresolved-ltex-explicit-opt-in\""
            ",\"worldspace_scope\":\"all-winning-primary-land-jobs\","
            "\"ngio_worldspace_filter_status\":" +
            JsonString(cli.onlyWorldspaces.empty() && cli.skipWorldspaces.empty() ?
                "not-applied" : "applied") +
            ",\"ngio_direct_task_grid_status\":\"applied\"");
    }

    // --self-check: assembles the cell a second time and compares.
    void CompileRun::RepeatAndPublish(CellJob& job)
    {
        const auto assembled = AssembleJob(job);
        if (!assembled) {
            job.publicationStatus = "repeat-assembly-failed";
            job.publicationError = assembled.error;
        }
        else {
            const auto encoded = EncodeCgid(assembled.file);
            if (!encoded) {
                job.publicationStatus = "repeat-encode-failed";
                job.publicationError = encoded.error;
            }
            else if (
                assembled.counters.grassTypes != job.assemblyTypes ||
                assembled.counters.duplicateGrassTypes !=
                    job.assemblyDuplicateTypes ||
                assembled.counters.patches != job.assemblyPatches ||
                assembled.counters.instances != job.assemblyInstances ||
                assembled.counters.measuredBytes != job.assemblyBytes ||
                ComputeSha256(encoded.value) != job.assemblySha256) {
                job.publicationStatus = "repeat-mismatch";
                job.publicationError =
                    "repeated placement/assembly changed encoded bytes";
            }
            else {
                const auto published =
                    outputRun->Publish(
                        job.worldspaceEditorId,
                        job.coordinates[0],
                        job.coordinates[1],
                        assembled.file,
                        job.ngioGenerations);
                if (published) {
                    job.publicationStatus = "published";
                    job.publishedPath =
                        (outputRun->Directory() /
                            published.filename).string();
                }
                else {
                    job.publicationStatus = "write-failed";
                    job.publicationError = published.error;
                }
            }
        }
    }

    void CompileRun::ReportWriteProgress(std::size_t index, double elapsed) const
    {
        const auto& job = jobs[index];
        const auto currentFilename = BuildGrassCacheFilename(
            job.worldspaceEditorId,
            job.coordinates[0],
            job.coordinates[1]);
        Emit(
            "\"event\":\"progress\",\"stage\":\"write\","
            "\"completed\":" + std::to_string(index + 1u) +
            ",\"total\":" + std::to_string(jobs.size()) +
            ",\"current_worldspace\":" +
            JsonString(job.worldspaceEditorId) +
            ",\"current_cell\":" +
            JsonString(FormKeyText(job.cell)) +
            ",\"current_x\":" +
            std::to_string(job.coordinates[0]) +
            ",\"current_y\":" +
            std::to_string(job.coordinates[1]) +
            ",\"current_filename\":" +
            JsonString(currentFilename.filename) +
            ",\"bytes_written\":" + std::to_string(
                outputRun->Progress().bytesPublished) +
            ",\"files_attempted\":" + std::to_string(
                outputRun->Progress().filesAttempted) +
            ",\"files_published\":" + std::to_string(
                outputRun->Progress().filesPublished) +
            ",\"files_failed\":" + std::to_string(
                outputRun->Progress().filesFailed) +
            // Fixed fields of schema 1, from the removed --resume-identical.
            ",\"reused_files\":0,\"reused_bytes\":0"
            ",\"files_revalidation_failed\":0"
            ",\"estimated_output_bytes\":" +
            std::to_string(generationEstimatedBytes) +
            ",\"eta_seconds\":" + std::to_string(
                EstimateRemaining(elapsed, index + 1u, jobs.size())));
    }

    bool CompileRun::WriteFiles()
    {
        auto prepared = PrepareCgidOutputRun(
            cli.outputGrassDirectory,
            cli.replaceExisting ? CgidWriteMode::replaceExisting :
                              CgidWriteMode::createNew);
        if (!prepared) {
            EmitError("output Grass directory: " + prepared.error);
            return false;
        }
        outputRun = std::move(prepared.run);
        Emit(
            "\"event\":\"output\",\"path\":" +
            JsonString(outputRun->Directory().string()) +
            ",\"directory_created\":" +
            (prepared.directoryCreated ? "true" : "false") +
            ",\"write_mode\":" + JsonString(
                cli.replaceExisting ? "replace-existing" : "create-new"));
        const auto publicationStarted = std::chrono::steady_clock::now();
        // Assembled files are staged (written to a temporary file and
        // verified) in parallel, a batch ahead, then published one by one
        // in job order: a failure stops at the same job as before, and
        // the batch's other temporary files are removed.
        const auto stagedDirectly = [&](const CellJob& job) {
            return job.publicationStatus == "validated" && job.assembledFile;
        };
        std::vector<std::optional<CgidResult<StagedCgidFile>>> staged(jobs.size());
        const std::size_t stageWorkers = cli.threads != 0 ?
            cli.threads : std::max(1u, std::thread::hardware_concurrency());
        const std::size_t stageBatch = std::max<std::size_t>(64u, stageWorkers * 8u);
        std::size_t stagedUpTo = 0;
        // Per file: writing and checking the temporary file, then
        // publishing it; for the log only.
        std::vector<float> stageSeconds(jobs.size(), -1.0F);
        std::vector<float> commitSeconds(jobs.size(), -1.0F);
        double stageWall = 0.0;
        double commitWall = 0.0;
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            if (index >= stagedUpTo) {
                stagedUpTo = std::min(jobs.size(), index + stageBatch);
                const auto batchStarted = std::chrono::steady_clock::now();
                ParallelFor(stagedUpTo - index, cli.threads, [&](std::size_t offset) {
                    const auto& stageJob = jobs[index + offset];
                    if (stagedDirectly(stageJob)) {
                        const ItemTimer timer{ stageSeconds[index + offset] };
                        staged[index + offset] = outputRun->Stage(
                            stageJob.worldspaceEditorId,
                            stageJob.coordinates[0],
                            stageJob.coordinates[1],
                            *stageJob.assembledFile,
                            stageJob.ngioGenerations);
                    }
                });
                stageWall += SecondsSince(batchStarted);
            }
            auto& job = jobs[index];
            if (job.publicationStatus != "validated") {
                continue;  // omitted or skipped
            }
            if (job.assembledFile) {
                // Assembled and encoded once in the assemble stage.
                const auto commitStarted = std::chrono::steady_clock::now();
                const auto published = outputRun->Commit(
                    *staged[index],
                    job.worldspaceEditorId,
                    job.coordinates[0],
                    job.coordinates[1]);
                staged[index].reset();
                commitSeconds[index] = static_cast<float>(SecondsSince(commitStarted));
                commitWall += commitSeconds[index];
                if (published) {
                    job.publicationStatus = "published";
                    job.publishedPath =
                        (outputRun->Directory() / published.filename).string();
                }
                else {
                    job.publicationStatus = "write-failed";
                    job.publicationError = published.error;
                }
                job.assembledFile.reset();
            }
            else {
                RepeatAndPublish(job);
            }
            if (job.publicationStatus != "published") {
                ++generationFailedCells;
                for (std::size_t remaining = index + 1u;
                     remaining < jobs.size();
                     ++remaining) {
                    jobs[remaining].publicationStatus =
                        "blocked-after-write-failure";
                    jobs[remaining].publicationError =
                        "an earlier publication failed";
                    ++generationBlockedCells;
                }
                break;
            }
            ReportWriteProgress(index, SecondsSince(publicationStarted));
        }
        // Staged files left after a failure, then the staging folder.
        staged.clear();
        outputRun->RemoveStaging();
        std::vector<float> fileSeconds(jobs.size(), -1.0F);
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            if (commitSeconds[index] >= 0.0F) {
                fileSeconds[index] = std::max(0.0F, stageSeconds[index]) + commitSeconds[index];
            }
        }
        phases.Items("write", fileSeconds, [&](std::size_t index) {
            return BuildGrassCacheFilename(jobs[index].worldspaceEditorId,
                jobs[index].coordinates[0], jobs[index].coordinates[1]).filename;
        });
        phases.Part("write", "writing and checking", stageWall);
        phases.Part("write", "publishing", commitWall);
        return true;
    }
}
