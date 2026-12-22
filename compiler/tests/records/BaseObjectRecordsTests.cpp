#include "ogc/records/BaseObjectRecords.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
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

    template <class T>
    void AppendLittle(std::vector<std::byte>& bytes, T value)
    {
        using Unsigned = std::make_unsigned_t<T>;
        const auto bits = static_cast<Unsigned>(value);
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (bits >> (index * 8u)) & static_cast<Unsigned>(0xFFu)));
        }
    }

    void AppendSubrecord(
        std::vector<std::byte>& payload,
        std::uint32_t type,
        std::span<const std::byte> data)
    {
        Require(
            data.size() <= std::numeric_limits<std::uint16_t>::max(),
            "synthetic subrecord size");
        AppendLittle(payload, type);
        AppendLittle(payload, static_cast<std::uint16_t>(data.size()));
        payload.insert(payload.end(), data.begin(), data.end());
    }

    std::vector<std::byte> Bounds(
        const std::array<std::int16_t, 3>& minimum = { -1, -2, -3 },
        const std::array<std::int16_t, 3>& maximum = { 4, 5, 6 })
    {
        std::vector<std::byte> bytes;
        for (const auto value : minimum) {
            AppendLittle(bytes, value);
        }
        for (const auto value : maximum) {
            AppendLittle(bytes, value);
        }
        return bytes;
    }

    std::vector<std::byte> Text(std::string_view value, bool terminate = true)
    {
        std::vector<std::byte> bytes;
        for (const auto character : value) {
            bytes.push_back(static_cast<std::byte>(
                static_cast<unsigned char>(character)));
        }
        if (terminate) {
            bytes.push_back(std::byte{ 0 });
        }
        return bytes;
    }

    std::vector<std::byte> GenericPayload(
        std::optional<std::string_view> model = "meshes\\fixture.nif")
    {
        std::vector<std::byte> payload;
        const auto bounds = Bounds();
        AppendSubrecord(payload, Type("OBND"), bounds);
        if (model) {
            const auto text = Text(*model);
            AppendSubrecord(payload, Type("MODL"), text);
        }
        return payload;
    }

    ogc::PluginRecord Record(std::uint32_t type)
    {
        ogc::PluginRecord record{};
        record.type = type;
        return record;
    }

    void TestTypeGate()
    {
        constexpr std::array generic{
            Type("ACTI"), Type("ADDN"), Type("ALCH"), Type("AMMO"),
            Type("APPA"), Type("ARTO"), Type("BOOK"), Type("CONT"),
            Type("DOOR"), Type("FLOR"), Type("FURN"), Type("IDLM"),
            Type("INGR"), Type("KEYM"), Type("LIGH"), Type("MISC"),
            Type("MSTT"), Type("SCRL"), Type("SLGM"), Type("STAT"),
            Type("TACT"), Type("TREE"), Type("WEAP"),
        };
        Require(generic.size() == 23u, "exact generic model type count");
        for (const auto type : generic) {
            Require(
                ogc::ClassifyBaseObjectModelSchema(type) ==
                    ogc::BaseObjectModelSchema::genericModel,
                "generic model type gate");
        }
        Require(
            ogc::ClassifyBaseObjectModelSchema(Type("ARMO")) ==
                ogc::BaseObjectModelSchema::armorWorldModels,
            "ARMO schema gate");
        for (const auto type :
             { Type("ASPC"), Type("SOUN"), Type("TXST") }) {
            Require(
                ogc::ClassifyBaseObjectModelSchema(type) ==
                    ogc::BaseObjectModelSchema::noModel,
                "no-model schema gate");
        }
        Require(
            ogc::ClassifyBaseObjectModelSchema(Type("NPC_")) ==
                ogc::BaseObjectModelSchema::compositeActor,
            "NPC_ schema gate");
        Require(
            ogc::ClassifyBaseObjectModelSchema(Type("SPEL")) ==
                ogc::BaseObjectModelSchema::unsupported,
            "unsupported base type gate");
    }

    void TestGenericDecode()
    {
        std::vector<std::byte> payload;
        const auto bounds = Bounds(
            { std::numeric_limits<std::int16_t>::min(), -300, -1 },
            { 0, 300, std::numeric_limits<std::int16_t>::max() });
        const auto model = Text("Meshes\\Clutter\\Fixture.NIF");
        AppendSubrecord(payload, Type("OBND"), bounds);
        AppendSubrecord(payload, Type("MODL"), model);

        const auto decoded = ogc::DecodeBaseObjectDefinition(
            payload, Record(Type("STAT")));
        Require(static_cast<bool>(decoded), "decode generic base definition");
        Require(
            decoded.status == ogc::BaseObjectRecordStatus::decodedModel &&
                decoded.definition && decoded.definition->model &&
                *decoded.definition->model == "Meshes\\Clutter\\Fixture.NIF",
            "decode strict generic MODL");
        Require(
            decoded.definition->bounds.minimum ==
                    std::array<std::int16_t, 3>{
                        std::numeric_limits<std::int16_t>::min(), -300, -1 } &&
                decoded.definition->bounds.maximum ==
                    std::array<std::int16_t, 3>{
                        0, 300, std::numeric_limits<std::int16_t>::max() },
            "decode signed OBND extrema");

        const auto withoutModel = ogc::DecodeBaseObjectDefinition(
            GenericPayload(std::nullopt), Record(Type("TREE")));
        Require(
            withoutModel &&
                withoutModel.status ==
                    ogc::BaseObjectRecordStatus::noDeclaredModel &&
                withoutModel.definition && !withoutModel.definition->model,
            "generic MODL is optional");

        std::vector<std::byte> unterminated;
        AppendSubrecord(unterminated, Type("OBND"), Bounds());
        AppendSubrecord(
            unterminated, Type("MODL"), Text("meshes\\valid.nif", false));
        const auto decodedUnterminated = ogc::DecodeBaseObjectDefinition(
            unterminated, Record(Type("MISC")));
        Require(
            decodedUnterminated && decodedUnterminated.definition &&
                decodedUnterminated.definition->model == "meshes\\valid.nif",
            "strict MODL permits a bounded unterminated string");
    }

    void TestStrictFailures()
    {
        const auto missingBounds = ogc::DecodeBaseObjectDefinition(
            {}, Record(Type("STAT")));
        Require(
            !missingBounds &&
                missingBounds.status ==
                    ogc::BaseObjectRecordStatus::missingRequiredBounds,
            "reject missing required OBND");

        std::vector<std::byte> shortBounds;
        const std::array shortData{ std::byte{ 0 }, std::byte{ 1 } };
        AppendSubrecord(shortBounds, Type("OBND"), shortData);
        const auto malformedBounds = ogc::DecodeBaseObjectDefinition(
            shortBounds, Record(Type("STAT")));
        Require(
            !malformedBounds &&
                malformedBounds.status ==
                    ogc::BaseObjectRecordStatus::malformedBounds,
            "reject wrong-sized OBND");

        auto duplicateBounds = GenericPayload(std::nullopt);
        AppendSubrecord(duplicateBounds, Type("OBND"), Bounds());
        const auto duplicateBoundsResult = ogc::DecodeBaseObjectDefinition(
            duplicateBounds, Record(Type("STAT")));
        Require(
            !duplicateBoundsResult &&
                duplicateBoundsResult.status ==
                    ogc::BaseObjectRecordStatus::malformedBounds,
            "reject duplicate OBND");

        auto duplicateModel = GenericPayload();
        AppendSubrecord(duplicateModel, Type("MODL"), Text("second.nif"));
        const auto duplicateModelResult = ogc::DecodeBaseObjectDefinition(
            duplicateModel, Record(Type("STAT")));
        Require(
            !duplicateModelResult &&
                duplicateModelResult.status ==
                    ogc::BaseObjectRecordStatus::malformedModel,
            "reject duplicate generic MODL");

        std::vector<std::byte> embeddedNull;
        AppendSubrecord(embeddedNull, Type("OBND"), Bounds());
        auto invalidModel = Text("bad");
        invalidModel.push_back(std::byte{ 0 });
        invalidModel.push_back(std::byte{ 'x' });
        AppendSubrecord(embeddedNull, Type("MODL"), invalidModel);
        const auto embeddedNullResult = ogc::DecodeBaseObjectDefinition(
            embeddedNull, Record(Type("STAT")));
        Require(
            !embeddedNullResult &&
                embeddedNullResult.status ==
                    ogc::BaseObjectRecordStatus::malformedModel,
            "reject embedded NUL in generic MODL");

        const std::array truncated{ std::byte{ 1 } };
        const auto malformedPayload = ogc::DecodeBaseObjectDefinition(
            truncated, Record(Type("STAT")));
        Require(
            !malformedPayload &&
                malformedPayload.status ==
                    ogc::BaseObjectRecordStatus::malformedPayload,
            "report malformed subrecord stream");

        const auto unsupported = ogc::DecodeBaseObjectDefinition(
            {}, Record(Type("SPEL")));
        Require(
            !unsupported &&
                unsupported.status ==
                    ogc::BaseObjectRecordStatus::unsupportedBaseType,
            "report unsupported base type before schema decode");
    }

    void TestSpecialSchemasDoNotMisdecodeModelFields()
    {
        for (const auto [type, expected] :
             std::array{
                 std::pair{ Type("ARMO"),
                     ogc::BaseObjectRecordStatus::armorWorldModelSchema },
                 std::pair{ Type("ASPC"),
                     ogc::BaseObjectRecordStatus::noModelSchema },
                 std::pair{ Type("SOUN"),
                     ogc::BaseObjectRecordStatus::noModelSchema },
                 std::pair{ Type("TXST"),
                     ogc::BaseObjectRecordStatus::noModelSchema },
                 std::pair{ Type("NPC_"),
                     ogc::BaseObjectRecordStatus::compositeActorSchema },
             }) {
            std::vector<std::byte> payload;
            AppendSubrecord(payload, Type("OBND"), Bounds());
            const std::array binaryModel{
                std::byte{ 0x34 }, std::byte{ 0x12 },
                std::byte{ 0x00 }, std::byte{ 0x00 },
            };
            AppendSubrecord(payload, Type("MODL"), binaryModel);
            const auto decoded = ogc::DecodeBaseObjectDefinition(
                payload, Record(type));
            Require(
                decoded && decoded.status == expected && decoded.definition &&
                    !decoded.definition->model,
                "special schema does not misdecode MODL bytes");
        }
    }

    std::size_t AppendRecordPayload(
        std::vector<std::byte>& plugin,
        const std::vector<std::byte>& payload)
    {
        const auto offset = plugin.size();
        plugin.insert(plugin.end(), payload.begin(), payload.end());
        return offset;
    }

    ogc::PlacedReferenceInventoryEntry Reference(
        std::string plugin,
        std::uint32_t localId,
        ogc::PlacedReferenceInventoryStatus status =
            ogc::PlacedReferenceInventoryStatus::decoded)
    {
        ogc::PlacedReferenceInventoryEntry entry{};
        entry.status = status;
        if (status == ogc::PlacedReferenceInventoryStatus::decoded) {
            entry.base = ogc::FormKey{ std::move(plugin), localId };
        }
        return entry;
    }

    void TestWinningDeduplicatedInventory()
    {
        std::array<std::vector<std::byte>, 2> pluginBytes;
        std::array<ogc::PluginIndex, 2> indexes;

        const auto addBase = [&](std::uint32_t type,
                                 std::uint32_t localId,
                                 std::vector<std::byte> payload,
                                 std::uint32_t flags = 0u) {
            const auto offset = AppendRecordPayload(pluginBytes[0], payload);
            indexes[0].records.push_back(ogc::PluginRecord{
                type, localId, flags, offset,
                static_cast<std::uint32_t>(payload.size()) });
        };
        addBase(Type("STAT"), 0x100u, GenericPayload("old.nif"));
        addBase(Type("ARMO"), 0x101u, GenericPayload(std::nullopt));
        addBase(Type("ASPC"), 0x102u, GenericPayload(std::nullopt));
        addBase(Type("NPC_"), 0x103u, GenericPayload(std::nullopt));
        addBase(Type("SPEL"), 0x104u, {});
        addBase(Type("MISC"), 0x105u, GenericPayload(), 0x20u);

        const auto overridePayload = GenericPayload("winner.nif");
        const auto overrideOffset = AppendRecordPayload(
            pluginBytes[1], overridePayload);
        indexes[1].records.push_back(ogc::PluginRecord{
            Type("STAT"), 0x100u, 0u, overrideOffset,
            static_cast<std::uint32_t>(overridePayload.size()) });

        const std::array headers{
            ogc::PluginHeader{ "Base.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{
                "Patch.esp", ogc::PluginStyle::full, { "Base.esm" } },
        };
        const std::array<std::span<const std::byte>, 2> plugins{
            std::span<const std::byte>(pluginBytes[0]),
            std::span<const std::byte>(pluginBytes[1]),
        };

        ogc::PlacedReferenceInventory references;
        references.entries.push_back(Reference("base.esm", 0x100u));
        references.entries.push_back(Reference("base.esm", 0x100u));
        references.entries.push_back(Reference("base.esm", 0x101u));
        references.entries.push_back(Reference("base.esm", 0x102u));
        references.entries.push_back(Reference("base.esm", 0x103u));
        auto invalidBaseType = Reference("base.esm", 0x104u);
        invalidBaseType.status =
            ogc::PlacedReferenceInventoryStatus::invalidBaseType;
        references.entries.push_back(std::move(invalidBaseType));
        references.entries.push_back(Reference("base.esm", 0x999u));
        references.entries.push_back(Reference("base.esm", 0x105u));
        references.entries.push_back(Reference(
            "", 0u, ogc::PlacedReferenceInventoryStatus::deleted));

        const auto built = ogc::BuildWinningBaseObjectInventory(
            plugins, headers, indexes, references);
        Require(static_cast<bool>(built), "build winning base inventory");
        const auto& inventory = built.value;
        Require(
            inventory.entries.size() == 7u &&
                inventory.counters.requestedReferences == 9u &&
                inventory.counters.skippedReferenceEntries == 1u &&
                inventory.counters.uniqueBases == 7u,
            "deduplicate referenced bases and count skipped references");

        const auto& winner = inventory.entries[0];
        Require(
            winner.referenceCount == 2u && winner.firstReferenceEntry == 0u &&
                winner.pluginIndex == 1u && winner.recordIndex == 0u &&
                winner.status == ogc::BaseObjectRecordStatus::decodedModel &&
                winner.definition && winner.definition->model == "winner.nif",
            "later winning override provenance and first-reference order");
        Require(
            inventory.entries[1].status ==
                    ogc::BaseObjectRecordStatus::armorWorldModelSchema &&
                inventory.entries[2].status ==
                    ogc::BaseObjectRecordStatus::noModelSchema &&
                inventory.entries[3].status ==
                    ogc::BaseObjectRecordStatus::compositeActorSchema &&
                inventory.entries[4].status ==
                    ogc::BaseObjectRecordStatus::unsupportedBaseType &&
                inventory.entries[5].status ==
                    ogc::BaseObjectRecordStatus::missingWinningRecord &&
                inventory.entries[6].status ==
                    ogc::BaseObjectRecordStatus::deletedWinningRecord,
            "inventory preserves explicit per-schema and failure statuses");
        Require(
            inventory.counters.decodedModels == 1u &&
                inventory.counters.armorWorldModelSchemas == 1u &&
                inventory.counters.noModelSchemas == 1u &&
                inventory.counters.compositeActorSchemas == 1u &&
                inventory.counters.unsupportedBaseTypes == 1u &&
                inventory.counters.missingWinningRecords == 1u &&
                inventory.counters.deletedWinningRecords == 1u,
            "inventory status counters are exact");

        const auto resolved = ogc::ResolveWinningRecords(headers, indexes);
        Require(static_cast<bool>(resolved), "resolve reusable winner snapshot");
        const auto compact = ogc::WinningRecordIndex::Create(
            resolved.value,
            indexes);
        Require(static_cast<bool>(compact), "build reusable compact winner index");
        const auto reused = ogc::BuildWinningBaseObjectInventory(
            plugins,
            indexes,
            compact.value,
            references);
        Require(
            reused && reused.value.entries.size() == inventory.entries.size() &&
                reused.value.counters.uniqueBases ==
                    inventory.counters.uniqueBases &&
                reused.value.entries[0].definition &&
                reused.value.entries[0].definition->model == "winner.nif",
            "reuse an existing immutable winner snapshot");

        auto mismatchedIndexes = indexes;
        mismatchedIndexes[1].records[0].type = Type("TREE");
        Require(
            !ogc::BuildWinningBaseObjectInventory(
                plugins,
                mismatchedIndexes,
                compact.value,
                references),
            "reject a compact base index from another source snapshot");

        auto invalidWinners = resolved.value;
        invalidWinners[0].pluginIndex = indexes.size();
        Require(
            !ogc::BuildWinningBaseObjectInventory(
                plugins,
                indexes,
                invalidWinners,
                references),
            "reject an invalid reusable winner snapshot");
    }
}

int main()
{
    TestTypeGate();
    TestGenericDecode();
    TestStrictFailures();
    TestSpecialSchemasDoNotMisdecodeModelFields();
    TestWinningDeduplicatedInventory();
    std::cout << "All base-object record tests passed\n";
    return EXIT_SUCCESS;
}
