#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    struct PluginRecord
    {
        std::uint32_t type{};
        std::uint32_t formId{};
        std::uint32_t flags{};
        std::size_t dataOffset{};
        std::uint32_t dataSize{};
        std::uint32_t worldspaceFormId{};
        std::uint32_t cellFormId{};
        std::uint32_t cellChildGroupType{};
    };

    struct PluginIndex
    {
        std::vector<PluginRecord> records;
        std::size_t groupCount{};
        std::size_t maximumGroupDepth{};
    };

    struct PluginScanResult
    {
        PluginIndex index;
        std::string error;
        std::size_t errorOffset{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    [[nodiscard]] PluginScanResult ScanPlugin(
        std::span<const std::byte> bytes);
    [[nodiscard]] std::string FourCC(std::uint32_t value);
}
