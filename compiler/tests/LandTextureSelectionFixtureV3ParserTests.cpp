#include "ogc/records/LandscapeRecords.h"
#include "ogc/records/LoadOrder.h"
#include "ogc/records/PluginScanner.h"
#include "ogc/records/RecordReader.h"
#include "ogc/records/WorldspaceRecords.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <span>
#include <string_view>
#include <utility>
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

    constexpr auto kTes4 = Type("TES4");
    constexpr auto kHedr = Type("HEDR");
    constexpr auto kWorldspace = Type("WRLD");
    constexpr auto kCell = Type("CELL");
    constexpr auto kLand = Type("LAND");
    constexpr auto kLtex = Type("LTEX");
    constexpr auto kData = Type("DATA");
    constexpr auto kNormals = Type("VNML");
    constexpr auto kHeights = Type("VHGT");
    constexpr auto kColors = Type("VCLR");
    constexpr auto kBaseTexture = Type("BTXT");
    constexpr auto kAlphaTexture = Type("ATXT");
    constexpr auto kAlphaData = Type("VTXT");
    constexpr auto kTextureList = Type("VTEX");
    constexpr std::uint32_t kWorldspaceId = 0x000800u;
    constexpr std::uint32_t kCaseCellBase = 0x400001u;
    constexpr std::uint32_t kCaseLandBase = 0x500000u;
    constexpr std::uint32_t kNeighborCell = 0x410001u;
    constexpr std::uint32_t kNeighborLand = 0x510020u;
    constexpr std::uint32_t kK0 = 0x000801u;
    constexpr std::uint32_t kK1 = 0x000802u;
    constexpr std::uint32_t kK2 = 0x000803u;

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
        Require(static_cast<bool>(stream), "v3 fixture opens");
        const auto end = stream.tellg();
        Require(end > 0, "v3 fixture is nonempty");
        std::vector<std::byte> bytes(static_cast<std::size_t>(end));
        stream.seekg(0, std::ios::beg);
        stream.read(reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        Require(static_cast<bool>(stream), "v3 fixture reads completely");
        return bytes;
    }

    template <class T>
    T ReadValue(std::span<const std::byte> bytes, std::size_t offset)
    {
        T value{};
        Require(offset <= bytes.size() && sizeof(T) <= bytes.size() - offset,
            "v3 field lies inside payload");
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        return value;
    }

    std::vector<std::uint32_t> Types(std::span<const std::byte> payload)
    {
        const auto scan = ogc::ScanSubrecords(payload);
        Require(static_cast<bool>(scan), "v3 LAND subrecords scan");
        std::vector<std::uint32_t> result;
        for (const auto& subrecord : scan.subrecords)
            result.push_back(subrecord.type);
        return result;
    }

    void CheckLayer(
        const ogc::LandscapeLayer& layer,
        std::uint32_t texture,
        std::uint8_t quadrant,
        bool alpha,
        std::initializer_list<std::pair<std::uint16_t, float>> values)
    {
        Require(layer.textureFormId == texture && layer.quadrant == quadrant &&
                layer.layerNumber == 0u && layer.alphaLayer == alpha,
            "v3 LAND layer header round-trips");
        Require(layer.alpha.size() == values.size(),
            "v3 LAND VTXT entry count round-trips");
        std::size_t index = 0;
        for (const auto [position, opacity] : values) {
            Require(layer.alpha[index].position == position &&
                    layer.alpha[index].opacity == opacity,
                "v3 LAND VTXT position/opacity round-trips");
            ++index;
        }
    }

    void CheckFullCoverageLayer(
        const ogc::LandscapeLayer& layer,
        std::uint32_t texture,
        std::uint8_t quadrant,
        float opacity)
    {
        Require(layer.textureFormId == texture && layer.quadrant == quadrant &&
                layer.layerNumber == 0u && layer.alphaLayer,
            "v3 full-coverage LAND layer header round-trips");
        Require(layer.alpha.size() == ogc::kLandscapeAlphaCount,
            "v3 full-coverage LAND has all 289 VTXT entries");
        for (std::size_t index = 0; index < layer.alpha.size(); ++index) {
            Require(layer.alpha[index].position == index &&
                    layer.alpha[index].opacity == opacity,
                "v3 full-coverage VTXT positions and opacity round-trip");
        }
    }

    void CheckDuplicateVtxtLayer(const ogc::LandscapeLayer& layer)
    {
        Require(layer.textureFormId == kK1 && layer.quadrant == 0u &&
                layer.layerNumber == 0u && layer.alphaLayer,
            "v3 duplicate-VTXT LAND layer header round-trips");
        Require(layer.alpha.size() == ogc::kLandscapeAlphaCount + 1u,
            "v3 duplicate-VTXT preserves the appended declaration");
        for (std::size_t index = 0; index < ogc::kLandscapeAlphaCount; ++index) {
            Require(layer.alpha[index].position == index &&
                    layer.alpha[index].opacity == 1.0F,
                "v3 duplicate-VTXT clean baseline remains complete");
        }
        Require(layer.alpha.back().position == 0u && layer.alpha.back().opacity == 0.5F,
            "v3 duplicate-VTXT preserves repeated position and differing opacity");
    }

    void ValidateLand(
        std::span<const std::byte> plugin,
        const ogc::PluginRecord& record,
        std::size_t caseIndex)
    {
        const auto payload = ogc::ReadRecordPayload(plugin, record);
        Require(static_cast<bool>(payload), "v3 LAND payload reads");
        const auto decoded = ogc::DecodeLandscapeRecord(payload.bytes, record);
        Require(static_cast<bool>(decoded), "v3 LAND payload decodes");
        Require(decoded.value.worldspaceFormId == kWorldspaceId,
            "v3 LAND inherits WRLD ownership");
        Require(decoded.value.cellFormId == kCaseCellBase + caseIndex,
            "v3 LAND inherits CELL ownership");
        Require(record.cellChildGroupType == 0u,
            "v3 LAND is nested below canonical CELL children group");
        Require(decoded.value.flags == 0x1Cu && decoded.value.textureFormIds.empty(),
            "v3 LAND DATA and no-VTEX shape round-trip");
        Require(decoded.value.normals.has_value() && decoded.value.heightOffset.has_value() &&
                decoded.value.heightDeltas.has_value() && decoded.value.colors.has_value(),
            "v3 LAND flat geometry is complete");
        Require(*decoded.value.heightOffset == 0.0F,
            "v3 LAND flat height offset is zero");
        for (std::size_t index = 0; index < ogc::kLandscapeVertexCount; ++index) {
            Require((*decoded.value.heightDeltas)[index] == 0,
                "v3 LAND flat height delta is zero");
            const auto signedNormalX = static_cast<std::int8_t>(
                (*decoded.value.normals)[index * 3]);
            const auto signedNormalY = static_cast<std::int8_t>(
                (*decoded.value.normals)[index * 3 + 1]);
            const auto signedNormalZ = static_cast<std::int8_t>(
                (*decoded.value.normals)[index * 3 + 2]);
            Require(signedNormalX == 0 && signedNormalY == 0 && signedNormalZ == 127,
                "v3 LAND flat signed up-normal decodes as [0,0,127]");
            Require((*decoded.value.colors)[index * 3] == 0xFFu &&
                    (*decoded.value.colors)[index * 3 + 1] == 0xFFu &&
                    (*decoded.value.colors)[index * 3 + 2] == 0xFFu,
                "v3 LAND flat color bytes round-trip");
        }

        const std::vector<std::vector<std::uint32_t>> expectedTypes{
            { kData, kNormals, kHeights, kColors, kBaseTexture },
            { kData, kNormals, kHeights, kColors, kBaseTexture },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData, kAlphaTexture, kAlphaData },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData, kAlphaTexture, kAlphaData },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData, kAlphaTexture, kAlphaData },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData, kAlphaTexture, kAlphaData },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData, kAlphaTexture, kAlphaData },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData, kBaseTexture, kAlphaTexture, kAlphaData },
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData, kAlphaData },
            {},
            { kData, kNormals, kHeights, kColors, kBaseTexture, kAlphaTexture, kAlphaData },
        };
        Require(Types(payload.bytes) == expectedTypes[caseIndex],
            "v3 raw LAND declaration order is canonical");

        const auto& layers = decoded.value.layers;
        const std::vector<std::vector<std::uint32_t>> expectedTextures{
            { kK0 }, { 0u }, { kK0, kK1 }, { kK0, kK1, kK2 },
            { kK0, kK1, kK2 }, { kK0, kK2, kK1 }, { kK0, kK1, kK2 },
            { kK0, kK1 }, { kK0, kK1, kK2 }, { kK0, kK1, kK0, kK1 },
            { kK0, kK1 }, {}, { kK0, 0u },
        };
        Require(caseIndex < expectedTextures.size() && layers.size() == expectedTextures[caseIndex].size(),
            "v3 parsed LAND layer count is canonical");
        for (std::size_t index = 0; index < layers.size(); ++index)
            Require(layers[index].textureFormId == expectedTextures[caseIndex][index],
                "v3 parsed LAND layer texture identity is canonical");
        if (caseIndex == 0u)
            CheckLayer(layers[0], kK0, 0, false, {});
        if (caseIndex == 1u)
            CheckLayer(layers[0], 0, 0, false, {});
        if (caseIndex == 2u)
            CheckFullCoverageLayer(layers[1], kK1, 0, 1.0F);
        if (caseIndex == 3u) {
            CheckLayer(layers[1], kK1, 0, true, {{ 0u, 1.0F }});
            CheckLayer(layers[2], kK2, 1, true, {{ 288u, 0.5F }});
        }
        if (caseIndex == 4u || caseIndex == 5u) {
            CheckFullCoverageLayer(layers[1], caseIndex == 4u ? kK1 : kK2, 0, 0.5F);
            CheckFullCoverageLayer(layers[2], caseIndex == 4u ? kK2 : kK1, 0, 0.5F);
        }
        if (caseIndex == 6u) {
            CheckLayer(layers[1], kK1, 0, true, {{ 16u, 0.5F }});
            CheckLayer(layers[2], kK2, 1, true, {{ 0u, 0.5F }});
        }
        if (caseIndex == 7u)
            CheckLayer(layers[1], kK1, 0, true, {{ 0u, 0.25F }, { 1u, 0.5F }, { 17u, 0.75F }, { 18u, 1.0F }});
        if (caseIndex == 8u) {
            CheckLayer(layers[1], kK1, 0, true, {{ 0u, 0.5F }});
            CheckLayer(layers[2], kK2, 1, true, {{ 0u, 0.5F }});
        }
        if (caseIndex == 9u) {
            CheckFullCoverageLayer(layers[1], kK1, 0, 1.0F);
            CheckLayer(layers[2], kK0, 0, false, {});
            CheckFullCoverageLayer(layers[3], kK1, 0, 1.0F);
        }
        if (caseIndex == 10u) {
            CheckDuplicateVtxtLayer(layers[1]);
        }
        if (caseIndex == 12u)
            CheckLayer(layers[1], 0, 0, true, {{ 0u, 1.0F }});
        for (const auto& layer : layers) {
            Require(layer.quadrant < 4u && layer.layerNumber < 6u,
                "v3 LAND layer domains round-trip");
            for (const auto& alpha : layer.alpha)
                Require(alpha.position < 289u && std::isfinite(alpha.opacity) &&
                        alpha.opacity >= 0.0F && alpha.opacity <= 1.0F,
                    "v3 LAND alpha domains round-trip");
        }
    }
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "usage: offline_land_texture_selection_fixture_v3_parser_tests FIXTURE.esp\n";
        return EXIT_FAILURE;
    }
    const auto bytes = Read(argv[1]);
    Require(bytes.size() <= 1024u * 1024u, "v3 fixture remains bounded");
    const auto scan = ogc::ScanPlugin(bytes);
    Require(static_cast<bool>(scan), "production scanner accepts v3 fixture");
    Require(scan.index.maximumGroupDepth == 5u && scan.index.groupCount == 22u,
        "v3 canonical WRLD block/sub-block/CELL group depth round-trips");
    const auto header = ogc::DecodePluginHeader(bytes, scan.index, "OgcLandTextureSelectionFixtureV3.esp");
    Require(static_cast<bool>(header) && header.value.style == ogc::PluginStyle::full &&
            header.value.masters.empty(), "v3 TES4 header is full and masterless");
    const auto tes4Payload = ogc::ReadRecordPayload(bytes, scan.index.records.front());
    Require(static_cast<bool>(tes4Payload), "v3 TES4 payload reads");
    const auto tes4Subrecords = ogc::ScanSubrecords(tes4Payload.bytes);
    Require(static_cast<bool>(tes4Subrecords), "v3 TES4 subrecords scan");
    const auto hedr = std::find_if(
        tes4Subrecords.subrecords.begin(), tes4Subrecords.subrecords.end(),
        [](const auto& subrecord) { return subrecord.type == kHedr; });
    Require(hedr != tes4Subrecords.subrecords.end() && hedr->dataSize == 12u &&
            ReadValue<std::uint32_t>(tes4Payload.bytes, hedr->dataOffset + 4u) == 31u,
        "v3 TES4 HEDR record count matches all non-TES4 records");
    const std::array<ogc::PluginHeader, 1> loadOrder{ header.value };
    const auto resolver = ogc::FormIdResolver::Create(loadOrder);
    Require(static_cast<bool>(resolver), "v3 load-order resolver accepts fixture");
    const auto nullReference = resolver.value.ResolveReference(0, 0u);
    Require(static_cast<bool>(nullReference) && !nullReference.value.has_value(),
        "v3 resolver preserves literal null BTXT/ATXT references");

    std::map<std::uint32_t, std::size_t> counts;
    std::vector<const ogc::PluginRecord*> lands;
    std::map<std::uint32_t, const ogc::PluginRecord*> cells;
    const ogc::PluginRecord* worldspace = nullptr;
    std::array<const ogc::PluginRecord*, 3> textures{};
    for (const auto& record : scan.index.records) {
        ++counts[record.type];
        if (record.type == kLand)
            lands.push_back(&record);
        if (record.type == kCell)
            Require(cells.emplace(record.formId, &record).second, "v3 CELL FormIDs are unique");
        if (record.type == kWorldspace)
            worldspace = &record;
        if (record.type == kLtex && record.formId >= kK0 && record.formId <= kK2)
            textures[record.formId - kK0] = &record;
    }
    Require(counts[kTes4] == 1u && counts[kWorldspace] == 1u && counts[kLtex] == 3u &&
            counts[kCell] == 14u && counts[kLand] == 13u,
        "v3 record counts include all cases and one neighbor");
    Require(worldspace != nullptr && worldspace->formId == kWorldspaceId,
        "v3 WRLD record identity round-trips");
    for (const auto* texture : textures) {
        Require(texture != nullptr, "v3 K0/K1/K2 records exist");
        const auto payload = ogc::ReadRecordPayload(bytes, *texture);
        Require(static_cast<bool>(payload), "v3 LTEX payload reads");
        const auto decoded = ogc::DecodeLandscapeTextureRecord(payload.bytes, *texture);
        Require(static_cast<bool>(decoded) && decoded.value.grasses.empty(),
            "v3 LTEX payload decodes without grass links");
    }
    std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t> coordinates;
    for (const auto& [formId, cell] : cells) {
        Require(cell->worldspaceFormId == kWorldspaceId,
            "v3 CELL inherits WRLD ownership");
        const auto payload = ogc::ReadRecordPayload(bytes, *cell);
        Require(static_cast<bool>(payload), "v3 CELL payload reads");
        const auto decoded = ogc::DecodeCellRecord(payload.bytes, *cell);
        Require(static_cast<bool>(decoded) && decoded.value.coordinates.has_value(),
            "v3 CELL XCLC coordinates decode");
        const auto coord = *decoded.value.coordinates;
        Require(coordinates.emplace(std::make_pair(coord[0], coord[1]), formId).second,
            "v3 exterior CELL coordinates are unique");
    }
    Require(cells.contains(kNeighborCell) && coordinates.at({ 9, 4 }) == kNeighborCell,
        "v3 adjacent support CELL is explicit at (9,4)");
    for (std::size_t index = 0; index < 13u; ++index) {
        const auto cell = cells.find(kCaseCellBase + index);
        Require(cell != cells.end(), "v3 every case CELL is present");
        const auto expected = std::array<std::int32_t, 2>{
            std::array<std::int32_t, 13>{ 0, 4, 8, 12, 16, 20, 0, 4, 8, 12, 16, 20, 0 }[index],
            std::array<std::int32_t, 13>{ 0, 0, 0, 0, 0, 0, 4, 4, 4, 4, 4, 4, 8 }[index],
        };
        const auto payload = ogc::ReadRecordPayload(bytes, *cell->second);
        const auto decoded = ogc::DecodeCellRecord(payload.bytes, *cell->second);
        Require(static_cast<bool>(decoded) && decoded.value.coordinates == expected,
            "v3 case CELL coordinate mapping is canonical");
        const auto caseLand = std::find_if(lands.begin(), lands.end(),
            [&](const auto* land) { return land->cellFormId == cell->first; });
        Require((index == 11u) == (caseLand == lands.end()),
            "v3 missing-LAND presence mapping is canonical");
        if (caseLand != lands.end())
            ValidateLand(bytes, **caseLand, index);
    }
    const auto supportLand = std::find_if(lands.begin(), lands.end(),
        [](const auto* land) { return land->formId == kNeighborLand; });
    Require(supportLand != lands.end() && (*supportLand)->cellFormId == kNeighborCell,
        "v3 adjacent support LAND ownership round-trips");
    {
        const auto payload = ogc::ReadRecordPayload(bytes, **supportLand);
        Require(static_cast<bool>(payload), "v3 support LAND payload reads");
        const auto decoded = ogc::DecodeLandscapeRecord(payload.bytes, **supportLand);
        Require(static_cast<bool>(decoded) && decoded.value.layers.size() == 1u &&
                decoded.value.layers[0].textureFormId == kK2 &&
                !decoded.value.layers[0].alphaLayer && decoded.value.textureFormIds.empty(),
            "v3 support LAND declaration and no-VTEX shape round-trip");
        Require(Types(payload.bytes) ==
                std::vector<std::uint32_t>{ kData, kNormals, kHeights, kColors, kBaseTexture },
            "v3 support LAND raw declaration order is canonical");
    }
    std::cout << "LandTextureSelectionFixtureV3ParserTests: production parser round-trip passed\n";
    return EXIT_SUCCESS;
}


