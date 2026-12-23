#include "ogc/records/GrassRecords.h"

#include "ogc/records/RecordReader.h"

#include <cstring>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kEditorId = 0x44494445u;
        constexpr std::uint32_t kObjectBounds = 0x444E424Fu;
        constexpr std::uint32_t kModel = 0x4C444F4Du;
        constexpr std::uint32_t kData = 0x41544144u;
        constexpr std::uint32_t kIcon = 0x4E4F4349u;
        constexpr std::uint32_t kGrassLink = 0x4D414E47u;
        constexpr std::size_t kGrassDataSize = 32;

        template <class T>
        T Read(std::span<const std::byte> bytes, std::size_t offset) noexcept
        {
            T value{};
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }

        std::string ReadString(std::span<const std::byte> bytes)
        {
            auto length = bytes.size();
            while (length != 0 && bytes[length - 1] == std::byte{ 0 }) {
                --length;
            }
            return std::string(
                reinterpret_cast<const char*>(bytes.data()),
                length);
        }
    }

    DecodeResult<GrassRecord> DecodeGrassRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record)
    {
        DecodeResult<GrassRecord> result{};
        result.value.formId = record.formId;
        const auto scan = ScanSubrecords(payload);
        if (!scan) {
            result.error = scan.error;
            return result;
        }

        bool foundData = false;
        bool foundObjectBounds = false;
        for (const auto& subrecord : scan.subrecords) {
            const auto data = payload.subspan(
                subrecord.dataOffset,
                subrecord.dataSize);
            if (subrecord.type == kEditorId) {
                result.value.editorId = ReadString(data);
            } else if (subrecord.type == kObjectBounds) {
                if (foundObjectBounds || data.size() != 12u) {
                    result.error =
                        "GRAS OBND must occur at most once with 12 bytes";
                    return result;
                }
                GrassObjectBounds bounds;
                for (std::size_t axis = 0; axis < 3u; ++axis) {
                    bounds.minimum[axis] = Read<std::int16_t>(
                        data, axis * sizeof(std::int16_t));
                    bounds.maximum[axis] = Read<std::int16_t>(
                        data, (axis + 3u) * sizeof(std::int16_t));
                }
                result.value.objectBounds = bounds;
                foundObjectBounds = true;
            } else if (subrecord.type == kModel) {
                result.value.model = ReadString(data);
            } else if (subrecord.type == kData) {
                if (foundData || data.size() != kGrassDataSize) {
                    result.error =
                        "GRAS DATA must occur once with exactly 32 bytes";
                    return result;
                }
                auto& grass = result.value.data;
                grass.density = Read<std::uint8_t>(data, 0);
                grass.minimumSlopeDegrees = Read<std::uint8_t>(data, 1);
                grass.maximumSlopeDegrees = Read<std::uint8_t>(data, 2);
                grass.unitsFromWater = Read<std::uint16_t>(data, 4);
                grass.waterState = Read<std::uint32_t>(data, 8);
                grass.positionRange = Read<float>(data, 12);
                grass.heightRange = Read<float>(data, 16);
                grass.colorRange = Read<float>(data, 20);
                grass.wavePeriod = Read<float>(data, 24);
                grass.flags = Read<std::uint8_t>(data, 28);
                foundData = true;
            }
        }
        if (!foundData) {
            result.error = "GRAS record has no DATA subrecord";
        }
        return result;
    }

    DecodeResult<LandscapeTextureRecord> DecodeLandscapeTextureRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record)
    {
        DecodeResult<LandscapeTextureRecord> result{};
        result.value.formId = record.formId;
        const auto scan = ScanSubrecords(payload);
        if (!scan) {
            result.error = scan.error;
            return result;
        }

        for (const auto& subrecord : scan.subrecords) {
            const auto data = payload.subspan(
                subrecord.dataOffset,
                subrecord.dataSize);
            if (subrecord.type == kEditorId) {
                result.value.editorId = ReadString(data);
            } else if (subrecord.type == kIcon) {
                result.value.texture = ReadString(data);
            } else if (subrecord.type == kGrassLink) {
                if (data.size() != sizeof(std::uint32_t)) {
                    result.error = "LTEX GNAM must contain exactly one FormID";
                    return result;
                }
                result.value.grasses.push_back(Read<std::uint32_t>(data, 0));
            }
        }
        return result;
    }
}
