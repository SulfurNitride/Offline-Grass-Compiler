#pragma once

#include "ogc/records/LoadOrder.h"
#include "ogc/records/PluginScanner.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    struct WinningRecordId
    {
        std::uint32_t value{};

        [[nodiscard]] friend bool operator==(
            const WinningRecordId&,
            const WinningRecordId&) = default;
    };
    static_assert(sizeof(WinningRecordId) == 4u);

    enum class WinningRecordLookupStatus
    {
        missing,
        live,
        deleted,
    };

    struct WinningRecordView
    {
        WinningRecordId id;
        std::string_view plugin;
        std::uint32_t localId{};
        std::uint32_t type{};
        std::size_t pluginIndex{};
        std::size_t recordIndex{};
        bool deleted{};
    };

    struct WinningRecordLookup
    {
        WinningRecordLookupStatus status{ WinningRecordLookupStatus::missing };
        std::optional<WinningRecordView> record;
    };

    struct WinningRecordIndexStorage
    {
        std::size_t entryCount{};
        std::size_t pluginNameCount{};
        std::size_t packedEntryBytes{};
        std::size_t entryStorageBytes{};
        std::size_t pluginNameCharacters{};
        std::size_t estimatedOwnedBytes{};
    };

    // Immutable after Create: plugin names are interned once and entries are
    // held as sorted fixed-width integer rows. Returned string_views remain
    // valid only while this index is alive and unmoved.
    class WinningRecordIndex
    {
    public:
        [[nodiscard]] static LoadOrderResult<WinningRecordIndex> Create(
            std::span<const ResolvedRecord> winners,
            std::span<const PluginIndex> indexes);
        [[nodiscard]] static LoadOrderResult<WinningRecordIndex> Create(
            std::span<const ResolvedRecord> winners,
            std::span<const PluginIndex> indexes,
            const FormIdResolver& resolver);

        [[nodiscard]] WinningRecordLookup Lookup(
            const FormKey& key) const;
        [[nodiscard]] WinningRecordLookup Lookup(
            std::string_view plugin,
            std::uint32_t localId) const;
        [[nodiscard]] bool IsLiveType(
            const FormKey& key,
            std::uint32_t expectedType) const;
        [[nodiscard]] std::optional<WinningRecordView> EntryAt(
            std::size_t index) const;
        [[nodiscard]] std::optional<WinningRecordView> EntryAt(
            WinningRecordId id) const;
        [[nodiscard]] std::size_t Size() const noexcept;
        [[nodiscard]] WinningRecordIndexStorage Storage() const noexcept;
        [[nodiscard]] std::string_view SnapshotDescriptor() const noexcept;

    private:
        struct PackedEntry
        {
            std::uint32_t pluginNameIndex{};
            std::uint32_t localId{};
            std::uint32_t type{};
            std::uint32_t sourcePluginIndexAndDeleted{};
            std::uint32_t sourceRecordIndex{};
        };
        static_assert(sizeof(PackedEntry) == 20u);

        [[nodiscard]] WinningRecordView View(
            const PackedEntry& entry,
            WinningRecordId id) const;

        std::vector<std::string> pluginNames_;
        std::vector<PackedEntry> entries_;
        std::string snapshotDescriptor_;
    };
}
