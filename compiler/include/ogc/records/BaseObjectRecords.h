#pragma once

#include "ogc/records/LoadOrder.h"
#include "ogc/records/PlacedReferenceRecords.h"
#include "ogc/records/PluginScanner.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    enum class BaseObjectModelSchema
    {
        genericModel,
        armorWorldModels,
        noModel,
        compositeActor,
        unsupported,
    };

    enum class BaseObjectRecordStatus
    {
        decodedModel,
        noDeclaredModel,
        armorWorldModelSchema,
        noModelSchema,
        compositeActorSchema,
        missingRequiredBounds,
        malformedBounds,
        malformedModel,
        malformedPayload,
        unsupportedBaseType,
        missingWinningRecord,
        deletedWinningRecord,
    };

    struct BaseObjectBounds
    {
        std::array<std::int16_t, 3> minimum{};
        std::array<std::int16_t, 3> maximum{};
    };

    struct BaseObjectDefinition
    {
        std::uint32_t type{};
        BaseObjectModelSchema modelSchema{ BaseObjectModelSchema::unsupported };
        BaseObjectBounds bounds;
        std::optional<std::string> model;
    };

    struct BaseObjectDecodeResult
    {
        BaseObjectRecordStatus status{ BaseObjectRecordStatus::unsupportedBaseType };
        std::optional<BaseObjectDefinition> definition;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    struct BaseObjectInventoryEntry
    {
        FormKey key;
        std::optional<std::size_t> pluginIndex;
        std::optional<std::size_t> recordIndex;
        std::optional<std::uint32_t> type;
        std::size_t firstReferenceEntry{};
        std::size_t referenceCount{};
        BaseObjectRecordStatus status{
            BaseObjectRecordStatus::missingWinningRecord };
        std::optional<BaseObjectDefinition> definition;
        std::string error;
    };

    struct BaseObjectInventoryCounters
    {
        std::size_t requestedReferences{};
        std::size_t skippedReferenceEntries{};
        std::size_t uniqueBases{};
        std::size_t decodedModels{};
        std::size_t noDeclaredModels{};
        std::size_t armorWorldModelSchemas{};
        std::size_t noModelSchemas{};
        std::size_t compositeActorSchemas{};
        std::size_t missingRequiredBounds{};
        std::size_t malformedBounds{};
        std::size_t malformedModels{};
        std::size_t malformedPayloads{};
        std::size_t unsupportedBaseTypes{};
        std::size_t missingWinningRecords{};
        std::size_t deletedWinningRecords{};
    };

    struct BaseObjectInventory
    {
        std::vector<BaseObjectInventoryEntry> entries;
        BaseObjectInventoryCounters counters;
    };

    [[nodiscard]] BaseObjectModelSchema ClassifyBaseObjectModelSchema(
        std::uint32_t recordType) noexcept;

    // Supported records require exactly one 12-byte signed OBND. The 23
    // generic-model record types may omit MODL, but a present MODL is decoded
    // strictly and may occur only once. ARMO, no-model, and NPC_ payloads are
    // deliberately classified without interpreting their incompatible model
    // subrecord layouts.
    [[nodiscard]] BaseObjectDecodeResult DecodeBaseObjectDefinition(
        std::span<const std::byte> payload,
        const PluginRecord& record);

    // Produces one entry per distinct resolved base FormKey retained by the
    // placed-reference inventory, including invalid/missing/deleted base
    // statuses. Entry order is the first-reference order; each entry identifies
    // the winning base-record provenance when one exists.
    [[nodiscard]] LoadOrderResult<BaseObjectInventory>
        BuildWinningBaseObjectInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginHeader> headers,
            std::span<const PluginIndex> indexes,
            const PlacedReferenceInventory& references);

    [[nodiscard]] LoadOrderResult<BaseObjectInventory>
        BuildWinningBaseObjectInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginIndex> indexes,
            std::span<const ResolvedRecord> winners,
            const PlacedReferenceInventory& references);

    [[nodiscard]] LoadOrderResult<BaseObjectInventory>
        BuildWinningBaseObjectInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginIndex> indexes,
            const WinningRecordIndex& winningIndex,
            const PlacedReferenceInventory& references);
}
