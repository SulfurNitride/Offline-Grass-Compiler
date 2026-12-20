#pragma once

#include "ogc/CgidFile.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <memory>
#include <string>
#include <string_view>

namespace ogc
{
    enum class CgidOutputRunPolicy : std::uint8_t
    {
        createNew,
        replaceExisting,
        resumeIdentical,
    };

    struct CgidOutputRunProgress
    {
        std::size_t filesAttempted{};
        std::size_t filesPublished{};
        std::size_t filesFailed{};
        std::size_t filesReused{};
        std::size_t filesRevalidationFailed{};
        std::uint64_t bytesPublished{};
        std::uint64_t bytesReused{};
        bool byteCountSaturated{};
        bool reuseByteCountSaturated{};
    };

    struct CgidOutputPublishResult
    {
        std::string filename;
        std::size_t bytesPublished{};
        std::size_t bytesReused{};
        CgidOutputRunProgress progress;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    class CgidOutputRun
    {
    public:
        CgidOutputRun(const CgidOutputRun&) = delete;
        CgidOutputRun& operator=(const CgidOutputRun&) = delete;
        CgidOutputRun(CgidOutputRun&&) = delete;
        CgidOutputRun& operator=(CgidOutputRun&&) = delete;
        // Removes the staging directory, if Stage made one.
        ~CgidOutputRun();

        [[nodiscard]] const std::filesystem::path& Directory() const noexcept;
        [[nodiscard]] CgidWriteMode WriteMode() const noexcept;
        [[nodiscard]] CgidOutputRunPolicy Policy() const noexcept;
        [[nodiscard]] const CgidOutputRunProgress& Progress() const noexcept;

        [[nodiscard]] CgidOutputPublishResult Publish(
            std::string_view worldspaceEditorId,
            std::int32_t cellX,
            std::int32_t cellY,
            const CgidFile& file,
            std::size_t documentCount = 1);

        // Publish in two halves, for writing many files: Stage checks the
        // directory and writes and verifies the temporary file (const, safe
        // to call in parallel); Commit, called in order, counts the attempt,
        // checks the directory again and publishes. Stage then Commit is
        // Publish. Temporary files go to one staging directory inside the
        // output directory (".ogc-staging-*", made on first use, removed by
        // RemoveStaging or the destructor); in create-new mode the
        // destination is checked only by the atomic no-replace rename.
        [[nodiscard]] CgidResult<StagedCgidFile> Stage(
            std::string_view worldspaceEditorId,
            std::int32_t cellX,
            std::int32_t cellY,
            const CgidFile& file,
            std::size_t documentCount = 1) const;
        [[nodiscard]] CgidOutputPublishResult Commit(
            CgidResult<StagedCgidFile>& staged,
            std::string_view worldspaceEditorId,
            std::int32_t cellX,
            std::int32_t cellY);

        // Removes the staging directory and anything left in it.
        void RemoveStaging() noexcept;

        // Revalidates an existing resume candidate against freshly encoded
        // canonical bytes. This never writes and does not count as an attempt.
        [[nodiscard]] CgidOutputPublishResult ReuseIdentical(
            std::string_view worldspaceEditorId,
            std::int32_t cellX,
            std::int32_t cellY,
            const CgidFile& file);

    private:
        friend struct CgidOutputRunCreateAccess;

        CgidOutputRun(
            std::filesystem::path directory,
            CgidOutputRunPolicy policy);

        // The staging directory, made on first use; empty when it could not
        // be made (temporary files then go beside their destinations).
        [[nodiscard]] const std::filesystem::path& Staging() const;

        std::filesystem::path directory_;
        CgidOutputRunPolicy policy_{ CgidOutputRunPolicy::createNew };
        CgidOutputRunProgress progress_;
        mutable std::once_flag stagingOnce_;
        mutable std::filesystem::path staging_;
    };

    struct CgidOutputRunResult
    {
        std::unique_ptr<CgidOutputRun> run;
        bool directoryCreated{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty() && run != nullptr;
        }
    };

    // The caller supplies the exact final `Grass` directory. The function
    // creates only that final directory when absent; it never creates parent
    // trees, follows directory symlinks, or removes existing contents.
    [[nodiscard]] CgidOutputRunResult PrepareCgidOutputRun(
        const std::filesystem::path& grassDirectory,
        CgidWriteMode writeMode = CgidWriteMode::createNew);

    [[nodiscard]] CgidOutputRunResult PrepareCgidOutputRun(
        const std::filesystem::path& grassDirectory,
        CgidOutputRunPolicy policy);

    // Read-only early validation for CLI preflight. The final directory may be
    // absent, but its syntax and complete existing parent chain must be safe.
    [[nodiscard]] std::string ValidateCgidOutputRunPath(
        const std::filesystem::path& grassDirectory);
}
