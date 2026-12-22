#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ogc
{
    struct GrassCacheFilenameResult
    {
        std::string filename;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    [[nodiscard]] GrassCacheFilenameResult BuildGrassCacheFilename(
        std::string_view worldspaceEditorId,
        std::int32_t cellX,
        std::int32_t cellY);
}
