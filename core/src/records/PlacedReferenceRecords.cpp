#include "ogc/records/PlacedReferenceRecords.h"

#include "ogc/records/RecordReader.h"

#include <cmath>
#include <cstring>
#include <string_view>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kPlacedObject = 0x52464552u;
        constexpr std::uint32_t kPlacedNpc = 0x52484341u;
        constexpr std::uint32_t kBase = 0x454D414Eu;
        constexpr std::uint32_t kPlacement = 0x41544144u;
        constexpr std::uint32_t kScale = 0x4C435358u;
        constexpr std::uint32_t kEnableParent = 0x50534558u;
        constexpr std::uint32_t kOwner = 0x4E574F58u;
        constexpr std::uint32_t kFactionRank = 0x4B4E5258u;

        constexpr std::uint32_t RecordType(
            char first,
            char second,
            char third,
            char fourth) noexcept
        {
            return static_cast<std::uint32_t>(first) |
                (static_cast<std::uint32_t>(second) << 8u) |
                (static_cast<std::uint32_t>(third) << 16u) |
                (static_cast<std::uint32_t>(fourth) << 24u);
        }

        [[nodiscard]] bool IsPlacedObjectBaseType(
            std::uint32_t type) noexcept
        {
            switch (type) {
            case RecordType('A', 'C', 'T', 'I'):
            case RecordType('A', 'D', 'D', 'N'):
            case RecordType('A', 'L', 'C', 'H'):
            case RecordType('A', 'M', 'M', 'O'):
            case RecordType('A', 'P', 'P', 'A'):
            case RecordType('A', 'R', 'M', 'O'):
            case RecordType('A', 'R', 'T', 'O'):
            case RecordType('A', 'S', 'P', 'C'):
            case RecordType('B', 'O', 'O', 'K'):
            case RecordType('C', 'O', 'N', 'T'):
            case RecordType('D', 'O', 'O', 'R'):
            case RecordType('F', 'L', 'O', 'R'):
            case RecordType('F', 'U', 'R', 'N'):
            case RecordType('I', 'D', 'L', 'M'):
            case RecordType('I', 'N', 'G', 'R'):
            case RecordType('K', 'E', 'Y', 'M'):
            case RecordType('L', 'I', 'G', 'H'):
            case RecordType('M', 'I', 'S', 'C'):
            case RecordType('M', 'S', 'T', 'T'):
            case RecordType('S', 'C', 'R', 'L'):
            case RecordType('S', 'L', 'G', 'M'):
            case RecordType('S', 'O', 'U', 'N'):
            case RecordType('S', 'T', 'A', 'T'):
            case RecordType('T', 'A', 'C', 'T'):
            case RecordType('T', 'R', 'E', 'E'):
            case RecordType('T', 'X', 'S', 'T'):
            case RecordType('W', 'E', 'A', 'P'):
                return true;
            default:
                return false;
            }
        }

        template <class T>
        [[nodiscard]] T Read(
            std::span<const std::byte> bytes,
            std::size_t offset) noexcept
        {
            T value{};
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }

        [[nodiscard]] bool MarkOnce(bool& found) noexcept
        {
            if (found) {
                return false;
            }
            found = true;
            return true;
        }

        [[nodiscard]] bool IsMissingRequiredDataError(
            std::string_view error) noexcept
        {
            return error == "active placed reference has no NAME base FormID" ||
                error == "active placed reference has no DATA transform" ||
                error ==
                    "active placed-reference NAME base FormID is null";
        }

        void CountInventoryStatus(
            PlacedReferenceInventoryCounters& counters,
            PlacedReferenceInventoryStatus status) noexcept
        {
            switch (status) {
            case PlacedReferenceInventoryStatus::decoded:
                ++counters.decoded;
                break;
            case PlacedReferenceInventoryStatus::deleted:
                ++counters.deleted;
                break;
            case PlacedReferenceInventoryStatus::missingRequiredData:
                ++counters.missingRequiredData;
                break;
            case PlacedReferenceInventoryStatus::malformedPayload:
                ++counters.malformedPayloads;
                break;
            case PlacedReferenceInventoryStatus::malformedRecord:
                ++counters.malformedRecords;
                break;
            case PlacedReferenceInventoryStatus::unresolvedReference:
                ++counters.unresolvedReferences;
                break;
            case PlacedReferenceInventoryStatus::missingBaseRecord:
                ++counters.missingBaseRecords;
                break;
            case PlacedReferenceInventoryStatus::deletedBaseRecord:
                ++counters.deletedBaseRecords;
                break;
            case PlacedReferenceInventoryStatus::invalidBaseType:
                ++counters.invalidBaseTypes;
                break;
            }
        }
    }

    bool IsValidPlacedReferenceBaseType(
        PlacedReferenceKind kind,
        std::uint32_t type) noexcept
    {
        return kind == PlacedReferenceKind::npc ?
            type == RecordType('N', 'P', 'C', '_') :
            IsPlacedObjectBaseType(type);
    }

    DecodeResult<PlacedReferenceRecord> DecodePlacedReferenceRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record)
    {
        DecodeResult<PlacedReferenceRecord> result;
        if (record.type != kPlacedObject && record.type != kPlacedNpc) {
            result.error = "placed-reference decoder requires REFR or ACHR";
            return result;
        }

        auto& placed = result.value;
        placed.kind = record.type == kPlacedNpc ?
            PlacedReferenceKind::npc : PlacedReferenceKind::object;
        placed.formId = record.formId;
        placed.flags = record.flags;
        placed.worldspaceFormId = record.worldspaceFormId;
        placed.cellFormId = record.cellFormId;
        placed.cellChildGroupType = record.cellChildGroupType;
        placed.deleted = (record.flags & kPlacedReferenceDeleted) != 0;
        placed.persistent =
            (record.flags & kPlacedReferencePersistent) != 0;
        placed.initiallyDisabled =
            (record.flags & kPlacedReferenceInitiallyDisabled) != 0;
        if (placed.deleted) {
            return result;
        }

        const auto scan = ScanSubrecords(payload);
        if (!scan) {
            result.error = scan.error;
            return result;
        }

        bool foundBase = false;
        bool foundPlacement = false;
        bool foundScale = false;
        bool foundEnableParent = false;
        bool foundOwner = false;
        bool foundFactionRank = false;
        for (const auto& subrecord : scan.subrecords) {
            const auto data = payload.subspan(
                subrecord.dataOffset,
                subrecord.dataSize);
            if (subrecord.type == kBase) {
                if (!MarkOnce(foundBase) || data.size() != sizeof(std::uint32_t)) {
                    result.error = "placed-reference NAME must occur once with four bytes";
                    return result;
                }
                placed.baseFormId = Read<std::uint32_t>(data, 0);
                if (*placed.baseFormId == 0) {
                    result.error =
                        "active placed-reference NAME base FormID is null";
                    return result;
                }
            }
            else if (subrecord.type == kPlacement) {
                if (!MarkOnce(foundPlacement) || data.size() != 6u * sizeof(float)) {
                    result.error = "placed-reference DATA must occur once with six floats";
                    return result;
                }
                PlacedReferenceTransform transform;
                for (std::size_t axis = 0; axis < 3u; ++axis) {
                    transform.position[axis] = Read<float>(
                        data, axis * sizeof(float));
                    transform.rotationRadians[axis] = Read<float>(
                        data, (axis + 3u) * sizeof(float));
                    if (!std::isfinite(transform.position[axis]) ||
                        !std::isfinite(transform.rotationRadians[axis])) {
                        result.error =
                            "placed-reference DATA floats must be finite";
                        return result;
                    }
                }
                placed.transform = transform;
            }
            else if (subrecord.type == kScale) {
                if (!MarkOnce(foundScale) || data.size() != sizeof(float)) {
                    result.error = "placed-reference XSCL must occur at most once with four bytes";
                    return result;
                }
                placed.rawScale = Read<float>(data, 0);
                if (!std::isfinite(*placed.rawScale)) {
                    result.error =
                        "placed-reference XSCL float must be finite";
                    return result;
                }
                placed.declaredScale = *placed.rawScale;
            }
            else if (subrecord.type == kEnableParent) {
                if (!MarkOnce(foundEnableParent) || data.size() != 8u) {
                    result.error = "placed-reference XESP must occur at most once with eight bytes";
                    return result;
                }
                placed.enableParent = PlacedReferenceEnableParent{
                    Read<std::uint32_t>(data, 0),
                    Read<std::uint8_t>(data, 4),
                    {
                        Read<std::uint8_t>(data, 5),
                        Read<std::uint8_t>(data, 6),
                        Read<std::uint8_t>(data, 7),
                    },
                };
            }
            else if (subrecord.type == kOwner) {
                // Fallout 4 has eight more bytes after the owner.
                if (!MarkOnce(foundOwner) || (data.size() != 4u && data.size() != 12u)) {
                    result.error = "placed-reference XOWN must occur at most once with four or twelve bytes";
                    return result;
                }
                placed.ownerFormId = Read<std::uint32_t>(data, 0);
            }
            else if (subrecord.type == kFactionRank) {
                if (!MarkOnce(foundFactionRank) || data.size() != sizeof(std::int32_t)) {
                    result.error = "placed-reference XRNK must occur at most once with four bytes";
                    return result;
                }
                placed.factionRank = Read<std::int32_t>(data, 0);
            }
        }

        if (!foundBase) {
            result.error = "active placed reference has no NAME base FormID";
        }
        else if (!foundPlacement) {
            result.error = "active placed reference has no DATA transform";
        }
        return result;
    }

    LoadOrderResult<PlacedReferenceInventory>
        BuildWinningPlacedReferenceInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginHeader> headers,
            std::span<const PluginIndex> indexes)
    {
        LoadOrderResult<PlacedReferenceInventory> result;
        if (plugins.size() != headers.size() || plugins.size() != indexes.size()) {
            result.error =
                "placed-reference inventory input counts differ";
            return result;
        }

        const auto winners = ResolveWinningRecords(headers, indexes);
        if (!winners) {
            result.error = winners.error;
            return result;
        }
        const auto resolver = FormIdResolver::Create(headers);
        if (!resolver) {
            result.error = resolver.error;
            return result;
        }

        return BuildWinningPlacedReferenceInventory(
            plugins,
            indexes,
            winners.value,
            resolver.value);
    }

    LoadOrderResult<PlacedReferenceInventory>
        BuildWinningPlacedReferenceInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginIndex> indexes,
            std::span<const ResolvedRecord> winners,
            const FormIdResolver& resolver)
    {
        LoadOrderResult<PlacedReferenceInventory> result;
        if (plugins.size() != indexes.size() ||
            resolver.PluginCount() != indexes.size()) {
            result.error =
                "placed-reference inventory snapshot counts differ";
            return result;
        }

        const auto winningIndex = WinningRecordIndex::Create(
            winners,
            indexes,
            resolver);
        if (!winningIndex) {
            result.error = winningIndex.error;
            return result;
        }
        return BuildWinningPlacedReferenceInventory(
            plugins,
            indexes,
            resolver,
            winningIndex.value);
    }

    LoadOrderResult<PlacedReferenceInventory>
        BuildWinningPlacedReferenceInventory(
            std::span<const std::span<const std::byte>> plugins,
            std::span<const PluginIndex> indexes,
            const FormIdResolver& resolver,
            const WinningRecordIndex& winningIndex)
    {
        LoadOrderResult<PlacedReferenceInventory> result;
        if (plugins.size() != indexes.size() ||
            resolver.PluginCount() != indexes.size() ||
            resolver.SnapshotDescriptor().empty() ||
            winningIndex.SnapshotDescriptor() !=
                resolver.SnapshotDescriptor()) {
            result.error =
                "placed-reference inventory compact snapshot counts differ";
            return result;
        }

        std::size_t placedWinnerCount = 0;
        for (std::size_t index = 0; index < winningIndex.Size(); ++index) {
            const auto winner = winningIndex.EntryAt(index);
            if (!winner) {
                result.error = "compact winning-record iteration failed";
                return result;
            }
            if (winner->pluginIndex >= indexes.size() ||
                winner->recordIndex >=
                    indexes[winner->pluginIndex].records.size()) {
                result.error =
                    "compact winning record has invalid source provenance";
                return result;
            }
            const auto& sourceRecord = indexes[winner->pluginIndex]
                                           .records[winner->recordIndex];
            if (sourceRecord.type != winner->type ||
                ((sourceRecord.flags & kPlacedReferenceDeleted) != 0u) !=
                    winner->deleted) {
                result.error =
                    "compact winning record disagrees with source provenance";
                return result;
            }
            const auto type = winner->type;
            placedWinnerCount +=
                type == kPlacedObject || type == kPlacedNpc;
        }

        auto& inventory = result.value;
        inventory.entries.reserve(placedWinnerCount);
        for (std::size_t index = 0; index < winningIndex.Size(); ++index) {
            const auto winnerValue = winningIndex.EntryAt(index);
            if (!winnerValue) {
                result.error = "compact winning-record iteration failed";
                return result;
            }
            const auto& winner = *winnerValue;
            const auto& sourceIndex = indexes[winner.pluginIndex];
            const auto& sourceRecord = sourceIndex.records[winner.recordIndex];
            if (sourceRecord.type != kPlacedObject &&
                sourceRecord.type != kPlacedNpc) {
                continue;
            }

            auto& counters = inventory.counters;
            if (sourceRecord.type == kPlacedObject) {
                ++counters.winningObjects;
            } else {
                ++counters.winningNpcs;
            }
            counters.persistentFlags +=
                (sourceRecord.flags & kPlacedReferencePersistent) != 0;
            counters.initiallyDisabledFlags +=
                (sourceRecord.flags & kPlacedReferenceInitiallyDisabled) != 0;
            switch (sourceRecord.cellChildGroupType) {
            case kCellPersistentChildrenGroup:
                ++counters.persistentChildGroups;
                break;
            case kCellTemporaryChildrenGroup:
                ++counters.temporaryChildGroups;
                break;
            case kCellVisibleDistantChildrenGroup:
                ++counters.visibleDistantChildGroups;
                break;
            case 0:
                ++counters.missingChildGroups;
                break;
            default:
                break;
            }

            PlacedReferenceInventoryEntry entry;
            entry.id = winner.id;
            entry.key = FormKey{ std::string(winner.plugin), winner.localId };
            entry.pluginIndex = winner.pluginIndex;
            entry.recordIndex = winner.recordIndex;
            const auto finish = [&](PlacedReferenceInventoryStatus status,
                                    std::string error = {}) {
                entry.status = status;
                entry.error = std::move(error);
                CountInventoryStatus(counters, status);
                inventory.entries.push_back(std::move(entry));
            };

            if (winner.deleted) {
                const auto decoded = DecodePlacedReferenceRecord({}, sourceRecord);
                entry.record = decoded.value;
                finish(PlacedReferenceInventoryStatus::deleted);
                continue;
            }

            const auto payload = ReadRecordPayload(
                plugins[winner.pluginIndex], sourceRecord);
            if (!payload) {
                finish(
                    PlacedReferenceInventoryStatus::malformedPayload,
                    payload.error);
                continue;
            }
            auto decoded = DecodePlacedReferenceRecord(
                payload.bytes, sourceRecord);
            if (!decoded) {
                entry.record = std::move(decoded.value);
                const auto status = IsMissingRequiredDataError(decoded.error) ?
                    PlacedReferenceInventoryStatus::missingRequiredData :
                    PlacedReferenceInventoryStatus::malformedRecord;
                finish(
                    status,
                    std::move(decoded.error));
                continue;
            }
            entry.record = std::move(decoded.value);
            const auto& placed = *entry.record;
            counters.enableParents += placed.enableParent.has_value();
            counters.gameplayOwners += placed.ownerFormId.has_value();

            if (!placed.baseFormId || *placed.baseFormId == 0 ||
                placed.cellFormId == 0 || placed.cellChildGroupType == 0) {
                finish(
                    PlacedReferenceInventoryStatus::missingRequiredData,
                    "active placed reference lacks a base or physical CELL owner");
                continue;
            }
            if (placed.cellChildGroupType != kCellPersistentChildrenGroup &&
                placed.cellChildGroupType != kCellTemporaryChildrenGroup &&
                placed.cellChildGroupType !=
                    kCellVisibleDistantChildrenGroup) {
                finish(
                    PlacedReferenceInventoryStatus::malformedRecord,
                    "active placed reference has an invalid cell-child group type");
                continue;
            }

            const auto resolve = [&](std::uint32_t rawFormId,
                                     std::optional<FormKey>& destination,
                                     std::string_view field,
                                     bool allowNull) {
                const auto resolved = resolver.ResolveReference(
                    winner.pluginIndex, rawFormId);
                if (!resolved) {
                    entry.error = std::string(field) + ": " + resolved.error;
                    return false;
                }
                if (!resolved.value && !allowNull) {
                    entry.error = std::string(field) + " is a null FormID";
                    return false;
                }
                destination = resolved.value;
                return true;
            };

            const auto validateLink = [&winningIndex](
                                          const std::optional<FormKey>& key,
                                          std::string_view field,
                                          const auto& typeAllowed) {
                std::string error;
                if (!key) {
                    return error;
                }
                const auto target = winningIndex.Lookup(*key);
                if (target.status == WinningRecordLookupStatus::missing ||
                    !target.record) {
                    return std::string(field) +
                        " resolves to no winning record";
                }
                if (target.status == WinningRecordLookupStatus::deleted) {
                    return std::string(field) +
                        " resolves to a deleted winning record";
                }
                if (!typeAllowed(target.record->type)) {
                    return std::string(field) +
                        " resolves to an invalid record type";
                }
                return error;
            };

            if (!resolve(
                    placed.worldspaceFormId,
                    entry.worldspace,
                    "WRLD",
                    true) ||
                !resolve(placed.cellFormId, entry.cell, "CELL", false)) {
                finish(
                    PlacedReferenceInventoryStatus::unresolvedReference,
                    std::move(entry.error));
                continue;
            }
            auto linkError = validateLink(
                entry.worldspace,
                "WRLD",
                [](std::uint32_t type) {
                    return type == RecordType('W', 'R', 'L', 'D');
                });
            if (linkError.empty()) {
                linkError = validateLink(
                    entry.cell,
                    "CELL",
                    [](std::uint32_t type) {
                        return type == RecordType('C', 'E', 'L', 'L');
                    });
            }
            if (!linkError.empty()) {
                finish(
                    PlacedReferenceInventoryStatus::unresolvedReference,
                    std::move(linkError));
                continue;
            }

            if (!resolve(*placed.baseFormId, entry.base, "NAME", false)) {
                finish(
                    PlacedReferenceInventoryStatus::unresolvedReference,
                    std::move(entry.error));
                continue;
            }
            const auto baseWinner = winningIndex.Lookup(*entry.base);
            if (baseWinner.status == WinningRecordLookupStatus::missing ||
                !baseWinner.record) {
                finish(
                    PlacedReferenceInventoryStatus::missingBaseRecord,
                    "NAME resolves to no winning base record");
                continue;
            }
            if (baseWinner.status == WinningRecordLookupStatus::deleted) {
                finish(
                    PlacedReferenceInventoryStatus::deletedBaseRecord,
                    "NAME resolves to a deleted winning base record");
                continue;
            }
            entry.baseType = baseWinner.record->type;
            if (!IsValidPlacedReferenceBaseType(
                    placed.kind, *entry.baseType)) {
                finish(
                    PlacedReferenceInventoryStatus::invalidBaseType,
                    "NAME resolves to a base record type invalid for REFR/ACHR");
                continue;
            }

            if ((placed.enableParent &&
                 !resolve(
                     placed.enableParent->parentFormId,
                     entry.enableParent,
                     "XESP",
                     false)) ||
                (placed.ownerFormId &&
                 !resolve(*placed.ownerFormId, entry.owner, "XOWN", false))) {
                finish(
                    PlacedReferenceInventoryStatus::unresolvedReference,
                    std::move(entry.error));
                continue;
            }

            linkError = validateLink(
                entry.enableParent,
                "XESP",
                [](std::uint32_t type) {
                    switch (type) {
                    case RecordType('P', 'L', 'Y', 'R'):
                    case RecordType('A', 'C', 'H', 'R'):
                    case RecordType('R', 'E', 'F', 'R'):
                    case RecordType('P', 'G', 'R', 'E'):
                    case RecordType('P', 'H', 'Z', 'D'):
                    case RecordType('P', 'M', 'I', 'S'):
                    case RecordType('P', 'A', 'R', 'W'):
                    case RecordType('P', 'B', 'A', 'R'):
                    case RecordType('P', 'B', 'E', 'A'):
                    case RecordType('P', 'C', 'O', 'N'):
                    case RecordType('P', 'F', 'L', 'A'):
                        return true;
                    default:
                        return false;
                    }
                });
            if (linkError.empty()) {
                linkError = validateLink(
                    entry.owner,
                    "XOWN",
                    [](std::uint32_t type) {
                        return type == RecordType('F', 'A', 'C', 'T') ||
                            type == RecordType('N', 'P', 'C', '_');
                    });
            }
            if (!linkError.empty()) {
                finish(
                    PlacedReferenceInventoryStatus::unresolvedReference,
                    std::move(linkError));
                continue;
            }
            finish(PlacedReferenceInventoryStatus::decoded);
        }
        return result;
    }
}
