#include "ogc/GrassRecords.h"
#include "ogc/LandscapeRecords.h"
#include "ogc/LoadOrder.h"
#include "ogc/RecordReader.h"
#include "ogc/PluginScanner.h"
#include "ogc/WorldspaceRecords.h"

#include <array>
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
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

    constexpr auto kTes4 = Type("TES4");
    constexpr auto kWorldspace = Type("WRLD");
    constexpr auto kCell = Type("CELL");
    constexpr auto kLand = Type("LAND");
    constexpr auto kLtex = Type("LTEX");
    constexpr auto kData = Type("DATA");
    constexpr auto kBaseTexture = Type("BTXT");
    constexpr auto kAlphaTexture = Type("ATXT");
    constexpr auto kAlphaData = Type("VTXT");
    constexpr auto kTextureList = Type("VTEX");
    constexpr std::uint32_t kWorldspaceId = 0x000001u;
    constexpr std::uint32_t kCaseCellBase = 0x200001u;
    constexpr std::uint32_t kCaseLandBase = 0x100001u;
    constexpr std::uint32_t kSupportCellBase = 0x300001u;
    constexpr std::uint32_t kSupportLandBase = 0x310001u;
    constexpr std::uint32_t kK0 = 0x000101u;
    constexpr std::uint32_t kK1 = 0x000102u;
    constexpr std::uint32_t kK2 = 0x000103u;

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
        Require(static_cast<bool>(stream), "fixture opens");
        const auto end = stream.tellg();
        Require(end > 0, "fixture has bounded nonzero size");
        std::vector<std::byte> bytes(static_cast<std::size_t>(end));
        stream.seekg(0, std::ios::beg);
        stream.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        Require(static_cast<bool>(stream), "fixture reads completely");
        return bytes;
    }

    template <class T>
    T ReadValue(std::span<const std::byte> bytes, std::size_t offset)
    {
        T value{};
        Require(offset <= bytes.size() && sizeof(T) <= bytes.size() - offset,
            "subrecord value lies inside payload");
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        return value;
    }

    std::vector<std::uint32_t> Types(
        std::span<const std::byte> payload)
    {
        const auto scan = ogc::ScanSubrecords(payload);
        Require(static_cast<bool>(scan), "LAND subrecords scan");
        std::vector<std::uint32_t> result;
        result.reserve(scan.subrecords.size());
        for (const auto& subrecord : scan.subrecords)
            result.push_back(subrecord.type);
        return result;
    }

    void ValidateLand(
        std::span<const std::byte> plugin,
        const ogc::PluginRecord& record,
        std::size_t caseIndex)
    {
        const auto payload = ogc::ReadRecordPayload(plugin, record);
        Require(static_cast<bool>(payload), "LAND payload reads");
        const auto decoded = ogc::DecodeLandscapeRecord(payload.bytes, record);
        Require(static_cast<bool>(decoded), "LAND payload decodes");
        Require(decoded.value.worldspaceFormId == kWorldspaceId,
            "LAND ownership retains WRLD group label");
        Require(decoded.value.cellFormId == kCaseCellBase + caseIndex,
            "LAND ownership retains case CELL group label");
        Require(decoded.value.flags == 0x1Cu, "LAND DATA flags round-trip");
        const auto rawTypes = Types(payload.bytes);

        const std::vector<std::vector<std::uint32_t>> expectedTypes{
            { kData, kBaseTexture, kTextureList },
            { kData, kBaseTexture, kTextureList },
            { kData, kBaseTexture, kAlphaTexture, kAlphaData, kTextureList },
            { kData, kBaseTexture, kAlphaTexture, kAlphaData,
              kAlphaTexture, kAlphaData, kTextureList },
            { kData, kBaseTexture, kAlphaTexture, kAlphaData, kTextureList },
            { kData, kAlphaTexture, kAlphaData, kBaseTexture, kTextureList },
            { kData, kBaseTexture, kAlphaTexture, kAlphaData,
              kAlphaTexture, kAlphaData, kTextureList },
            { kData, kBaseTexture, kAlphaTexture, kAlphaData,
              kAlphaTexture, kAlphaData, kTextureList },
            { kData, kBaseTexture, kAlphaTexture, kAlphaData,
              kAlphaTexture, kAlphaData, kTextureList },
            { kData, kBaseTexture, kAlphaTexture, kAlphaData,
              kBaseTexture, kAlphaTexture, kAlphaData, kTextureList },
            { kData, kBaseTexture, kAlphaTexture, kAlphaData,
              kAlphaData, kTextureList },
            {},
            { kData, kBaseTexture, kTextureList },
        };
        Require(caseIndex < expectedTypes.size(), "case index bounded");
        Require(rawTypes == expectedTypes[caseIndex],
            "LAND raw BTXT/ATXT/VTXT order is canonical");

        const std::array<std::size_t, 13> expectedLayers{
            1u, 1u, 2u, 3u, 2u, 2u, 3u, 3u, 3u, 4u, 2u, 0u, 1u,
        };
        Require(decoded.value.layers.size() == expectedLayers[caseIndex],
            "LAND effective layer count is canonical");
        const std::vector<std::vector<std::uint32_t>> expectedTextureLists{
            { kK0 }, { 0u }, { kK0, kK1 }, { kK0, kK1, kK2 },
            { kK0, kK1 }, { kK1, kK0 }, { kK0, kK1, kK2 },
            { kK0, kK1, kK2 }, { kK0, kK1, kK2 }, { kK0, kK1 },
            { kK0, kK1 }, {}, { kK0 },
        };
        // F-263's texture_reference is not tied to a native LAND field.  This
        // checks only the project parser's effective VTEX representation; it
        // is deliberately not a GetLandTexture selection expectation.
        Require(decoded.value.textureFormIds == expectedTextureLists[caseIndex],
            "LAND parser VTEX field and serialized order are canonical");
        for (const auto& layer : decoded.value.layers) {
            Require(layer.quadrant < ogc::kLandscapeQuadrantCount &&
                    layer.layerNumber < ogc::kLandscapeAlphaLayerCount,
                "LAND alpha quadrant/layer domains round-trip");
            for (const auto& alpha : layer.alpha) {
                Require(alpha.position < ogc::kLandscapeAlphaCount &&
                        std::isfinite(alpha.opacity) &&
                        alpha.opacity >= 0.0F && alpha.opacity <= 1.0F,
                    "LAND alpha positions and values round-trip");
            }
            if (layer.alphaLayer) {
                Require(layer.textureFormId == kK1 ||
                        layer.textureFormId == kK2,
                    "LAND ATXT references resolve to synthetic LTEX IDs");
            } else {
                Require(layer.textureFormId == kK0 ||
                        (caseIndex == 12u && layer.textureFormId == 0u),
                    "LAND BTXT reference resolves to base or literal null");
            }
        }
        if (caseIndex == 1u || caseIndex == 12u) {
            const auto scan = ogc::ScanSubrecords(payload.bytes);
            const auto base = std::span<const std::byte>(payload.bytes).subspan(
                scan.subrecords[1].dataOffset, scan.subrecords[1].dataSize);
            Require(ReadValue<std::uint32_t>(base, 0) ==
                    (caseIndex == 12u ? 0u : kK0),
                "null/base BTXT FormID is represented literally");
        }
        if (caseIndex == 0u || caseIndex == 2u || caseIndex == 3u ||
            caseIndex == 4u || caseIndex == 5u || caseIndex == 6u ||
            caseIndex == 7u || caseIndex == 8u || caseIndex == 9u ||
            caseIndex == 10u || caseIndex == 12u) {
            Require(!decoded.value.textureFormIds.empty(),
                "present texture reference has VTEX data");
        }
        if (caseIndex == 1u)
            Require(decoded.value.textureFormIds.size() == 1u &&
                    decoded.value.textureFormIds.front() == 0u,
                "parser-only null-reference carrier is a literal zero VTEX FormID");
        if (caseIndex == 9u) {
            Require(decoded.value.layers[1].textureFormId == kK1 &&
                    decoded.value.layers[3].textureFormId == kK1,
                "duplicate BTXT/ATXT records remain effective layers");
        }
        if (caseIndex == 10u) {
            Require(decoded.value.layers[1].alpha.size() == 2u,
                "duplicate VTXT entries remain parsed, not normalized");
            Require(decoded.value.layers[1].alpha[0].opacity == 1.0F &&
                    decoded.value.layers[1].alpha[1].opacity == 0.5F,
                "duplicate VTXT alpha positions/values round-trip");
        }
        if (caseIndex == 2u) {
            Require(decoded.value.layers[1].alpha.size() == 1u &&
                    decoded.value.layers[1].alpha[0].position == 0u &&
                    decoded.value.layers[1].alpha[0].opacity == 1.0F,
                "full-alpha position/value round-trip");
        }
        if (caseIndex == 3u) {
            Require(decoded.value.layers[1].alpha[0].position == 0u &&
                    decoded.value.layers[2].alpha[0].position == 288u &&
                    decoded.value.layers[2].alpha[0].opacity == 0.5F,
                "single-vertex alpha positions/values round-trip");
        }
        if (caseIndex == 4u || caseIndex == 5u) {
            const auto equalLayer = std::find_if(
                decoded.value.layers.begin(), decoded.value.layers.end(),
                [](const auto& layer) { return layer.alphaLayer; });
            Require(equalLayer != decoded.value.layers.end() &&
                    equalLayer->layerNumber == 0u &&
                    equalLayer->alpha.size() == 1u &&
                    equalLayer->alpha[0].position == 144u &&
                    equalLayer->alpha[0].opacity == 0.5F,
                "equal-layer alpha position/value round-trip");
        }
        if (caseIndex >= 6u && caseIndex <= 8u) {
            Require(decoded.value.layers[1].quadrant == 0u &&
                    decoded.value.layers[2].quadrant == 1u &&
                    decoded.value.layers[1].alpha[1].position == 1u &&
                    decoded.value.layers[1].alpha[1].opacity == 0.5F,
                "boundary alpha quadrant/position/value round-trip");
        }
    }
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "usage: offline_land_texture_selection_fixture_parser_tests FIXTURE.esp\n";
        return EXIT_FAILURE;
    }
    const auto bytes = Read(argv[1]);
    Require(bytes.size() <= 1024u * 1024u, "fixture remains within generator cap");
    const auto scan = ogc::ScanPlugin(bytes);
    Require(static_cast<bool>(scan), "production PluginScanner accepts fixture");
    const auto header = ogc::DecodePluginHeader(bytes, scan.index, "OgcLandTextureSelectionFixture.esp");
    Require(static_cast<bool>(header), "production TES4 decoder accepts fixture");
    Require(header.value.style == ogc::PluginStyle::full && header.value.masters.empty(),
        "fixture has bounded full-plugin header without masters");
    const std::array<ogc::PluginHeader, 1> loadOrder{ header.value };
    const auto resolver = ogc::FormIdResolver::Create(loadOrder);
    Require(static_cast<bool>(resolver), "production load-order resolver accepts fixture");
    const auto ownKey = resolver.value.ResolveRecord(0, kK0);
    Require(static_cast<bool>(ownKey) && ownKey.value.plugin ==
            "ogclandtextureselectionfixture.esp" && ownKey.value.localId == kK0,
        "FormID resolver resolves synthetic LTEX owner");
    const auto nullReference = resolver.value.ResolveReference(0, 0u);
    Require(static_cast<bool>(nullReference) && !nullReference.value.has_value(),
        "FormID resolver preserves literal null reference");

    std::map<std::uint32_t, std::size_t> counts;
    std::vector<const ogc::PluginRecord*> lands;
    std::vector<const ogc::PluginRecord*> cells;
    const ogc::PluginRecord* worldspace = nullptr;
    std::array<const ogc::PluginRecord*, 3> textures{};
    for (const auto& record : scan.index.records) {
        ++counts[record.type];
        if (record.type == kLand)
            lands.push_back(&record);
        else if (record.type == kCell)
            cells.push_back(&record);
        else if (record.type == kWorldspace)
            worldspace = &record;
        else if (record.type == kLtex && record.formId >= kK0 && record.formId <= kK2)
            textures[record.formId - kK0] = &record;
    }
    Require(counts[kTes4] == 1u && counts[kWorldspace] == 1u &&
            counts[kLtex] == 3u && counts[kCell] == 15u &&
            counts[kLand] == 14u,
        "fixture record counts include 13 cases and adjacent support cells");
    Require(worldspace != nullptr && worldspace->worldspaceFormId == kWorldspaceId,
        "WRLD is owned by its worldspace group");
    for (std::size_t index = 0; index < textures.size(); ++index) {
        Require(textures[index] != nullptr, "all K0/K1/K2 LTEX records present");
        const auto payload = ogc::ReadRecordPayload(bytes, *textures[index]);
        Require(static_cast<bool>(payload), "LTEX payload reads");
        const auto decoded = ogc::DecodeLandscapeTextureRecord(
            payload.bytes, *textures[index]);
        Require(static_cast<bool>(decoded) && decoded.value.grasses.empty(),
            "LTEX records decode without unsupported grass links");
    }
    {
        const auto payload = ogc::ReadRecordPayload(bytes, *worldspace);
        Require(static_cast<bool>(payload), "WRLD payload reads");
        const auto decoded = ogc::DecodeWorldspaceRecord(payload.bytes, *worldspace);
        Require(static_cast<bool>(decoded) && decoded.value.formId == kWorldspaceId,
            "WRLD payload decodes through production parser");
    }

    std::map<std::uint32_t, const ogc::PluginRecord*> byCell;
    for (const auto* record : cells) {
        Require(record->worldspaceFormId == kWorldspaceId,
            "CELL ownership retains WRLD group label");
        const auto payload = ogc::ReadRecordPayload(bytes, *record);
        Require(static_cast<bool>(payload), "CELL payload reads");
        const auto decoded = ogc::DecodeCellRecord(payload.bytes, *record);
        Require(static_cast<bool>(decoded) && decoded.value.coordinates.has_value(),
            "CELL XCLC coordinates decode");
        if (record->formId >= kCaseCellBase && record->formId < kCaseCellBase + 13u) {
            const auto caseIndex = record->formId - kCaseCellBase;
            const auto expectedX = caseIndex == 8u ? 1 : 0;
            Require((*decoded.value.coordinates)[0] == expectedX &&
                    (*decoded.value.coordinates)[1] == 0,
                "case CELL coordinates match canonical center owner");
        } else if (record->formId == kSupportCellBase) {
            Require(*decoded.value.coordinates == std::array<std::int32_t, 2>{ 0, 0 },
                "first adjacent support CELL coordinate round-trips");
        } else if (record->formId == kSupportCellBase + 1u) {
            Require(*decoded.value.coordinates == std::array<std::int32_t, 2>{ 1, -1 },
                "second adjacent support CELL coordinate round-trips");
        }
        Require(byCell.emplace(record->formId, record).second,
            "CELL FormIDs are unique");
    }
    for (std::size_t index = 0; index < 13u; ++index) {
        const auto found = byCell.find(kCaseCellBase + index);
        Require(found != byCell.end(), "every semantic case has one CELL");
        const auto hasLand = std::count_if(
            lands.begin(), lands.end(),
            [&](const auto* land) { return land->cellFormId == found->first; });
        Require(hasLand == (index == 11u ? 0 : 1),
            "missing-LAND case has no LAND record and others have one");
        if (index != 11u) {
            const auto land = std::find_if(
                lands.begin(), lands.end(),
                [&](const auto* candidate) {
                    return candidate->formId == kCaseLandBase + index;
                });
            Require(land != lands.end(), "case LAND FormID is canonical");
            ValidateLand(bytes, **land, index);
        }
    }
    Require(byCell.contains(kSupportCellBase) && byCell.contains(kSupportCellBase + 1u),
        "adjacent-cell boundary has two explicit support CELLs");
    for (std::size_t support = 0; support < 2u; ++support) {
        const auto found = std::find_if(
            lands.begin(), lands.end(),
            [&](const auto* land) {
                return land->formId == 0x310001u + support;
            });
        Require(found != lands.end() &&
                (*found)->cellFormId == kSupportCellBase + support,
            "adjacent support LAND ownership round-trips");
    }
    std::cout << "LandTextureSelectionFixtureParserTests: production parser round-trip passed\n";
    return EXIT_SUCCESS;
}
