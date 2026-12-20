#pragma once

#include "ogc/Cgid.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace ogc
{
    enum class CgidFileIdentityStatus : std::uint8_t
    {
        missing,
        identical,
        mismatch,
        unsafe,
        readError,
    };

    struct CgidFileIdentityResult
    {
        CgidFileIdentityStatus status{
            CgidFileIdentityStatus::readError
        };
        std::size_t expectedBytes{};
        std::size_t observedBytes{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == CgidFileIdentityStatus::identical;
        }
    };

    enum class CgidWriteMode : std::uint8_t
    {
        createNew,
        replaceExisting,
    };

    // Compares an existing final leaf to the supplied canonical bytes without
    // allocating from its reported size. Symlinks and non-regular files are
    // unsafe; a missing leaf is distinct from a byte mismatch.
    [[nodiscard]] CgidFileIdentityResult CompareExistingCgidFile(
        const std::filesystem::path& path,
        std::span<const std::byte> expectedBytes);

    // A verified temporary CGID (beside its destination or in a staging
    // directory on the same volume), not yet published.
    // Move-only; destroying an uncommitted one removes the temporary file.
    class StagedCgidFile
    {
    public:
        StagedCgidFile() = default;
        StagedCgidFile(std::filesystem::path temporary,
            std::filesystem::path destination, std::size_t bytes) noexcept;
        StagedCgidFile(StagedCgidFile&& other) noexcept;
        StagedCgidFile& operator=(StagedCgidFile&& other) noexcept;
        StagedCgidFile(const StagedCgidFile&) = delete;
        StagedCgidFile& operator=(const StagedCgidFile&) = delete;
        ~StagedCgidFile();

        [[nodiscard]] const std::filesystem::path& Temporary() const noexcept { return temporary_; }
        [[nodiscard]] const std::filesystem::path& Destination() const noexcept { return destination_; }
        [[nodiscard]] std::size_t Bytes() const noexcept { return bytes_; }
        // After a successful publish: nothing left to remove.
        void Release() noexcept { temporary_.clear(); }

    private:
        void Remove() noexcept;

        std::filesystem::path temporary_;
        std::filesystem::path destination_;
        std::size_t bytes_{};
    };

    // The first half of WriteEncodedCgidFileAtomically: checks the
    // destination, writes the temporary file and verifies it (reread, decode,
    // round trip). Safe to run for different destinations in parallel.
    //
    // With a staging directory (on the destination's volume) the temporary
    // file is written there, and in create-new mode the destination is not
    // looked up: the commit's rename refuses an existing one atomically.
    // Under Wine every lookup of a name that does not exist scans the whole
    // directory, so this keeps a large Grass folder from being scanned
    // several times per file.
    [[nodiscard]] CgidResult<StagedCgidFile> StageEncodedCgidFile(
        const std::filesystem::path& destination,
        const CgidFile& expectedFile,
        std::span<const std::byte> encodedBytes,
        CgidWriteMode mode = CgidWriteMode::createNew,
        std::size_t documentCount = 1,
        const std::filesystem::path& stagingDirectory = {});

    // The second half: checks the destination again (unless checkDestination
    // is false, in create-new mode only) and publishes the staged file
    // atomically. Returns the bytes published.
    [[nodiscard]] CgidResult<std::size_t> CommitStagedCgidFile(
        StagedCgidFile& staged,
        CgidWriteMode mode = CgidWriteMode::createNew,
        bool checkDestination = true);

    [[nodiscard]] CgidResult<std::size_t> WriteCgidFileAtomically(
        const std::filesystem::path& destination,
        const CgidFile& file,
        CgidWriteMode mode = CgidWriteMode::createNew,
        std::size_t documentCount = 1);

    // documentCount > 1 writes the same document back to back, as the engine
    // does when bGenerateGrassDataFiles generates a cell again: its writer
    // appends another document to the existing leaf.
    //
    // This overload is the validated delivery boundary for callers that encode
    // or stream elsewhere. The supplied bytes must be the canonical encoding of
    // expectedFile or the temporary file is removed without publishing it.
    [[nodiscard]] CgidResult<std::size_t> WriteEncodedCgidFileAtomically(
        const std::filesystem::path& destination,
        const CgidFile& expectedFile,
        std::span<const std::byte> encodedBytes,
        CgidWriteMode mode = CgidWriteMode::createNew,
        std::size_t documentCount = 1);
}
