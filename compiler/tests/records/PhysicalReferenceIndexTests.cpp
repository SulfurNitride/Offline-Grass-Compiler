#include "ogc/records/PhysicalReferenceIndex.h"
#include "ogc/records/LandscapeRecords.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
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

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    template <class T>
    void Append(std::vector<std::byte>& bytes, T value)
    {
        const auto raw = std::as_bytes(std::span{ &value, 1u });
        bytes.insert(bytes.end(), raw.begin(), raw.end());
    }

    template <class... Values>
    void AppendSubrecord(
        std::vector<std::byte>& bytes,
        std::string_view type,
        Values... values)
    {
        Append(bytes, Type(type));
        Append(bytes, static_cast<std::uint16_t>((sizeof(Values) + ... + 0u)));
        (Append(bytes, values), ...);
    }

    std::vector<std::byte> ExteriorCell(
        std::int32_t x,
        std::int32_t y,
        bool duplicateCoordinates = false)
    {
        std::vector<std::byte> bytes;
        AppendSubrecord(bytes, "DATA", std::uint16_t{ 0u });
        AppendSubrecord(bytes, "XCLC", x, y);
        if (duplicateCoordinates) {
            AppendSubrecord(bytes, "XCLC", x, y);
        }
        return bytes;
    }

    std::vector<std::byte> InteriorCell()
    {
        std::vector<std::byte> bytes;
        AppendSubrecord(bytes, "DATA", ogc::kCellIsInterior);
        return bytes;
    }

    struct Fixture
    {
        std::vector<std::byte> plugin;
        std::vector<ogc::PluginIndex> indexes{ 1u };
        ogc::FormIdResolver resolver;
        ogc::WinningRecordIndex winners;

        std::size_t AddRecord(
            std::uint32_t type,
            std::uint32_t formId,
            std::uint32_t flags = 0u,
            std::vector<std::byte> payload = {},
            std::uint32_t worldspace = 0u,
            std::uint32_t cell = 0u,
            std::uint32_t childGroup = 0u)
        {
            const auto offset = plugin.size();
            plugin.insert(plugin.end(), payload.begin(), payload.end());
            indexes[0].records.push_back(ogc::PluginRecord{
                type,
                formId,
                flags,
                offset,
                static_cast<std::uint32_t>(payload.size()),
                worldspace,
                cell,
                childGroup,
            });
            return indexes[0].records.size() - 1u;
        }

        void Finalize()
        {
            const std::array headers{ ogc::PluginHeader{
                "base.esm", ogc::PluginStyle::full, {} } };
            auto resolverResult = ogc::FormIdResolver::Create(headers);
            Require(static_cast<bool>(resolverResult), "create fixture resolver");
            resolver = std::move(resolverResult.value);

            std::vector<ogc::ResolvedRecord> resolved;
            resolved.reserve(indexes[0].records.size());
            for (std::size_t i = 0u; i < indexes[0].records.size(); ++i) {
                const auto& record = indexes[0].records[i];
                resolved.push_back(ogc::ResolvedRecord{
                    ogc::FormKey{ "base.esm", record.formId },
                    0u,
                    i,
                    (record.flags & ogc::kPlacedReferenceDeleted) != 0u,
                });
            }
            auto winningResult =
                ogc::WinningRecordIndex::Create(resolved, indexes, resolver);
            Require(static_cast<bool>(winningResult), "create bound fixture winners");
            winners = std::move(winningResult.value);
        }

        ogc::WinningRecordId Id(std::uint32_t localId) const
        {
            const auto found = winners.Lookup("base.esm", localId);
            Require(found.record.has_value(), "fixture dense ID exists");
            return found.record->id;
        }

        std::array<std::span<const std::byte>, 1> Plugins() const
        {
            return { std::span<const std::byte>(plugin) };
        }
    };

    ogc::PlacedReferenceInventoryEntry DecodedReference(
        const Fixture& fixture,
        std::uint32_t reference,
        std::size_t recordIndex,
        std::uint32_t base,
        std::uint32_t cell,
        std::uint32_t world,
        std::uint32_t group,
        float marker)
    {
        ogc::PlacedReferenceRecord record{};
        record.formId = reference;
        record.cellFormId = cell;
        record.worldspaceFormId = world;
        record.cellChildGroupType = group;
        record.baseFormId = base;
        record.transform = ogc::PlacedReferenceTransform{
            { marker, marker + 1.0F, marker + 2.0F },
            { marker + 3.0F, marker + 4.0F, marker + 5.0F },
        };
        record.declaredScale = 1.25F;

        ogc::PlacedReferenceInventoryEntry entry{};
        entry.id = fixture.Id(reference);
        entry.key = ogc::FormKey{ "base.esm", reference };
        entry.pluginIndex = 0u;
        entry.recordIndex = recordIndex;
        entry.record = record;
        entry.base = ogc::FormKey{ "base.esm", base };
        entry.baseType = Type("STAT");
        entry.cell = ogc::FormKey{ "base.esm", cell };
        if (world != 0u) {
            entry.worldspace = ogc::FormKey{ "base.esm", world };
        }
        return entry;
    }

    ogc::LoadOrderResult<ogc::PhysicalReferenceIndex> CreateIndex(
        const Fixture& fixture,
        const ogc::PlacedReferenceInventory& inventory,
        const ogc::EnableStateAuthoringGraph* graph = nullptr)
    {
        const auto plugins = fixture.Plugins();
        return ogc::PhysicalReferenceIndex::Create(
            plugins,
            fixture.indexes,
            fixture.resolver,
            fixture.winners,
            inventory,
            graph);
    }

    void TestDirectRowsAndBlockers()
    {
        Fixture fixture;
        fixture.AddRecord(Type("WRLD"), 0x3Cu);
        fixture.AddRecord(
            Type("CELL"), 0x100u, 0u, ExteriorCell(1, 2), 0x3Cu);
        fixture.AddRecord(Type("CELL"), 0x101u, 0u, InteriorCell());
        fixture.AddRecord(Type("STAT"), 0x200u);
        const auto temporary = fixture.AddRecord(
            Type("REFR"), 0x300u, 0u, {}, 0x3Cu, 0x100u,
            ogc::kCellTemporaryChildrenGroup);
        const auto persistent = fixture.AddRecord(
            Type("REFR"), 0x301u, 0u, {}, 0x3Cu, 0x100u,
            ogc::kCellPersistentChildrenGroup);
        const auto distant = fixture.AddRecord(
            Type("REFR"), 0x302u, 0u, {}, 0x3Cu, 0x100u,
            ogc::kCellVisibleDistantChildrenGroup);
        const auto enabled = fixture.AddRecord(
            Type("REFR"), 0x303u, 0u, {}, 0x3Cu, 0x100u,
            ogc::kCellTemporaryChildrenGroup);
        fixture.Finalize();

        ogc::PlacedReferenceInventory inventory;
        inventory.entries.push_back(DecodedReference(
            fixture, 0x300u, temporary, 0x200u, 0x100u, 0x3Cu,
            ogc::kCellTemporaryChildrenGroup, 10.0F));
        inventory.entries.push_back(DecodedReference(
            fixture, 0x301u, persistent, 0x200u, 0x100u, 0x3Cu,
            ogc::kCellPersistentChildrenGroup, 20.0F));
        inventory.entries.push_back(DecodedReference(
            fixture, 0x302u, distant, 0x200u, 0x100u, 0x3Cu,
            ogc::kCellVisibleDistantChildrenGroup, 30.0F));
        auto withParent = DecodedReference(
            fixture, 0x303u, enabled, 0x200u, 0x100u, 0x3Cu,
            ogc::kCellTemporaryChildrenGroup, 40.0F);
        withParent.record->enableParent = ogc::PlacedReferenceEnableParent{
            0x300u, 0u, {} };
        withParent.enableParent = ogc::FormKey{ "base.esm", 0x300u };
        inventory.entries.push_back(std::move(withParent));
        std::ranges::reverse(inventory.entries);

        const auto graphResult = ogc::EnableStateAuthoringGraph::Create(
            inventory, fixture.winners);
        Require(static_cast<bool>(graphResult), "create clean enable graph");
        const auto created = CreateIndex(
            fixture, inventory, &graphResult.value);
        Require(static_cast<bool>(created), "create physical index");
        const auto& index = created.value;
        const auto lookup = index.LookupCell(
            fixture.Id(0x3Cu), fixture.Id(0x100u),
            std::array<std::int32_t, 2>{ 1, 2 });
        Require(
            lookup.status == ogc::PhysicalCellLookupStatus::found &&
                lookup.bucket && lookup.bucket->directReferences.size() == 4u,
            "exterior lookup returns four direct declarations");
        Require(
            lookup.bucket->directReferences[0].reference == fixture.Id(0x300u) &&
                lookup.bucket->directReferences[0].base == fixture.Id(0x200u) &&
                lookup.bucket->directReferences[0].position[0] == 10.0F &&
                lookup.bucket->directReferences[0].scale == 1.25F,
            "compact row retains dense identities and transform");
        Require(
            ogc::HasPhysicalReferenceBlocker(
                lookup.bucket->blockers,
                ogc::PhysicalReferenceBlocker::persistentAttachmentUnknown) &&
                ogc::HasPhysicalReferenceBlocker(
                    lookup.bucket->blockers,
                    ogc::PhysicalReferenceBlocker::visibleDistantAttachmentUnknown) &&
                ogc::HasPhysicalReferenceBlocker(
                    lookup.bucket->blockers,
                    ogc::PhysicalReferenceBlocker::enableStateRuntimeUnknown) &&
                ogc::HasPhysicalReferenceBlocker(
                    lookup.bucket->blockers,
                    ogc::PhysicalReferenceBlocker::largeReferenceMergeUnknown),
            "group and XESP uncertainty remains explicit");
        const auto& counters = index.Counters();
        Require(
            counters.winningCells == 2u && counters.cellBuckets == 2u &&
                counters.exteriorCells == 1u && counters.interiorCells == 1u &&
                counters.blockedCells == 1u &&
                counters.persistentAttachmentUnknownCells == 1u &&
                counters.visibleDistantAttachmentUnknownCells == 1u &&
                counters.enableStateRuntimeUnknownCells == 1u &&
                counters.indexedDirectReferences == 4u &&
                counters.persistentChildReferences == 1u &&
                counters.temporaryChildReferences == 2u &&
                counters.visibleDistantChildReferences == 1u &&
                counters.enableParentReferences == 1u,
            "physical counters are exact");
        Require(
            index.LookupCell(
                fixture.Id(0x3Cu), fixture.Id(0x100u),
                std::array<std::int32_t, 2>{ 9, 2 }).status ==
                    ogc::PhysicalCellLookupStatus::identityMismatch &&
                index.LookupCell(
                    std::nullopt, fixture.Id(0x101u), std::nullopt).status ==
                    ogc::PhysicalCellLookupStatus::found &&
                index.LookupCell(
                    std::nullopt, fixture.Id(0x200u), std::nullopt).status ==
                    ogc::PhysicalCellLookupStatus::missingCell,
            "lookup verifies full identity and distinguishes missing IDs");
        const auto storage = index.Storage();
        Require(
            index.CellCount() == 2u && index.CellAt(0u) &&
                index.CellAt(0u)->cell == fixture.Id(0x100u) &&
                index.CellAt(0u)->directReferences.size() == 4u &&
                index.CellAt(1u) &&
                index.CellAt(1u)->cell == fixture.Id(0x101u) &&
                !index.CellAt(2u) && storage.bucketCount == 2u &&
                storage.referenceRowCount == 4u &&
                storage.referenceRowBytes == 44u &&
                storage.estimatedOwnedBytes == storage.bucketStorageBytes +
                    storage.referenceStorageBytes +
                    storage.denseLookupStorageBytes,
            "storage report covers persistent compact allocations");
    }

    void TestMalformedAndAmbiguousCells()
    {
        Fixture fixture;
        fixture.AddRecord(Type("WRLD"), 0x3Cu);
        fixture.AddRecord(
            Type("CELL"), 0x110u, 0u, ExteriorCell(4, 5), 0x3Cu);
        fixture.AddRecord(
            Type("CELL"), 0x111u, 0u, ExteriorCell(4, 5), 0x3Cu);
        fixture.AddRecord(
            Type("CELL"), 0x112u, 0u, ExteriorCell(6, 7, true), 0x3Cu);
        fixture.Finalize();

        const ogc::PlacedReferenceInventory inventory;
        const auto created = CreateIndex(fixture, inventory);
        Require(static_cast<bool>(created), "retain fail-closed CELL buckets");
        const auto first = created.value.LookupCell(
            fixture.Id(0x3Cu), fixture.Id(0x110u),
            std::array<std::int32_t, 2>{ 4, 5 });
        Require(
            first.bucket && ogc::HasPhysicalReferenceBlocker(
                first.bucket->blockers,
                ogc::PhysicalReferenceBlocker::ambiguousCoordinates) &&
                ogc::HasPhysicalReferenceBlocker(
                    first.bucket->blockers,
                    ogc::PhysicalReferenceBlocker::largeReferenceMergeUnknown),
            "duplicate coordinate and RNAM boundary block exterior cell");
        Require(
            created.value.LookupCell(
                fixture.Id(0x3Cu), fixture.Id(0x112u),
                std::array<std::int32_t, 2>{ 6, 7 }).status ==
                ogc::PhysicalCellLookupStatus::identityMismatch,
            "duplicate XCLC cannot be queried using an invented coordinate");
        const auto malformed = created.value.LookupCell(
            fixture.Id(0x3Cu), fixture.Id(0x112u), std::nullopt);
        Require(
            malformed.bucket && ogc::HasPhysicalReferenceBlocker(
                malformed.bucket->blockers,
                ogc::PhysicalReferenceBlocker::malformedCell),
            "malformed CELL remains addressable only by exact retained identity");
        Require(
            created.value.Counters().ambiguousCoordinateCells == 2u &&
                created.value.Counters().malformedCells == 1u &&
                created.value.Counters().largeReferenceUnknownCells == 2u,
            "malformed and ambiguity counters are per affected CELL");
    }

    void TestNonDecodedLocalizationAndGraphValidation()
    {
        Fixture fixture;
        fixture.AddRecord(Type("WRLD"), 0x3Cu);
        fixture.AddRecord(
            Type("CELL"), 0x100u, 0u, ExteriorCell(1, 2), 0x3Cu);
        fixture.AddRecord(Type("STAT"), 0x200u);
        const auto localizedRecord = fixture.AddRecord(Type("REFR"), 0x310u);
        const auto globalRecord = fixture.AddRecord(Type("REFR"), 0x311u);
        fixture.AddRecord(
            Type("REFR"), 0x312u, ogc::kPlacedReferenceDeleted);
        fixture.Finalize();

        ogc::PlacedReferenceInventory inventory;
        auto localized = DecodedReference(
            fixture, 0x310u, localizedRecord, 0x200u, 0x100u, 0x3Cu,
            ogc::kCellTemporaryChildrenGroup, 1.0F);
        localized.status = ogc::PlacedReferenceInventoryStatus::invalidBaseType;
        inventory.entries.push_back(std::move(localized));

        ogc::PlacedReferenceInventoryEntry global{};
        global.id = fixture.Id(0x311u);
        global.key = ogc::FormKey{ "base.esm", 0x311u };
        global.pluginIndex = 0u;
        global.recordIndex = globalRecord;
        global.status = ogc::PlacedReferenceInventoryStatus::malformedPayload;
        inventory.entries.push_back(std::move(global));

        ogc::PlacedReferenceInventoryEntry deleted{};
        deleted.id = fixture.Id(0x312u);
        deleted.key = ogc::FormKey{ "base.esm", 0x312u };
        deleted.pluginIndex = 0u;
        deleted.recordIndex = fixture.winners.Lookup(
            "base.esm", 0x312u).record->recordIndex;
        deleted.status = ogc::PlacedReferenceInventoryStatus::deleted;
        inventory.entries.push_back(std::move(deleted));

        const auto created = CreateIndex(fixture, inventory);
        Require(static_cast<bool>(created), "index incomplete inventory as blockers");
        Require(
            ogc::HasPhysicalReferenceBlocker(
                created.value.GlobalBlockers(),
                ogc::PhysicalReferenceBlocker::incompleteDirectInventory),
            "unowned nondecoded entry becomes global blocker");
        const auto lookup = created.value.LookupCell(
            fixture.Id(0x3Cu), fixture.Id(0x100u),
            std::array<std::int32_t, 2>{ 1, 2 });
        Require(
            lookup.bucket && lookup.bucket->directReferences.empty() &&
                ogc::HasPhysicalReferenceBlocker(
                    lookup.bucket->blockers,
                    ogc::PhysicalReferenceBlocker::incompleteDirectInventory) &&
                created.value.Counters().localizedNonDecodedReferences == 1u &&
                created.value.Counters().globalNonDecodedReferences == 1u &&
                created.value.Counters().deletedReferencesExcluded == 1u,
            "owner-known failure is local and deleted tombstone is harmless");

        ogc::PlacedReferenceInventory emptyInventory;
        const auto unrelatedGraph = ogc::EnableStateAuthoringGraph::Create(
            emptyInventory, fixture.winners);
        Require(static_cast<bool>(unrelatedGraph), "create unrelated empty graph");
        const auto mismatch = CreateIndex(
            fixture, inventory, &unrelatedGraph.value);
        Require(
            !mismatch && mismatch.error.find("does not describe") !=
                std::string::npos,
            "optional enable graph must match the exact inventory");
    }

    void TestInventoryCompletenessAndDecodedRejection()
    {
        Fixture fixture;
        fixture.AddRecord(Type("WRLD"), 0x3Cu);
        fixture.AddRecord(
            Type("CELL"), 0x100u, 0u, ExteriorCell(1, 2), 0x3Cu);
        fixture.AddRecord(Type("STAT"), 0x200u);
        const auto firstRecord = fixture.AddRecord(
            Type("REFR"), 0x320u, 0u, {}, 0x3Cu, 0x100u,
            ogc::kCellTemporaryChildrenGroup);
        const auto secondRecord = fixture.AddRecord(
            Type("REFR"), 0x321u, 0u, {}, 0x3Cu, 0x100u,
            ogc::kCellTemporaryChildrenGroup);
        fixture.Finalize();

        ogc::PlacedReferenceInventory inventory;
        inventory.entries.push_back(DecodedReference(
            fixture, 0x320u, firstRecord, 0x200u, 0x100u, 0x3Cu,
            ogc::kCellTemporaryChildrenGroup, 1.0F));
        inventory.entries.push_back(DecodedReference(
            fixture, 0x321u, secondRecord, 0x200u, 0x100u, 0x3Cu,
            ogc::kCellTemporaryChildrenGroup, 2.0F));
        Require(static_cast<bool>(CreateIndex(fixture, inventory)),
            "complete winning-reference inventory is accepted");

        auto omitted = inventory;
        omitted.entries.pop_back();
        const auto omittedResult = CreateIndex(fixture, omitted);
        Require(
            !omittedResult && omittedResult.error.find("count") !=
                std::string::npos,
            "omitted winning reference is rejected before clean indexing");

        auto duplicate = inventory;
        duplicate.entries[1] = duplicate.entries[0];
        const auto duplicateResult = CreateIndex(fixture, duplicate);
        Require(
            !duplicateResult && duplicateResult.error.find("duplicate") !=
                std::string::npos,
            "duplicate dense reference ID is rejected");

        auto nonfinite = inventory;
        nonfinite.entries[0].record->transform->position[1] =
            std::numeric_limits<float>::quiet_NaN();
        const auto nonfiniteResult = CreateIndex(fixture, nonfinite);
        Require(static_cast<bool>(nonfiniteResult),
            "nonfinite decoded row is retained as localized blocker");
        const auto lookup = nonfiniteResult.value.LookupCell(
            fixture.Id(0x3Cu), fixture.Id(0x100u),
            std::array<std::int32_t, 2>{ 1, 2 });
        Require(
            lookup.bucket && lookup.bucket->directReferences.size() == 1u &&
                nonfiniteResult.value.Counters().decodedReferencesRejected == 1u &&
                ogc::HasPhysicalReferenceBlocker(
                    lookup.bucket->blockers,
                    ogc::PhysicalReferenceBlocker::incompleteDirectInventory),
            "nonfinite transform cannot enter compact scene rows");

        auto invalidBase = inventory;
        invalidBase.entries[0].record->baseFormId = 0x3Cu;
        invalidBase.entries[0].base = ogc::FormKey{ "base.esm", 0x3Cu };
        invalidBase.entries[0].baseType = Type("WRLD");
        const auto invalidBaseResult = CreateIndex(fixture, invalidBase);
        Require(static_cast<bool>(invalidBaseResult),
            "forged decoded base type is retained as localized blocker");
        const auto invalidBaseLookup = invalidBaseResult.value.LookupCell(
            fixture.Id(0x3Cu), fixture.Id(0x100u),
            std::array<std::int32_t, 2>{ 1, 2 });
        Require(
            invalidBaseLookup.bucket &&
                invalidBaseLookup.bucket->directReferences.size() == 1u &&
                invalidBaseResult.value.Counters().decodedReferencesRejected ==
                    1u,
            "live but invalid REFR base type cannot enter compact scene rows");
    }
}

int main()
{
    TestDirectRowsAndBlockers();
    TestMalformedAndAmbiguousCells();
    TestNonDecodedLocalizationAndGraphValidation();
    TestInventoryCompletenessAndDecodedRejection();
    std::cout << "PhysicalReferenceIndexTests: all tests passed\n";
    return EXIT_SUCCESS;
}
