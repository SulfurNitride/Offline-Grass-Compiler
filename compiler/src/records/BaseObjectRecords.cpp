#include "ogc/records/BaseObjectRecords.h"

#include "ogc/records/RecordReader.h"

#include <array>
#include <cstring>
#include <functional>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kObjectBounds = 0x444E424Fu;
        constexpr std::uint32_t kModel = 0x4C444F4Du;
        constexpr std::uint32_t kDeleted = 0x00000020u;

        constexpr std::uint32_t Type(std::string_view value) noexcept
        {
            return static_cast<std::uint32_t>(value[0]) |
                (static_cast<std::uint32_t>(value[1]) << 8u) |
                (static_cast<std::uint32_t>(value[2]) << 16u) |
                (static_cast<std::uint32_t>(value[3]) << 24u);
        }

        constexpr std::array kGenericModelTypes{
            Type("ACTI"), Type("ADDN"), Type("ALCH"), Type("AMMO"),
            Type("APPA"), Type("ARTO"), Type("BOOK"), Type("CONT"),
            Type("DOOR"), Type("FLOR"), Type("FURN"), Type("IDLM"),
            Type("INGR"), Type("KEYM"), Type("LIGH"), Type("MISC"),
            Type("MSTT"), Type("SCRL"), Type("SLGM"), Type("STAT"),
            Type("TACT"), Type("TREE"), Type("WEAP"),
        };
        static_assert(kGenericModelTypes.size() == 23u);

        template <class T>
        T Read(std::span<const std::byte> bytes, std::size_t offset) noexcept
        {
            T value{};
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }

        bool IsStrictModelByte(unsigned char value) noexcept
        {
            return value >= 0x20u && value != 0x7Fu;
        }

        std::optional<std::string> ReadStrictModel(
            std::span<const std::byte> data)
        {
            if (data.empty()) {
                return std::nullopt;
            }
            auto length = data.size();
            if (data[length - 1u] == std::byte{ 0 }) {
                --length;
            }
            if (length == 0u) {
                return std::nullopt;
            }
            for (std::size_t index = 0; index < length; ++index) {
                const auto value = std::to_integer<unsigned char>(data[index]);
                if (!IsStrictModelByte(value)) {
                    return std::nullopt;
                }
            }
            return std::string(
                reinterpret_cast<const char*>(data.data()),
                length);
        }

        struct FormKeyHash
        {
            std::size_t operator()(const FormKey& key) const noexcept
            {
                const auto first = std::hash<std::string>{}(key.plugin);
                const auto second = std::hash<std::uint32_t>{}(key.localId);
                return first ^
                    (second + 0x9E3779B9u + (first << 6u) + (first >> 2u));
            }
        };

        void CountStatus(
            BaseObjectInventoryCounters& counters,
            BaseObjectRecordStatus status) noexcept
        {
            switch (status) {
            case BaseObjectRecordStatus::decodedModel:
                ++counters.decodedModels;
                break;
            case BaseObjectRecordStatus::noDeclaredModel:
                ++counters.noDeclaredModels;
                break;
            case BaseObjectRecordStatus::armorWorldModelSchema:
                ++counters.armorWorldModelSchemas;
                break;
            case BaseObjectRecordStatus::noModelSchema:
                ++counters.noModelSchemas;
                break;
            case BaseObjectRecordStatus::compositeActorSchema:
                ++counters.compositeActorSchemas;
                break;
            case BaseObjectRecordStatus::missingRequiredBounds:
                ++counters.missingRequiredBounds;
                break;
            case BaseObjectRecordStatus::malformedBounds:
                ++counters.malformedBounds;
                break;
            case BaseObjectRecordStatus::malformedModel:
                ++counters.malformedModels;
                break;
            case BaseObjectRecordStatus::malformedPayload:
                ++counters.malformedPayloads;
                break;
            case BaseObjectRecordStatus::unsupportedBaseType:
                ++counters.unsupportedBaseTypes;
                break;
            case BaseObjectRecordStatus::missingWinningRecord:
                ++counters.missingWinningRecords;
                break;
            case BaseObjectRecordStatus::deletedWinningRecord:
                ++counters.deletedWinningRecords;
                break;
            }
        }
    }

    BaseObjectModelSchema ClassifyBaseObjectModelSchema(
        std::uint32_t recordType) noexcept
    {
        for (const auto type : kGenericModelTypes) {
            if (recordType == type) {
                return BaseObjectModelSchema::genericModel;
            }
        }
        if (recordType == Type("ARMO")) {
            return BaseObjectModelSchema::armorWorldModels;
        }
        if (recordType == Type("ASPC") || recordType == Type("SOUN") ||
            recordType == Type("TXST")) {
            return BaseObjectModelSchema::noModel;
        }
        if (recordType == Type("NPC_")) {
            return BaseObjectModelSchema::compositeActor;
        }
        return BaseObjectModelSchema::unsupported;
    }

    BaseObjectDecodeResult DecodeBaseObjectDefinition(
        std::span<const std::byte> payload,
        const PluginRecord& record)
    {
        BaseObjectDecodeResult result{};
        const auto schema = ClassifyBaseObjectModelSchema(record.type);
        if (schema == BaseObjectModelSchema::unsupported) {
            result.status = BaseObjectRecordStatus::unsupportedBaseType;
            result.error = "unsupported placed-reference base record type " +
                FourCC(record.type);
            return result;
        }

        const auto scan = ScanSubrecords(payload);
        if (!scan) {
            result.status = BaseObjectRecordStatus::malformedPayload;
            result.error = scan.error;
            return result;
        }

        BaseObjectDefinition definition{};
        definition.type = record.type;
        definition.modelSchema = schema;
        bool foundBounds = false;
        bool foundModel = false;
        for (const auto& subrecord : scan.subrecords) {
            const auto data = payload.subspan(
                subrecord.dataOffset,
                subrecord.dataSize);
            if (subrecord.type == kObjectBounds) {
                if (foundBounds || data.size() != 12u) {
                    result.status = BaseObjectRecordStatus::malformedBounds;
                    result.error =
                        "base OBND must occur exactly once with 12 bytes";
                    return result;
                }
                for (std::size_t axis = 0; axis < 3u; ++axis) {
                    definition.bounds.minimum[axis] = Read<std::int16_t>(
                        data, axis * sizeof(std::int16_t));
                    definition.bounds.maximum[axis] = Read<std::int16_t>(
                        data, (axis + 3u) * sizeof(std::int16_t));
                }
                foundBounds = true;
            } else if (schema == BaseObjectModelSchema::genericModel &&
                subrecord.type == kModel) {
                if (foundModel) {
                    result.status = BaseObjectRecordStatus::malformedModel;
                    result.error = "generic base MODL must occur at most once";
                    return result;
                }
                const auto model = ReadStrictModel(data);
                if (!model) {
                    result.status = BaseObjectRecordStatus::malformedModel;
                    result.error =
                        "generic base MODL must be a nonempty control-free string";
                    return result;
                }
                definition.model = *model;
                foundModel = true;
            }
        }
        if (!foundBounds) {
            result.status = BaseObjectRecordStatus::missingRequiredBounds;
            result.error = "supported base record has no required OBND";
            return result;
        }

        result.definition = std::move(definition);
        if (schema == BaseObjectModelSchema::genericModel) {
            result.status = foundModel ?
                BaseObjectRecordStatus::decodedModel :
                BaseObjectRecordStatus::noDeclaredModel;
        } else if (schema == BaseObjectModelSchema::armorWorldModels) {
            result.status = BaseObjectRecordStatus::armorWorldModelSchema;
        } else if (schema == BaseObjectModelSchema::noModel) {
            result.status = BaseObjectRecordStatus::noModelSchema;
        } else {
            result.status = BaseObjectRecordStatus::compositeActorSchema;
        }
        return result;
    }

    LoadOrderResult<BaseObjectInventory> BuildWinningBaseObjectInventory(
        std::span<const std::span<const std::byte>> plugins,
        std::span<const PluginHeader> headers,
        std::span<const PluginIndex> indexes,
        const PlacedReferenceInventory& references)
    {
        LoadOrderResult<BaseObjectInventory> result{};
        if (plugins.size() != headers.size() || headers.size() != indexes.size()) {
            result.error = "plugin data, header, and index counts differ";
            return result;
        }

        const auto winners = ResolveWinningRecords(headers, indexes);
        if (!winners) {
            result.error = winners.error;
            return result;
        }

        return BuildWinningBaseObjectInventory(
            plugins,
            indexes,
            winners.value,
            references);
    }

    LoadOrderResult<BaseObjectInventory> BuildWinningBaseObjectInventory(
        std::span<const std::span<const std::byte>> plugins,
        std::span<const PluginIndex> indexes,
        std::span<const ResolvedRecord> winners,
        const PlacedReferenceInventory& references)
    {
        LoadOrderResult<BaseObjectInventory> result{};
        if (plugins.size() != indexes.size()) {
            result.error = "plugin data and index counts differ";
            return result;
        }
        const auto winningIndex = WinningRecordIndex::Create(winners, indexes);
        if (!winningIndex) {
            result.error = winningIndex.error;
            return result;
        }
        return BuildWinningBaseObjectInventory(
            plugins,
            indexes,
            winningIndex.value,
            references);
    }

    LoadOrderResult<BaseObjectInventory> BuildWinningBaseObjectInventory(
        std::span<const std::span<const std::byte>> plugins,
        std::span<const PluginIndex> indexes,
        const WinningRecordIndex& winningIndex,
        const PlacedReferenceInventory& references)
    {
        LoadOrderResult<BaseObjectInventory> result{};
        if (plugins.size() != indexes.size()) {
            result.error = "plugin data and index counts differ";
            return result;
        }

        std::unordered_map<FormKey, std::size_t, FormKeyHash> entryByKey;
        entryByKey.reserve(references.entries.size());
        auto& inventory = result.value;
        for (std::size_t referenceIndex = 0;
             referenceIndex < references.entries.size();
             ++referenceIndex) {
            const auto& reference = references.entries[referenceIndex];
            ++inventory.counters.requestedReferences;
            if (!reference.base) {
                ++inventory.counters.skippedReferenceEntries;
                continue;
            }
            const auto existing = entryByKey.find(*reference.base);
            if (existing != entryByKey.end()) {
                ++inventory.entries[existing->second].referenceCount;
                continue;
            }

            BaseObjectInventoryEntry entry{};
            entry.key = *reference.base;
            entry.firstReferenceEntry = referenceIndex;
            entry.referenceCount = 1u;
            const auto winner = winningIndex.Lookup(entry.key);
            if (winner.status == WinningRecordLookupStatus::missing ||
                !winner.record) {
                entry.status = BaseObjectRecordStatus::missingWinningRecord;
                entry.error = "referenced base has no winning record";
            } else {
                entry.pluginIndex = winner.record->pluginIndex;
                entry.recordIndex = winner.record->recordIndex;
                if (*entry.pluginIndex >= indexes.size() ||
                    *entry.recordIndex >=
                        indexes[*entry.pluginIndex].records.size()) {
                    result.error =
                        "compact winning record has invalid source provenance";
                    return result;
                }
                const auto& record = indexes[*entry.pluginIndex]
                    .records[*entry.recordIndex];
                if (record.type != winner.record->type ||
                    ((record.flags & kDeleted) != 0u) !=
                        winner.record->deleted) {
                    result.error =
                        "compact winning record disagrees with source provenance";
                    return result;
                }
                entry.type = record.type;
                if (winner.status == WinningRecordLookupStatus::deleted) {
                    entry.status = BaseObjectRecordStatus::deletedWinningRecord;
                    entry.error = "referenced base winning record is deleted";
                } else {
                    const auto payload = ReadRecordPayload(
                        plugins[*entry.pluginIndex], record);
                    if (!payload) {
                        entry.status = BaseObjectRecordStatus::malformedPayload;
                        entry.error = payload.error;
                    } else {
                        auto decoded = DecodeBaseObjectDefinition(
                            payload.bytes, record);
                        entry.status = decoded.status;
                        entry.definition = std::move(decoded.definition);
                        entry.error = std::move(decoded.error);
                    }
                }
            }

            CountStatus(inventory.counters, entry.status);
            const auto position = inventory.entries.size();
            entryByKey.emplace(entry.key, position);
            inventory.entries.push_back(std::move(entry));
        }
        inventory.counters.uniqueBases = inventory.entries.size();
        return result;
    }
}
