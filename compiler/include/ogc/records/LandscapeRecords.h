#pragma once

#include "ogc/records/GrassRecords.h"
#include "ogc/records/LoadOrder.h"
#include "ogc/records/PluginScanner.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr std::size_t kLandscapeSide = 33;
    inline constexpr std::size_t kLandscapeVertexCount =
        kLandscapeSide * kLandscapeSide;
    inline constexpr std::size_t kLandscapeAlphaSide = 17;
    inline constexpr std::size_t kLandscapeAlphaCount =
        kLandscapeAlphaSide * kLandscapeAlphaSide;
    inline constexpr std::size_t kLandscapeQuadrantCount = 4;
    inline constexpr std::size_t kLandscapeAlphaLayerCount = 6;
    inline constexpr std::size_t kLandscapeNativeAlphaWritableLayers = 5;
    inline constexpr std::size_t kLandscapeAlphaPlaneSize =
        kLandscapeQuadrantCount * kLandscapeAlphaCount *
        kLandscapeAlphaLayerCount;
    inline constexpr float kLandscapeCellSize = 4096.0F;
    inline constexpr float kLandscapeQuadrantSize = 2048.0F;
    inline constexpr float kLandscapeVertexSpacing = 128.0F;
    inline constexpr float kLandscapeNormalScale = 1.0F / 127.0F;
    inline constexpr float kLandscapeColorScale = 1.0F / 255.0F;

    struct LandscapeAlpha
    {
        std::uint16_t position{};
        float opacity{};
    };

    struct LandscapeLayer
    {
        std::uint32_t textureFormId{};
        std::uint8_t quadrant{};
        std::uint16_t layerNumber{};
        bool alphaLayer{};
        std::vector<LandscapeAlpha> alpha;
    };

    struct LandscapeRecord
    {
        std::uint32_t formId{};
        std::uint32_t worldspaceFormId{};
        std::uint32_t cellFormId{};
        std::uint32_t flags{};
        std::optional<std::array<std::uint8_t, kLandscapeVertexCount * 3>> normals;
        std::optional<float> heightOffset;
        std::optional<std::array<std::int8_t, kLandscapeVertexCount>> heightDeltas;
        std::optional<std::array<std::uint8_t, kLandscapeVertexCount * 3>> colors;
        std::vector<LandscapeLayer> layers;
        std::vector<std::uint32_t> textureFormIds;
    };

    struct SoulCairnSourceProvenance
    {
        std::string plugin;
        std::size_t pluginIndex{};
        std::size_t recordIndex{};

        [[nodiscard]] bool operator==(
            const SoulCairnSourceProvenance&) const = default;
    };

    // This is the immutable approval snapshot shared by plan and assembly.
    // The source identities identify the winning serialized definitions, while
    // the effective WRLD fields prevent an origin FormKey from authorizing an
    // override with different DNAM/WNAM/PNAM state.
    struct SoulCairnRuntimeInitializationContext
    {
        FormKey landscapeKey;
        FormKey worldspaceKey;
        FormKey cellKey;
        std::uint32_t rawLandscapeFormId{};
        std::uint32_t rawWorldspaceFormId{};
        std::uint32_t rawCellFormId{};
        std::uint32_t landscapeFlags{};
        std::array<std::int32_t, 2> cellCoordinates{};
        std::size_t layerCount{};
        SoulCairnSourceProvenance landscapeSource;
        SoulCairnSourceProvenance worldspaceSource;
        SoulCairnSourceProvenance cellSource;
        bool hasWorldspaceLandDefaults{};
        std::uint32_t worldspaceLandHeightBits{};
        bool hasWorldspaceParent{};
        std::uint32_t rawWorldspaceParentFormId{};
        std::uint16_t worldspaceParentFlags{};
        std::optional<FormKey> resolvedWorldspaceParent;

        [[nodiscard]] bool operator==(
            const SoulCairnRuntimeInitializationContext&) const = default;
    };

    struct CellRecord
    {
        std::uint32_t formId{};
        std::optional<std::uint16_t> flags;
        std::optional<std::array<std::int32_t, 2>> coordinates;
        std::optional<float> waterLevel;
    };

    inline constexpr std::uint16_t kCellIsInterior = 1u << 0u;
    inline constexpr std::uint16_t kCellHasWater = 1u << 1u;

    struct LandscapeGrassDescriptor
    {
        std::uint8_t quadrant{};
        std::uint8_t vertexColumn{};
        std::uint8_t vertexRow{};
        std::array<float, 2> quadrantLocalPosition{};
        std::array<float, 2> triangleLocalPosition{};
        std::array<std::uint16_t, 3> trianglePositions{};
        std::uint16_t selectedPosition{};
        bool oddSquare{};
        bool alternateTriangle{};
    };

    [[nodiscard]] DecodeResult<LandscapeRecord> DecodeLandscapeRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record);
    [[nodiscard]] bool IsConfirmedSoulCairnRuntimeInitializationContext(
        const SoulCairnRuntimeInitializationContext& context) noexcept;
    [[nodiscard]] bool ApplyConfirmedSoulCairnRuntimeInitialization(
        LandscapeRecord& landscape,
        const SoulCairnRuntimeInitializationContext& context) noexcept;
    // ID 18788 (LAND loaded-data initializer, Skyrim 1.6.1170) writes the
    // worldspace default land height (ID 20483) to every height, an up normal
    // [0,0,127] and white colour to every vertex before the record's VHGT,
    // VNML and VCLR are parsed. A LAND whose DATA bit 0x1 is clear and that
    // has none of those subrecords keeps these values. Returns false and
    // leaves the record unchanged for any other record.
    [[nodiscard]] bool ApplyMissingHeightLandInitialization(
        LandscapeRecord& landscape,
        float defaultLandHeight) noexcept;
    [[nodiscard]] DecodeResult<CellRecord> DecodeCellRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record);
    [[nodiscard]] DecodeResult<std::array<float, kLandscapeVertexCount>>
        ReconstructLandscapeHeights(const LandscapeRecord& landscape);
    [[nodiscard]] DecodeResult<
        std::array<std::uint8_t, kLandscapeAlphaPlaneSize>>
        ExpandLandscapeAlphaPlane(const LandscapeRecord& landscape);
    [[nodiscard]] std::optional<std::array<float, 2>>
        ComputeLandscapeAlphaVertexWorldPosition(
            const std::array<std::int32_t, 2>& cellCoordinates,
            std::uint8_t quadrant,
            std::uint16_t position) noexcept;
    [[nodiscard]] std::optional<std::int32_t>
        ComputeExteriorCellCoordinate(float worldCoordinate) noexcept;
    [[nodiscard]] std::optional<std::array<std::int32_t, 2>>
        ComputeExteriorCellCoordinates(
            const std::array<float, 2>& worldPosition) noexcept;
    [[nodiscard]] std::optional<LandscapeGrassDescriptor>
        BuildLandscapeGrassDescriptor(
            const std::array<std::int32_t, 2>& cellCoordinates,
            const std::array<float, 2>& worldPosition) noexcept;
    [[nodiscard]] std::optional<std::size_t>
        ResolveLandscapeVertexIndex(
            std::uint8_t quadrant,
            std::uint16_t quadrantPosition) noexcept;
    [[nodiscard]] std::optional<std::array<float, 3>>
        SampleLandscapeGrassNormal(
            const std::array<std::uint8_t, kLandscapeVertexCount * 3>& normals,
            const std::array<std::int32_t, 2>& cellCoordinates,
            const std::array<float, 2>& worldPosition) noexcept;
    [[nodiscard]] std::optional<std::array<float, 4>>
        SampleLandscapeGrassColor(
            const std::array<std::uint8_t, kLandscapeVertexCount * 3>& colors,
            const std::array<std::int32_t, 2>& cellCoordinates,
            const std::array<float, 2>& worldPosition) noexcept;
    [[nodiscard]] std::optional<std::array<float, 4>>
        SampleLandscapeGrassColor(
            const LandscapeRecord& landscape,
            const std::array<std::int32_t, 2>& cellCoordinates,
            const std::array<float, 2>& worldPosition) noexcept;
    [[nodiscard]] float SampleLandscapeHeight(
        const std::array<float, kLandscapeVertexCount>& heights,
        std::int32_t cellX,
        std::int32_t cellY,
        float worldX,
        float worldY) noexcept;
}
