#pragma once

#include "ogc/CgidFile.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace ogc
{
    struct CgidOutputRunProgress
    {
        std::size_t filesAttempted{};
        std::size_t filesPublished{};
        std::size_t filesFailed{};
        std::uint64_t bytesPublished{};
        bool byteCountSaturated{};
    };

    struct CgidOutputPublishResult
    {
        std::string filename;
        std::size_t bytesPublished{};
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

        [[nodiscard]] const std::filesystem::path& Directory() const noexcept;
        [[nodiscard]] CgidWriteMode WriteMode() const noexcept;
        [[nodiscard]] const CgidOutputRunProgress& Progress() const noexcept;

        [[nodiscard]] CgidOutputPublishResult Publish(
            std::string_view worldspaceEditorId,
            std::int32_t cellX,
            std::int32_t cellY,
            const CgidFile& file);

    private:
        friend struct CgidOutputRunCreateAccess;

        CgidOutputRun(
            std::filesystem::path directory,
            CgidWriteMode writeMode);

        std::filesystem::path directory_;
        CgidWriteMode writeMode_{ CgidWriteMode::createNew };
        CgidOutputRunProgress progress_;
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

    // Read-only early validation for CLI preflight. The final directory may be
    // absent, but its syntax and complete existing parent chain must be safe.
    [[nodiscard]] std::string ValidateCgidOutputRunPath(
        const std::filesystem::path& grassDirectory);
}
