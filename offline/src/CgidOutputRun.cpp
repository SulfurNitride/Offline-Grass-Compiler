#include "ogc/CgidOutputRun.h"
#include <chrono>

#include "ogc/GrassCacheFilename.h"

#include <iterator>
#include <limits>
#include <new>
#include <string>
#include <system_error>
#include <utility>

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool IsNotFound(
            const std::filesystem::file_status& status,
            const std::error_code& error) noexcept
        {
            return status.type() == std::filesystem::file_type::not_found ||
                error == std::errc::no_such_file_or_directory;
        }

        [[nodiscard]] std::string ValidatePathSyntax(
            const std::filesystem::path& path)
        {
            if (path.empty() || !path.is_absolute() ||
                path.filename() != std::filesystem::path("Grass")) {
                return "output path must be an absolute path naming the exact Grass directory";
            }
            for (const auto& component : path.relative_path()) {
                if (component.empty() || component == "." || component == "..") {
                    return "output Grass path contains an empty or dot component";
                }
            }
            const auto text = path.generic_string();
            for (const unsigned char byte : text) {
                if (byte < 0x20u || byte == 0x7Fu) {
                    return "output Grass path contains a control byte";
                }
            }
            return {};
        }

        [[nodiscard]] std::string ValidateExistingDirectoryChain(
            const std::filesystem::path& path,
            bool includeFinal)
        {
            auto current = path.root_path();
            const auto relative = path.relative_path();
            std::size_t position = 0;
            const auto componentCount = static_cast<std::size_t>(
                std::distance(relative.begin(), relative.end()));
            for (const auto& component : relative) {
                ++position;
                if (!includeFinal && position == componentCount) {
                    break;
                }
                current /= component;
                std::error_code error;
                const auto status = std::filesystem::symlink_status(
                    current, error);
                if (error || !std::filesystem::exists(status)) {
                    return "output Grass path has a missing directory component";
                }
                if (std::filesystem::is_symlink(status)) {
                    return "output Grass path contains a symbolic link: " +
                        current.string();
                }
#if defined(_WIN32)
                // A directory junction or volume mount point above the Grass
                // directory is part of the location the user chose (Wine
                // presents Unix mount points this way). The Grass directory
                // itself must still be a plain directory.
                if (status.type() == std::filesystem::file_type::junction &&
                    position != componentCount) {
                    if (!std::filesystem::is_directory(current, error) || error) {
                        return "output Grass path has a junction that is not a directory: " +
                            current.string();
                    }
                    continue;
                }
#endif
                if (!std::filesystem::is_directory(status)) {
                    return "output Grass path contains a non-directory component: " +
                        current.string();
                }
            }
            return {};
        }

        [[nodiscard]] std::string ValidatePreparedDirectory(
            const std::filesystem::path& path)
        {
            if (const auto syntax = ValidatePathSyntax(path); !syntax.empty()) {
                return syntax;
            }
            return ValidateExistingDirectoryChain(path, true);
        }

        void AddPublishedBytes(
            CgidOutputRunProgress& progress,
            std::size_t bytes) noexcept
        {
            constexpr auto maximum =
                (std::numeric_limits<std::uint64_t>::max)();
            if (bytes > maximum - progress.bytesPublished) {
                progress.bytesPublished = maximum;
                progress.byteCountSaturated = true;
                return;
            }
            progress.bytesPublished += static_cast<std::uint64_t>(bytes);
        }

        void AddReusedBytes(
            CgidOutputRunProgress& progress,
            std::size_t bytes) noexcept
        {
            constexpr auto maximum =
                (std::numeric_limits<std::uint64_t>::max)();
            if (bytes > maximum - progress.bytesReused) {
                progress.bytesReused = maximum;
                progress.reuseByteCountSaturated = true;
                return;
            }
            progress.bytesReused += static_cast<std::uint64_t>(bytes);
        }

        [[nodiscard]] CgidOutputRunPolicy PolicyForWriteMode(
            CgidWriteMode mode) noexcept
        {
            switch (mode) {
            case CgidWriteMode::createNew:
                return CgidOutputRunPolicy::createNew;
            case CgidWriteMode::replaceExisting:
                return CgidOutputRunPolicy::replaceExisting;
            }
            return CgidOutputRunPolicy::createNew;
        }

        [[nodiscard]] CgidWriteMode WriteModeForPolicy(
            CgidOutputRunPolicy policy) noexcept
        {
            switch (policy) {
            case CgidOutputRunPolicy::createNew:
            case CgidOutputRunPolicy::resumeIdentical:
                return CgidWriteMode::createNew;
            case CgidOutputRunPolicy::replaceExisting:
                return CgidWriteMode::replaceExisting;
            }
            return CgidWriteMode::createNew;
        }

        [[nodiscard]] bool IsValidWriteMode(CgidWriteMode mode) noexcept
        {
            switch (mode) {
            case CgidWriteMode::createNew:
            case CgidWriteMode::replaceExisting:
                return true;
            }
            return false;
        }

        [[nodiscard]] bool IsValidPolicy(CgidOutputRunPolicy policy) noexcept
        {
            switch (policy) {
            case CgidOutputRunPolicy::createNew:
            case CgidOutputRunPolicy::replaceExisting:
            case CgidOutputRunPolicy::resumeIdentical:
                return true;
            }
            return false;
        }
    }

    struct CgidOutputRunCreateAccess
    {
        [[nodiscard]] static std::unique_ptr<CgidOutputRun> Create(
            std::filesystem::path directory,
            CgidOutputRunPolicy policy)
        {
            return std::unique_ptr<CgidOutputRun>(
                new CgidOutputRun(std::move(directory), policy));
        }
    };

    CgidOutputRun::CgidOutputRun(
        std::filesystem::path directory,
        CgidOutputRunPolicy policy) :
        directory_(std::move(directory)),
        policy_(policy)
    {}

    CgidOutputRun::~CgidOutputRun()
    {
        RemoveStaging();
    }

    const std::filesystem::path& CgidOutputRun::Staging() const
    {
        std::call_once(stagingOnce_, [this] {
            const auto now = static_cast<std::uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count());
            for (int attempt = 0; attempt < 16; ++attempt) {
                const auto path = directory_ / (".ogc-staging-" + std::to_string(now) +
                    '-' + std::to_string(attempt));
                std::error_code error;
                if (!std::filesystem::create_directory(path, error) || error) {
                    continue;
                }
                const auto status = std::filesystem::symlink_status(path, error);
                if (!error && std::filesystem::is_directory(status) &&
                    !std::filesystem::is_symlink(status)) {
                    staging_ = path;
                }
                return;
            }
        });
        return staging_;
    }

    void CgidOutputRun::RemoveStaging() noexcept
    {
        if (!staging_.empty()) {
            std::error_code ignored;
            // remove_all does not follow symbolic links.
            std::filesystem::remove_all(staging_, ignored);
            staging_.clear();
        }
    }

    const std::filesystem::path& CgidOutputRun::Directory() const noexcept
    {
        return directory_;
    }

    CgidWriteMode CgidOutputRun::WriteMode() const noexcept
    {
        return WriteModeForPolicy(policy_);
    }

    CgidOutputRunPolicy CgidOutputRun::Policy() const noexcept
    {
        return policy_;
    }

    const CgidOutputRunProgress& CgidOutputRun::Progress() const noexcept
    {
        return progress_;
    }

    CgidOutputPublishResult CgidOutputRun::Publish(
        std::string_view worldspaceEditorId,
        std::int32_t cellX,
        std::int32_t cellY,
        const CgidFile& file,
        std::size_t documentCount)
    {
        ++progress_.filesAttempted;
        CgidOutputPublishResult result;
        const auto fail = [&](std::string error) {
            ++progress_.filesFailed;
            result.progress = progress_;
            result.error = std::move(error);
            return result;
        };

        const auto filename = BuildGrassCacheFilename(
            worldspaceEditorId, cellX, cellY);
        if (!filename) {
            return fail("unsafe CGID filename: " + filename.error);
        }
        result.filename = filename.filename;
        if (const auto directoryError =
                ValidatePreparedDirectory(directory_);
            !directoryError.empty()) {
            return fail("output Grass directory is no longer safe: " +
                directoryError);
        }

        const auto published = WriteCgidFileAtomically(
            directory_ / filename.filename,
            file,
            WriteModeForPolicy(policy_),
            documentCount);
        if (!published) {
            return fail(published.error);
        }
        ++progress_.filesPublished;
        AddPublishedBytes(progress_, published.value);
        result.bytesPublished = published.value;
        result.progress = progress_;
        return result;
    }

    CgidResult<StagedCgidFile> CgidOutputRun::Stage(
        std::string_view worldspaceEditorId,
        std::int32_t cellX,
        std::int32_t cellY,
        const CgidFile& file,
        std::size_t documentCount) const
    {
        CgidResult<StagedCgidFile> result;
        const auto filename = BuildGrassCacheFilename(
            worldspaceEditorId, cellX, cellY);
        if (!filename) {
            result.error = "unsafe CGID filename: " + filename.error;
            return result;
        }
        if (const auto directoryError =
                ValidatePreparedDirectory(directory_);
            !directoryError.empty()) {
            result.error = "output Grass directory is no longer safe: " +
                directoryError;
            return result;
        }
        const auto& staging = Staging();
        if (!staging.empty()) {
            std::error_code error;
            const auto status = std::filesystem::symlink_status(staging, error);
            if (error || !std::filesystem::is_directory(status) ||
                std::filesystem::is_symlink(status)) {
                result.error = "output staging directory is no longer safe";
                return result;
            }
        }
        const auto encoded = EncodeCgid(file);
        if (!encoded) {
            result.error = "could not encode CGID: " + encoded.error;
            return result;
        }
        return StageEncodedCgidFile(
            directory_ / filename.filename,
            file,
            encoded.value,
            WriteModeForPolicy(policy_),
            documentCount,
            staging);
    }

    CgidOutputPublishResult CgidOutputRun::Commit(
        CgidResult<StagedCgidFile>& staged,
        std::string_view worldspaceEditorId,
        std::int32_t cellX,
        std::int32_t cellY)
    {
        ++progress_.filesAttempted;
        CgidOutputPublishResult result;
        const auto fail = [&](std::string error) {
            ++progress_.filesFailed;
            result.progress = progress_;
            result.error = std::move(error);
            return result;
        };
        const auto filename = BuildGrassCacheFilename(
            worldspaceEditorId, cellX, cellY);
        if (!filename) {
            return fail("unsafe CGID filename: " + filename.error);
        }
        result.filename = filename.filename;
        if (!staged) {
            return fail(staged.error);
        }
        if (const auto directoryError =
                ValidatePreparedDirectory(directory_);
            !directoryError.empty()) {
            return fail("output Grass directory is no longer safe: " +
                directoryError);
        }
        // Staged in the staging directory: in create-new mode the no-replace
        // rename is the destination check.
        const auto published = CommitStagedCgidFile(
            staged.value, WriteModeForPolicy(policy_),
            staged.value.Temporary().parent_path() != staging_ || staging_.empty());
        if (!published) {
            return fail(published.error);
        }
        ++progress_.filesPublished;
        AddPublishedBytes(progress_, published.value);
        result.bytesPublished = published.value;
        result.progress = progress_;
        return result;
    }

    CgidOutputPublishResult CgidOutputRun::ReuseIdentical(
        std::string_view worldspaceEditorId,
        std::int32_t cellX,
        std::int32_t cellY,
        const CgidFile& file)
    {
        CgidOutputPublishResult result;
        const auto fail = [&](std::string error) {
            ++progress_.filesRevalidationFailed;
            result.progress = progress_;
            result.error = std::move(error);
            return result;
        };
        try {
        if (policy_ != CgidOutputRunPolicy::resumeIdentical) {
            return fail("identical reuse requires resume-identical output policy");
        }
        const auto filename = BuildGrassCacheFilename(
            worldspaceEditorId, cellX, cellY);
        if (!filename) {
            return fail("unsafe CGID filename: " + filename.error);
        }
        result.filename = filename.filename;
        if (const auto directoryError =
                ValidatePreparedDirectory(directory_);
            !directoryError.empty()) {
            return fail("output Grass directory is no longer safe: " +
                directoryError);
        }
        const auto encoded = EncodeCgid(file);
        if (!encoded) {
            return fail("could not encode CGID for resume comparison: " +
                encoded.error);
        }
        const auto identity = CompareExistingCgidFile(
            directory_ / filename.filename,
            encoded.value);
        if (!identity) {
            std::string reason = identity.error;
            if (reason.empty()) {
                switch (identity.status) {
                case CgidFileIdentityStatus::missing:
                    reason = "resume-identical CGID disappeared";
                    break;
                case CgidFileIdentityStatus::mismatch:
                    reason = "resume-identical CGID bytes differ from canonical output";
                    break;
                case CgidFileIdentityStatus::unsafe:
                    reason = "resume-identical CGID is not a regular non-symlink file";
                    break;
                case CgidFileIdentityStatus::identical:
                    reason = "resume-identical comparison failed";
                    break;
                case CgidFileIdentityStatus::readError:
                    reason = "could not compare resume-identical CGID";
                    break;
                }
            }
            return fail(std::move(reason));
        }
        ++progress_.filesReused;
        AddReusedBytes(progress_, encoded.value.size());
        result.bytesReused = encoded.value.size();
        result.progress = progress_;
        return result;
        } catch (const std::bad_alloc&) {
            return fail("allocation failure during resume-identical validation");
        }
    }

    CgidOutputRunResult PrepareCgidOutputRun(
        const std::filesystem::path& grassDirectory,
        CgidWriteMode writeMode)
    {
        if (!IsValidWriteMode(writeMode)) {
            CgidOutputRunResult result;
            result.error = "unknown CGID output write mode";
            return result;
        }
        return PrepareCgidOutputRun(
            grassDirectory,
            PolicyForWriteMode(writeMode));
    }

    CgidOutputRunResult PrepareCgidOutputRun(
        const std::filesystem::path& grassDirectory,
        CgidOutputRunPolicy policy)
    {
        CgidOutputRunResult result;
        if (!IsValidPolicy(policy)) {
            result.error = "unknown CGID output policy";
            return result;
        }
        if (const auto syntax = ValidatePathSyntax(grassDirectory);
            !syntax.empty()) {
            result.error = syntax;
            return result;
        }
        if (const auto parentError =
                ValidateExistingDirectoryChain(grassDirectory, false);
            !parentError.empty()) {
            result.error = parentError;
            return result;
        }

        std::error_code statusError;
        const auto status = std::filesystem::symlink_status(
            grassDirectory, statusError);
        if (!statusError && std::filesystem::exists(status)) {
            if (std::filesystem::is_symlink(status)) {
                result.error = "output Grass directory is a symbolic link";
                return result;
            }
            if (!std::filesystem::is_directory(status)) {
                result.error = "output Grass path exists and is not a directory";
                return result;
            }
        } else if (!IsNotFound(status, statusError)) {
            result.error = "could not inspect output Grass directory: " +
                statusError.message();
            return result;
        } else {
            std::error_code createError;
            if (!std::filesystem::create_directory(
                    grassDirectory, createError) || createError) {
                result.error = "could not create output Grass directory";
                if (createError) {
                    result.error += ": " + createError.message();
                }
                return result;
            }
            result.directoryCreated = true;
        }

        if (const auto prepared = ValidatePreparedDirectory(grassDirectory);
            !prepared.empty()) {
            result.error = prepared;
            return result;
        }
        try {
            result.run = CgidOutputRunCreateAccess::Create(
                grassDirectory, policy);
        } catch (const std::bad_alloc&) {
            result.error = "could not allocate output run";
            return result;
        }
        return result;
    }

    std::string ValidateCgidOutputRunPath(
        const std::filesystem::path& grassDirectory)
    {
        if (const auto syntax = ValidatePathSyntax(grassDirectory);
            !syntax.empty()) {
            return syntax;
        }
        return ValidateExistingDirectoryChain(grassDirectory, false);
    }
}
