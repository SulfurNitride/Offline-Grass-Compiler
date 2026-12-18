#include "ogc/GrassRecords.h"
#include "ogc/PluginScanner.h"
#include "ogc/RecordReader.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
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
    constexpr auto kWorldspace = Type("WRLD");
    constexpr std::uint32_t kK0 = 0x801u;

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
        Require(static_cast<bool>(stream), "v4 fixture opens");
        const auto end = stream.tellg();
        Require(end > 0, "v4 fixture is nonempty");
        std::vector<std::byte> bytes(static_cast<std::size_t>(end));
        stream.seekg(0, std::ios::beg);
        stream.read(reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        Require(static_cast<bool>(stream), "v4 fixture reads completely");
        return bytes;
    }

    std::vector<std::byte> SubrecordData(
        std::span<const std::byte> payload,
        std::uint32_t type)
    {
        const auto scan = ogc::ScanSubrecords(payload);
        Require(static_cast<bool>(scan), "v4 LTEX subrecords scan");
        for (const auto& subrecord : scan.subrecords) {
            if (subrecord.type == type) {
                return std::vector<std::byte>(
                    payload.begin() + static_cast<std::ptrdiff_t>(subrecord.dataOffset),
                    payload.begin() + static_cast<std::ptrdiff_t>(subrecord.dataOffset + subrecord.dataSize));
            }
        }
        return {};
    }
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "usage: offline_land_texture_selection_fixture_v4_parser_tests FIXTURE.esp\n";
        return EXIT_FAILURE;
    }
    const auto bytes = Read(argv[1]);
    Require(bytes.size() <= 1024u * 1024u, "v4 fixture remains bounded");
    const auto scan = ogc::ScanPlugin(bytes);
    Require(static_cast<bool>(scan), "production scanner accepts v4 fixture");
    Require(scan.index.groupCount == 22u && scan.index.maximumGroupDepth == 5u,
        "v4 group hierarchy remains the frozen shape");
    std::size_t textureCount = 0;
    std::size_t worldspaceCount = 0;
    for (const auto& record : scan.index.records) {
        if (record.type == kWorldspace) {
            ++worldspaceCount;
        }
        if (record.type != kLtex || record.formId < kK0 || record.formId > kK0 + 2u) {
            continue;
        }
        ++textureCount;
        const auto payload = ogc::ReadRecordPayload(bytes, record);
        Require(static_cast<bool>(payload), "v4 LTEX payload reads");
        const auto decoded = ogc::DecodeLandscapeTextureRecord(payload.bytes, record);
        Require(static_cast<bool>(decoded) && decoded.value.grasses.empty(),
            "v4 LTEX payload decodes without links");
        const auto scalar = SubrecordData(payload.bytes, Type("SNAM"));
        Require(scalar.size() == 1u && std::to_integer<unsigned char>(scalar[0]) ==
                std::array<unsigned char, 3>{ 17u, 34u, 51u }[record.formId - kK0],
            "v4 LTEX SNAM scalar fingerprint round-trips");
    }
    Require(textureCount == 3u && worldspaceCount == 1u,
        "v4 has exactly three LTEX records and one WRLD");
    std::cout << "LandTextureSelectionFixtureV4ParserTests: production parser round-trip passed\n";
    return EXIT_SUCCESS;
}
