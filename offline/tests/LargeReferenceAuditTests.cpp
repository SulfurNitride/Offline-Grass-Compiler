#include "ogc/LargeReferenceAudit.h"
#include "ogc/LargeReferenceAuditJson.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iostream>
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
            std::fprintf(stderr, "FAILED: %s\n", message);
            std::exit(EXIT_FAILURE);
        }
    }

    struct Fixture
    {
        std::array<ogc::PluginHeader, 1> headers{
            ogc::PluginHeader{ "synthetic.esm", ogc::PluginStyle::full, {} } };
        std::array<ogc::PluginIndex, 1> indexes;
        ogc::FormIdResolver resolver;
        ogc::WinningRecordIndex winners;

        Fixture()
        {
            indexes[0].records = {
                ogc::PluginRecord{ Type("WRLD"), 0x10u, 0u },
                ogc::PluginRecord{ Type("REFR"), 0x20u, 0u },
            };
            auto resolverResult = ogc::FormIdResolver::Create(headers);
            Require(static_cast<bool>(resolverResult), "resolver");
            resolver = std::move(resolverResult.value);
            const std::array winnersInput{
                ogc::ResolvedRecord{
                    { "synthetic.esm", 0x10u }, 0u, 0u, false },
                ogc::ResolvedRecord{
                    { "synthetic.esm", 0x20u }, 0u, 1u, false },
            };
            auto winningResult = ogc::WinningRecordIndex::Create(
                winnersInput, indexes, resolver);
            Require(static_cast<bool>(winningResult), "winning index");
            winners = std::move(winningResult.value);
        }
    };

    ogc::LargeReferenceOccurrenceIndex Occurrences(const Fixture& fixture)
    {
        ogc::WorldspaceLargeReferenceDefinition definition;
        definition.rawWorldspaceFormId = 0x10u;
        definition.sourcePluginIndex = 0u;
        definition.sourceRecordIndex = 0u;
        ogc::WorldspaceLargeReferenceBlock block;
        block.gridCell = { -1, 0 };
        block.sourceSubrecordIndex = 3u;
        block.sourceRnamIndex = 4u;
        block.entries = {
            ogc::WorldspaceLargeReferenceEntry{ 0x20u, { -1, 0 }, 5u, false, false },
            ogc::WorldspaceLargeReferenceEntry{ 0x20u, { -1, 0 }, 6u, true, true },
        };
        definition.blocks.push_back(std::move(block));
        auto result = ogc::LargeReferenceOccurrenceIndex::Create(
            std::array{ definition }, fixture.resolver, fixture.winners);
        Require(static_cast<bool>(result), "occurrence index");
        return std::move(result.value);
    }

    ogc::PlacedReferenceInventory Placed(const Fixture& fixture)
    {
        ogc::PlacedReferenceInventory result;
        const auto id = fixture.winners.Lookup("synthetic.esm", 0x20u);
        Require(id.record.has_value(), "reference winner");
        result.entries.push_back(ogc::PlacedReferenceInventoryEntry{
            id.record->id,
            { "synthetic.esm", 0x20u },
            0u,
            1u,
            ogc::PlacedReferenceInventoryStatus::malformedPayload,
            std::nullopt,
            std::nullopt,
            std::nullopt,
            std::nullopt,
            std::nullopt,
            std::nullopt,
            std::nullopt,
            "synthetic malformed payload",
        });
        return result;
    }

    template <class T>
    void Append(std::vector<std::byte>& bytes, T value)
    {
        static_assert(std::is_integral_v<T>);
        for (std::size_t index = 0u; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (static_cast<std::uint64_t>(value) >> (index * 8u)) & 0xFFu));
        }
    }

    void AppendFloat(std::vector<std::byte>& bytes, float value)
    {
        Append(bytes, std::bit_cast<std::uint32_t>(value));
    }

    void Subrecord(
        std::vector<std::byte>& payload,
        std::uint32_t type,
        std::span<const std::byte> data)
    {
        Append(payload, type);
        Append(payload, static_cast<std::uint16_t>(data.size()));
        payload.insert(payload.end(), data.begin(), data.end());
    }
}

