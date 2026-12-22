#pragma once

#include <array>

#include "ogc/records/GrassRecords.h"
#include "ogc/records/PluginScanner.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr std::uint16_t kWorldspaceParentUseLandData = 1u << 0u;
    inline constexpr std::uint16_t kWorldspaceParentUseWaterData = 1u << 3u;
    // Serialized WRLD DATA bit name; native CGID writer behavior is unverified.
    inline constexpr std::uint8_t kWorldspaceNoGrass = 1u << 7u;
    // WRLD DATA 0x40, Fixed Dimensions: the engine loads the grid around WCTR.
    inline constexpr std::uint8_t kWorldspaceFixedDimensions = 1u << 6u;
    inline constexpr float kCellWaterDefaultThreshold = 2147483600.0F;

    struct WorldspaceParentData
    {
        std::uint32_t worldspaceFormId{};
        std::uint16_t flags{};
    };

    struct WorldspaceLandDefaults
    {
        float landHeight{};
        float waterHeight{};
    };

    struct WorldspaceRecord
    {
        std::uint32_t formId{};
        std::string editorId;
        std::optional<std::uint8_t> flags;
        std::optional<WorldspaceParentData> parent;
        std::optional<std::uint32_t> waterFormId;
        std::optional<std::uint32_t> lodWaterFormId;
        std::optional<float> lodWaterHeight;
        std::optional<WorldspaceLandDefaults> landDefaults;
        // WCTR: the fixed-dimensions centre cell (int16 x, int16 y).
        std::optional<std::array<std::int16_t, 2>> fixedCenterCell;
    };

    struct WorldspaceLargeReferenceCell
    {
        std::int16_t x{};
        std::int16_t y{};
    };

    struct WorldspaceLargeReferenceEntry
    {
        std::uint32_t referenceFormId{};
        WorldspaceLargeReferenceCell containingCell;
        std::size_t sourceEntryIndex{};
        bool duplicateReferenceFormId{};
        bool duplicateExactEntry{};
    };

    struct WorldspaceLargeReferenceBlock
    {
        WorldspaceLargeReferenceCell gridCell;
        std::size_t sourceSubrecordIndex{};
        std::size_t sourceRnamIndex{};
        bool duplicateGridCell{};
        std::vector<WorldspaceLargeReferenceEntry> entries;
    };

    struct WorldspaceLargeReferenceCounters
    {
        std::size_t blocks{};
        std::size_t references{};
        std::size_t duplicateGridBlocks{};
        std::size_t duplicateReferenceFormIds{};
        std::size_t duplicateExactEntries{};
    };

    struct WorldspaceLargeReferenceDefinition
    {
        std::uint32_t rawWorldspaceFormId{};
        std::uint32_t recordFlags{};
        std::size_t sourcePluginIndex{};
        std::size_t sourceRecordIndex{};
        std::vector<WorldspaceLargeReferenceBlock> blocks;
        WorldspaceLargeReferenceCounters counters;
    };

    struct WorldspaceWaterNode
    {
        std::optional<float> defaultWaterHeight;
        std::optional<std::size_t> parentIndex;
        std::uint16_t parentFlags{};
        bool hasParent{};
    };

    enum class WaterResolutionStatus
    {
        resolvedCell,
        resolvedWorldspace,
        noWater,
        interior,
        missingCellFlags,
        missingWorldspace,
        missingParent,
        missingWorldspaceDefault,
        parentCycle,
    };

    struct WaterResolution
    {
        WaterResolutionStatus status{ WaterResolutionStatus::missingWorldspace };
        std::optional<float> waterHeight;
        std::optional<std::size_t> sourceWorldspaceIndex;
    };

    [[nodiscard]] DecodeResult<WorldspaceRecord> DecodeWorldspaceRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record);
    // This preserves one WRLD definition exactly as supplied. It neither
    // resolves FormIDs nor applies Skyrim's runtime merge/filter/attachment
    // behavior.
    [[nodiscard]] DecodeResult<WorldspaceLargeReferenceDefinition>
        DecodeWorldspaceLargeReferenceDefinition(
            std::span<const std::byte> payload,
            const PluginRecord& record,
            std::size_t sourcePluginIndex,
            std::size_t sourceRecordIndex);
    [[nodiscard]] WaterResolution ResolveWorldspaceDefaultWater(
        std::span<const WorldspaceWaterNode> worldspaces,
        std::size_t worldspaceIndex);
    [[nodiscard]] WaterResolution ResolveExteriorCellWater(
        std::optional<std::uint16_t> cellFlags,
        std::optional<float> rawCellWaterHeight,
        std::span<const WorldspaceWaterNode> worldspaces,
        std::optional<std::size_t> worldspaceIndex);
}
