#include "ogc/records/WinningRecordIndex.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    constexpr std::uint32_t Type(std::string_view value) noexcept
    {
        return static_cast<std::uint32_t>(value[0]) |
            (static_cast<std::uint32_t>(value[1]) << 8u) |
            (static_cast<std::uint32_t>(value[2]) << 16u) |
            (static_cast<std::uint32_t>(value[3]) << 24u);
    }

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    ogc::ResolvedRecord Winner(
        std::string plugin,
        std::uint32_t localId,
        std::size_t pluginIndex,
        std::size_t recordIndex,
        bool deleted = false)
    {
        return ogc::ResolvedRecord{
            ogc::FormKey{ std::move(plugin), localId },
            pluginIndex,
            recordIndex,
            deleted,
        };
    }

    void TestLookupAndIteration()
    {
        std::array<ogc::PluginIndex, 2> indexes;
        indexes[0].records.push_back(ogc::PluginRecord{
            Type("STAT"), 0x100u, 0u });
        indexes[0].records.push_back(ogc::PluginRecord{
            Type("TREE"), 0x200u, 0x20u });
        indexes[1].records.push_back(ogc::PluginRecord{
            Type("MISC"), 0x300u, 0u });

        const std::array winners{
            Winner("z-last.esp", 0x300u, 1u, 0u),
            Winner("base.esm", 0x200u, 0u, 1u, true),
            Winner("base.esm", 0x100u, 0u, 0u),
        };
        const auto created = ogc::WinningRecordIndex::Create(winners, indexes);
        Require(static_cast<bool>(created), "create compact winning index");
        const auto& index = created.value;
        Require(index.Size() == 3u, "winning index size");

        const auto live = index.Lookup(ogc::FormKey{ "base.esm", 0x100u });
        Require(
            live.status == ogc::WinningRecordLookupStatus::live &&
                live.record && live.record->id.value == 0u &&
                live.record->plugin == "base.esm" &&
                live.record->localId == 0x100u &&
                live.record->type == Type("STAT") &&
                live.record->pluginIndex == 0u &&
                live.record->recordIndex == 0u && !live.record->deleted,
            "live lookup retains type and source provenance");
        Require(
            index.IsLiveType(
                ogc::FormKey{ "base.esm", 0x100u }, Type("STAT")) &&
                !index.IsLiveType(
                    ogc::FormKey{ "base.esm", 0x100u }, Type("TREE")),
            "live type predicate");

        const auto deleted = index.Lookup("base.esm", 0x200u);
        Require(
            deleted.status == ogc::WinningRecordLookupStatus::deleted &&
                deleted.record && deleted.record->id.value == 1u &&
                deleted.record->deleted &&
                deleted.record->type == Type("TREE") &&
                !index.IsLiveType(
                    ogc::FormKey{ "base.esm", 0x200u }, Type("TREE")),
            "deleted lookup retains type but is not live");
        Require(
            index.Lookup("base.esm", 0x999u).status ==
                    ogc::WinningRecordLookupStatus::missing &&
                index.Lookup("Base.esm", 0x100u).status ==
                    ogc::WinningRecordLookupStatus::missing,
            "missing and exact plugin-name lookup");

        const auto first = index.EntryAt(0u);
        const auto second = index.EntryAt(1u);
        const auto third = index.EntryAt(2u);
        Require(
            first && first->plugin == "base.esm" && first->localId == 0x100u &&
                second && second->plugin == "base.esm" &&
                second->localId == 0x200u && third &&
                third->plugin == "z-last.esp" &&
                !index.EntryAt(3u),
            "deterministic plugin/local-ID iteration order");
        const auto byId = index.EntryAt(ogc::WinningRecordId{ 2u });
        Require(
            byId && byId->plugin == "z-last.esp" &&
                byId->localId == 0x300u &&
                !index.EntryAt(ogc::WinningRecordId{ 3u }),
            "opaque dense identity resolves only within the index");
        Require(
            !index.Lookup("base.esm", 0x999u).record,
            "missing lookup has no dense identity");

        const std::array permutedWinners{
            winners[2],
            winners[0],
            winners[1],
        };
        const auto permuted = ogc::WinningRecordIndex::Create(
            permutedWinners,
            indexes);
        Require(
            permuted &&
                permuted.value.Lookup("base.esm", 0x100u).record->id ==
                    live.record->id &&
                permuted.value.Lookup("base.esm", 0x200u).record->id ==
                    deleted.record->id &&
                permuted.value.Lookup("z-last.esp", 0x300u).record->id ==
                    byId->id,
            "dense identities are stable under input permutation");

        const auto storage = index.Storage();
        Require(
            storage.entryCount == 3u && storage.pluginNameCount == 2u &&
                storage.packedEntryBytes == 20u &&
                storage.pluginNameCharacters == 18u,
            "compact storage metrics and one owned name per plugin");
    }

    void TestValidation()
    {
        std::array<ogc::PluginIndex, 1> indexes;
        indexes[0].records.push_back(ogc::PluginRecord{
            Type("STAT"), 0x100u, 0u });

        const std::array duplicate{
            Winner("base.esm", 0x100u, 0u, 0u),
            Winner("base.esm", 0x100u, 0u, 0u),
        };
        Require(
            !ogc::WinningRecordIndex::Create(duplicate, indexes),
            "reject duplicate FormKeys");

        const std::array emptyPlugin{
            Winner("", 0x100u, 0u, 0u),
        };
        Require(
            !ogc::WinningRecordIndex::Create(emptyPlugin, indexes),
            "reject empty plugin key");

        const std::array invalidPlugin{
            Winner("base.esm", 0x100u, 1u, 0u),
        };
        Require(
            !ogc::WinningRecordIndex::Create(invalidPlugin, indexes),
            "reject invalid source plugin index");

        const std::array invalidRecord{
            Winner("base.esm", 0x100u, 0u, 1u),
        };
        Require(
            !ogc::WinningRecordIndex::Create(invalidRecord, indexes),
            "reject invalid source record index");

        const std::array mismatchedDeletion{
            Winner("base.esm", 0x100u, 0u, 0u, true),
        };
        Require(
            !ogc::WinningRecordIndex::Create(mismatchedDeletion, indexes),
            "reject inconsistent deletion state");

        const std::array<ogc::ResolvedRecord, 0> emptyWinners{};
        const auto empty = ogc::WinningRecordIndex::Create(emptyWinners, indexes);
        Require(
            empty && empty.value.Size() == 0u &&
                empty.value.Storage().pluginNameCount == 0u,
            "empty snapshot creates an empty immutable index");

        const std::array headers{
            ogc::PluginHeader{ "Base.esm", ogc::PluginStyle::full, {} },
        };
        const auto resolver = ogc::FormIdResolver::Create(headers);
        Require(static_cast<bool>(resolver), "create bound index resolver");
        const std::array boundWinner{
            Winner("base.esm", 0x100u, 0u, 0u),
        };
        const auto bound = ogc::WinningRecordIndex::Create(
            boundWinner,
            indexes,
            resolver.value);
        Require(
            bound && !bound.value.SnapshotDescriptor().empty() &&
                bound.value.SnapshotDescriptor() ==
                    resolver.value.SnapshotDescriptor(),
            "bind compact index to the exact resolver snapshot");
        const std::array wrongKey{
            Winner("Other.esm", 0x100u, 0u, 0u),
        };
        Require(
            !ogc::WinningRecordIndex::Create(
                wrongKey,
                indexes,
                resolver.value),
            "reject a winner FormKey from another resolver snapshot");
    }

    void TestMemoryLayoutBenchmark()
    {
        constexpr std::size_t pluginCount = 10u;
        constexpr std::size_t recordsPerPlugin = 10'000u;
        constexpr std::size_t winnerCount = pluginCount * recordsPerPlugin;
        std::array<ogc::PluginIndex, pluginCount> indexes;
        std::vector<ogc::ResolvedRecord> winners;
        winners.reserve(winnerCount);
        for (std::size_t pluginIndex = 0;
             pluginIndex < pluginCount;
             ++pluginIndex) {
            auto& records = indexes[pluginIndex].records;
            records.reserve(recordsPerPlugin);
            const auto plugin = "fixture-" + std::to_string(pluginIndex) + ".esp";
            for (std::size_t recordIndex = 0;
                 recordIndex < recordsPerPlugin;
                 ++recordIndex) {
                const auto localId = static_cast<std::uint32_t>(recordIndex + 1u);
                records.push_back(ogc::PluginRecord{
                    Type("STAT"), localId, 0u });
                winners.push_back(Winner(
                    plugin,
                    localId,
                    pluginIndex,
                    recordIndex));
            }
        }

        const auto buildStart = std::chrono::steady_clock::now();
        const auto created = ogc::WinningRecordIndex::Create(winners, indexes);
        const auto buildEnd = std::chrono::steady_clock::now();
        Require(static_cast<bool>(created), "build benchmark winning index");
        const auto& index = created.value;
        const auto storage = index.Storage();
        Require(
            storage.entryCount == winnerCount &&
                storage.pluginNameCount == pluginCount &&
                storage.packedEntryBytes == 20u &&
                storage.entryStorageBytes >= winnerCount * 20u &&
                storage.estimatedOwnedBytes <
                    winnerCount * sizeof(ogc::ResolvedRecord),
            "memory benchmark uses compact rows and interned names");

        std::size_t liveCount = 0u;
        const auto lookupStart = std::chrono::steady_clock::now();
        for (std::size_t pluginIndex = 0;
             pluginIndex < pluginCount;
             ++pluginIndex) {
            const auto plugin = "fixture-" + std::to_string(pluginIndex) + ".esp";
            for (std::uint32_t localId = 1u;
                 localId <= recordsPerPlugin;
                 ++localId) {
                liveCount += index.Lookup(plugin, localId).status ==
                    ogc::WinningRecordLookupStatus::live;
            }
        }
        const auto lookupEnd = std::chrono::steady_clock::now();
        Require(liveCount == winnerCount, "benchmark lookup coverage");

        const auto buildMilliseconds =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                buildEnd - buildStart).count();
        const auto lookupMilliseconds =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                lookupEnd - lookupStart).count();
        std::cout << "winning-index benchmark entries=" << winnerCount
                  << " plugins=" << pluginCount
                  << " packed_entry_bytes=" << storage.packedEntryBytes
                  << " estimated_owned_bytes=" << storage.estimatedOwnedBytes
                  << " build_ms=" << buildMilliseconds
                  << " lookup_ms=" << lookupMilliseconds << '\n';
    }
}

int main()
{
    TestLookupAndIteration();
    TestValidation();
    TestMemoryLayoutBenchmark();
    std::cout << "All winning-record index tests passed\n";
    return EXIT_SUCCESS;
}
