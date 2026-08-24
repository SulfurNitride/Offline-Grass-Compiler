#include "ogc/LoadOrder.h"
#include "ogc/RecordReader.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <span>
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

    constexpr auto kTes4 = Type("TES4");
    constexpr auto kWrld = Type("WRLD");
    constexpr auto kCell = Type("CELL");
    constexpr auto kRefr = Type("REFR");
    constexpr auto kRnam = Type("RNAM");
    constexpr auto kXclc = Type("XCLC");

    [[noreturn]] void Fail(const std::string& message)
    {
        std::cerr << "fixture parser validation failed: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }

    void Require(bool condition, const std::string& message)
    {
        if (!condition) {
            Fail(message);
        }
    }

    std::vector<std::byte> Read(const std::filesystem::path& path)
    {
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        Require(static_cast<bool>(input), "cannot open " + path.string());
        const auto end = input.tellg();
        Require(end >= 0, "cannot size " + path.string());
        std::vector<std::byte> bytes(static_cast<std::size_t>(end));
        input.seekg(0);
        input.read(reinterpret_cast<char*>(bytes.data()), end);
        Require(static_cast<bool>(input), "cannot read " + path.string());
        return bytes;
    }

    std::uint16_t ReadU16(std::span<const std::byte> bytes, std::size_t offset)
    {
        Require(offset + 2u <= bytes.size(), "subrecord u16 overflow");
        return static_cast<std::uint16_t>(
            static_cast<unsigned char>(bytes[offset]) |
            (static_cast<std::uint16_t>(static_cast<unsigned char>(bytes[offset + 1u])) << 8u));
    }

    std::uint32_t ReadU32(std::span<const std::byte> bytes, std::size_t offset)
    {
        Require(offset + 4u <= bytes.size(), "subrecord u32 overflow");
        return static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset])) |
            (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset + 1u])) << 8u) |
            (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset + 2u])) << 16u) |
            (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset + 3u])) << 24u);
    }

    std::int32_t ReadI32(std::span<const std::byte> bytes, std::size_t offset)
    {
        return static_cast<std::int32_t>(ReadU32(bytes, offset));
    }

    struct FixturePlugin
    {
        std::string name;
        std::vector<std::byte> bytes;
        ogc::PluginScanResult scan;
        ogc::PluginHeader header;
    };

    void ValidateWorldPayload(
        const FixturePlugin& plugin,
        std::size_t pluginIndex,
        const ogc::FormIdResolver& resolver)
    {
        const auto wrlds = std::count_if(
            plugin.scan.index.records.begin(),
            plugin.scan.index.records.end(),
            [](const ogc::PluginRecord& record) { return record.type == kWrld; });
        Require(wrlds == 1, plugin.name + ": exactly one WRLD");
        const auto& world = *std::find_if(
            plugin.scan.index.records.begin(),
            plugin.scan.index.records.end(),
            [](const ogc::PluginRecord& record) { return record.type == kWrld; });
        // WRLD is an override of MergeMaster, so its raw FormID stays in
        // master slot zero in both sibling plugins.  Newly-created sibling
        // CELLs below intentionally use the current-plugin slot instead.
        constexpr auto expectedWorldId = 0x800u;
        Require(world.formId == expectedWorldId, plugin.name + ": WRLD uses MergeMaster raw ID");
        Require(world.worldspaceFormId == 0u,
            plugin.name + ": WRLD is in a top-level type-0 group");
        const auto worldKey = resolver.ResolveRecord(pluginIndex, world.formId);
        Require(worldKey && worldKey.value.plugin == "mergemaster.esm",
            plugin.name + ": WRLD resolves to MergeMaster master");

        const auto payload = ogc::ReadRecordPayload(plugin.bytes, world);
        Require(static_cast<bool>(payload), plugin.name + ": readable WRLD payload");
        const auto subrecords = ogc::ScanSubrecords(payload.bytes);
        Require(static_cast<bool>(subrecords), plugin.name + ": valid WRLD subrecords");
        std::size_t rnamCount = 0;
        std::vector<std::int32_t> rnamOuterX;
        for (const auto& subrecord : subrecords.subrecords) {
            if (subrecord.type != kRnam) {
                continue;
            }
            ++rnamCount;
            Require(subrecord.dataSize >= 8u, plugin.name + ": RNAM header");
            const auto data = std::span<const std::byte>(payload.bytes).subspan(
                subrecord.dataOffset, subrecord.dataSize);
            rnamOuterX.push_back(static_cast<std::int32_t>(ReadU16(data, 2u)));
            const auto count = ReadU32(data, 4u);
            Require(count <= 8192u, plugin.name + ": RNAM bound");
            Require(data.size() == 8u + static_cast<std::size_t>(count) * 8u,
                plugin.name + ": RNAM exact size");
            for (std::uint32_t index = 0; index < count; ++index) {
                const auto formId = ReadU32(data, 8u + index * 8u);
                const auto reference = resolver.ResolveReference(pluginIndex, formId);
                Require(reference && reference.value &&
                    reference.value->plugin == "mergemaster.esm",
                    plugin.name + ": RNAM reference resolves to MergeMaster");
            }
        }
        Require(rnamCount != 0u, plugin.name + ": WRLD RNAM present");
        const std::vector<std::int32_t> expectedOuterX = plugin.name == "MergeMaster.esm" ?
            std::vector<std::int32_t>{ 0, 1, 2, 4, 5, 7, 8 } :
            (plugin.name == "MergeSiblingA.esp" ?
                std::vector<std::int32_t>{ 1, 3, 5 } :
                std::vector<std::int32_t>{ 1, 7, 8 });
        Require(rnamOuterX == expectedOuterX,
            plugin.name + ": RNAM outer-grid case corpus");
    }

    void ValidateCellsAndReferences(
        const FixturePlugin& plugin,
        std::size_t pluginIndex,
        const ogc::FormIdResolver& resolver)
    {
        std::size_t cells = 0;
        std::size_t refs = 0;
        std::size_t temporaryRefs = 0;
        for (std::size_t index = 0; index < plugin.scan.index.records.size(); ++index) {
            const auto& record = plugin.scan.index.records[index];
            if (record.type == kCell) {
                ++cells;
                Require(record.worldspaceFormId != 0u && record.cellFormId == 0u,
                    plugin.name + ": CELL is nested under WRLD world children without cell provenance (world=" +
                        std::to_string(record.worldspaceFormId) + ", cell=" +
                        std::to_string(record.cellFormId) + ", id=" +
                        std::to_string(record.formId) + ")");
                const auto key = resolver.ResolveRecord(pluginIndex, record.formId);
                Require(key && key.value.plugin == ogc::NormalizePluginName(plugin.name),
                    plugin.name + ": CELL resolves to owning plugin");
                const auto payload = ogc::ReadRecordPayload(plugin.bytes, record);
                Require(static_cast<bool>(payload), plugin.name + ": readable CELL payload");
                const auto subrecords = ogc::ScanSubrecords(payload.bytes);
                Require(static_cast<bool>(subrecords), plugin.name + ": valid CELL subrecords");
                bool hasXclc = false;
                for (const auto& subrecord : subrecords.subrecords) {
                    if (subrecord.type == kXclc) {
                        Require(subrecord.dataSize == 12u, plugin.name + ": XCLC size");
                        const auto xclc = std::span<const std::byte>(payload.bytes).subspan(
                            subrecord.dataOffset, subrecord.dataSize);
                        const auto localCell = record.formId & 0x00FFFFFFu;
                        const std::array<std::pair<std::uint32_t, std::pair<std::int32_t, std::int32_t>>, 10u> coordinates{
                            std::pair{ 0xA01u, std::pair{ 0, 0 } },
                            std::pair{ 0xA02u, std::pair{ 1, 0 } },
                            std::pair{ 0xA03u, std::pair{ 2, 0 } },
                            std::pair{ 0xA04u, std::pair{ 4, 1 } },
                            std::pair{ 0xA05u, std::pair{ 5, 0 } },
                            std::pair{ 0xA06u, std::pair{ 7, 0 } },
                            std::pair{ 0xA07u, std::pair{ 8, 0 } },
                            std::pair{ 0xA08u, std::pair{ 5, 0 } },
                            std::pair{ 0xA09u, std::pair{ 7, 0 } },
                            std::pair{ 0xA0Au, std::pair{ 8, 0 } },
                        };
                        const auto coordinate = std::find_if(
                            coordinates.begin(), coordinates.end(),
                            [&](const auto& value) { return value.first == localCell; });
                        Require(coordinate != coordinates.end(), plugin.name + ": unknown fixture cell coordinate");
                        Require(ReadI32(xclc, 0u) == coordinate->second.first &&
                            ReadI32(xclc, 4u) == coordinate->second.second,
                            plugin.name + ": XCLC coordinate matches case fixture");
                        hasXclc = true;
                    }
                }
                Require(hasXclc, plugin.name + ": exterior CELL has XCLC");
            } else if (record.type == kRefr) {
                ++refs;
                Require(record.worldspaceFormId != 0u && record.cellFormId != 0u,
                    plugin.name + ": REFR has WRLD/CELL provenance");
                Require(record.cellChildGroupType == 8u || record.cellChildGroupType == 9u,
                    plugin.name + ": REFR has persistent/temporary group provenance");
                if (record.cellChildGroupType == 9u) {
                    ++temporaryRefs;
                    Require((record.flags & 0x800u) != 0u,
                        plugin.name + ": temporary fixture REFR is initially disabled");
                }
                if (plugin.name == "MergeSiblingB.esp" &&
                    (record.formId & 0x00FFFFFFu) == 0x806u) {
                    Require((record.flags & 0x20u) != 0u,
                        plugin.name + ": deleted fixture REFR carries deleted flag");
                }
                const auto key = resolver.ResolveRecord(pluginIndex, record.formId);
                Require(key && key.value.plugin == "mergemaster.esm",
                    plugin.name + ": REFR ownership/override resolves through master");
            } else if (record.type != kTes4 && record.type != Type("STAT") && record.type != kWrld) {
                Fail(plugin.name + ": unexpected record " + ogc::FourCC(record.type));
            }
        }
        const auto expectedCells = plugin.name == "MergeMaster.esm" ? 7u :
            (plugin.name == "MergeSiblingA.esp" ? 1u : 2u);
        Require(cells == expectedCells, plugin.name + ": expected CELL count");
        const auto expectedRefs = plugin.name == "MergeMaster.esm" ? 7u :
            (plugin.name == "MergeSiblingA.esp" ? 1u : 2u);
        Require(refs == expectedRefs, plugin.name + ": expected REFR count");
        Require(temporaryRefs == (plugin.name == "MergeSiblingB.esp" ? 1u : 0u),
            plugin.name + ": expected temporary/persistent fixture split");
    }
}

