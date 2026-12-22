#include "ogc/records/WinningRecordIndex.h"

#include <algorithm>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kDeletedRecordFlag = 0x00000020u;
        constexpr std::uint32_t kDeletedIndexBit = 0x80000000u;
        constexpr std::uint32_t kSourceIndexMask = 0x7FFFFFFFu;

        struct PendingEntry
        {
            std::string_view plugin;
            std::uint32_t localId{};
            std::uint32_t type{};
            std::uint32_t sourcePluginIndex{};
            std::uint32_t sourceRecordIndex{};
            bool deleted{};
        };

        bool KeyLess(
            std::string_view leftPlugin,
            std::uint32_t leftLocalId,
            std::string_view rightPlugin,
            std::uint32_t rightLocalId) noexcept
        {
            if (leftPlugin != rightPlugin) {
                return leftPlugin < rightPlugin;
            }
            return leftLocalId < rightLocalId;
        }
    }

    LoadOrderResult<WinningRecordIndex> WinningRecordIndex::Create(
        std::span<const ResolvedRecord> winners,
        std::span<const PluginIndex> indexes)
    {
        LoadOrderResult<WinningRecordIndex> result{};
        if (indexes.size() > kSourceIndexMask) {
            result.error = "winning-record source plugin count exceeds compact index";
            return result;
        }
        if (winners.size() >
            static_cast<std::size_t>(
                std::numeric_limits<std::uint32_t>::max())) {
            result.error = "winning-record count exceeds compact identity range";
            return result;
        }

        std::vector<PendingEntry> pending;
        pending.reserve(winners.size());
        for (const auto& winner : winners) {
            if (winner.key.plugin.empty()) {
                result.error = "winning-record key contains an empty plugin name";
                return result;
            }
            if (winner.pluginIndex >= indexes.size()) {
                result.error = "winning-record source plugin index is out of range";
                return result;
            }
            const auto& source = indexes[winner.pluginIndex].records;
            if (winner.recordIndex >= source.size()) {
                result.error = "winning-record source record index is out of range";
                return result;
            }
            if (winner.recordIndex >
                std::numeric_limits<std::uint32_t>::max()) {
                result.error = "winning-record source record index exceeds compact index";
                return result;
            }
            const auto& record = source[winner.recordIndex];
            const bool sourceDeleted =
                (record.flags & kDeletedRecordFlag) != 0u;
            if (sourceDeleted != winner.deleted) {
                result.error =
                    "winning-record deletion state disagrees with source record";
                return result;
            }
            pending.push_back(PendingEntry{
                winner.key.plugin,
                winner.key.localId,
                record.type,
                static_cast<std::uint32_t>(winner.pluginIndex),
                static_cast<std::uint32_t>(winner.recordIndex),
                winner.deleted,
            });
        }

        std::ranges::sort(pending, [](const auto& left, const auto& right) {
            return KeyLess(
                left.plugin,
                left.localId,
                right.plugin,
                right.localId);
        });

        auto& index = result.value;
        index.entries_.reserve(pending.size());
        for (std::size_t position = 0; position < pending.size(); ++position) {
            const auto& entry = pending[position];
            if (position != 0u &&
                entry.plugin == pending[position - 1u].plugin &&
                entry.localId == pending[position - 1u].localId) {
                result.error = "winning-record snapshot contains a duplicate FormKey";
                result.value = {};
                return result;
            }
            if (index.pluginNames_.empty() ||
                index.pluginNames_.back() != entry.plugin) {
                if (index.pluginNames_.size() >
                    std::numeric_limits<std::uint32_t>::max()) {
                    result.error =
                        "winning-record plugin-name table exceeds compact index";
                    result.value = {};
                    return result;
                }
                index.pluginNames_.emplace_back(entry.plugin);
            }
            const auto pluginNameIndex = static_cast<std::uint32_t>(
                index.pluginNames_.size() - 1u);
            index.entries_.push_back(PackedEntry{
                pluginNameIndex,
                entry.localId,
                entry.type,
                entry.sourcePluginIndex |
                    (entry.deleted ? kDeletedIndexBit : 0u),
                entry.sourceRecordIndex,
            });
        }
        return result;
    }

    LoadOrderResult<WinningRecordIndex> WinningRecordIndex::Create(
        std::span<const ResolvedRecord> winners,
        std::span<const PluginIndex> indexes,
        const FormIdResolver& resolver)
    {
        LoadOrderResult<WinningRecordIndex> result{};
        if (resolver.PluginCount() != indexes.size() ||
            resolver.SnapshotDescriptor().empty()) {
            result.error =
                "winning-record resolver snapshot does not match plugin indexes";
            return result;
        }
        for (const auto& winner : winners) {
            if (winner.pluginIndex >= indexes.size() ||
                winner.recordIndex >=
                    indexes[winner.pluginIndex].records.size()) {
                result.error =
                    "winning-record source provenance lies outside plugin indexes";
                return result;
            }
            const auto resolved = resolver.ResolveRecord(
                winner.pluginIndex,
                indexes[winner.pluginIndex].records[winner.recordIndex].formId);
            if (!resolved || resolved.value != winner.key) {
                result.error =
                    "winning-record FormKey disagrees with resolver snapshot";
                return result;
            }
        }
        result = Create(winners, indexes);
        if (result) {
            result.value.snapshotDescriptor_ =
                std::string(resolver.SnapshotDescriptor());
        }
        return result;
    }

    WinningRecordLookup WinningRecordIndex::Lookup(const FormKey& key) const
    {
        return Lookup(key.plugin, key.localId);
    }

    WinningRecordLookup WinningRecordIndex::Lookup(
        std::string_view plugin,
        std::uint32_t localId) const
    {
        WinningRecordLookup result{};
        const auto pluginIterator = std::lower_bound(
            pluginNames_.begin(),
            pluginNames_.end(),
            plugin,
            [](const std::string& left, std::string_view right) {
                return std::string_view(left) < right;
            });
        if (pluginIterator == pluginNames_.end() ||
            std::string_view(*pluginIterator) != plugin) {
            return result;
        }
        const auto pluginNameIndex = static_cast<std::uint32_t>(
            pluginIterator - pluginNames_.begin());
        const auto entryIterator = std::lower_bound(
            entries_.begin(),
            entries_.end(),
            std::pair{ pluginNameIndex, localId },
            [](const PackedEntry& left, const auto& right) {
                return left.pluginNameIndex < right.first ||
                    (left.pluginNameIndex == right.first &&
                     left.localId < right.second);
            });
        if (entryIterator == entries_.end() ||
            entryIterator->pluginNameIndex != pluginNameIndex ||
            entryIterator->localId != localId) {
            return result;
        }

        const auto id = WinningRecordId{
            static_cast<std::uint32_t>(entryIterator - entries_.begin()),
        };
        result.record = View(*entryIterator, id);
        result.status = result.record->deleted ?
            WinningRecordLookupStatus::deleted :
            WinningRecordLookupStatus::live;
        return result;
    }

    bool WinningRecordIndex::IsLiveType(
        const FormKey& key,
        std::uint32_t expectedType) const
    {
        const auto lookup = Lookup(key);
        return lookup.status == WinningRecordLookupStatus::live &&
            lookup.record && lookup.record->type == expectedType;
    }

    std::optional<WinningRecordView> WinningRecordIndex::EntryAt(
        std::size_t index) const
    {
        if (index >= entries_.size()) {
            return std::nullopt;
        }
        return View(
            entries_[index],
            WinningRecordId{ static_cast<std::uint32_t>(index) });
    }

    std::optional<WinningRecordView> WinningRecordIndex::EntryAt(
        WinningRecordId id) const
    {
        return EntryAt(static_cast<std::size_t>(id.value));
    }

    std::size_t WinningRecordIndex::Size() const noexcept
    {
        return entries_.size();
    }

    WinningRecordIndexStorage WinningRecordIndex::Storage() const noexcept
    {
        WinningRecordIndexStorage storage{};
        storage.entryCount = entries_.size();
        storage.pluginNameCount = pluginNames_.size();
        storage.packedEntryBytes = sizeof(PackedEntry);
        storage.entryStorageBytes = entries_.capacity() * sizeof(PackedEntry);
        storage.estimatedOwnedBytes = storage.entryStorageBytes +
            pluginNames_.capacity() * sizeof(std::string);
        for (const auto& plugin : pluginNames_) {
            storage.pluginNameCharacters += plugin.size();
            storage.estimatedOwnedBytes += plugin.capacity() + 1u;
        }
        return storage;
    }

    std::string_view WinningRecordIndex::SnapshotDescriptor() const noexcept
    {
        return snapshotDescriptor_;
    }

    WinningRecordView WinningRecordIndex::View(
        const PackedEntry& entry,
        WinningRecordId id) const
    {
        return WinningRecordView{
            id,
            pluginNames_[entry.pluginNameIndex],
            entry.localId,
            entry.type,
            static_cast<std::size_t>(
                entry.sourcePluginIndexAndDeleted & kSourceIndexMask),
            static_cast<std::size_t>(entry.sourceRecordIndex),
            (entry.sourcePluginIndexAndDeleted & kDeletedIndexBit) != 0u,
        };
    }
}
