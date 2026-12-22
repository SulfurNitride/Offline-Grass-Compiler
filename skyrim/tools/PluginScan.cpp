#include "ogc/records/PluginScanner.h"
#include "ogc/records/GrassRecords.h"
#include "ogc/grass/GrassPlacement.h"
#include "ogc/records/LandscapeRecords.h"
#include "ogc/records/RecordReader.h"
#include "ogc/records/WorldspaceRecords.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <unordered_map>
#include <vector>

int main(int argc, char** argv)
{
    if (argc < 2 || argc > 3 ||
        (argc == 3 && std::string_view(argv[2]) != "--oracle-details")) {
        std::cerr << "usage: offline_plugin_scan <plugin.esm> [--oracle-details]\n";
        return EXIT_FAILURE;
    }
    const bool oracleDetails = argc == 3;

    const std::filesystem::path path(argv[1]);
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        std::cerr << "could not open " << path << '\n';
        return EXIT_FAILURE;
    }
    stream.seekg(0, std::ios::end);
    const auto end = stream.tellg();
    if (end < 0) {
        std::cerr << "could not determine size of " << path << '\n';
        return EXIT_FAILURE;
    }
    std::vector<std::byte> bytes(static_cast<std::size_t>(end));
    stream.seekg(0, std::ios::beg);
    stream.read(
        reinterpret_cast<char*>(bytes.data()),
        static_cast<std::streamsize>(bytes.size()));
    if (!stream && !bytes.empty()) {
        std::cerr << "could not read " << path << '\n';
        return EXIT_FAILURE;
    }

    const auto start = std::chrono::steady_clock::now();
    const auto result = ogc::ScanPlugin(bytes);
    const auto elapsed = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - start).count();
    if (!result) {
        std::cerr << "scan failed at 0x" << std::hex << result.errorOffset
                  << ": " << result.error << '\n';
        return EXIT_FAILURE;
    }

    std::map<std::uint32_t, std::size_t> counts;
    std::size_t decodedGrassCount = 0;
    std::size_t grassObjectBoundsCount = 0;
    std::size_t decodedTextureCount = 0;
    std::size_t grassLinkCount = 0;
    std::size_t decodedWorldspaceCount = 0;
    std::size_t worldspaceParentCount = 0;
    std::size_t worldspaceWaterCount = 0;
    std::size_t worldspaceLodWaterCount = 0;
    std::size_t worldspaceLodWaterHeightCount = 0;
    std::size_t worldspaceLandDefaultsCount = 0;
    std::set<std::uint32_t> localGrassTextureFormIds;
    std::optional<ogc::GrassRecord> capturedGrass;
    std::unordered_map<std::uint32_t, std::array<std::int32_t, 2>> cellCoordinates;
    std::size_t decodedLandscapeCount = 0;
    std::size_t landscapeHeightCount = 0;
    std::size_t landscapeNormalCount = 0;
    std::size_t landscapeColorCount = 0;
    std::size_t landscapeNormalOnlyCount = 0;
    std::size_t landscapeColorOnlyCount = 0;
    std::size_t landscapeNeitherCount = 0;
    std::size_t landscapeLocalGrassTextureCount = 0;
    std::size_t landscapeLocalGrassTextureWithoutColorCount = 0;
    std::size_t landscapeMissingColorDetailCount = 0;
    std::size_t landscapeLayerCount = 0;
    std::optional<ogc::LandscapeRecord> riverwoodLandscape;
    std::optional<ogc::LandscapeRecord> capturedCandidateLandscape;
    for (const auto& record : result.index.records) {
        ++counts[record.type];
        const auto type = ogc::FourCC(record.type);
        if (
            type != "GRAS" && type != "LTEX" &&
            type != "LAND" && type != "CELL" && type != "WRLD") {
            continue;
        }
        const auto payload = ogc::ReadRecordPayload(bytes, record);
        if (!payload) {
            std::cerr << type << " " << std::hex << record.formId << std::dec
                      << ": " << payload.error << '\n';
            return EXIT_FAILURE;
        }
        if (type == "GRAS") {
            const auto grass = ogc::DecodeGrassRecord(payload.bytes, record);
            if (!grass) {
                std::cerr << "GRAS " << std::hex << record.formId << std::dec
                          << ": " << grass.error << '\n';
                return EXIT_FAILURE;
            }
            ++decodedGrassCount;
            grassObjectBoundsCount += grass.value.objectBounds.has_value();
            if (record.formId == 0x00048749) {
                capturedGrass = grass.value;
            }
            if (oracleDetails && (
                    record.formId == 0x00048749 ||
                    record.formId == 0x000173F4 ||
                    record.formId == 0x000BC025)) {
                std::cout << "oracle-grass=" << std::hex << record.formId
                          << std::dec
                          << " editor=" << grass.value.editorId
                          << " density="
                          << static_cast<unsigned>(grass.value.data.density)
                          << " position-range="
                          << grass.value.data.positionRange << '\n';
            }
        } else if (type == "LTEX") {
            const auto texture = ogc::DecodeLandscapeTextureRecord(
                payload.bytes,
                record);
            if (!texture) {
                std::cerr << "LTEX " << std::hex << record.formId << std::dec
                          << ": " << texture.error << '\n';
                return EXIT_FAILURE;
            }
            ++decodedTextureCount;
            grassLinkCount += texture.value.grasses.size();
            if (!texture.value.grasses.empty()) {
                localGrassTextureFormIds.insert(record.formId);
            }
            constexpr std::array<std::uint32_t, 7> kProbeTextures{
                0x00000AE4, 0x00013876, 0x000137C8, 0x00000C16,
                0x000181FA, 0x0001342A, 0x000137CC,
            };
            if (oracleDetails && std::find(
                    kProbeTextures.begin(),
                    kProbeTextures.end(),
                    record.formId) != kProbeTextures.end()) {
                std::cout << "oracle-ltex=" << std::hex << record.formId
                          << std::dec << " editor=" << texture.value.editorId
                          << " grasses=";
                for (const auto grassFormId : texture.value.grasses) {
                    std::cout << std::hex << grassFormId << ',' << std::dec;
                }
                std::cout << '\n';
            }
        } else if (type == "WRLD") {
            const auto worldspace = ogc::DecodeWorldspaceRecord(
                payload.bytes,
                record);
            if (!worldspace) {
                std::cerr << "WRLD " << std::hex << record.formId << std::dec
                          << ": " << worldspace.error << '\n';
                return EXIT_FAILURE;
            }
            ++decodedWorldspaceCount;
            worldspaceParentCount += worldspace.value.parent.has_value();
            worldspaceWaterCount += worldspace.value.waterFormId.has_value();
            worldspaceLodWaterCount +=
                worldspace.value.lodWaterFormId.has_value();
            worldspaceLodWaterHeightCount +=
                worldspace.value.lodWaterHeight.has_value();
            worldspaceLandDefaultsCount +=
                worldspace.value.landDefaults.has_value();
        } else if (type == "CELL") {
            const auto cell = ogc::DecodeCellRecord(payload.bytes, record);
            if (!cell) {
                std::cerr << "CELL " << std::hex << record.formId << std::dec
                          << ": " << cell.error << '\n';
                return EXIT_FAILURE;
            }
            if (cell.value.coordinates) {
                cellCoordinates[record.formId] = *cell.value.coordinates;
            }
        } else {
            const auto landscape = ogc::DecodeLandscapeRecord(
                payload.bytes,
                record);
            if (!landscape) {
                std::cerr << "LAND " << std::hex << record.formId << std::dec
                          << ": " << landscape.error << '\n';
                return EXIT_FAILURE;
            }
            ++decodedLandscapeCount;
            landscapeHeightCount += landscape.value.heightDeltas.has_value();
            landscapeNormalCount += landscape.value.normals.has_value();
            landscapeColorCount += landscape.value.colors.has_value();
            if (landscape.value.normals && !landscape.value.colors) {
                ++landscapeNormalOnlyCount;
            } else if (!landscape.value.normals && landscape.value.colors) {
                ++landscapeColorOnlyCount;
            } else if (!landscape.value.normals && !landscape.value.colors) {
                ++landscapeNeitherCount;
            }
            landscapeLayerCount += landscape.value.layers.size();
            const bool hasLocalGrassTexture = std::any_of(
                landscape.value.layers.begin(),
                landscape.value.layers.end(),
                [&localGrassTextureFormIds](const ogc::LandscapeLayer& layer) {
                    return localGrassTextureFormIds.contains(
                        layer.textureFormId);
                });
            landscapeLocalGrassTextureCount += hasLocalGrassTexture;
            landscapeLocalGrassTextureWithoutColorCount +=
                hasLocalGrassTexture && !landscape.value.colors;
            if (oracleDetails && hasLocalGrassTexture &&
                landscape.value.normals && !landscape.value.colors &&
                landscapeMissingColorDetailCount < 8) {
                ++landscapeMissingColorDetailCount;
                std::cout << "oracle-land-missing-color=" << std::hex
                          << record.formId << " cell=" << record.cellFormId
                          << " world=" << record.worldspaceFormId << std::dec;
                const auto coordinates = cellCoordinates.find(
                    record.cellFormId);
                if (coordinates != cellCoordinates.end()) {
                    std::cout << " coordinates=(" << coordinates->second[0]
                              << ',' << coordinates->second[1] << ')';
                }
                std::cout << '\n';
            }
            if (record.cellFormId == 0x00009732) {
                riverwoodLandscape = landscape.value;
            }
            const auto cell = cellCoordinates.find(record.cellFormId);
            if (
                cell != cellCoordinates.end() &&
                cell->second == std::array<std::int32_t, 2>{ 2, -14 } &&
                record.worldspaceFormId == 0x0000003C) {
                capturedCandidateLandscape = landscape.value;
            }
        }
    }
    std::cout << "bytes=" << bytes.size()
              << " records=" << result.index.records.size()
              << " groups=" << result.index.groupCount
              << " max-depth=" << result.index.maximumGroupDepth
              << " scan-seconds=" << elapsed << '\n';
    std::cout << "decoded-grass=" << decodedGrassCount
              << " grass-with-object-bounds=" << grassObjectBoundsCount
              << " decoded-ltex=" << decodedTextureCount
              << " ltex-grass-links=" << grassLinkCount << '\n';
    std::cout << "decoded-wrld=" << decodedWorldspaceCount
              << " wrld-with-parent=" << worldspaceParentCount
              << " wrld-with-water=" << worldspaceWaterCount
              << " wrld-with-lod-water=" << worldspaceLodWaterCount
              << " wrld-with-lod-water-height="
              << worldspaceLodWaterHeightCount
              << " wrld-with-land-defaults="
              << worldspaceLandDefaultsCount << '\n';
    std::cout << "decoded-land=" << decodedLandscapeCount
              << " land-with-heights=" << landscapeHeightCount
              << " land-with-normals=" << landscapeNormalCount
              << " land-with-colors=" << landscapeColorCount
              << " land-normal-only=" << landscapeNormalOnlyCount
              << " land-color-only=" << landscapeColorOnlyCount
              << " land-neither=" << landscapeNeitherCount
              << " land-with-local-grass-texture="
              << landscapeLocalGrassTextureCount
              << " land-local-grass-texture-without-color="
              << landscapeLocalGrassTextureWithoutColorCount
              << " land-layers=" << landscapeLayerCount
              << " exterior-cells=" << cellCoordinates.size() << '\n';
    if (capturedGrass) {
        std::cout << "fixture-grass=" << capturedGrass->editorId
                  << " density=" << static_cast<unsigned>(capturedGrass->data.density)
                  << " position-range=" << capturedGrass->data.positionRange
                  << " height-range=" << capturedGrass->data.heightRange
                  << " color-range=" << capturedGrass->data.colorRange
                  << " flags=" << static_cast<unsigned>(capturedGrass->data.flags)
                  << '\n';
    }
    if (riverwoodLandscape) {
        std::cout << "riverwood-land=" << std::hex
                  << riverwoodLandscape->formId << std::dec
                  << " world=" << std::hex
                  << riverwoodLandscape->worldspaceFormId << std::dec
                  << " layers=" << riverwoodLandscape->layers.size()
                  << " height-offset="
                  << riverwoodLandscape->heightOffset.value_or(0.0F)
                  << '\n';
    }
    if (capturedCandidateLandscape) {
        const auto heights = ogc::ReconstructLandscapeHeights(
            *capturedCandidateLandscape);
        if (!heights) {
            std::cerr << "captured candidate LAND: " << heights.error << '\n';
            return EXIT_FAILURE;
        }
        const auto alphaPlane = ogc::ExpandLandscapeAlphaPlane(
            *capturedCandidateLandscape);
        if (!alphaPlane) {
            std::cerr << "captured candidate LAND alpha: "
                      << alphaPlane.error << '\n';
            return EXIT_FAILURE;
        }
        const auto nonzeroAlphaBytes = std::count_if(
            alphaPlane.value.begin(),
            alphaPlane.value.end(),
            [](std::uint8_t value) { return value != 0; });
        std::cout << "terrain-alpha-plane-bytes=" << alphaPlane.value.size()
                  << " nonzero=" << nonzeroAlphaBytes << '\n';
        const auto rockLayer = std::find_if(
            capturedCandidateLandscape->layers.begin(),
            capturedCandidateLandscape->layers.end(),
            [](const ogc::LandscapeLayer& layer) {
                return layer.textureFormId == 0x00000AE4 &&
                    layer.quadrant == 0 && !layer.alphaLayer;
            });
        if (rockLayer != capturedCandidateLandscape->layers.end()) {
            const auto coverage = ogc::SampleLandscapeBaseGrid(
                alphaPlane.value,
                0,
                18);
            if (!coverage) {
                std::cerr << "captured rock base grid failed\n";
                return EXIT_FAILURE;
            }
            const auto density = ogc::BuildGrassDensityGrid(
                *coverage,
                40,
                0.0F);
            std::cout << "terrain-rock-density-grid=";
            for (const auto value : density) {
                std::cout << value << ',';
            }
            std::cout << '\n';
        }
        constexpr float kCapturedX = 8416.0F;
        constexpr float kCapturedY = -57172.0F;
        constexpr float kCapturedZ = 1459.25F;
        const auto sampled = ogc::SampleLandscapeHeight(
            heights.value,
            2,
            -14,
            kCapturedX,
            kCapturedY);
        constexpr std::size_t kProbeX = 1;
        constexpr std::size_t kProbeY = 1;
        std::cout << "terrain-probe-land=" << std::hex
                  << capturedCandidateLandscape->formId << std::dec
                  << " sampled-z=" << sampled
                  << " captured-z=" << kCapturedZ
                  << " delta=" << sampled - kCapturedZ
                  << " corners="
                  << heights.value[kProbeY * ogc::kLandscapeSide + kProbeX]
                  << ','
                  << heights.value[kProbeY * ogc::kLandscapeSide + kProbeX + 1]
                  << ','
                  << heights.value[(kProbeY + 1) * ogc::kLandscapeSide + kProbeX]
                  << ','
                  << heights.value[(kProbeY + 1) * ogc::kLandscapeSide + kProbeX + 1]
                  << '\n';
        if (capturedCandidateLandscape->normals) {
            const auto sampledNormal = ogc::SampleLandscapeGrassNormal(
                *capturedCandidateLandscape->normals,
                { 2, -14 },
                { kCapturedX, kCapturedY });
            if (!sampledNormal) {
                std::cerr << "captured candidate LAND normal sample failed\n";
                return EXIT_FAILURE;
            }
            constexpr std::array<float, 3> kCapturedNormal{
                -0.0396201983F,
                0.0396201983F,
                0.998429F,
            };
            std::cout << "terrain-normal sampled="
                      << (*sampledNormal)[0] << ','
                      << (*sampledNormal)[1] << ','
                      << (*sampledNormal)[2]
                      << " captured="
                      << kCapturedNormal[0] << ','
                      << kCapturedNormal[1] << ','
                      << kCapturedNormal[2]
                      << " delta="
                      << (*sampledNormal)[0] - kCapturedNormal[0] << ','
                      << (*sampledNormal)[1] - kCapturedNormal[1] << ','
                      << (*sampledNormal)[2] - kCapturedNormal[2] << '\n';
        }
        if (capturedCandidateLandscape->colors) {
            const auto sampledColor = ogc::SampleLandscapeGrassColor(
                *capturedCandidateLandscape->colors,
                { 2, -14 },
                { kCapturedX, kCapturedY });
            if (!sampledColor) {
                std::cerr << "captured candidate LAND color sample failed\n";
                return EXIT_FAILURE;
            }
            std::cout << "terrain-color sampled="
                      << (*sampledColor)[0] << ','
                      << (*sampledColor)[1] << ','
                      << (*sampledColor)[2] << ','
                      << (*sampledColor)[3]
                      << " captured=1,1,1,1 delta="
                      << (*sampledColor)[0] - 1.0F << ','
                      << (*sampledColor)[1] - 1.0F << ','
                      << (*sampledColor)[2] - 1.0F << ','
                      << (*sampledColor)[3] - 1.0F << '\n';
        }
        constexpr std::array<std::array<float, 7>, 4> kAdditionalProbes{
            std::array<float, 7>{
                8264.0F, -57020.0F, 1431.0F,
                -0.10321036F, 0.285813302F, 0.952711105F,
                254.0F * ogc::kLandscapeColorScale },
            std::array<float, 7>{
                8368.0F, -56836.0F, 1383.25F,
                -0.14227581F, 0.308264285F, 0.94060123F,
                1.0F },
            std::array<float, 7>{
                8272.0F, -56772.0F, 1348.25F,
                -0.14227581F, 0.308264285F, 0.94060123F,
                1.0F },
            std::array<float, 7>{
                8232.0F, -56420.0F, 1255.0F,
                -0.308611542F, 0.0553918146F, 0.949573994F,
                -1.0F },
        };
        for (const auto& probe : kAdditionalProbes) {
            const auto probeZ = ogc::SampleLandscapeHeight(
                heights.value,
                2,
                -14,
                probe[0],
                probe[1]);
            const float gridX = (probe[0] - 8192.0F) / 128.0F;
            const float gridY = (probe[1] + 57344.0F) / 128.0F;
            const auto x0 = static_cast<std::size_t>(gridX);
            const auto y0 = static_cast<std::size_t>(gridY);
            std::cout << "terrain-probe xyz=" << probe[0] << ',' << probe[1]
                      << ',' << probeZ << " captured-z=" << probe[2]
                      << " delta=" << probeZ - probe[2]
                      << " grid=" << gridX << ',' << gridY
                      << " corners="
                      << heights.value[y0 * ogc::kLandscapeSide + x0] << ','
                      << heights.value[y0 * ogc::kLandscapeSide + x0 + 1] << ','
                      << heights.value[(y0 + 1) * ogc::kLandscapeSide + x0] << ','
                      << heights.value[(y0 + 1) * ogc::kLandscapeSide + x0 + 1]
                      << '\n';
            if (capturedCandidateLandscape->normals) {
                const auto probeNormal = ogc::SampleLandscapeGrassNormal(
                    *capturedCandidateLandscape->normals,
                    { 2, -14 },
                    { probe[0], probe[1] });
                if (!probeNormal) {
                    std::cerr << "additional LAND normal sample failed\n";
                    return EXIT_FAILURE;
                }
                std::cout << "terrain-normal-probe xy="
                          << probe[0] << ',' << probe[1]
                          << " sampled="
                          << (*probeNormal)[0] << ','
                          << (*probeNormal)[1] << ','
                          << (*probeNormal)[2]
                          << " captured="
                          << probe[3] << ',' << probe[4] << ',' << probe[5]
                          << " delta="
                          << (*probeNormal)[0] - probe[3] << ','
                          << (*probeNormal)[1] - probe[4] << ','
                          << (*probeNormal)[2] - probe[5] << '\n';
            }
            if (capturedCandidateLandscape->colors && probe[6] >= 0.0F) {
                const auto probeColor = ogc::SampleLandscapeGrassColor(
                    *capturedCandidateLandscape->colors,
                    { 2, -14 },
                    { probe[0], probe[1] });
                if (!probeColor) {
                    std::cerr << "additional LAND color sample failed\n";
                    return EXIT_FAILURE;
                }
                std::cout << "terrain-color-probe xy="
                          << probe[0] << ',' << probe[1]
                          << " sampled="
                          << (*probeColor)[0] << ','
                          << (*probeColor)[1] << ','
                          << (*probeColor)[2] << ','
                          << (*probeColor)[3]
                          << " captured="
                          << probe[6] << ',' << probe[6] << ','
                          << probe[6] << ",1 delta="
                          << (*probeColor)[0] - probe[6] << ','
                          << (*probeColor)[1] - probe[6] << ','
                          << (*probeColor)[2] - probe[6] << ','
                          << (*probeColor)[3] - 1.0F << '\n';
            }
        }
        if (oracleDetails) {
            for (const auto& layer : capturedCandidateLandscape->layers) {
                std::set<float> opacities;
                for (const auto& alpha : layer.alpha) {
                    opacities.insert(alpha.opacity);
                }
                std::cout << "terrain-layer texture=" << std::hex
                          << layer.textureFormId << std::dec
                          << " quadrant=" << static_cast<unsigned>(layer.quadrant)
                          << " layer=" << layer.layerNumber
                          << " alpha=" << layer.alpha.size()
                          << " values=";
                std::size_t shown = 0;
                for (const auto opacity : opacities) {
                    if (shown++ == 12) {
                        std::cout << "...";
                        break;
                    }
                    std::cout << opacity << ',';
                }
                std::cout << '\n';
                for (const auto& alpha : layer.alpha) {
                    std::cout << "terrain-alpha quadrant="
                              << static_cast<unsigned>(layer.quadrant)
                              << " layer=" << layer.layerNumber
                              << " position=" << alpha.position
                              << " opacity=" << alpha.opacity << '\n';
                }
                if (
                    layer.textureFormId == 0x00000AE4 &&
                    layer.alphaLayer && layer.alpha.size() <= 32) {
                    std::cout << "terrain-layer-positions=";
                    for (const auto& alpha : layer.alpha) {
                        std::cout << alpha.position << ',';
                    }
                    std::cout << '\n';
                }
            }
        }
    }
    for (const auto& [type, count] : counts) {
        std::cout << ogc::FourCC(type) << '=' << count << '\n';
    }
    return EXIT_SUCCESS;
}