int main()
{
    Fixture fixture;
    const auto pluginViews = std::array<std::span<const std::byte>, 1>{
        std::span<const std::byte>{} };
    const auto placed = Placed(fixture);
    const auto physical = ogc::PhysicalReferenceIndex::Create(
        pluginViews,
        fixture.indexes,
        fixture.resolver,
        fixture.winners,
        placed);
    Require(static_cast<bool>(physical), "physical index");
    const auto occurrences = Occurrences(fixture);
    const auto audit = ogc::BuildLargeReferenceAuditIndex(
        occurrences, placed, physical.value, fixture.winners);
    Require(static_cast<bool>(audit), "audit build");
    Require(
        audit.audit.Rows().size() == 2u &&
            audit.audit.Rows()[0].occurrenceIndex == 0u &&
            audit.audit.Rows()[1].occurrenceIndex == 1u,
        "audit preserves source occurrence order");
    Require(
        audit.audit.Groups().size() == 1u &&
            audit.audit.Groups()[0].occurrenceCount == 2u &&
            audit.audit.Groups()[0].sameDefinitionDuplicate &&
            !audit.audit.Groups()[0].crossDefinitionDuplicate,
        "audit groups canonical resolved pair without selecting a winner");
    Require(
        audit.audit.Rows()[0].status ==
                ogc::LargeReferenceAuditRowStatus::authoringMismatch &&
            (audit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditRuntimeMembershipUnknown) != 0u &&
            (audit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditNativeMergeUnknown) != 0u,
        "mismatch retains unconditional runtime and merge unknown facts");
    Require(
        audit.audit.Counters().sameDefinitionDuplicates == 1u &&
            audit.audit.Counters().placedEntriesUnavailable == 2u &&
            audit.audit.Counters().physicalMissing == 2u,
        "audit counters expose independent missing and duplicate facts");

    ogc::WorldspaceLargeReferenceDefinition bothMissingDefinition;
    bothMissingDefinition.rawWorldspaceFormId = 0x99u;
    bothMissingDefinition.sourcePluginIndex = 0u;
    bothMissingDefinition.sourceRecordIndex = 0u;
    ogc::WorldspaceLargeReferenceBlock bothMissingBlock;
    bothMissingBlock.entries.push_back(
        ogc::WorldspaceLargeReferenceEntry{ 0x98u, { 0, 0 }, 0u, false, false });
    bothMissingDefinition.blocks.push_back(std::move(bothMissingBlock));
    const auto bothMissingOccurrences =
        ogc::LargeReferenceOccurrenceIndex::Create(
            std::array{ bothMissingDefinition },
            fixture.resolver,
            fixture.winners);
    Require(static_cast<bool>(bothMissingOccurrences), "both missing occurrences");
    const auto bothMissingAudit = ogc::BuildLargeReferenceAuditIndex(
        bothMissingOccurrences.value,
        placed,
        physical.value,
        fixture.winners);
    Require(
        bothMissingAudit && bothMissingAudit.audit.Rows().size() == 1u &&
            (bothMissingAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditWorldspaceNotLive) != 0u &&
            (bothMissingAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditReferenceNotLive) != 0u &&
            bothMissingAudit.audit.Counters().worldspaceNotLiveRows == 1u &&
            bothMissingAudit.audit.Counters().referenceNotLiveRows == 1u,
        "worldspace and reference non-live facts are retained independently");

    auto occurrenceLimit = ogc::LargeReferenceAuditLimits{};
    occurrenceLimit.maximumOccurrences = 1u;
    const auto limited = ogc::BuildLargeReferenceAuditIndex(
        occurrences, placed, physical.value, fixture.winners, occurrenceLimit);
    Require(
        !limited && limited.status == ogc::LargeReferenceAuditStatus::resourceLimit,
        "caller occurrence limit narrows transactionally");
    auto groupLimit = ogc::LargeReferenceAuditLimits{};
    groupLimit.maximumGroups = 0u;
    const auto groupLimited = ogc::BuildLargeReferenceAuditIndex(
        occurrences, placed, physical.value, fixture.winners, groupLimit);
    Require(
        !groupLimited && groupLimited.status ==
            ogc::LargeReferenceAuditStatus::resourceLimit,
        "caller group limit narrows transactionally");
    auto cellLimit = ogc::LargeReferenceAuditLimits{};
    cellLimit.maximumCells = 0u;
    const auto cellLimited = ogc::BuildLargeReferenceAuditIndex(
        occurrences, placed, physical.value, fixture.winners, cellLimit);
    Require(
        cellLimited && cellLimited.status ==
            ogc::LargeReferenceAuditStatus::ready,
        "empty physical-cell view fits a zero cell cap");
    auto retainedLimit = ogc::LargeReferenceAuditLimits{};
    retainedLimit.maximumRetainedBytes =
        audit.audit.Storage().estimatedOwnedBytes - 1u;
    const auto retainedLimited = ogc::BuildLargeReferenceAuditIndex(
        occurrences, placed, physical.value, fixture.winners, retainedLimit);
    Require(
        !retainedLimited && retainedLimited.status ==
            ogc::LargeReferenceAuditStatus::resourceLimit,
        "caller retained-byte limit narrows transactionally");
    auto workLimit = ogc::LargeReferenceAuditLimits{};
    workLimit.maximumWorkItems = 1u;
    const auto workLimited = ogc::BuildLargeReferenceAuditIndex(
        occurrences, placed, physical.value, fixture.winners, workLimit);
    Require(
        !workLimited && workLimited.status ==
            ogc::LargeReferenceAuditStatus::resourceLimit,
        "caller work-item limit narrows before temporary indexing");
    auto workBytesLimit = ogc::LargeReferenceAuditLimits{};
    workBytesLimit.maximumWorkBytes = 1u;
    const auto workBytesLimited = ogc::BuildLargeReferenceAuditIndex(
        occurrences, placed, physical.value, fixture.winners, workBytesLimit);
    Require(
        !workBytesLimited && workBytesLimited.status ==
            ogc::LargeReferenceAuditStatus::resourceLimit,
        "caller work-byte limit narrows before temporary indexing");

    Fixture emptyFixture;
    const std::array<ogc::ResolvedRecord, 0> noWinners{};
    const std::array<ogc::PluginIndex, 1> emptyIndexes{};
    const auto emptyWinning = ogc::WinningRecordIndex::Create(
        noWinners, emptyIndexes, emptyFixture.resolver);
    Require(static_cast<bool>(emptyWinning), "empty winning index");
    const std::array<ogc::WorldspaceLargeReferenceDefinition, 0> noDefinitions{};
    const auto emptyOccurrences = ogc::LargeReferenceOccurrenceIndex::Create(
        noDefinitions, emptyFixture.resolver, emptyWinning.value);
    Require(static_cast<bool>(emptyOccurrences), "empty occurrence index");
    ogc::PlacedReferenceInventory emptyPlaced;
    const auto emptyPhysical = ogc::PhysicalReferenceIndex::Create(
        pluginViews,
        emptyIndexes,
        emptyFixture.resolver,
        emptyWinning.value,
        emptyPlaced);
    Require(static_cast<bool>(emptyPhysical), "empty physical index");
    const auto emptyAudit = ogc::BuildLargeReferenceAuditIndex(
        emptyOccurrences.value,
        emptyPlaced,
        emptyPhysical.value,
        emptyWinning.value);
    Require(
        static_cast<bool>(emptyAudit) && emptyAudit.audit.Rows().empty() &&
            emptyAudit.audit.Groups().empty() &&
            emptyAudit.audit.Cells().empty(),
        "empty inputs produce empty audit");

    // A valid direct group-9 exterior row is a local authoring match, but the
    // physical index's native RNAM merge unknown remains visible and the row
    // still carries both unconditional nonclaim bits.
    std::vector<std::byte> uniquePlugin;
    ogc::PluginIndex uniqueIndex;
    const auto addUniqueRecord =
        [&uniquePlugin, &uniqueIndex](
            std::uint32_t type,
            std::uint32_t formId,
            std::uint32_t worldspace,
            std::uint32_t cell,
            std::uint32_t group,
            const std::vector<std::byte>& payload) {
            const auto offset = uniquePlugin.size();
            uniquePlugin.insert(
                uniquePlugin.end(), payload.begin(), payload.end());
            uniqueIndex.records.push_back(ogc::PluginRecord{
                type,
                formId,
                0u,
                offset,
                static_cast<std::uint32_t>(payload.size()),
                worldspace,
                cell,
                group,
            });
        };
    std::vector<std::byte> cellPayload;
    const auto dataType = Type("DATA");
    const auto xclcType = Type("XCLC");
    const auto nameType = Type("NAME");
    const auto placementType = Type("DATA");
    std::vector<std::byte> cellData;
    Append(cellData, static_cast<std::uint16_t>(0u));
    Subrecord(cellPayload, dataType, cellData);
    std::vector<std::byte> coordinates;
    Append(coordinates, static_cast<std::int32_t>(0));
    Append(coordinates, static_cast<std::int32_t>(0));
    Subrecord(cellPayload, xclcType, coordinates);
    std::vector<std::byte> refrPayload;
    std::vector<std::byte> baseData;
    Append(baseData, static_cast<std::uint32_t>(0x30u));
    Subrecord(refrPayload, nameType, baseData);
    std::vector<std::byte> transformData;
    for (std::size_t index = 0u; index < 6u; ++index)
        AppendFloat(transformData, 0.0F);
    Subrecord(refrPayload, placementType, transformData);
    addUniqueRecord(Type("WRLD"), 0x10u, 0u, 0u, 0u, {});
    addUniqueRecord(Type("CELL"), 0x20u, 0x10u, 0u, 0u, cellPayload);
    addUniqueRecord(Type("STAT"), 0x30u, 0u, 0u, 0u, {});
    addUniqueRecord(Type("REFR"), 0x40u, 0x10u, 0x20u, 9u, refrPayload);
    addUniqueRecord(Type("WRLD"), 0x11u, 0u, 0u, 0u, {});
    const std::array uniqueHeaders{
        ogc::PluginHeader{ "unique.esm", ogc::PluginStyle::full, {} } };
    const auto uniqueResolver = ogc::FormIdResolver::Create(uniqueHeaders);
    Require(static_cast<bool>(uniqueResolver), "unique resolver");
    const std::array uniqueIndexes{ uniqueIndex };
    const std::array uniqueWinners{
        ogc::ResolvedRecord{ { "unique.esm", 0x10u }, 0u, 0u, false },
        ogc::ResolvedRecord{ { "unique.esm", 0x20u }, 0u, 1u, false },
        ogc::ResolvedRecord{ { "unique.esm", 0x30u }, 0u, 2u, false },
        ogc::ResolvedRecord{ { "unique.esm", 0x40u }, 0u, 3u, false },
        ogc::ResolvedRecord{ { "unique.esm", 0x11u }, 0u, 4u, false },
    };
    const auto uniqueWinning = ogc::WinningRecordIndex::Create(
        uniqueWinners, uniqueIndexes, uniqueResolver.value);
    Require(static_cast<bool>(uniqueWinning), "unique winners");
    const auto uniqueViews = std::array<std::span<const std::byte>, 1>{
        std::span<const std::byte>(uniquePlugin) };
    const auto uniquePlaced = ogc::BuildWinningPlacedReferenceInventory(
        uniqueViews,
        uniqueIndexes,
        uniqueResolver.value,
        uniqueWinning.value);
    Require(static_cast<bool>(uniquePlaced), "unique placed inventory");
    const auto uniqueGraph = ogc::EnableStateAuthoringGraph::Create(
        uniquePlaced.value, uniqueWinning.value);
    Require(static_cast<bool>(uniqueGraph), "unique enable graph");
    const auto uniquePhysical = ogc::PhysicalReferenceIndex::Create(
        uniqueViews,
        uniqueIndexes,
        uniqueResolver.value,
        uniqueWinning.value,
        uniquePlaced.value,
        &uniqueGraph.value);
    Require(static_cast<bool>(uniquePhysical), "unique physical index");
    ogc::WorldspaceLargeReferenceDefinition uniqueDefinition;
    uniqueDefinition.rawWorldspaceFormId = 0x10u;
    uniqueDefinition.sourcePluginIndex = 0u;
    uniqueDefinition.sourceRecordIndex = 0u;
    ogc::WorldspaceLargeReferenceBlock uniqueBlock;
    uniqueBlock.gridCell = { 0, 0 };
    uniqueBlock.entries.push_back(
        ogc::WorldspaceLargeReferenceEntry{ 0x40u, { 0, 0 }, 0u, false, false });
    uniqueDefinition.blocks.push_back(std::move(uniqueBlock));
    const auto uniqueOccurrences = ogc::LargeReferenceOccurrenceIndex::Create(
        std::array{ uniqueDefinition },
        uniqueResolver.value,
        uniqueWinning.value);
    Require(static_cast<bool>(uniqueOccurrences), "unique occurrences");
    const auto uniqueAudit = ogc::BuildLargeReferenceAuditIndex(
        uniqueOccurrences.value,
        uniquePlaced.value,
        uniquePhysical.value,
        uniqueWinning.value);
    Require(static_cast<bool>(uniqueAudit), "unique audit");
    Require(
        uniqueAudit.audit.Rows()[0].occurrenceWorldspaceMatchesDirect &&
            uniqueAudit.audit.Rows()[0].occurrenceWorldspaceMatchesPhysical,
        "unique row compares RNAM worldspace to both direct and physical identities");
    auto mismatchedDefinition = uniqueDefinition;
    mismatchedDefinition.rawWorldspaceFormId = 0x11u;
    const auto mismatchedOccurrences = ogc::LargeReferenceOccurrenceIndex::Create(
        std::array{ mismatchedDefinition },
        uniqueResolver.value,
        uniqueWinning.value);
    Require(static_cast<bool>(mismatchedOccurrences), "mismatched occurrences");
    const auto mismatchedAudit = ogc::BuildLargeReferenceAuditIndex(
        mismatchedOccurrences.value,
        uniquePlaced.value,
        uniquePhysical.value,
        uniqueWinning.value);
    Require(
        mismatchedAudit && mismatchedAudit.audit.Rows().size() == 1u &&
            mismatchedAudit.audit.Rows()[0].status ==
                ogc::LargeReferenceAuditRowStatus::authoringMismatch &&
            mismatchedAudit.audit.Rows()[0].directWorldspaceMatchesPhysical &&
            !mismatchedAudit.audit.Rows()[0].occurrenceWorldspaceMatchesDirect &&
            !mismatchedAudit.audit.Rows()[0].occurrenceWorldspaceMatchesPhysical &&
            (mismatchedAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditOccurrenceDirectWorldspaceMismatch) != 0u &&
            (mismatchedAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditOccurrencePhysicalWorldspaceMismatch) != 0u &&
            (mismatchedAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditRuntimeMembershipUnknown) != 0u &&
            (mismatchedAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditNativeMergeUnknown) != 0u,
        "RNAM worldspace mismatch blocks unique label without native inference");
    const std::array<std::pair<float, std::int32_t>, 5> floorCases{
        std::pair{ -4096.5F, -2 },
        std::pair{ -4096.0F, -1 },
        std::pair{ 0.0F, 0 },
        std::pair{ 4095.999F, 0 },
        std::pair{ 4096.0F, 1 },
    };
    for (const auto [position, expectedCell] : floorCases) {
        auto movedPlaced = uniquePlaced.value;
        movedPlaced.entries[0].record->transform->position[0] = position;
        const auto floorAudit = ogc::BuildLargeReferenceAuditIndex(
            uniqueOccurrences.value,
            movedPlaced,
            uniquePhysical.value,
            uniqueWinning.value);
        Require(
            static_cast<bool>(floorAudit) &&
                floorAudit.audit.Rows()[0].positionStatus ==
                    ogc::LargeReferenceAuditPositionStatus::valid &&
                floorAudit.audit.Rows()[0].positionCell &&
                (*floorAudit.audit.Rows()[0].positionCell)[0] == expectedCell,
            "position-derived cell uses mathematical floor at boundaries");
    }
    const auto auditWithPlaced =
        [&uniqueOccurrences, &uniquePhysical, &uniqueWinning, &uniquePlaced](
            const ogc::PlacedReferenceRecord& record) {
            auto changedPlaced = uniquePlaced.value;
            changedPlaced.entries[0].record = record;
            return ogc::BuildLargeReferenceAuditIndex(
                uniqueOccurrences.value,
                changedPlaced,
                uniquePhysical.value,
                uniqueWinning.value);
        };
    auto groupEight = *uniquePlaced.value.entries[0].record;
    groupEight.cellChildGroupType = ogc::kCellPersistentChildrenGroup;
    const auto groupEightAudit = auditWithPlaced(groupEight);
    Require(
        groupEightAudit && (groupEightAudit.audit.Rows()[0].flags &
            ogc::kLargeReferenceAuditPersistentGroupUnknown) != 0u,
        "group 8 remains attachment unknown");
    auto groupTen = groupEight;
    groupTen.cellChildGroupType = ogc::kCellVisibleDistantChildrenGroup;
    const auto groupTenAudit = auditWithPlaced(groupTen);
    Require(
        groupTenAudit && (groupTenAudit.audit.Rows()[0].flags &
            ogc::kLargeReferenceAuditVisibleDistantGroupUnknown) != 0u,
        "group 10 remains attachment unknown");
    auto unknownGroup = groupEight;
    unknownGroup.cellChildGroupType = 77u;
    const auto unknownGroupAudit = auditWithPlaced(unknownGroup);
    Require(
        unknownGroupAudit && (unknownGroupAudit.audit.Rows()[0].flags &
            ogc::kLargeReferenceAuditUnknownGroup) != 0u,
        "unknown group provenance remains explicit");
    auto actor = groupEight;
    actor.cellChildGroupType = ogc::kCellTemporaryChildrenGroup;
    actor.kind = ogc::PlacedReferenceKind::npc;
    const auto actorAudit = auditWithPlaced(actor);
    Require(
        actorAudit && (actorAudit.audit.Rows()[0].flags &
            ogc::kLargeReferenceAuditActorCollisionUnsupported) != 0u,
        "ACHR actor collision input remains unsupported");
    auto state = actor;
    state.kind = ogc::PlacedReferenceKind::object;
    state.cellChildGroupType = ogc::kCellTemporaryChildrenGroup;
    state.persistent = true;
    state.initiallyDisabled = true;
    state.enableParent = ogc::PlacedReferenceEnableParent{};
    const auto stateAudit = auditWithPlaced(state);
    Require(
        stateAudit && (stateAudit.audit.Rows()[0].flags &
            ogc::kLargeReferenceAuditPersistentFlag) != 0u &&
            (stateAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditInitiallyDisabled) != 0u &&
            (stateAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditEnableParent) != 0u,
        "persistent/XESP/initial-disable facts remain independent");
    Require(
        uniqueAudit.audit.Rows().size() == 1u &&
            uniqueAudit.audit.Rows()[0].status ==
                ogc::LargeReferenceAuditRowStatus::uniqueAuthoringMatch &&
            ogc::HasPhysicalReferenceBlocker(
                uniqueAudit.audit.Rows()[0].effectivePhysicalBlockers,
                ogc::PhysicalReferenceBlocker::largeReferenceMergeUnknown) &&
            uniqueAudit.audit.Counters().physicalFound == 1u &&
            (uniqueAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditRuntimeMembershipUnknown) != 0u &&
            (uniqueAudit.audit.Rows()[0].flags &
                ogc::kLargeReferenceAuditNativeMergeUnknown) != 0u,
        "unique authoring match retains native/runtime unknown nonclaims");
    Require(
        uniqueAudit.audit.Storage().estimatedOwnedBytes ==
                uniqueAudit.audit.Storage().rowStorageBytes +
                uniqueAudit.audit.Storage().groupStorageBytes +
                uniqueAudit.audit.Storage().cellStorageBytes +
                uniqueAudit.audit.Storage().snapshotBytes &&
            uniqueAudit.audit.Storage().workStorageBytes > 0u &&
            uniqueAudit.audit.Storage().workStorageBytes <=
                ogc::kMaximumLargeReferenceAuditWorkBytes,
        "audit reports actual retained and peak scratch storage categories");
    const auto privateJson = ogc::SerializeLargeReferenceAuditJsonl(
        uniqueAudit.audit);
    Require(
        privateJson &&
            privateJson.json ==
                ogc::SerializeLargeReferenceAuditJsonl(uniqueAudit.audit).json &&
            privateJson.json.find("{\"schema\":1") == 0u &&
            privateJson.json.back() == '\n' &&
            privateJson.json.find("\n", privateJson.json.find('\n') + 1u) ==
                std::string::npos,
        "private audit JSONL is deterministic and one-line valid-shaped output");
    auto narrowJsonLimits = ogc::LargeReferenceAuditJsonLimits{};
    narrowJsonLimits.maximumBytes = privateJson.json.size() - 1u;
    const auto narrowJson = ogc::SerializeLargeReferenceAuditJsonl(
        uniqueAudit.audit, narrowJsonLimits);
    Require(
        !narrowJson &&
            narrowJson.status == ogc::LargeReferenceAuditJsonStatus::resourceLimit &&
            narrowJson.json.empty() &&
            !narrowJson.error.empty(),
        "bounded JSON serialization fails transactionally before partial output");
    for (const auto character : privateJson.json) {
        Require(
            static_cast<unsigned char>(character) >= 0x20u ||
                character == '\n',
            "private audit JSONL contains no raw controls");
    }
    std::cout << "LargeReferenceAuditTests: all tests passed\n";
}
