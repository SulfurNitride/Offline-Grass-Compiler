#include "ogc/GrassRecords.h"
#include "ogc/PluginScanner.h"
#include "ogc/RecordReader.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    constexpr std::uint32_t Type(std::string_view value) noexcept
    {
        return static_cast<std::uint32_t>(value[0]) |
            (static_cast<std::uint32_t>(value[1]) << 8u) |
            (static_cast<std::uint32_t>(value[2]) << 16u) |
            (static_cast<std::uint32_t>(value[3]) << 24u);
    }

    constexpr auto kLtex = Type("LTEX");
    constexpr auto kTxst = Type("TXST");
    constexpr auto kWorldspace = Type("WRLD");
    constexpr auto kK0 = 0x801u;
    constexpr auto kTxst0 = 0x804u;

    void Require(bool condition, std::string_view message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    std::vector<std::byte> Read(const std::filesystem::path& path)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        Require(static_cast<bool>(stream), "v7 fixture opens");
        const auto end = stream.tellg();
        Require(end > 0, "v7 fixture is nonempty");
        std::vector<std::byte> bytes(static_cast<std::size_t>(end));
        stream.seekg(0, std::ios::beg);
        stream.read(reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        Require(static_cast<bool>(stream), "v7 fixture reads completely");
        return bytes;
    }

    std::vector<std::byte> ExactSubrecordData(
        std::span<const std::byte> payload,
        std::uint32_t type,
        std::size_t expectedCount,
        std::string_view message)
    {
        const auto scan = ogc::ScanSubrecords(payload);
        Require(static_cast<bool>(scan), "v7 exact subrecords scan");
        std::vector<std::byte> result;
        std::size_t count = 0u;
        for (const auto& subrecord : scan.subrecords) {
            if (subrecord.type != type) {
                continue;
            }
            ++count;
            if (count == 1u) {
                result.assign(
                    payload.begin() + static_cast<std::ptrdiff_t>(subrecord.dataOffset),
                    payload.begin() + static_cast<std::ptrdiff_t>(
                        subrecord.dataOffset + subrecord.dataSize));
            }
        }
        Require(count == expectedCount, message);
        return result;
    }

    std::vector<std::byte> Text(std::string_view value)
    {
        std::vector<std::byte> result;
        result.reserve(value.size() + 1u);
        for (const auto character : value) {
            result.push_back(static_cast<std::byte>(
                static_cast<unsigned char>(character)));
        }
        result.push_back(std::byte{});
        return result;
    }

    std::uint32_t DecodeU32(std::span<const std::byte> bytes)
    {
        Require(bytes.size() == sizeof(std::uint32_t), "four-byte v7 FormID payload");
        return static_cast<std::uint32_t>(std::to_integer<unsigned char>(bytes[0])) |
            (static_cast<std::uint32_t>(std::to_integer<unsigned char>(bytes[1])) << 8u) |
            (static_cast<std::uint32_t>(std::to_integer<unsigned char>(bytes[2])) << 16u) |
            (static_cast<std::uint32_t>(std::to_integer<unsigned char>(bytes[3])) << 24u);
    }
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "usage: offline_land_texture_selection_fixture_v7_parser_tests FIXTURE.esp\n";
        return EXIT_FAILURE;
    }
    const auto bytes = Read(argv[1]);
    Require(bytes.size() <= 1024u * 1024u, "v7 fixture remains bounded");
    const auto scan = ogc::ScanPlugin(bytes);
    Require(static_cast<bool>(scan), "production scanner accepts v7 fixture");
    Require(scan.index.groupCount == 23u && scan.index.maximumGroupDepth == 5u,
        "v7 group hierarchy remains bounded");

    std::map<std::uint32_t, const ogc::PluginRecord*> textureSets;
    for (const auto& record : scan.index.records) {
        if (record.type != kTxst) {
            continue;
        }
        Require(record.formId >= kTxst0 && record.formId <= kTxst0 + 2u,
            "v7 TXST FormID is controlled");
        Require(textureSets.emplace(record.formId, &record).second,
            "v7 TXST FormID is unique");
        const auto payload = ogc::ReadRecordPayload(bytes, record);
        Require(static_cast<bool>(payload), "v7 TXST payload reads");
        const auto subrecords = ogc::ScanSubrecords(payload.bytes);
        Require(static_cast<bool>(subrecords) && subrecords.subrecords.size() == 3u,
            "v7 TXST has exactly EDID, OBND, TX00");
        Require(subrecords.subrecords[0].type == Type("EDID") &&
                subrecords.subrecords[1].type == Type("OBND") &&
                subrecords.subrecords[2].type == Type("TX00"),
            "v7 TXST subrecord order is exact");
        const auto index = record.formId - kTxst0;
        const auto label = std::string("K") + std::to_string(index);
        Require(ExactSubrecordData(payload.bytes, Type("EDID"), 1u,
                    "v7 TXST EDID is unique") == Text("OGC_V5_TXST_" + label),
            "v7 TXST EDID retains the v5 identity");
        const auto bounds = ExactSubrecordData(payload.bytes, Type("OBND"), 1u,
            "v7 TXST OBND is unique");
        Require(bounds.size() == 12u && std::all_of(bounds.begin(), bounds.end(),
            [](std::byte value) { return value == std::byte{}; }),
            "v7 TXST OBND remains zeroed");
        const auto path = ExactSubrecordData(payload.bytes, Type("TX00"), 1u,
            "v7 TXST TX00 is unique");
        const auto expected = std::string("textures\\ogc\\land_v7_") +
            std::string("k") + std::string(1, static_cast<char>('0' + index)) + ".dds";
        Require(path == Text(expected), "v7 TX00 path is exact and terminated");
    }
    Require(textureSets.size() == 3u, "v7 has exactly three TXST records");

    std::array<bool, 3u> seenTextures{};
    std::size_t textureCount = 0u;
    std::size_t worldspaceCount = 0u;
    for (const auto& record : scan.index.records) {
        if (record.type == kWorldspace) {
            ++worldspaceCount;
        }
        if (record.type != kLtex || record.formId < kK0 || record.formId > kK0 + 2u) {
            continue;
        }
        ++textureCount;
        const auto index = record.formId - kK0;
        Require(!seenTextures[index], "v7 LTEX FormID is unique");
        seenTextures[index] = true;
        const auto payload = ogc::ReadRecordPayload(bytes, record);
        Require(static_cast<bool>(payload), "v7 LTEX payload reads");
        const auto decoded = ogc::DecodeLandscapeTextureRecord(payload.bytes, record);
        Require(static_cast<bool>(decoded) && decoded.value.grasses.empty(),
            "v7 LTEX payload decodes");
        const auto subrecords = ogc::ScanSubrecords(payload.bytes);
        Require(static_cast<bool>(subrecords) && subrecords.subrecords.size() == 3u,
            "v7 LTEX has exactly EDID, SNAM, TNAM");
        Require(subrecords.subrecords[0].type == Type("EDID") &&
                subrecords.subrecords[1].type == Type("SNAM") &&
                subrecords.subrecords[2].type == Type("TNAM"),
            "v7 LTEX subrecord order is exact");
        const auto label = std::string("K") + std::to_string(index);
        Require(ExactSubrecordData(payload.bytes, Type("EDID"), 1u,
                    "v7 LTEX EDID is unique") == Text("OGC_V5_" + label),
            "v7 LTEX EDID retains the v5 identity");
        const auto scalar = ExactSubrecordData(payload.bytes, Type("SNAM"), 1u,
            "v7 LTEX SNAM is unique");
        Require(scalar.size() == 1u && std::to_integer<unsigned char>(scalar[0]) ==
            std::array<unsigned char, 3>{ 17u, 34u, 51u }[index],
            "v7 LTEX SNAM fingerprint is exact");
        const auto target = DecodeU32(ExactSubrecordData(payload.bytes, Type("TNAM"), 1u,
            "v7 LTEX TNAM is unique"));
        Require(target == kTxst0 + index && textureSets.contains(target),
            "v7 LTEX TNAM target is an admitted TXST");
    }
    Require(textureCount == 3u && worldspaceCount == 1u &&
            std::all_of(seenTextures.begin(), seenTextures.end(),
                [](bool value) { return value; }),
        "v7 has exactly three LTEX records and one WRLD");
    std::cout << "LandTextureSelectionFixtureV7ParserTests: production parser round-trip passed\n";
    return EXIT_SUCCESS;
}
