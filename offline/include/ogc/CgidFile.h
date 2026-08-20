#pragma once

#include "ogc/Cgid.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

namespace ogc
{
    enum class CgidWriteMode : std::uint8_t
    {
        createNew,
        replaceExisting,
    };

    [[nodiscard]] CgidResult<std::size_t> WriteCgidFileAtomically(
        const std::filesystem::path& destination,
        const CgidFile& file,
        CgidWriteMode mode = CgidWriteMode::createNew);

    // This overload is the validated delivery boundary for callers that encode
    // or stream elsewhere. The supplied bytes must be the canonical encoding of
    // expectedFile or the temporary file is removed without publishing it.
    [[nodiscard]] CgidResult<std::size_t> WriteEncodedCgidFileAtomically(
        const std::filesystem::path& destination,
        const CgidFile& expectedFile,
        std::span<const std::byte> encodedBytes,
        CgidWriteMode mode = CgidWriteMode::createNew);
}
