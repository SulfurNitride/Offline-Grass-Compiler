#include "ogc/PluginScanner.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kHeaderSize = 24;
        constexpr std::size_t kMaximumGroupDepth = 64;
        constexpr std::uint32_t kGroupType = 0x50555247u;

        std::uint32_t ReadU32(
            std::span<const std::byte> bytes,
            std::size_t offset) noexcept
        {
            std::uint32_t value{};
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }

        bool AddWithoutOverflow(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left > std::numeric_limits<std::size_t>::max() - right) {
                return false;
            }
            result = left + right;
            return true;
        }

        bool ScanRange(
            std::span<const std::byte> bytes,
            std::size_t begin,
            std::size_t end,
            std::size_t depth,
            std::uint32_t worldspaceFormId,
            std::uint32_t cellFormId,
            std::uint32_t cellChildGroupType,
            PluginScanResult& result)
        {
            if (depth > kMaximumGroupDepth) {
                result.error = "group nesting exceeds safety limit";
                result.errorOffset = begin;
                return false;
            }
            result.index.maximumGroupDepth =
                (std::max)(result.index.maximumGroupDepth, depth);

            auto cursor = begin;
            while (cursor < end) {
                std::size_t headerEnd{};
                if (!AddWithoutOverflow(cursor, kHeaderSize, headerEnd) ||
                    headerEnd > end) {
                    result.error = "truncated record or group header";
                    result.errorOffset = cursor;
                    return false;
                }

                const auto type = ReadU32(bytes, cursor);
                const auto size = ReadU32(bytes, cursor + 4);
                std::size_t itemEnd{};
                if (type == kGroupType) {
                    if (size < kHeaderSize ||
                        !AddWithoutOverflow(cursor, size, itemEnd) ||
                        itemEnd > end) {
                        result.error = "invalid group size";
                        result.errorOffset = cursor;
                        return false;
                    }
                    ++result.index.groupCount;
                    const auto label = ReadU32(bytes, cursor + 8);
                    const auto groupType = ReadU32(bytes, cursor + 12);
                    auto childWorldspace = worldspaceFormId;
                    auto childCell = cellFormId;
                    auto childCellGroupType = cellChildGroupType;
                    if (groupType == 1) {
                        childWorldspace = label;
                        childCell = 0;
                        childCellGroupType = 0;
                    } else if (groupType == 6) {
                        childCell = label;
                        childCellGroupType = 0;
                    } else if (
                        groupType == 8 || groupType == 9 ||
                        groupType == 10) {
                        childCell = label;
                        childCellGroupType = groupType;
                    }
                    if (!ScanRange(
                            bytes,
                            headerEnd,
                            itemEnd,
                            depth + 1,
                            childWorldspace,
                            childCell,
                            childCellGroupType,
                            result)) {
                        return false;
                    }
                } else {
                    if (!AddWithoutOverflow(headerEnd, size, itemEnd) ||
                        itemEnd > end) {
                        result.error = "record payload exceeds containing range";
                        result.errorOffset = cursor;
                        return false;
                    }
                    result.index.records.push_back(PluginRecord{
                        type,
                        ReadU32(bytes, cursor + 12),
                        ReadU32(bytes, cursor + 8),
                        headerEnd,
                        size,
                        worldspaceFormId,
                        cellFormId,
                        cellChildGroupType,
                    });
                }
                cursor = itemEnd;
            }
            return true;
        }
    }

    PluginScanResult ScanPlugin(std::span<const std::byte> bytes)
    {
        PluginScanResult result{};
        if (bytes.empty()) {
            result.error = "plugin is empty";
            return result;
        }
        ScanRange(bytes, 0, bytes.size(), 0, 0, 0, 0, result);
        return result;
    }

    std::string FourCC(std::uint32_t value)
    {
        std::array<char, 4> characters{};
        std::memcpy(characters.data(), &value, characters.size());
        for (auto& character : characters) {
            const auto byte = static_cast<unsigned char>(character);
            if (byte < 0x20u || byte > 0x7Eu) {
                character = '?';
            }
        }
        return std::string(characters.data(), characters.size());
    }
}
