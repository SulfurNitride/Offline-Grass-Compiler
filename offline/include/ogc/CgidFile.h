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
