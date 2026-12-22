#include "ogc/records/PhysicalReferenceIndex.h"

#include "ogc/records/LandscapeRecords.h"
#include "ogc/records/RecordReader.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <tuple>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t Type(const char (&value)[5]) noexcept
        {
            return static_cast<std::uint32_t>(value[0]) |
                (static_cast<std::uint32_t>(value[1]) << 8u) |
                (static_cast<std::uint32_t>(value[2]) << 16u) |
                (static_cast<std::uint32_t>(value[3]) << 24u);
        }

        constexpr auto kCellType = Type("CELL");
        constexpr auto kWorldspaceType = Type("WRLD");
        constexpr auto kObjectReferenceType = Type("REFR");
        constexpr auto kNpcReferenceType = Type("ACHR");
        constexpr auto kCellData = Type("DATA");
        constexpr auto kCellCoordinates = Type("XCLC");
        constexpr auto kCellWaterLevel = Type("XCLW");
        constexpr auto kNoBucket = std::numeric_limits<std::uint32_t>::max();

        struct PendingReference
        {
            std::uint32_t bucket{};
            PhysicalReferenceRow row;
        };

        bool SameSource(
            const WinningRecordView& winner,
            const PlacedReferenceInventoryEntry& entry) noexcept
        {
            return winner.id == entry.id && winner.plugin == entry.key.plugin &&
                winner.localId == entry.key.localId &&
                winner.pluginIndex == entry.pluginIndex &&
                winner.recordIndex == entry.recordIndex;
        }

        bool IsReferenceType(std::uint32_t type) noexcept
        {
            return type == kObjectReferenceType || type == kNpcReferenceType;
        }

        template <class T>
        LoadOrderResult<T> Failure(std::string error)
        {
            LoadOrderResult<T> result{};
            result.error = std::move(error);
            return result;
        }
    }

    LoadOrderResult<PhysicalReferenceIndex> PhysicalReferenceIndex::Create(
        std::span<const std::span<const std::byte>> plugins,
        std::span<const PluginIndex> indexes,
        const FormIdResolver& resolver,
        const WinningRecordIndex& winningRecords,
        const PlacedReferenceInventory& placedReferences,
        const EnableStateAuthoringGraph* enableStateGraph)
    {
        if (plugins.size() != indexes.size() ||
            plugins.size() != resolver.PluginCount()) {
            return Failure<PhysicalReferenceIndex>(
                "plugin bytes, indexes, and resolver describe different load orders");
        }
        if (winningRecords.SnapshotDescriptor().empty() ||
            winningRecords.SnapshotDescriptor() !=
                resolver.SnapshotDescriptor()) {
            return Failure<PhysicalReferenceIndex>(
                "winning-record index is not bound to this resolver snapshot");
        }
        if (winningRecords.Size() >
            static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
            return Failure<PhysicalReferenceIndex>(
                "winning-record index exceeds dense-ID capacity");
        }

        std::size_t winningCellCount = 0u;
        std::size_t winningReferenceCount = 0u;
        for (std::size_t i = 0u; i < winningRecords.Size(); ++i) {
            const auto winner = winningRecords.EntryAt(i);
            if (!winner) {
                return Failure<PhysicalReferenceIndex>(
                    "winning-record dense iteration is inconsistent");
            }
            winningCellCount +=
                !winner->deleted && winner->type == kCellType ? 1u : 0u;
            winningReferenceCount += IsReferenceType(winner->type) ? 1u : 0u;
        }
        if (placedReferences.entries.size() != winningReferenceCount) {
            return Failure<PhysicalReferenceIndex>(
                "placed-reference inventory count does not match winning references");
        }

        std::size_t decodedEntryCount = 0u;
        for (const auto& entry : placedReferences.entries) {
            decodedEntryCount += entry.DecodedRecord() != nullptr ? 1u : 0u;
        }
        if (enableStateGraph != nullptr) {
            const auto nodes = enableStateGraph->Nodes();
            const auto& graphCounters = enableStateGraph->Counters();
            if (graphCounters.inputEntries != placedReferences.entries.size() ||
                graphCounters.activeDecodedNodes != decodedEntryCount ||
                nodes.size() != decodedEntryCount) {
                return Failure<PhysicalReferenceIndex>(
                    "enable-state graph does not describe this placed-reference inventory");
            }
            std::vector<bool> seen(placedReferences.entries.size(), false);
            for (const auto& node : nodes) {
                if (node.placedInventoryIndex >= placedReferences.entries.size() ||
                    seen[node.placedInventoryIndex]) {
                    return Failure<PhysicalReferenceIndex>(
                        "enable-state graph has an invalid or duplicate inventory index");
                }
                seen[node.placedInventoryIndex] = true;
                const auto& entry =
                    placedReferences.entries[node.placedInventoryIndex];
                const auto* record = entry.DecodedRecord();
                if (record == nullptr || node.key != entry.key ||
                    node.sourcePluginIndex != entry.pluginIndex ||
                    node.sourceRecordIndex != entry.recordIndex ||
                    node.kind != record->kind ||
                    node.rawRecordFlags != record->flags ||
                    node.initiallyDisabled != record->initiallyDisabled) {
                    return Failure<PhysicalReferenceIndex>(
                        "enable-state graph node provenance does not match inventory");
                }
            }
        }

        PhysicalReferenceIndex result;
        result.bucketByWinningId_.assign(winningRecords.Size(), kNoBucket);
        result.buckets_.reserve(winningCellCount);

        for (std::size_t denseIndex = 0u;
             denseIndex < winningRecords.Size(); ++denseIndex) {
            const auto winner = winningRecords.EntryAt(denseIndex);
            if (!winner || winner->id.value != denseIndex) {
                return Failure<PhysicalReferenceIndex>(
                    "winning-record dense iteration is inconsistent");
            }
            if (winner->deleted || winner->type != kCellType) {
                continue;
            }
            ++result.counters_.winningCells;
            if (winner->pluginIndex >= indexes.size() ||
                winner->recordIndex >=
                    indexes[winner->pluginIndex].records.size()) {
                return Failure<PhysicalReferenceIndex>(
                    "winning CELL source provenance is out of range");
            }
            const auto& source = indexes[winner->pluginIndex]
                                     .records[winner->recordIndex];
            if (source.type != kCellType || source.formId == 0u ||
                (source.flags & kPlacedReferenceDeleted) != 0u) {
                return Failure<PhysicalReferenceIndex>(
                    "winning CELL source provenance is inconsistent");
            }

            CellBucket bucket{};
            bucket.cell = winner->id;
            auto malformed = false;

            const auto resolvedWorldspace = resolver.ResolveReference(
                winner->pluginIndex, source.worldspaceFormId);
            if (!resolvedWorldspace) {
                malformed = true;
            } else if (resolvedWorldspace.value) {
                const auto world = winningRecords.Lookup(*resolvedWorldspace.value);
                if (world.status != WinningRecordLookupStatus::live ||
                    !world.record || world.record->type != kWorldspaceType) {
                    malformed = true;
                } else {
                    bucket.worldspace = world.record->id;
                }
            }

            const auto payload = ReadRecordPayload(
                plugins[winner->pluginIndex], source);
            if (!payload) {
                malformed = true;
            } else {
                const auto scan = ScanSubrecords(payload.bytes);
                if (!scan) {
                    malformed = true;
                } else {
                    std::size_t dataCount = 0u;
                    std::size_t coordinateCount = 0u;
                    std::size_t waterCount = 0u;
                    for (const auto& subrecord : scan.subrecords) {
                        dataCount += subrecord.type == kCellData ? 1u : 0u;
                        coordinateCount +=
                            subrecord.type == kCellCoordinates ? 1u : 0u;
                        waterCount +=
                            subrecord.type == kCellWaterLevel ? 1u : 0u;
                    }
                    if (dataCount != 1u || coordinateCount > 1u ||
                        waterCount > 1u) {
                        malformed = true;
                    } else {
                        const auto decoded = DecodeCellRecord(payload.bytes, source);
                        if (!decoded) {
                            malformed = true;
                        } else {
                            bucket.cellFlags = decoded.value.flags;
                            bucket.coordinates = decoded.value.coordinates;
                            const auto interior =
                                decoded.value.flags &&
                                ((*decoded.value.flags & kCellIsInterior) != 0u);
                            if (interior) {
                                ++result.counters_.interiorCells;
                                if (bucket.worldspace || bucket.coordinates) {
                                    malformed = true;
                                }
                            } else {
                                ++result.counters_.exteriorCells;
                                if (!bucket.worldspace || !bucket.coordinates) {
                                    malformed = true;
                                }
                            }
                        }
                    }
                }
            }
            if (malformed) {
                bucket.blockers |= PhysicalReferenceBlocker::malformedCell;
                ++result.counters_.malformedCells;
            }
            if (result.buckets_.size() >=
                static_cast<std::size_t>(kNoBucket)) {
                return Failure<PhysicalReferenceIndex>(
                    "CELL bucket count exceeds compact lookup capacity");
            }
            const auto bucketIndex =
                static_cast<std::uint32_t>(result.buckets_.size());
            result.bucketByWinningId_[winner->id.value] = bucketIndex;
            result.buckets_.push_back(std::move(bucket));
        }
        result.counters_.cellBuckets = result.buckets_.size();
        if (result.counters_.winningCells != winningCellCount ||
            result.buckets_.size() != winningCellCount) {
            return Failure<PhysicalReferenceIndex>(
                "winning CELL prepass disagrees with bucket construction");
        }

        struct CoordinateRow
        {
            std::uint32_t world{};
            std::int32_t x{};
            std::int32_t y{};
            std::uint32_t bucket{};
        };
        std::vector<CoordinateRow> coordinates;
        coordinates.reserve(result.counters_.exteriorCells);
        for (std::uint32_t i = 0u; i < result.buckets_.size(); ++i) {
            const auto& bucket = result.buckets_[i];
            if (!HasPhysicalReferenceBlocker(
                    bucket.blockers, PhysicalReferenceBlocker::malformedCell) &&
                bucket.worldspace && bucket.coordinates) {
                coordinates.push_back(CoordinateRow{
                    bucket.worldspace->value,
                    (*bucket.coordinates)[0],
                    (*bucket.coordinates)[1],
                    i,
                });
            }
        }
        std::sort(
            coordinates.begin(), coordinates.end(),
            [](const CoordinateRow& left, const CoordinateRow& right) {
                return std::tie(left.world, left.x, left.y) <
                    std::tie(right.world, right.x, right.y);
            });
        for (std::size_t begin = 0u; begin < coordinates.size();) {
            auto end = begin + 1u;
            while (end < coordinates.size() &&
                coordinates[end].world == coordinates[begin].world &&
                coordinates[end].x == coordinates[begin].x &&
                coordinates[end].y == coordinates[begin].y) {
                ++end;
            }
            if (end - begin > 1u) {
                for (auto i = begin; i < end; ++i) {
                    result.buckets_[coordinates[i].bucket].blockers |=
                        PhysicalReferenceBlocker::ambiguousCoordinates;
                    ++result.counters_.ambiguousCoordinateCells;
                }
            }
            begin = end;
        }

        for (auto& bucket : result.buckets_) {
            if (bucket.worldspace && bucket.coordinates) {
                bucket.blockers |=
                    PhysicalReferenceBlocker::largeReferenceMergeUnknown;
                ++result.counters_.largeReferenceUnknownCells;
            }
        }

        std::vector<PendingReference> pending;
        pending.reserve(decodedEntryCount);
        result.counters_.inputReferenceEntries = placedReferences.entries.size();
        std::vector<bool> seenInventoryEntry(winningRecords.Size(), false);

        for (const auto& entry : placedReferences.entries) {
            const auto winner = winningRecords.EntryAt(entry.id);
            if (!winner || !SameSource(*winner, entry) ||
                !IsReferenceType(winner->type)) {
                return Failure<PhysicalReferenceIndex>(
                    "placed-reference inventory provenance does not match winning index");
            }
            if (seenInventoryEntry[entry.id.value]) {
                return Failure<PhysicalReferenceIndex>(
                    "placed-reference inventory contains a duplicate winner");
            }
            seenInventoryEntry[entry.id.value] = true;
            if (entry.pluginIndex >= indexes.size() ||
                entry.recordIndex >= indexes[entry.pluginIndex].records.size()) {
                return Failure<PhysicalReferenceIndex>(
                    "placed-reference source provenance is out of range");
            }
            const auto& source =
                indexes[entry.pluginIndex].records[entry.recordIndex];
            if (source.type != winner->type) {
                return Failure<PhysicalReferenceIndex>(
                    "placed-reference source type disagrees with winning index");
            }
            if (entry.status == PlacedReferenceInventoryStatus::deleted) {
                if (!winner->deleted ||
                    (source.flags & kPlacedReferenceDeleted) == 0u) {
                    return Failure<PhysicalReferenceIndex>(
                        "deleted inventory entry is not a deleted winner");
                }
                ++result.counters_.deletedReferencesExcluded;
                continue;
            }
            if (winner->deleted) {
                return Failure<PhysicalReferenceIndex>(
                    "active inventory entry names a deleted winner");
            }

            std::optional<WinningRecordId> cellId;
            if (entry.cell) {
                const auto cell = winningRecords.Lookup(*entry.cell);
                if (cell.status == WinningRecordLookupStatus::live &&
                    cell.record && cell.record->type == kCellType) {
                    cellId = cell.record->id;
                }
            } else if (entry.record && entry.record->cellFormId != 0u) {
                const auto key = resolver.ResolveReference(
                    entry.pluginIndex, entry.record->cellFormId);
                if (key && key.value) {
                    const auto cell = winningRecords.Lookup(*key.value);
                    if (cell.status == WinningRecordLookupStatus::live &&
                        cell.record && cell.record->type == kCellType) {
                        cellId = cell.record->id;
                    }
                }
            }
            std::optional<std::uint32_t> bucketIndex;
            if (cellId && cellId->value < result.bucketByWinningId_.size() &&
                result.bucketByWinningId_[cellId->value] != kNoBucket) {
                bucketIndex = result.bucketByWinningId_[cellId->value];
            }

            const auto* record = entry.DecodedRecord();
            if (record == nullptr) {
                if (bucketIndex) {
                    result.buckets_[*bucketIndex].blockers |=
                        PhysicalReferenceBlocker::incompleteDirectInventory;
                    ++result.counters_.localizedNonDecodedReferences;
                } else {
                    result.globalBlockers_ |=
                        PhysicalReferenceBlocker::incompleteDirectInventory;
                    ++result.counters_.globalNonDecodedReferences;
                }
                continue;
            }
            ++result.counters_.decodedReferences;

            auto rejectDecoded = [&]() {
                ++result.counters_.decodedReferencesRejected;
                if (bucketIndex) {
                    result.buckets_[*bucketIndex].blockers |=
                        PhysicalReferenceBlocker::incompleteDirectInventory;
                } else {
                    result.globalBlockers_ |=
                        PhysicalReferenceBlocker::incompleteDirectInventory;
                }
            };
            const auto expectedKind = winner->type == kNpcReferenceType ?
                PlacedReferenceKind::npc : PlacedReferenceKind::object;
            const auto finiteTransform = record->transform &&
                std::ranges::all_of(
                    record->transform->position,
                    [](float value) { return std::isfinite(value); }) &&
                std::ranges::all_of(
                    record->transform->rotationRadians,
                    [](float value) { return std::isfinite(value); });
            if (!bucketIndex || !entry.base || !entry.cell ||
                !record->transform || record->cellChildGroupType > 0xFFu ||
                !std::isfinite(record->declaredScale) || !finiteTransform ||
                record->kind != expectedKind ||
                record->formId != source.formId || record->deleted ||
                record->persistent !=
                    ((record->flags & kPlacedReferencePersistent) != 0u) ||
                record->initiallyDisabled !=
                    ((record->flags & kPlacedReferenceInitiallyDisabled) != 0u) ||
                source.flags != record->flags ||
                source.worldspaceFormId != record->worldspaceFormId ||
                source.cellFormId != record->cellFormId ||
                source.cellChildGroupType != record->cellChildGroupType) {
                rejectDecoded();
                continue;
            }

            const auto rawCell = resolver.ResolveReference(
                entry.pluginIndex, record->cellFormId);
            const auto rawWorld = resolver.ResolveReference(
                entry.pluginIndex, record->worldspaceFormId);
            if (!record->baseFormId) {
                rejectDecoded();
                continue;
            }
            const auto rawBase = resolver.ResolveReference(
                entry.pluginIndex, *record->baseFormId);
            if (!rawCell || !rawCell.value || *rawCell.value != *entry.cell ||
                !rawWorld || rawWorld.value != entry.worldspace ||
                !rawBase || !rawBase.value || *rawBase.value != *entry.base) {
                rejectDecoded();
                continue;
            }
            const auto base = winningRecords.Lookup(*entry.base);
            if (base.status != WinningRecordLookupStatus::live || !base.record ||
                !entry.baseType || *entry.baseType != base.record->type ||
                !IsValidPlacedReferenceBaseType(
                    record->kind, base.record->type)) {
                rejectDecoded();
                continue;
            }
            std::optional<WinningRecordId> declaredWorldspace;
            if (entry.worldspace) {
                const auto world = winningRecords.Lookup(*entry.worldspace);
                if (world.status != WinningRecordLookupStatus::live ||
                    !world.record || world.record->type != kWorldspaceType) {
                    rejectDecoded();
                    continue;
                }
                declaredWorldspace = world.record->id;
            }
            auto& bucket = result.buckets_[*bucketIndex];
            if (bucket.cell != *cellId ||
                bucket.worldspace != declaredWorldspace) {
                rejectDecoded();
                continue;
            }

            PhysicalReferenceRow row{};
            row.reference = entry.id;
            row.base = base.record->id;
            row.position = record->transform->position;
            row.rotationRadians = record->transform->rotationRadians;
            row.scale = record->declaredScale;
            row.recordFlags = record->flags;
            row.childGroupType =
                static_cast<std::uint8_t>(record->cellChildGroupType);
            row.kind = record->kind == PlacedReferenceKind::npc ?
                PhysicalReferenceKind::npc : PhysicalReferenceKind::object;
            row.hasEnableParent = record->enableParent.has_value();
            row.initiallyDisabled = record->initiallyDisabled;

            switch (record->cellChildGroupType) {
            case kCellPersistentChildrenGroup:
                bucket.blockers |=
                    PhysicalReferenceBlocker::persistentAttachmentUnknown;
                ++result.counters_.persistentChildReferences;
                break;
            case kCellTemporaryChildrenGroup:
                ++result.counters_.temporaryChildReferences;
                break;
            case kCellVisibleDistantChildrenGroup:
                bucket.blockers |=
                    PhysicalReferenceBlocker::visibleDistantAttachmentUnknown;
                ++result.counters_.visibleDistantChildReferences;
                break;
            default:
                // Keep the direct declaration so downstream authoring
                // inventories can report unknown group provenance explicitly.
                // It is blocked by the index rather than silently omitted.
                bucket.blockers |=
                    PhysicalReferenceBlocker::unsupportedChildGroup;
                ++result.counters_.unsupportedChildGroupReferences;
                break;
            }
            if (record->enableParent) {
                bucket.blockers |=
                    PhysicalReferenceBlocker::enableStateRuntimeUnknown;
                ++result.counters_.enableParentReferences;
            }
            if (record->initiallyDisabled) {
                bucket.blockers |=
                    PhysicalReferenceBlocker::enableStateRuntimeUnknown;
                ++result.counters_.initiallyDisabledReferences;
            }
            pending.push_back(PendingReference{ *bucketIndex, row });
            ++result.counters_.indexedDirectReferences;
        }

        for (std::size_t i = 0u; i < winningRecords.Size(); ++i) {
            const auto winner = winningRecords.EntryAt(i);
            if (winner && IsReferenceType(winner->type) &&
                !seenInventoryEntry[i]) {
                return Failure<PhysicalReferenceIndex>(
                    "placed-reference inventory omits a winning reference");
            }
        }

        std::ranges::sort(
            pending,
            [](const PendingReference& left, const PendingReference& right) {
                return std::pair{ left.bucket, left.row.reference.value } <
                    std::pair{ right.bucket, right.row.reference.value };
            });
        std::vector<std::uint32_t> counts(result.buckets_.size(), 0u);
        for (const auto& item : pending) {
            if (counts[item.bucket] == std::numeric_limits<std::uint32_t>::max()) {
                return Failure<PhysicalReferenceIndex>(
                    "one CELL has too many direct references");
            }
            ++counts[item.bucket];
        }
        std::uint64_t total = 0u;
        for (std::size_t i = 0u; i < result.buckets_.size(); ++i) {
            if (total > std::numeric_limits<std::uint32_t>::max()) {
                return Failure<PhysicalReferenceIndex>(
                    "direct-reference table exceeds compact offset capacity");
            }
            result.buckets_[i].firstReference =
                static_cast<std::uint32_t>(total);
            result.buckets_[i].referenceCount = counts[i];
            total += counts[i];
        }
        if (total > std::numeric_limits<std::uint32_t>::max()) {
            return Failure<PhysicalReferenceIndex>(
                "direct-reference table exceeds compact offset capacity");
        }
        result.references_.resize(static_cast<std::size_t>(total));
        std::vector<std::uint32_t> writeOffsets;
        writeOffsets.reserve(result.buckets_.size());
        for (const auto& bucket : result.buckets_) {
            writeOffsets.push_back(bucket.firstReference);
        }
        for (const auto& item : pending) {
            result.references_[writeOffsets[item.bucket]++] = item.row;
        }

        for (const auto& bucket : result.buckets_) {
            const auto effectiveBlockers =
                bucket.blockers | result.globalBlockers_;
            result.counters_.blockedCells +=
                effectiveBlockers != PhysicalReferenceBlocker::none;
            result.counters_.incompleteDirectCells +=
                HasPhysicalReferenceBlocker(
                    effectiveBlockers,
                    PhysicalReferenceBlocker::incompleteDirectInventory);
            result.counters_.persistentAttachmentUnknownCells +=
                HasPhysicalReferenceBlocker(
                    effectiveBlockers,
                    PhysicalReferenceBlocker::persistentAttachmentUnknown);
            result.counters_.visibleDistantAttachmentUnknownCells +=
                HasPhysicalReferenceBlocker(
                    effectiveBlockers,
                    PhysicalReferenceBlocker::visibleDistantAttachmentUnknown);
            result.counters_.enableStateRuntimeUnknownCells +=
                HasPhysicalReferenceBlocker(
                    effectiveBlockers,
                    PhysicalReferenceBlocker::enableStateRuntimeUnknown);
        }

        LoadOrderResult<PhysicalReferenceIndex> created{};
        created.value = std::move(result);
        return created;
    }

    PhysicalCellLookup PhysicalReferenceIndex::LookupCell(
        std::optional<WinningRecordId> worldspace,
        WinningRecordId cell,
        std::optional<std::array<std::int32_t, 2>> coordinates) const
    {
        PhysicalCellLookup result{};
        if (cell.value >= bucketByWinningId_.size() ||
            bucketByWinningId_[cell.value] == kNoBucket) {
            result.status = PhysicalCellLookupStatus::missingCell;
            return result;
        }
        const auto& bucket = buckets_[bucketByWinningId_[cell.value]];
        if (bucket.cell != cell || bucket.worldspace != worldspace ||
            bucket.coordinates != coordinates) {
            result.status = PhysicalCellLookupStatus::identityMismatch;
            return result;
        }
        result.status = PhysicalCellLookupStatus::found;
        result.bucket = View(bucket);
        return result;
    }

    std::size_t PhysicalReferenceIndex::CellCount() const noexcept
    {
        return buckets_.size();
    }

    std::optional<PhysicalCellBucketView> PhysicalReferenceIndex::CellAt(
        std::size_t index) const noexcept
    {
        if (index >= buckets_.size()) {
            return std::nullopt;
        }
        return View(buckets_[index]);
    }

    const PhysicalReferenceIndexCounters& PhysicalReferenceIndex::Counters()
        const noexcept
    {
        return counters_;
    }

    PhysicalReferenceIndexStorage PhysicalReferenceIndex::Storage()
        const noexcept
    {
        PhysicalReferenceIndexStorage result{};
        result.bucketCount = buckets_.size();
        result.referenceRowCount = references_.size();
        result.bucketBytes = sizeof(CellBucket);
        result.referenceRowBytes = sizeof(PhysicalReferenceRow);
        result.bucketStorageBytes = buckets_.capacity() * sizeof(CellBucket);
        result.referenceStorageBytes =
            references_.capacity() * sizeof(PhysicalReferenceRow);
        result.denseLookupStorageBytes =
            bucketByWinningId_.capacity() * sizeof(std::uint32_t);
        result.estimatedOwnedBytes = result.bucketStorageBytes +
            result.referenceStorageBytes + result.denseLookupStorageBytes;
        return result;
    }

    PhysicalReferenceBlocker PhysicalReferenceIndex::GlobalBlockers()
        const noexcept
    {
        return globalBlockers_;
    }

    PhysicalCellBucketView PhysicalReferenceIndex::View(
        const CellBucket& bucket) const noexcept
    {
        const auto first = static_cast<std::size_t>(bucket.firstReference);
        return PhysicalCellBucketView{
            bucket.cell,
            bucket.worldspace,
            bucket.coordinates,
            bucket.cellFlags,
            bucket.blockers | globalBlockers_,
            bucket.blockers,
            std::span<const PhysicalReferenceRow>(references_).subspan(
                first, bucket.referenceCount),
        };
    }
}
