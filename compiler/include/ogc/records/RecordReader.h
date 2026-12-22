#pragma once

#include "ogc/records/PluginScanner.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr std::uint32_t kCompressedRecordFlag = 0x00040000u;
    inline constexpr std::size_t kMaximumRecordPayloadSize =
        256u * 1024u * 1024u;

    struct RecordPayloadResult
    {
        std::vector<std::byte> bytes;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    struct Subrecord
    {
        std::uint32_t type{};
        std::size_t dataOffset{};
        std::uint32_t dataSize{};
    };

    struct SubrecordScanResult
    {
        std::vector<Subrecord> subrecords;
        std::string error;
        std::size_t errorOffset{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    [[nodiscard]] RecordPayloadResult ReadRecordPayload(
        std::span<const std::byte> plugin,
        const PluginRecord& record);
    [[nodiscard]] SubrecordScanResult ScanSubrecords(
        std::span<const std::byte> payload);
}
