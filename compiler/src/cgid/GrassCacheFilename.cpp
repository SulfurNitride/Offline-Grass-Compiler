#include "ogc/cgid/GrassCacheFilename.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

namespace ogc
{
    namespace
    {
        std::string FormatCellCoordinate(std::int32_t coordinate)
        {
            const bool negative = coordinate < 0;
            const auto magnitude = negative ?
                static_cast<std::uint64_t>(
                    -static_cast<std::int64_t>(coordinate)) :
                static_cast<std::uint64_t>(coordinate);
            auto digits = std::to_string(magnitude);
            const std::size_t minimumDigits = negative ? 3 : 4;
            if (digits.size() < minimumDigits) {
                digits.insert(
                    digits.begin(),
                    minimumDigits - digits.size(),
                    '0');
            }
            return negative ? '-' + digits : digits;
        }

        bool IsDotName(std::string_view value) noexcept
        {
            return !value.empty() && std::ranges::all_of(
                value,
                [](char byte) { return byte == '.'; });
        }

        bool IsControlByte(unsigned char byte) noexcept
        {
            return byte < 0x20u || byte == 0x7Fu;
        }

        bool IsPathSyntaxByte(unsigned char byte) noexcept
        {
            switch (byte) {
            case '/':
            case '\\':
            case ':':
            case '<':
            case '>':
            case '"':
            case '|':
            case '?':
            case '*':
                return true;
            default:
                return false;
            }
        }
    }

    GrassCacheFilenameResult BuildGrassCacheFilename(
        std::string_view worldspaceEditorId,
        std::int32_t cellX,
        std::int32_t cellY)
    {
        if (worldspaceEditorId.empty()) {
            return { {}, "worldspace EDID is empty" };
        }
        if (IsDotName(worldspaceEditorId)) {
            return { {}, "worldspace EDID is a dot name" };
        }
        for (const unsigned char byte : worldspaceEditorId) {
            if (IsControlByte(byte)) {
                return { {}, "worldspace EDID contains a control byte" };
            }
            if (IsPathSyntaxByte(byte)) {
                return { {}, "worldspace EDID contains path syntax" };
            }
        }

        std::string filename(worldspaceEditorId);
        filename += 'x';
        filename += FormatCellCoordinate(cellX);
        filename += 'y';
        filename += FormatCellCoordinate(cellY);
        filename += ".cgid";
        return { std::move(filename), {} };
    }
}