int main(int argc, char** argv)
{
    if (argc != 2 && argc != 3) {
        std::cerr << "usage: offline_large_reference_fixture_parser_tests FIXTURE-DIR [a|b]\n";
        return EXIT_FAILURE;
    }
    const std::filesystem::path directory = argv[1];
    const std::string order = argc == 3 ? argv[2] : "a";
    Require(order == "a" || order == "b", "fixture order must be a or b");
    const std::vector<std::string> names{
        "MergeMaster.esm",
        order == "a" ? "MergeSiblingA.esp" : "MergeSiblingB.esp",
        order == "a" ? "MergeSiblingB.esp" : "MergeSiblingA.esp",
    };
    std::vector<FixturePlugin> fixture;
    fixture.reserve(names.size());
    for (const auto& name : names) {
        FixturePlugin plugin;
        plugin.name = name;
        plugin.bytes = Read(directory / name);
        plugin.scan = ogc::ScanPlugin(plugin.bytes);
        Require(static_cast<bool>(plugin.scan), name + ": production PluginScanner rejected plugin");
        auto decoded = ogc::DecodePluginHeader(plugin.bytes, plugin.scan.index, name);
        Require(static_cast<bool>(decoded), name + ": production TES4 decoder rejected plugin");
        plugin.header = std::move(decoded.value);
        fixture.push_back(std::move(plugin));
    }

    std::vector<ogc::PluginHeader> loadOrder{
        { "Skyrim.esm", ogc::PluginStyle::full, {} },
        { "Update.esm", ogc::PluginStyle::full, {} },
        { "Dawnguard.esm", ogc::PluginStyle::full, {} },
        { "HearthFires.esm", ogc::PluginStyle::full, {} },
        { "Dragonborn.esm", ogc::PluginStyle::full, {} },
    };
    for (const auto& plugin : fixture) {
        loadOrder.push_back(plugin.header);
    }
    const auto resolverResult = ogc::FormIdResolver::Create(loadOrder);
    Require(static_cast<bool>(resolverResult), "production FormIdResolver rejected fixture load order");
    const auto& resolver = resolverResult.value;
    for (std::size_t index = 0; index < fixture.size(); ++index) {
        const auto source = index + 5u;
        ValidateWorldPayload(fixture[index], source, resolver);
        ValidateCellsAndReferences(fixture[index], source, resolver);
    }

    std::vector<ogc::PluginIndex> indexes;
    indexes.resize(5u);
    indexes.reserve(loadOrder.size());
    for (const auto& plugin : fixture) {
        indexes.push_back(plugin.scan.index);
    }
    const auto winners = ogc::ResolveWinningRecords(
        loadOrder, indexes);
    Require(static_cast<bool>(winners), "production winning-record resolver rejected fixture");
    const auto movedPluginIndex = order == "a" ? 6u : 7u;
    const auto deletedPluginIndex = order == "a" ? 7u : 6u;
    const auto findWinner = [&](std::string_view plugin, std::uint32_t localId) {
        return std::find_if(
            winners.value.begin(),
            winners.value.end(),
            [&](const ogc::ResolvedRecord& winner) {
                return winner.key.plugin == plugin && winner.key.localId == localId;
            });
    };
    const auto moved = findWinner("mergemaster.esm", 0x805u);
    Require(moved != winners.value.end() && moved->pluginIndex == movedPluginIndex,
        "moved REFR winner is sourced from first sibling override");
    const auto deleted = findWinner("mergemaster.esm", 0x806u);
    Require(deleted != winners.value.end() && deleted->pluginIndex == deletedPluginIndex && deleted->deleted,
        "deleted REFR winner remains deleted through resolver");
    const auto disabled = findWinner("mergemaster.esm", 0x807u);
    Require(disabled != winners.value.end() && disabled->pluginIndex == deletedPluginIndex && !disabled->deleted,
        "initially-disabled REFR is not confused with deletion");
    std::cout << "LargeReferenceFixtureParserTests: production parser/resolver passed\n";
    return EXIT_SUCCESS;
}
