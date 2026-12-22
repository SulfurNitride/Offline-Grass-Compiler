#include "ogc/records/WorldspaceRecords.h"

#include "ogc/records/LandscapeRecords.h"
#include "ogc/records/RecordReader.h"

#include <cstring>
#include <functional>
#include <limits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kEditorId = 0x44494445u;
        constexpr std::uint32_t kWorldspaceData = 0x41544144u;
        constexpr std::uint32_t kWorldspace = 0x444C5257u;
        constexpr std::uint32_t kLargeReferences = 0x4D414E52u;
        constexpr std::uint32_t kParentWorldspace = 0x4D414E57u;
        constexpr std::uint32_t kParentFlags = 0x4D414E50u;
        constexpr std::uint32_t kWater = 0x324D414Eu;
        constexpr std::uint32_t kLodWater = 0x334D414Eu;
        constexpr std::uint32_t kLodWaterHeight = 0x344D414Eu;
        constexpr std::uint32_t kLandDefaults = 0x4D414E44u;
        constexpr std::uint32_t kFixedCenterCell = 0x52544357u;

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

        struct LargeReferenceCellHash
        {
            [[nodiscard]] std::size_t operator()(
                const WorldspaceLargeReferenceCell& cell) const noexcept
            {
                const auto x = static_cast<std::uint16_t>(cell.x);
                const auto y = static_cast<std::uint16_t>(cell.y);
                return std::hash<std::uint32_t>{}(
                    static_cast<std::uint32_t>(x) |
                    (static_cast<std::uint32_t>(y) << 16u));
            }
        };

        struct LargeReferenceCellEqual
        {
            [[nodiscard]] bool operator()(
                const WorldspaceLargeReferenceCell& left,
                const WorldspaceLargeReferenceCell& right) const noexcept
            {
                return left.x == right.x && left.y == right.y;
            }
        };

        struct LargeReferenceEntryKey
        {
            WorldspaceLargeReferenceCell gridCell;
            std::uint32_t referenceFormId{};
            WorldspaceLargeReferenceCell containingCell;
        };

        struct LargeReferenceEntryKeyHash
        {
            [[nodiscard]] std::size_t operator()(
                const LargeReferenceEntryKey& key) const noexcept
            {
                auto hash = LargeReferenceCellHash{}(key.gridCell);
                const auto combine = [&hash](std::size_t value) {
                    hash ^= value + 0x9E3779B9u + (hash << 6u) +
                        (hash >> 2u);
                };
                combine(std::hash<std::uint32_t>{}(key.referenceFormId));
                combine(LargeReferenceCellHash{}(key.containingCell));
                return hash;
            }
        };

        struct LargeReferenceEntryKeyEqual
        {
            [[nodiscard]] bool operator()(
                const LargeReferenceEntryKey& left,
                const LargeReferenceEntryKey& right) const noexcept
            {
                return LargeReferenceCellEqual{}(
                           left.gridCell, right.gridCell) &&
                    left.referenceFormId == right.referenceFormId &&
                    LargeReferenceCellEqual{}(
                        left.containingCell, right.containingCell);
            }
        };
    }

    DecodeResult<WorldspaceRecord> DecodeWorldspaceRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record)
    {
        DecodeResult<WorldspaceRecord> result{};
        result.value.formId = record.formId;
        const auto scan = ScanSubrecords(payload);
        if (!scan) {
            result.error = scan.error;
            return result;
        }

        std::optional<std::uint32_t> parentWorldspaceFormId;
        std::optional<std::uint16_t> parentFlags;
        for (const auto& subrecord : scan.subrecords) {
            const auto data = payload.subspan(
                subrecord.dataOffset,
                subrecord.dataSize);
            if (subrecord.type == kEditorId) {
                result.value.editorId = ReadString(data);
            } else if (subrecord.type == kWorldspaceData) {
                if (data.size() != sizeof(std::uint8_t) ||
                    result.value.flags.has_value()) {
                    result.error = "WRLD DATA must occur once and contain exactly one byte";
                    return result;
                }
                result.value.flags = Read<std::uint8_t>(data, 0);
            } else if (subrecord.type == kParentWorldspace) {
                if (data.size() != sizeof(std::uint32_t)) {
                    result.error = "WRLD WNAM must contain exactly one FormID";
                    return result;
                }
                parentWorldspaceFormId = Read<std::uint32_t>(data, 0);
            } else if (subrecord.type == kParentFlags) {
                if (data.size() != sizeof(std::uint16_t)) {
                    result.error = "WRLD PNAM must contain exactly two bytes";
                    return result;
                }
                parentFlags = Read<std::uint16_t>(data, 0);
            } else if (subrecord.type == kWater) {
                if (data.size() != sizeof(std::uint32_t)) {
                    result.error = "WRLD NAM2 must contain exactly one FormID";
                    return result;
                }
                result.value.waterFormId = Read<std::uint32_t>(data, 0);
            } else if (subrecord.type == kLodWater) {
                if (data.size() != sizeof(std::uint32_t)) {
                    result.error = "WRLD NAM3 must contain exactly one FormID";
                    return result;
                }
                result.value.lodWaterFormId = Read<std::uint32_t>(data, 0);
            } else if (subrecord.type == kLodWaterHeight) {
                if (data.size() != sizeof(float)) {
                    result.error = "WRLD NAM4 must contain exactly four bytes";
                    return result;
                }
                result.value.lodWaterHeight = Read<float>(data, 0);
            } else if (subrecord.type == kFixedCenterCell) {
                if (data.size() != sizeof(std::int16_t) * 2) {
                    result.error = "WRLD WCTR must contain exactly two int16 values";
                    return result;
                }
                result.value.fixedCenterCell = std::array<std::int16_t, 2>{
                    Read<std::int16_t>(data, 0),
                    Read<std::int16_t>(data, sizeof(std::int16_t)),
                };
            } else if (subrecord.type == kLandDefaults) {
                if (data.size() != sizeof(float) * 2) {
                    result.error = "WRLD DNAM must contain exactly two floats";
                    return result;
                }
                result.value.landDefaults = WorldspaceLandDefaults{
                    Read<float>(data, 0),
                    Read<float>(data, sizeof(float)),
                };
            }
        }

        if (parentWorldspaceFormId.has_value() != parentFlags.has_value()) {
            result.error = "WRLD parent data requires both WNAM and PNAM";
            return result;
        }
        if (parentWorldspaceFormId) {
            result.value.parent = WorldspaceParentData{
                *parentWorldspaceFormId,
                *parentFlags,
            };
        }
        return result;
    }

    DecodeResult<WorldspaceLargeReferenceDefinition>
        DecodeWorldspaceLargeReferenceDefinition(
            std::span<const std::byte> payload,
            const PluginRecord& record,
            std::size_t sourcePluginIndex,
            std::size_t sourceRecordIndex)
    {
        DecodeResult<WorldspaceLargeReferenceDefinition> result;
        if (record.type != kWorldspace) {
            result.error = "large-reference decoder requires WRLD";
            return result;
        }

        auto& definition = result.value;
        definition.rawWorldspaceFormId = record.formId;
        definition.recordFlags = record.flags;
        definition.sourcePluginIndex = sourcePluginIndex;
        definition.sourceRecordIndex = sourceRecordIndex;

        const auto scan = ScanSubrecords(payload);
        if (!scan) {
            result.error = scan.error;
            return result;
        }

        std::unordered_set<
            WorldspaceLargeReferenceCell,
            LargeReferenceCellHash,
            LargeReferenceCellEqual>
            seenGridCells;
        std::unordered_set<std::uint32_t> seenReferenceFormIds;
        std::unordered_set<
            LargeReferenceEntryKey,
            LargeReferenceEntryKeyHash,
            LargeReferenceEntryKeyEqual>
            seenExactEntries;

        for (std::size_t subrecordIndex = 0;
             subrecordIndex < scan.subrecords.size();
             ++subrecordIndex) {
            const auto& subrecord = scan.subrecords[subrecordIndex];
            if (subrecord.type != kLargeReferences) {
                continue;
            }
            const auto data = payload.subspan(
                subrecord.dataOffset,
                subrecord.dataSize);
            constexpr std::size_t headerSize =
                2u * sizeof(std::int16_t) + sizeof(std::uint32_t);
            constexpr std::size_t entrySize =
                sizeof(std::uint32_t) + 2u * sizeof(std::int16_t);
            if (data.size() < headerSize) {
                result.error =
                    "WRLD RNAM must contain an eight-byte header";
                return result;
            }
            const auto declaredCount = Read<std::uint32_t>(data, 4u);
            const auto entryBytes = data.size() - headerSize;
            if (entryBytes % entrySize != 0u ||
                declaredCount != entryBytes / entrySize) {
                result.error =
                    "WRLD RNAM reference count does not match exact size";
                return result;
            }

            WorldspaceLargeReferenceBlock block;
            // The on-disk order is Y then X in both coordinate pairs.
            block.gridCell = WorldspaceLargeReferenceCell{
                Read<std::int16_t>(data, sizeof(std::int16_t)),
                Read<std::int16_t>(data, 0u),
            };
            block.sourceSubrecordIndex = subrecordIndex;
            block.sourceRnamIndex = definition.blocks.size();
            block.duplicateGridCell =
                !seenGridCells.insert(block.gridCell).second;
            if (block.duplicateGridCell) {
                ++definition.counters.duplicateGridBlocks;
            }

            block.entries.reserve(declaredCount);
            for (std::size_t entryIndex = 0;
                 entryIndex < declaredCount;
                 ++entryIndex) {
                const auto offset = headerSize + entryIndex * entrySize;
                WorldspaceLargeReferenceEntry entry;
                entry.referenceFormId =
                    Read<std::uint32_t>(data, offset);
                entry.containingCell = WorldspaceLargeReferenceCell{
                    Read<std::int16_t>(
                        data,
                        offset + sizeof(std::uint32_t) +
                            sizeof(std::int16_t)),
                    Read<std::int16_t>(
                        data,
                        offset + sizeof(std::uint32_t)),
                };
                entry.sourceEntryIndex = entryIndex;
                entry.duplicateReferenceFormId =
                    !seenReferenceFormIds.insert(entry.referenceFormId).second;
                if (entry.duplicateReferenceFormId) {
                    ++definition.counters.duplicateReferenceFormIds;
                }
                const LargeReferenceEntryKey exactKey{
                    block.gridCell,
                    entry.referenceFormId,
                    entry.containingCell,
                };
                entry.duplicateExactEntry =
                    !seenExactEntries.insert(exactKey).second;
                if (entry.duplicateExactEntry) {
                    ++definition.counters.duplicateExactEntries;
                }
                block.entries.push_back(entry);
                ++definition.counters.references;
            }
            definition.blocks.push_back(std::move(block));
            ++definition.counters.blocks;
        }
        return result;
    }

    WaterResolution ResolveWorldspaceDefaultWater(
        std::span<const WorldspaceWaterNode> worldspaces,
        std::size_t worldspaceIndex)
    {
        if (worldspaceIndex >= worldspaces.size()) {
            return { WaterResolutionStatus::missingWorldspace, {}, {} };
        }

        std::vector<bool> visited(worldspaces.size());
        auto current = worldspaceIndex;
        while (true) {
            if (visited[current]) {
                return { WaterResolutionStatus::parentCycle, {}, current };
            }
            visited[current] = true;

            const auto& worldspace = worldspaces[current];
            if (worldspace.hasParent &&
                (worldspace.parentFlags & kWorldspaceParentUseLandData) != 0) {
                if (!worldspace.parentIndex ||
                    *worldspace.parentIndex >= worldspaces.size()) {
                    return {
                        WaterResolutionStatus::missingParent,
                        {},
                        current,
                    };
                }
                current = *worldspace.parentIndex;
                continue;
            }
            if (!worldspace.defaultWaterHeight) {
                return {
                    WaterResolutionStatus::missingWorldspaceDefault,
                    {},
                    current,
                };
            }
            return {
                WaterResolutionStatus::resolvedWorldspace,
                worldspace.defaultWaterHeight,
                current,
            };
        }
    }

    WaterResolution ResolveExteriorCellWater(
        std::optional<std::uint16_t> cellFlags,
        std::optional<float> rawCellWaterHeight,
        std::span<const WorldspaceWaterNode> worldspaces,
        std::optional<std::size_t> worldspaceIndex)
    {
        if (!cellFlags) {
            return { WaterResolutionStatus::missingCellFlags, {}, {} };
        }
        constexpr auto noWaterHeight =
            -(std::numeric_limits<float>::max)();
        if ((*cellFlags & kCellIsInterior) != 0) {
            return { WaterResolutionStatus::interior, noWaterHeight, {} };
        }
        if ((*cellFlags & kCellHasWater) == 0) {
            return { WaterResolutionStatus::noWater, noWaterHeight, {} };
        }
        if (rawCellWaterHeight &&
            *rawCellWaterHeight < kCellWaterDefaultThreshold) {
            return {
                WaterResolutionStatus::resolvedCell,
                rawCellWaterHeight,
                {},
            };
        }
        if (!worldspaceIndex || *worldspaceIndex >= worldspaces.size()) {
            return {
                WaterResolutionStatus::missingWorldspace,
                noWaterHeight,
                {},
            };
        }
        return ResolveWorldspaceDefaultWater(worldspaces, *worldspaceIndex);
    }
}
