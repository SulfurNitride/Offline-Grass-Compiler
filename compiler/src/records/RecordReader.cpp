#include "ogc/records/RecordReader.h"

#include <cstring>
#include <limits>

#include <zlib.h>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kExtendedSizeType = 0x58585858u;

        std::uint16_t ReadU16(
            std::span<const std::byte> bytes,
            std::size_t offset) noexcept
        {
            std::uint16_t value{};
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }

        std::uint32_t ReadU32(
            std::span<const std::byte> bytes,
            std::size_t offset) noexcept
        {
            std::uint32_t value{};
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }
    }

    RecordPayloadResult ReadRecordPayload(
        std::span<const std::byte> plugin,
        const PluginRecord& record)
    {
        RecordPayloadResult result{};
        if (record.dataOffset > plugin.size() ||
            record.dataSize > plugin.size() - record.dataOffset) {
            result.error = "record payload lies outside plugin";
            return result;
        }
        const auto raw = plugin.subspan(record.dataOffset, record.dataSize);
        if ((record.flags & kCompressedRecordFlag) == 0) {
            result.bytes.assign(raw.begin(), raw.end());
            return result;
        }
        if (raw.size() < sizeof(std::uint32_t)) {
            result.error = "compressed record lacks decompressed-size prefix";
            return result;
        }

        const auto expectedSize = ReadU32(raw, 0);
        if (expectedSize > kMaximumRecordPayloadSize) {
            result.error = "decompressed record exceeds safety limit";
            return result;
        }
        result.bytes.resize(expectedSize);
        uLongf actualSize = static_cast<uLongf>(result.bytes.size());
        const auto* source = reinterpret_cast<const Bytef*>(
            raw.data() + sizeof(std::uint32_t));
        const auto sourceSize = static_cast<uLong>(
            raw.size() - sizeof(std::uint32_t));
        auto* destination = reinterpret_cast<Bytef*>(result.bytes.data());
        const auto status = uncompress(
            destination,
            &actualSize,
            source,
            sourceSize);
        if (status != Z_OK || actualSize != expectedSize) {
            result.bytes.clear();
            result.error = "zlib decompression failed or produced unexpected size";
        }
        return result;
    }

    SubrecordScanResult ScanSubrecords(std::span<const std::byte> payload)
    {
        SubrecordScanResult result{};
        auto cursor = std::size_t{ 0 };
        while (cursor < payload.size()) {
            if (payload.size() - cursor < 6) {
                result.error = "truncated subrecord header";
                result.errorOffset = cursor;
                return result;
            }
            auto type = ReadU32(payload, cursor);
            auto size = static_cast<std::uint32_t>(ReadU16(payload, cursor + 4));
            cursor += 6;

            if (type == kExtendedSizeType) {
                if (size != 4 || payload.size() - cursor < 10) {
                    result.error = "invalid XXXX extended-size subrecord";
                    result.errorOffset = cursor - 6;
                    return result;
                }
                size = ReadU32(payload, cursor);
                cursor += 4;
                type = ReadU32(payload, cursor);
                cursor += 6;
            }

            if (size > payload.size() - cursor) {
                result.error = "subrecord payload exceeds record";
                result.errorOffset = cursor;
                return result;
            }
            result.subrecords.push_back(Subrecord{ type, cursor, size });
            cursor += size;
        }
        return result;
    }
}
