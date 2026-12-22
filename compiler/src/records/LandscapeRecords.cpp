#include "ogc/records/LandscapeRecords.h"

#include "ogc/records/RecordReader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <string_view>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kData = 0x41544144u;
        constexpr std::uint32_t kNormals = 0x4C4D4E56u;
        constexpr std::uint32_t kHeights = 0x54474856u;
        constexpr std::uint32_t kColors = 0x524C4356u;
        constexpr std::uint32_t kBaseTexture = 0x54585442u;
        constexpr std::uint32_t kAlphaTexture = 0x54585441u;
        constexpr std::uint32_t kAlphaData = 0x54585456u;
        constexpr std::uint32_t kTextureList = 0x58455456u;
        constexpr std::uint32_t kCellCoordinates = 0x434C4358u;
        constexpr std::uint32_t kCellWaterLevel = 0x574C4358u;
        constexpr std::uint32_t kCellData = 0x41544144u;
        constexpr std::size_t kVectorBytes = kLandscapeVertexCount * 3;
        constexpr std::size_t kHeightBytes = 4 + kLandscapeVertexCount + 3;

        template <class T>
        T Read(std::span<const std::byte> bytes, std::size_t offset) noexcept
        {
            T value{};
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }

        DecodeResult<LandscapeRecord> Failure(std::string message)
        {
            DecodeResult<LandscapeRecord> result{};
            result.error = std::move(message);
            return result;
        }

        std::int32_t OwningInterval(
            float coordinate,
            std::int32_t interval) noexcept
        {
            // ID 18754 first truncates the coordinate to an integer and assigns
            // an exact integer boundary to the interval on its lower side.
            const auto integral = static_cast<std::int32_t>(coordinate);
            auto quotient = static_cast<std::int32_t>(
                coordinate / static_cast<float>(interval));
            if (integral != 0 && integral % interval == 0) {
                --quotient;
            }
            return quotient;
        }

    }

    DecodeResult<LandscapeRecord> DecodeLandscapeRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record)
    {
        DecodeResult<LandscapeRecord> result{};
        auto& landscape = result.value;
        landscape.formId = record.formId;
        landscape.worldspaceFormId = record.worldspaceFormId;
        landscape.cellFormId = record.cellFormId;

        const auto scan = ScanSubrecords(payload);
        if (!scan) {
            result.error = scan.error;
            return result;
        }

        LandscapeLayer* currentAlphaLayer = nullptr;
        for (const auto& subrecord : scan.subrecords) {
            const auto data = payload.subspan(
                subrecord.dataOffset,
                subrecord.dataSize);
            if (subrecord.type == kData) {
                if (data.size() != 4) {
                    return Failure("LAND DATA must contain exactly four bytes");
                }
                landscape.flags = Read<std::uint32_t>(data, 0);
            } else if (subrecord.type == kNormals) {
                if (data.size() != kVectorBytes) {
                    return Failure("LAND VNML must contain 33x33 byte vectors");
                }
                landscape.normals.emplace();
                std::memcpy(landscape.normals->data(), data.data(), data.size());
            } else if (subrecord.type == kHeights) {
                if (data.size() != kHeightBytes) {
                    return Failure("LAND VHGT must contain 1096 bytes");
                }
                landscape.heightOffset = Read<float>(data, 0);
                landscape.heightDeltas.emplace();
                std::memcpy(
                    landscape.heightDeltas->data(),
                    data.data() + 4,
                    kLandscapeVertexCount);
            } else if (subrecord.type == kColors) {
                if (data.size() != kVectorBytes) {
                    return Failure("LAND VCLR must contain 33x33 byte colors");
                }
                landscape.colors.emplace();
                std::memcpy(landscape.colors->data(), data.data(), data.size());
            } else if (
                subrecord.type == kBaseTexture ||
                subrecord.type == kAlphaTexture) {
                if (data.size() != 8) {
                    return Failure("LAND BTXT/ATXT must contain eight bytes");
                }
                const auto quadrant = Read<std::uint8_t>(data, 4);
                if (quadrant > 3) {
                    return Failure("LAND texture quadrant lies outside 0..3");
                }
                landscape.layers.push_back(LandscapeLayer{
                    Read<std::uint32_t>(data, 0),
                    quadrant,
                    Read<std::uint16_t>(data, 6),
                    subrecord.type == kAlphaTexture,
                    {},
                });
                currentAlphaLayer =
                    landscape.layers.back().alphaLayer ?
                        &landscape.layers.back() : nullptr;
            } else if (subrecord.type == kAlphaData) {
                if (!currentAlphaLayer || data.size() % 8 != 0) {
                    return Failure("LAND VTXT lacks ATXT or has invalid length");
                }
                for (std::size_t offset = 0; offset < data.size(); offset += 8) {
                    const auto position = Read<std::uint16_t>(data, offset);
                    if (position >= kLandscapeAlphaCount) {
                        return Failure("LAND VTXT position lies outside 0..288");
                    }
                    currentAlphaLayer->alpha.push_back(LandscapeAlpha{
                        position,
                        Read<float>(data, offset + 4),
                    });
                }
            } else if (subrecord.type == kTextureList) {
                if (data.size() % 4 != 0) {
                    return Failure("LAND VTEX length is not a FormID array");
                }
                for (std::size_t offset = 0; offset < data.size(); offset += 4) {
                    landscape.textureFormIds.push_back(
                        Read<std::uint32_t>(data, offset));
                }
            }
        }
        return result;
    }

    namespace
    {
        constexpr std::string_view kDawnguard = "dawnguard.esm";
        constexpr std::string_view kSkyrim = "skyrim.esm";
        constexpr std::uint32_t kSoulCairnWorldspace = 0x001408u;
        constexpr std::uint32_t kParentWorldspace = 0x00003Cu;

        bool PluginNameEquals(
            std::string_view value,
            std::string_view expected) noexcept
        {
            if (value.size() != expected.size()) {
                return false;
            }
            for (std::size_t index = 0; index < value.size(); ++index) {
                auto left = static_cast<unsigned char>(value[index]);
                auto right = static_cast<unsigned char>(expected[index]);
                if (left >= static_cast<unsigned char>('A') &&
                    left <= static_cast<unsigned char>('Z')) {
                    left = static_cast<unsigned char>(left + ('a' - 'A'));
                }
                if (right >= static_cast<unsigned char>('A') &&
                    right <= static_cast<unsigned char>('Z')) {
                    right = static_cast<unsigned char>(right + ('a' - 'A'));
                }
                if (left != right) {
                    return false;
                }
            }
            return true;
        }

        struct ExpectedRecord
        {
            std::uint32_t landscapeId;
            std::uint32_t cellId;
            std::array<std::int32_t, 2> coordinates;
            std::size_t layerCount;
        };

        constexpr std::array kExpected{
            ExpectedRecord{ 0x00C0D9u, 0x0127C4u, { 7, 8 }, 3 },
            ExpectedRecord{ 0x00C143u, 0x0127C3u, { 8, 8 }, 2 },
            ExpectedRecord{ 0x00C0CDu, 0x01270Eu, { 9, 8 }, 6 },
            ExpectedRecord{ 0x00C0CEu, 0x012706u, { 9, 9 }, 2 },
        };
    }

    bool IsConfirmedSoulCairnRuntimeInitializationContext(
        const SoulCairnRuntimeInitializationContext& context) noexcept
    {
        // The engine's LAND initializer (ID 18788) runs for every LAND before
        // VHGT is parsed, so a later plugin overriding the CELL or WRLD does
        // not change the initialized surface. Only the LAND itself must still
        // come from Dawnguard. The WRLD values checked below must still hold
        // in the winning override (Frostbound overrides these records).
        if (!PluginNameEquals(context.landscapeKey.plugin, kDawnguard) ||
            !PluginNameEquals(context.worldspaceKey.plugin, kDawnguard) ||
            !PluginNameEquals(context.cellKey.plugin, kDawnguard) ||
            !PluginNameEquals(context.landscapeSource.plugin, kDawnguard) ||
            context.worldspaceKey.localId != kSoulCairnWorldspace ||
            (context.rawWorldspaceFormId & 0x00FFFFFFu) !=
                kSoulCairnWorldspace ||
            context.landscapeFlags != 0x1Cu ||
            !context.hasWorldspaceLandDefaults ||
            context.worldspaceLandHeightBits != 0x00000000u ||
            !context.hasWorldspaceParent ||
            context.rawWorldspaceParentFormId != kParentWorldspace ||
            context.worldspaceParentFlags != 0x0004u ||
            !context.resolvedWorldspaceParent ||
            !PluginNameEquals(context.resolvedWorldspaceParent->plugin, kSkyrim) ||
            context.resolvedWorldspaceParent->localId != kParentWorldspace) {
            return false;
        }

        return std::ranges::any_of(
            kExpected,
            [&](const ExpectedRecord& expected) {
                return expected.landscapeId == context.landscapeKey.localId &&
                    expected.landscapeId ==
                        (context.rawLandscapeFormId & 0x00FFFFFFu) &&
                    expected.cellId == context.cellKey.localId &&
                    expected.cellId ==
                        (context.rawCellFormId & 0x00FFFFFFu) &&
                    expected.coordinates == context.cellCoordinates &&
                    expected.layerCount == context.layerCount;
            });
    }

    bool ApplyConfirmedSoulCairnRuntimeInitialization(
        LandscapeRecord& landscape,
        const SoulCairnRuntimeInitializationContext& context) noexcept
    {
        if (!IsConfirmedSoulCairnRuntimeInitializationContext(context) ||
            landscape.formId != context.rawLandscapeFormId ||
            landscape.worldspaceFormId != context.rawWorldspaceFormId ||
            landscape.cellFormId != context.rawCellFormId ||
            landscape.flags != context.landscapeFlags ||
            landscape.layers.size() != context.layerCount ||
            landscape.heightOffset || landscape.heightDeltas ||
            landscape.normals || landscape.colors) {
            return false;
        }

        landscape.heightOffset = std::bit_cast<float>(
            context.worldspaceLandHeightBits);
        landscape.heightDeltas.emplace();
        landscape.heightDeltas->fill(0);
        landscape.normals.emplace();
        landscape.normals->fill(0);
        for (std::size_t vertex = 0;
             vertex < kLandscapeVertexCount;
             ++vertex) {
            (*landscape.normals)[vertex * 3 + 2] = 0x7Fu;
        }
        landscape.colors.emplace();
        landscape.colors->fill(0xFFu);
        return true;
    }

    bool ApplyMissingHeightLandInitialization(
        LandscapeRecord& landscape,
        float defaultLandHeight) noexcept
    {
        // Heights are rebuilt as (offset + deltas) * 8; dividing by 8 is exact
        // for every finite normal float, so the rebuilt height equals the
        // engine's plane value bit for bit.
        const float offset = defaultLandHeight / 8.0F;
        if ((landscape.flags & 0x1u) != 0u ||
            landscape.heightOffset || landscape.heightDeltas ||
            landscape.normals || landscape.colors ||
            !std::isfinite(defaultLandHeight) ||
            offset * 8.0F != defaultLandHeight) {
            return false;
        }
        landscape.heightOffset = offset;
        landscape.heightDeltas.emplace();
        landscape.heightDeltas->fill(0);
        landscape.normals.emplace();
        landscape.normals->fill(0);
        for (std::size_t vertex = 0; vertex < kLandscapeVertexCount; ++vertex) {
            (*landscape.normals)[vertex * 3 + 2] = 0x7Fu;
        }
        landscape.colors.emplace();
        landscape.colors->fill(0xFFu);
        return true;
    }

    DecodeResult<CellRecord> DecodeCellRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record)
    {
        DecodeResult<CellRecord> result{};
        result.value.formId = record.formId;
        const auto scan = ScanSubrecords(payload);
        if (!scan) {
            result.error = scan.error;
            return result;
        }
        bool foundData = false;
        bool foundCoordinates = false;
        bool foundWaterLevel = false;
        for (const auto& subrecord : scan.subrecords) {
            const auto data = payload.subspan(
                subrecord.dataOffset,
                subrecord.dataSize);
            if (subrecord.type == kCellData) {
                if (foundData ||
                    (data.size() != sizeof(std::uint8_t) &&
                     data.size() != sizeof(std::uint16_t))) {
                    result.error =
                        "CELL DATA must occur at most once with one or two flag bytes";
                    return result;
                }
                result.value.flags = data.size() == sizeof(std::uint8_t) ?
                    static_cast<std::uint16_t>(Read<std::uint8_t>(data, 0)) :
                    Read<std::uint16_t>(data, 0);
                foundData = true;
            } else if (subrecord.type == kCellCoordinates) {
                if (foundCoordinates ||
                    (data.size() != 8 && data.size() != 12)) {
                    result.error =
                        "CELL XCLC must occur at most once with eight or twelve bytes";
                    return result;
                }
                result.value.coordinates = std::array<std::int32_t, 2>{
                    Read<std::int32_t>(data, 0),
                    Read<std::int32_t>(data, 4),
                };
                foundCoordinates = true;
            } else if (subrecord.type == kCellWaterLevel) {
                if (foundWaterLevel || data.size() != sizeof(float)) {
                    result.error =
                        "CELL XCLW must occur at most once with exactly four bytes";
                    return result;
                }
                result.value.waterLevel = Read<float>(data, 0);
                foundWaterLevel = true;
            }
        }
        return result;
    }

    DecodeResult<std::array<float, kLandscapeVertexCount>>
        ReconstructLandscapeHeights(const LandscapeRecord& landscape)
    {
        DecodeResult<std::array<float, kLandscapeVertexCount>> result{};
        if (!landscape.heightOffset || !landscape.heightDeltas) {
            result.error = "LAND record has no VHGT data";
            return result;
        }

        float previousRowStart = *landscape.heightOffset;
        for (std::size_t row = 0; row < kLandscapeSide; ++row) {
            const auto rowOffset = row * kLandscapeSide;
            float height = previousRowStart +
                           static_cast<float>((*landscape.heightDeltas)[rowOffset]);
            previousRowStart = height;
            result.value[rowOffset] = height * 8.0F;
            for (std::size_t column = 1; column < kLandscapeSide; ++column) {
                height += static_cast<float>(
                    (*landscape.heightDeltas)[rowOffset + column]);
                result.value[rowOffset + column] = height * 8.0F;
            }
        }
        return result;
    }

    DecodeResult<std::array<std::uint8_t, kLandscapeAlphaPlaneSize>>
        ExpandLandscapeAlphaPlane(const LandscapeRecord& landscape)
    {
        DecodeResult<std::array<std::uint8_t, kLandscapeAlphaPlaneSize>> result{};
        for (const auto& layer : landscape.layers) {
            if (!layer.alphaLayer) {
                continue;
            }
            if (layer.quadrant >= kLandscapeQuadrantCount) {
                result.error = "LAND alpha quadrant lies outside 0..3";
                return result;
            }
            if (layer.layerNumber >= kLandscapeAlphaLayerCount) {
                result.error = "LAND alpha layer lies outside 0..5";
                return result;
            }
            // The native alpha setter (0x2A56C0) rejects layer >= 5, so a
            // layer-5 ATXT keeps its texture slot but its alpha stays zero.
            // The five-master engine reference sweep confirms the slot never
            // activates (experiments/engine-reference-sweep.md).
            if (layer.layerNumber >= kLandscapeNativeAlphaWritableLayers) {
                continue;
            }
            for (const auto& alpha : layer.alpha) {
                if (alpha.position >= kLandscapeAlphaCount) {
                    result.error = "LAND alpha position lies outside 0..288";
                    return result;
                }
                if (!std::isfinite(alpha.opacity) ||
                    alpha.opacity < 0.0F || alpha.opacity > 1.0F) {
                    result.error = "LAND alpha opacity lies outside 0..1";
                    return result;
                }
                const auto offset =
                    static_cast<std::size_t>(layer.quadrant) *
                        kLandscapeAlphaCount * kLandscapeAlphaLayerCount +
                    static_cast<std::size_t>(alpha.position) *
                        kLandscapeAlphaLayerCount +
                    layer.layerNumber;
                result.value[offset] = static_cast<std::uint8_t>(
                    alpha.opacity * 255.0F);
            }
        }
        return result;
    }

    std::optional<std::array<float, 2>>
        ComputeLandscapeAlphaVertexWorldPosition(
            const std::array<std::int32_t, 2>& cellCoordinates,
            std::uint8_t quadrant,
            std::uint16_t position) noexcept
    {
        if (quadrant >= kLandscapeQuadrantCount ||
            position >= kLandscapeAlphaCount) {
            return std::nullopt;
        }

        const auto row = position / kLandscapeAlphaSide;
        const auto column = position % kLandscapeAlphaSide;
        const float quadrantX = (quadrant & 1u) != 0u ?
            kLandscapeQuadrantSize : 0.0F;
        const float quadrantY = (quadrant & 2u) != 0u ?
            kLandscapeQuadrantSize : 0.0F;
        return std::array<float, 2>{
            static_cast<float>(cellCoordinates[0]) * kLandscapeCellSize +
                quadrantX + static_cast<float>(column) *
                    kLandscapeVertexSpacing,
            static_cast<float>(cellCoordinates[1]) * kLandscapeCellSize +
                quadrantY + static_cast<float>(row) *
                    kLandscapeVertexSpacing,
        };
    }

    std::optional<std::int32_t> ComputeExteriorCellCoordinate(
        float worldCoordinate) noexcept
    {
        if (!std::isfinite(worldCoordinate) ||
            worldCoordinate <
                static_cast<float>((std::numeric_limits<std::int32_t>::min)()) ||
            worldCoordinate >=
                static_cast<float>((std::numeric_limits<std::int32_t>::max)())) {
            return std::nullopt;
        }

        const auto floored = static_cast<std::int32_t>(
            std::floor(worldCoordinate));
        constexpr std::int64_t kCellSize = 4096;
        if (floored >= 0) {
            return floored / static_cast<std::int32_t>(kCellSize);
        }
        return static_cast<std::int32_t>(
            -((-static_cast<std::int64_t>(floored) + kCellSize - 1) /
              kCellSize));
    }

    std::optional<std::array<std::int32_t, 2>>
        ComputeExteriorCellCoordinates(
            const std::array<float, 2>& worldPosition) noexcept
    {
        const auto x = ComputeExteriorCellCoordinate(worldPosition[0]);
        const auto y = ComputeExteriorCellCoordinate(worldPosition[1]);
        if (!x || !y) {
            return std::nullopt;
        }
        return std::array<std::int32_t, 2>{ *x, *y };
    }

    std::optional<LandscapeGrassDescriptor> BuildLandscapeGrassDescriptor(
        const std::array<std::int32_t, 2>& cellCoordinates,
        const std::array<float, 2>& worldPosition) noexcept
    {
        if (!std::isfinite(worldPosition[0]) ||
            !std::isfinite(worldPosition[1])) {
            return std::nullopt;
        }

        const std::array<float, 2> cellMinimum{
            static_cast<float>(cellCoordinates[0]) * kLandscapeCellSize,
            static_cast<float>(cellCoordinates[1]) * kLandscapeCellSize,
        };
        const std::array<float, 2> cellLocal{
            worldPosition[0] - cellMinimum[0],
            worldPosition[1] - cellMinimum[1],
        };
        if (cellLocal[0] < 0.0F || cellLocal[0] > kLandscapeCellSize ||
            cellLocal[1] < 0.0F || cellLocal[1] > kLandscapeCellSize) {
            return std::nullopt;
        }

        const auto quadrantColumn = OwningInterval(
            cellLocal[0],
            static_cast<std::int32_t>(kLandscapeQuadrantSize));
        const auto quadrantRow = OwningInterval(
            cellLocal[1],
            static_cast<std::int32_t>(kLandscapeQuadrantSize));
        if (quadrantColumn < 0 || quadrantColumn > 1 ||
            quadrantRow < 0 || quadrantRow > 1) {
            return std::nullopt;
        }

        LandscapeGrassDescriptor result{};
        result.quadrant = static_cast<std::uint8_t>(
            quadrantColumn + quadrantRow * 2);
        result.quadrantLocalPosition = {
            cellLocal[0] - static_cast<float>(quadrantColumn) *
                kLandscapeQuadrantSize,
            cellLocal[1] - static_cast<float>(quadrantRow) *
                kLandscapeQuadrantSize,
        };

        const auto vertexColumn = OwningInterval(
            result.quadrantLocalPosition[0],
            static_cast<std::int32_t>(kLandscapeVertexSpacing));
        const auto vertexRow = OwningInterval(
            result.quadrantLocalPosition[1],
            static_cast<std::int32_t>(kLandscapeVertexSpacing));
        if (vertexColumn < 0 || vertexColumn > 15 ||
            vertexRow < 0 || vertexRow > 15) {
            return std::nullopt;
        }
        result.vertexColumn = static_cast<std::uint8_t>(vertexColumn);
        result.vertexRow = static_cast<std::uint8_t>(vertexRow);
        result.triangleLocalPosition = {
            result.quadrantLocalPosition[0] -
                static_cast<float>(vertexColumn) * kLandscapeVertexSpacing,
            result.quadrantLocalPosition[1] -
                static_cast<float>(vertexRow) * kLandscapeVertexSpacing,
        };

        const auto lowerLeft = static_cast<std::uint16_t>(
            vertexRow * static_cast<std::int32_t>(kLandscapeAlphaSide) +
            vertexColumn);
        result.oddSquare = ((vertexColumn + vertexRow) & 1) != 0;
        if (!result.oddSquare) {
            // Even squares use the lower-left to upper-right diagonal.
            result.alternateTriangle =
                result.triangleLocalPosition[0] <=
                result.triangleLocalPosition[1];
            result.trianglePositions = {
                static_cast<std::uint16_t>(
                    lowerLeft + (result.alternateTriangle ? 17 : 1)),
                lowerLeft,
                static_cast<std::uint16_t>(lowerLeft + 18),
            };
        } else {
            // Odd squares use the upper-left to lower-right diagonal.
            result.alternateTriangle =
                result.triangleLocalPosition[0] +
                    result.triangleLocalPosition[1] >
                kLandscapeVertexSpacing;
            result.trianglePositions = {
                static_cast<std::uint16_t>(
                    lowerLeft + (result.alternateTriangle ? 18 : 0)),
                static_cast<std::uint16_t>(lowerLeft + 1),
                static_cast<std::uint16_t>(lowerLeft + 17),
            };
        }

        const auto integralX = static_cast<std::int32_t>(worldPosition[0]);
        const auto integralY = static_cast<std::int32_t>(worldPosition[1]);
        // The loaded helper bypasses the distance loop at an exact 128-unit
        // world vertex and addresses that quadrant vertex directly.
        if (integralX % 128 == 0 && integralY % 128 == 0) {
            const auto column = static_cast<std::uint16_t>(
                result.quadrantLocalPosition[0] / kLandscapeVertexSpacing);
            const auto row = static_cast<std::uint16_t>(
                result.quadrantLocalPosition[1] / kLandscapeVertexSpacing);
            result.selectedPosition = static_cast<std::uint16_t>(
                row * kLandscapeAlphaSide + column);
            return result;
        }

        float bestDistance = (std::numeric_limits<float>::max)();
        result.selectedPosition = result.trianglePositions[0];
        for (const auto position : result.trianglePositions) {
            const float vertexX = static_cast<float>(
                position % kLandscapeAlphaSide) * kLandscapeVertexSpacing;
            const float vertexY = static_cast<float>(
                position / kLandscapeAlphaSide) * kLandscapeVertexSpacing;
            const float deltaX = vertexX - result.quadrantLocalPosition[0];
            const float deltaY = vertexY - result.quadrantLocalPosition[1];
            const float distance = deltaY * deltaY + deltaX * deltaX;
            if (distance < bestDistance) {
                bestDistance = distance;
                result.selectedPosition = position;
            }
        }
        return result;
    }

    std::optional<std::size_t> ResolveLandscapeVertexIndex(
        std::uint8_t quadrant,
        std::uint16_t quadrantPosition) noexcept
    {
        if (quadrant >= kLandscapeQuadrantCount ||
            quadrantPosition >= kLandscapeAlphaCount) {
            return std::nullopt;
        }
        const auto localColumn = quadrantPosition % kLandscapeAlphaSide;
        const auto localRow = quadrantPosition / kLandscapeAlphaSide;
        const auto globalColumn = localColumn +
            ((quadrant & 1u) != 0u ? 16u : 0u);
        const auto globalRow = localRow +
            ((quadrant & 2u) != 0u ? 16u : 0u);
        return static_cast<std::size_t>(
            globalRow * kLandscapeSide + globalColumn);
    }

    std::optional<std::array<float, 3>> SampleLandscapeGrassNormal(
        const std::array<std::uint8_t, kLandscapeVertexCount * 3>& normals,
        const std::array<std::int32_t, 2>& cellCoordinates,
        const std::array<float, 2>& worldPosition) noexcept
    {
        const auto descriptor = BuildLandscapeGrassDescriptor(
            cellCoordinates,
            worldPosition);
        if (!descriptor) {
            return std::nullopt;
        }
        const auto vertexIndex = ResolveLandscapeVertexIndex(
            descriptor->quadrant,
            descriptor->selectedPosition);
        if (!vertexIndex) {
            return std::nullopt;
        }
        const auto offset = *vertexIndex * 3;
        const float x = static_cast<float>(
            std::bit_cast<std::int8_t>(normals[offset])) *
            kLandscapeNormalScale;
        const float y = static_cast<float>(
            std::bit_cast<std::int8_t>(normals[offset + 1])) *
            kLandscapeNormalScale;
        const float z = static_cast<float>(
            std::bit_cast<std::int8_t>(normals[offset + 2])) *
            kLandscapeNormalScale;
        float squaredLength = x * x;
        squaredLength += y * y;
        squaredLength += z * z;
        if (squaredLength <= 0.0F) {
            return std::array<float, 3>{};
        }
        const float length = std::sqrt(squaredLength);
        const float inverseLength = 1.0F / length;
        return std::array<float, 3>{
            x * inverseLength,
            y * inverseLength,
            z * inverseLength,
        };
    }

    std::optional<std::array<float, 4>> SampleLandscapeGrassColor(
        const std::array<std::uint8_t, kLandscapeVertexCount * 3>& colors,
        const std::array<std::int32_t, 2>& cellCoordinates,
        const std::array<float, 2>& worldPosition) noexcept
    {
        const auto descriptor = BuildLandscapeGrassDescriptor(
            cellCoordinates,
            worldPosition);
        if (!descriptor) {
            return std::nullopt;
        }
        const auto vertexIndex = ResolveLandscapeVertexIndex(
            descriptor->quadrant,
            descriptor->selectedPosition);
        if (!vertexIndex) {
            return std::nullopt;
        }
        const auto offset = *vertexIndex * 3;
        return std::array<float, 4>{
            static_cast<float>(colors[offset]) * kLandscapeColorScale,
            static_cast<float>(colors[offset + 1]) * kLandscapeColorScale,
            static_cast<float>(colors[offset + 2]) * kLandscapeColorScale,
            1.0F,
        };
    }

    std::optional<std::array<float, 4>> SampleLandscapeGrassColor(
        const LandscapeRecord& landscape,
        const std::array<std::int32_t, 2>& cellCoordinates,
        const std::array<float, 2>& worldPosition) noexcept
    {
        if (!BuildLandscapeGrassDescriptor(cellCoordinates, worldPosition)) {
            return std::nullopt;
        }
        if (!landscape.colors) {
            // Skyrim initializes the inline LoadedLandData color plane to
            // 0xFF when LAND has no VCLR subrecord.
            return std::array<float, 4>{ 1.0F, 1.0F, 1.0F, 1.0F };
        }
        return SampleLandscapeGrassColor(
            *landscape.colors,
            cellCoordinates,
            worldPosition);
    }

    float SampleLandscapeHeight(
        const std::array<float, kLandscapeVertexCount>& heights,
        std::int32_t cellX,
        std::int32_t cellY,
        float worldX,
        float worldY) noexcept
    {
        const float minimumX = static_cast<float>(cellX) * kLandscapeCellSize;
        const float minimumY = static_cast<float>(cellY) * kLandscapeCellSize;
        const float gridX = std::clamp(
            (worldX - minimumX) / kLandscapeVertexSpacing,
            0.0F,
            32.0F);
        const float gridY = std::clamp(
            (worldY - minimumY) / kLandscapeVertexSpacing,
            0.0F,
            32.0F);
        const auto x0 = static_cast<std::size_t>(std::floor(gridX));
        const auto y0 = static_cast<std::size_t>(std::floor(gridY));
        const auto x1 = (std::min)(x0 + 1, kLandscapeSide - 1);
        const auto y1 = (std::min)(y0 + 1, kLandscapeSide - 1);
        const float tx = gridX - static_cast<float>(x0);
        const float ty = gridY - static_cast<float>(y0);
        const float h00 = heights[y0 * kLandscapeSide + x0];
        const float h10 = heights[y0 * kLandscapeSide + x1];
        const float h01 = heights[y1 * kLandscapeSide + x0];
        const float h11 = heights[y1 * kLandscapeSide + x1];

        if (((x0 + y0) & 1u) == 0u) {
            if (tx >= ty) {
                return h00 + tx * (h10 - h00) + ty * (h11 - h10);
            }
            return h00 + ty * (h01 - h00) + tx * (h11 - h01);
        }
        if (tx + ty <= 1.0F) {
            return h00 + tx * (h10 - h00) + ty * (h01 - h00);
        }
        return h11 + (1.0F - tx) * (h01 - h11) +
               (1.0F - ty) * (h10 - h11);
    }

}
