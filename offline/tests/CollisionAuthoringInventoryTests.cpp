#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <utility>
#include <vector>

// The catalog is intentionally immutable at its public boundary. This
// private test view lets this executable construct malformed accounting cases
// without adding a production mutation API.
#define private public
#include "ogc/NifCollisionAssetCatalog.h"
#undef private
#include "ogc/CollisionAuthoringInventory.h"
#include "ogc/NifCollisionOwnerAttachment.h"
#include "ogc/NifCollisionReferencePlacement.h"
#include "ogc/NifCollisionReferencePlacementJson.h"
#include "ogc/NifCollisionCellScene.h"
#include "ogc/EnableStateGraph.h"
#include "ogc/GrassSettings.h"
#include "ogc/LandscapeRecords.h"

// Reuse the production private-reference serializer for an executable
// positive-path assertion. The CLI entry point is renamed only for this test
// translation unit; no test-only serializer is substituted.
#define main OGCAssetSelectTestMain
#include "../tools/NifCollisionAssetSelect.cpp"
#undef main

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

    template <class T>
    void Append(std::vector<std::byte>& bytes, T value)
    {
        for (std::size_t index = 0u; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (static_cast<std::uint64_t>(value) >> (index * 8u)) & 0xFFu));
        }
    }

    void AppendFloat(std::vector<std::byte>& bytes, float value)
    {
        Append(bytes, std::bit_cast<std::uint32_t>(value));
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view value)
    {
        for (const auto character : value)
            bytes.push_back(static_cast<std::byte>(character));
    }

    void AppendSizedText(
        std::vector<std::byte>& bytes,
        std::string_view value)
    {
        Append(bytes, static_cast<std::uint32_t>(value.size()));
        AppendText(bytes, value);
    }

    std::vector<std::byte> Node(
        std::uint32_t collision,
        std::vector<std::uint32_t> children = {})
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        for (std::uint32_t value = 0u; value < 3u; ++value)
            AppendFloat(bytes, static_cast<float>(value));
        constexpr std::array rotation{
            1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F };
        for (const auto value : rotation) AppendFloat(bytes, value);
        AppendFloat(bytes, 1.0F);
        Append(bytes, collision);
        Append(bytes, static_cast<std::uint32_t>(children.size()));
        for (const auto child : children) Append(bytes, child);
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    std::vector<std::byte> CollisionObject(std::uint32_t body = 3u)
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint16_t{ 1u });
        Append(bytes, body);
        return bytes;
    }

    std::vector<std::byte> Rigid(
        std::uint32_t shape = 4u,
        bool constrained = false,
        std::uint8_t collisionLayer = 7u)
    {
        std::vector<std::byte> bytes(250u, std::byte{ 0 });
        for (std::size_t index = 0u; index < sizeof(shape); ++index) {
            bytes[index] = static_cast<std::byte>(
                (shape >> (index * 8u)) & 0xFFu);
        }
        bytes[sizeof(shape)] = static_cast<std::byte>(collisionLayer);
        if (constrained) {
            bytes[244u] = std::byte{ 1u };
            bytes.insert(bytes.end() - 2, 4u, std::byte{ 0 });
        }
        return bytes;
    }

    std::vector<std::byte> Mopp(std::uint32_t shape = 5u)
    {
        std::vector<std::byte> bytes;
        Append(bytes, shape);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        AppendFloat(bytes, 1.0F);
        Append(bytes, std::uint32_t{ 0u });
        for (std::uint32_t index = 0u; index < 4u; ++index)
            AppendFloat(bytes, 0.0F);
        Append(bytes, std::uint8_t{ 2u });
        return bytes;
    }

    std::vector<std::byte> Shape(std::uint32_t data = 6u)
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        AppendFloat(bytes, 0.1F);
        Append(bytes, std::uint32_t{ 0xFFFFFFFFu });
        for (std::uint32_t index = 0u; index < 4u; ++index)
            AppendFloat(bytes, 1.0F);
        AppendFloat(bytes, 0.1F);
        for (std::uint32_t index = 0u; index < 4u; ++index)
            AppendFloat(bytes, 1.0F);
        Append(bytes, data);
        return bytes;
    }

    std::vector<std::byte> PrimitiveShape(std::string_view type)
    {
        std::vector<std::byte> bytes;
        if (type == "bhkBoxShape") {
            Append(bytes, std::uint32_t{ 0x11223344u });
            AppendFloat(bytes, 1.25F);
            Append(bytes, std::uint64_t{ 0x8877665544332211ull });
            AppendFloat(bytes, 2.0F);
            AppendFloat(bytes, 3.0F);
            AppendFloat(bytes, 4.0F);
            AppendFloat(bytes, 5.0F);
        } else if (type == "bhkSphereShape") {
            Append(bytes, std::uint32_t{ 0x22334455u });
            AppendFloat(bytes, 2.25F);
        } else if (type == "bhkCapsuleShape") {
            Append(bytes, std::uint32_t{ 0x33445566u });
            AppendFloat(bytes, 3.25F);
            Append(bytes, std::uint64_t{ 0x0102030405060708ull });
            AppendFloat(bytes, 4.0F);
            AppendFloat(bytes, 5.0F);
            AppendFloat(bytes, 6.0F);
            AppendFloat(bytes, 0.75F);
            AppendFloat(bytes, 7.0F);
            AppendFloat(bytes, 8.0F);
            AppendFloat(bytes, 9.0F);
            AppendFloat(bytes, 1.25F);
        } else {
            Append(bytes, std::uint32_t{ 0x55667788u });
            AppendFloat(bytes, 2.5F);
            for (std::uint32_t value = 1u; value <= 6u; ++value)
                Append(bytes, value);
            Append(bytes, std::uint32_t{ 2u });
            for (std::uint32_t value = 0u; value < 8u; ++value)
                AppendFloat(bytes, static_cast<float>(value));
            Append(bytes, std::uint32_t{ 1u });
            for (std::uint32_t value = 8u; value < 12u; ++value)
                AppendFloat(bytes, static_cast<float>(value));
        }
        return bytes;
    }

    enum class DataKind
    {
        empty,
        triangle,
        unsupportedTransform,
        unsupportedReference,
        malformed,
        invalidIndex,
        degenerate,
    };

    std::vector<std::byte> Data(DataKind kind = DataKind::empty)
    {
        std::vector<std::byte> bytes;
        for (std::uint32_t index = 0u; index < 4u; ++index)
            Append(bytes, index);
        AppendFloat(bytes, 0.0F);
        for (std::uint32_t index = 0u; index < 8u; ++index)
            AppendFloat(bytes, 0.0F);
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        for (std::uint32_t index = 0u; index < 4u; ++index)
            Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{
            kind == DataKind::unsupportedTransform ? 1u : 0u }); // transforms
        if (kind == DataKind::unsupportedTransform) {
            for (std::size_t index = 0u; index < 8u; ++index)
                AppendFloat(bytes, 0.0F);
        }
        if (kind == DataKind::triangle || kind == DataKind::invalidIndex ||
            kind == DataKind::degenerate) {
            Append(bytes, std::uint32_t{ 3u }); // big vertices
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 1.0F);
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 1.0F);
            AppendFloat(bytes, 0.0F);
            AppendFloat(bytes, 0.0F);
            Append(bytes, std::uint32_t{ 1u }); // big triangles
            Append(bytes, std::uint16_t{ 0u });
            Append(bytes, std::uint16_t{ 1u });
            Append(bytes, static_cast<std::uint16_t>(
                kind == DataKind::invalidIndex ? 3u :
                    kind == DataKind::degenerate ? 0u : 2u));
            Append(bytes, std::uint32_t{ 0u });
            Append(bytes, std::uint16_t{ 0u });
        } else {
            Append(bytes, std::uint32_t{ 0u }); // big vertices
            Append(bytes, std::uint32_t{ 0u }); // big triangles
        }
        if (kind == DataKind::unsupportedTransform ||
            kind == DataKind::unsupportedReference ||
            kind == DataKind::malformed) {
            Append(bytes, std::uint32_t{ 1u }); // chunks
            for (std::uint32_t index = 0u; index < 4u; ++index)
                AppendFloat(bytes, 0.0F);
            Append(bytes, std::uint32_t{ 0u });
            Append(bytes, static_cast<std::uint16_t>(
                kind == DataKind::unsupportedReference ? 0u :
                    ogc::kNifCompressedMeshNoReference));
            Append(bytes, static_cast<std::uint16_t>(
                kind == DataKind::unsupportedTransform ? 0u :
                    ogc::kNifCompressedMeshNoTransform));
            Append(bytes, static_cast<std::uint32_t>(
                kind == DataKind::malformed ? 4u : 3u));
            Append(bytes, std::uint16_t{ 0u });
            Append(bytes, std::uint16_t{ 0u });
            Append(bytes, std::uint16_t{ 0u });
            if (kind == DataKind::malformed) Append(bytes, std::uint16_t{ 0u });
            Append(bytes, std::uint32_t{ 3u });
            Append(bytes, std::uint16_t{ 0u });
            Append(bytes, std::uint16_t{ 1u });
            Append(bytes, std::uint16_t{ 2u });
            Append(bytes, std::uint32_t{ 0u }); // strips
            Append(bytes, std::uint32_t{ 0u }); // welding information
        } else {
            Append(bytes, std::uint32_t{ 0u }); // chunks
        }
        Append(bytes, std::uint32_t{ 0u }); // convex pieces
        return bytes;
    }

    std::vector<std::byte> Nif(
        bool attachment,
        DataKind dataKind = DataKind::empty,
        bool secondOwner = false,
        bool wrongChain = false,
        bool primitiveShape = false,
        std::string_view primitiveType = "bhkBoxShape",
        bool constrained = false,
        std::uint8_t collisionLayer = 7u)
    {
        std::vector<std::string_view> types{
            "NiNode", "bhkCollisionObject", "bhkRigidBody",
            "bhkMoppBvTreeShape", "bhkCompressedMeshShape",
            "bhkCompressedMeshShapeData" };
        if (primitiveShape) types.push_back(primitiveType);
        std::vector<std::vector<std::byte>> blocks{
            Node(ogc::kNifNoReference, secondOwner ?
                std::vector<std::uint32_t>{ 1u, 7u } :
                std::vector<std::uint32_t>{ 1u }),
            Node(attachment ? (wrongChain ? 3u : 2u) :
                ogc::kNifNoReference),
            CollisionObject(),
            Rigid(primitiveShape ? 5u : 4u, constrained, collisionLayer),
            Mopp(),
            primitiveShape ? PrimitiveShape(primitiveType) : Shape(),
            Data(dataKind) };
        std::vector<std::uint16_t> typeIndices{
            0u, 0u, 1u, 2u, 3u,
            static_cast<std::uint16_t>(primitiveShape ? 6u : 4u), 5u };
        if (secondOwner) {
            blocks.push_back(Node(attachment ? 8u : ogc::kNifNoReference));
            blocks.push_back(CollisionObject(9u));
            blocks.push_back(Rigid(10u));
            blocks.push_back(Mopp(11u));
            blocks.push_back(Shape(12u));
            blocks.push_back(Data(dataKind));
            typeIndices.insert(typeIndices.end(), { 0u, 1u, 2u, 3u, 4u, 5u });
        }
        std::vector<std::byte> bytes;
        AppendText(bytes, "Gamebryo File Format, Version 20.2.0.7\n");
        Append(bytes, std::uint32_t{ 0x14020007u });
        Append(bytes, std::uint8_t{ 1u });
        Append(bytes, std::uint32_t{ 12u });
        Append(bytes, static_cast<std::uint32_t>(blocks.size()));
        Append(bytes, std::uint32_t{ 100u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, static_cast<std::uint16_t>(types.size()));
        for (const auto type : types) AppendSizedText(bytes, type);
        for (const auto type : typeIndices) Append(bytes, type);
        for (const auto& block : blocks)
            Append(bytes, static_cast<std::uint32_t>(block.size()));
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        for (const auto& block : blocks)
            bytes.insert(bytes.end(), block.begin(), block.end());
        Append(bytes, std::uint32_t{ 1u });
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    std::vector<std::byte> ExteriorCell()
    {
        std::vector<std::byte> bytes;
        Append(bytes, Type("DATA"));
        Append(bytes, std::uint16_t{ 2u });
        Append(bytes, std::uint16_t{ 0u });
        Append(bytes, Type("XCLC"));
        Append(bytes, std::uint16_t{ 8u });
        Append(bytes, std::int32_t{ 1 });
        Append(bytes, std::int32_t{ 2 });
        return bytes;
    }

    std::vector<std::byte> InteriorCell()
    {
        std::vector<std::byte> bytes;
        Append(bytes, Type("DATA"));
        Append(bytes, std::uint16_t{ 2u });
        Append(bytes, std::uint16_t{ ogc::kCellIsInterior });
        return bytes;
    }

    class Source final : public ogc::AssetSource
    {
    public:
        std::map<std::string, std::vector<std::byte>> entries;

        [[nodiscard]] ogc::AssetReadResult Read(
            std::string_view path) const override
        {
            const auto found = entries.find(std::string(path));
            if (found == entries.end()) {
                return { ogc::AssetReadStatus::notFound, std::string(path),
                    {}, {}, {} };
            }
            return { ogc::AssetReadStatus::found, std::string(path),
                found->second,
                { ogc::AssetSourceKind::inMemory, "synthetic", "synthetic" },
                {} };
        }
    };

    struct Fixture
    {
        std::vector<std::byte> plugin;
        ogc::PluginIndex index;
        ogc::FormIdResolver resolver;
        ogc::WinningRecordIndex winners;

        void Add(
            std::uint32_t type,
            std::uint32_t formId,
            std::uint32_t worldspace = 0u,
            std::uint32_t cell = 0u,
            std::uint32_t group = 0u,
            std::vector<std::byte> payload = {})
        {
            const auto offset = plugin.size();
            plugin.insert(plugin.end(), payload.begin(), payload.end());
            index.records.push_back({
                type, formId, 0u, static_cast<std::uint32_t>(offset),
                static_cast<std::uint32_t>(payload.size()),
                worldspace, cell, group });
        }

        void Finalize()
        {
            const std::array headers{ ogc::PluginHeader{
                "synthetic.esm", ogc::PluginStyle::full, {} } };
            auto resolverResult = ogc::FormIdResolver::Create(headers);
            Require(static_cast<bool>(resolverResult), "fixture resolver");
            resolver = std::move(resolverResult.value);
            std::vector<ogc::ResolvedRecord> resolved;
            for (std::size_t indexValue = 0u;
                 indexValue < index.records.size(); ++indexValue) {
                resolved.push_back({
                    { "synthetic.esm", index.records[indexValue].formId },
                    0u,
                    indexValue,
                    false });
            }
            std::array indexes{ index };
            auto winningResult = ogc::WinningRecordIndex::Create(
                resolved, indexes, resolver);
            Require(static_cast<bool>(winningResult), "fixture winning index");
            winners = std::move(winningResult.value);
        }

        ogc::WinningRecordId Id(std::uint32_t localId) const
        {
            const auto found = winners.Lookup("synthetic.esm", localId);
            Require(found.record.has_value(), "fixture ID");
            return found.record->id;
        }
    };

    ogc::PlacedReferenceInventoryEntry Reference(
        const Fixture& fixture,
        std::uint32_t id,
        std::uint32_t base,
        std::uint32_t cell,
        std::uint32_t group,
        bool npc = false,
        bool parent = false)
    {
        ogc::PlacedReferenceRecord record{};
        record.kind = npc ? ogc::PlacedReferenceKind::npc :
            ogc::PlacedReferenceKind::object;
        record.formId = id;
        record.worldspaceFormId = 0u;
        record.cellFormId = cell;
        record.cellChildGroupType = group;
        record.baseFormId = base;
        record.transform = ogc::PlacedReferenceTransform{};
        record.declaredScale = 1.0F;
        if (parent) record.enableParent = ogc::PlacedReferenceEnableParent{};
        ogc::PlacedReferenceInventoryEntry entry{};
        entry.id = fixture.Id(id);
        entry.key = { "synthetic.esm", id };
        entry.pluginIndex = 0u;
        entry.recordIndex = fixture.winners.EntryAt(entry.id)->recordIndex;
        entry.record = record;
        entry.base = ogc::FormKey{ "synthetic.esm", base };
        entry.baseType = Type(npc ? "NPC_" : "STAT");
        entry.cell = ogc::FormKey{ "synthetic.esm", cell };
        if (parent) entry.enableParent = ogc::FormKey{ "synthetic.esm", id };
        return entry;
    }

    void TestPrimitiveAuthoringPropagation()
    {
        Fixture fixture;
        fixture.Add(Type("WRLD"), 0x3Cu);
        fixture.Add(Type("CELL"), 0x100u, 0u, 0u, 0u, InteriorCell());
        fixture.Add(Type("STAT"), 0x400u);
        fixture.Add(Type("STAT"), 0x401u);
        fixture.Add(Type("STAT"), 0x402u);
        fixture.Add(Type("STAT"), 0x403u);
        fixture.Add(Type("REFR"), 0x500u, 0u, 0x100u, 9u);
        fixture.Add(Type("REFR"), 0x501u, 0u, 0x100u, 9u);
        fixture.Add(Type("REFR"), 0x502u, 0u, 0x100u, 9u);
        fixture.Add(Type("REFR"), 0x503u, 0u, 0x100u, 9u);
        fixture.Finalize();

        ogc::PlacedReferenceInventory references;
        references.entries.push_back(
            Reference(fixture, 0x500u, 0x400u, 0x100u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x501u, 0x401u, 0x100u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x502u, 0x402u, 0x100u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x503u, 0x403u, 0x100u, 9u));
        const auto graph = ogc::EnableStateAuthoringGraph::Create(
            references, fixture.winners);
        Require(static_cast<bool>(graph), "primitive authoring enable graph");
        const auto physical = ogc::PhysicalReferenceIndex::Create(
            std::array<std::span<const std::byte>, 1>{
                std::span<const std::byte>(fixture.plugin) },
            std::array<ogc::PluginIndex, 1>{ fixture.index },
            fixture.resolver,
            fixture.winners,
            references,
            &graph.value);
        Require(static_cast<bool>(physical), "primitive authoring physical index");

        constexpr std::array primitiveTypes{
            std::string_view("bhkBoxShape"),
            std::string_view("bhkSphereShape"),
            std::string_view("bhkCapsuleShape"),
            std::string_view("bhkConvexVerticesShape") };
        auto source = std::make_shared<Source>();
        source->entries.emplace(
            "meshes/primitive-box.nif",
            Nif(true, DataKind::empty, false, false, true, primitiveTypes[0]));
        source->entries.emplace(
            "meshes/primitive-sphere.nif",
            Nif(true, DataKind::empty, false, false, true, primitiveTypes[1]));
        source->entries.emplace(
            "meshes/primitive-capsule.nif",
            Nif(true, DataKind::empty, false, false, true, primitiveTypes[2]));
        source->entries.emplace(
            "meshes/primitive-convex.nif",
            Nif(true, DataKind::empty, false, false, true, primitiveTypes[3]));
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const std::array requests{
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x400u), "primitive-box.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x401u), "primitive-sphere.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x402u), "primitive-capsule.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x403u), "primitive-convex.nif" } };
        const auto catalog = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(static_cast<bool>(catalog), "primitive authoring catalog");
        Require(
            catalog.catalog.Counters().primitiveShapeOwners == 4u &&
                catalog.catalog.Counters().primitiveSerializedReadyOwners == 4u &&
                catalog.catalog.Counters().primitiveBoxOwners == 1u &&
                catalog.catalog.Counters().primitiveSphereOwners == 1u &&
                catalog.catalog.Counters().primitiveCapsuleOwners == 1u &&
                catalog.catalog.Counters().primitiveConvexVerticesOwners == 1u,
            "primitive catalog counters retain all four typed leaves");

        const auto inventory = ogc::BuildCollisionAuthoringInventory(
            physical.value, catalog.catalog);
        Require(static_cast<bool>(inventory), "primitive authoring inventory");
        const auto& counters = inventory.inventory.Counters();
        Require(
            counters.assetsPrimitiveSerializedReady == 4u &&
                counters.assetsPrimitiveBox == 1u &&
                counters.assetsPrimitiveSphere == 1u &&
                counters.assetsPrimitiveCapsule == 1u &&
                counters.assetsPrimitiveConvexVertices == 1u &&
                counters.referencesPrimitiveSerializedReady == 4u &&
                counters.referencesPrimitiveBox == 1u &&
                counters.referencesPrimitiveSphere == 1u &&
                counters.referencesPrimitiveCapsule == 1u &&
                counters.referencesPrimitiveConvexVertices == 1u,
            "primitive status and kind counters propagate through the join");
        for (std::size_t index = 0u; index < primitiveTypes.size(); ++index) {
            const auto& asset = inventory.inventory.Assets()[index];
            Require(
                asset.primitiveSerializedStatus ==
                        ogc::CollisionAuthoringPrimitiveStatus::serializedReady &&
                    asset.owners.size() == 1u &&
                    asset.owners[0].primitiveChainStatus ==
                        ogc::NifCollisionChainStatus::serializedReady &&
                    asset.owners[0].primitiveSerializedStatus ==
                        ogc::CollisionAuthoringPrimitiveStatus::serializedReady &&
                    asset.owners[0].hasPrimitiveChain &&
                    asset.owners[0].primitiveKind.has_value() &&
                    asset.primitiveSemanticBlockers !=
                        ogc::NifPrimitiveSemanticBlocker::none &&
                    asset.owners[0].primitiveSemanticBlockers ==
                        asset.primitiveSemanticBlockers,
                "primitive owner metadata is bounded and preserves blockers");
            const auto expectedKind = index == 0u ?
                ogc::NifPrimitiveShapeKind::box : index == 1u ?
                ogc::NifPrimitiveShapeKind::sphere : index == 2u ?
                ogc::NifPrimitiveShapeKind::capsule :
                ogc::NifPrimitiveShapeKind::convexVertices;
            Require(
                *asset.owners[0].primitiveKind == expectedKind &&
                    *asset.soleOwnerPrimitiveKind == expectedKind,
                "primitive kind identity propagates without payload duplication");
        }
        const auto rows = inventory.inventory.ReferencesForCell(0u);
        Require(rows.size() == 4u, "primitive authoring rows retained");
        for (const auto& row : rows) {
            Require(
                row.primitiveSerializedStatus ==
                    ogc::CollisionAuthoringPrimitiveStatus::serializedReady,
                "reference receives bound primitive serialized status");
        }

        auto constrainedSource = std::make_shared<Source>();
        constrainedSource->entries.emplace(
            "meshes/primitive-constrained.nif",
            Nif(
                true,
                DataKind::empty,
                false,
                false,
                true,
                primitiveTypes[0],
                true));
        const std::array<ogc::AssetSourcePtr, 1> constrainedSources{
            constrainedSource };
        const std::array constrainedRequests{
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x400u), "primitive-constrained.nif" } };
        const auto constrainedCatalog = ogc::BuildNifCollisionAssetCatalog(
            constrainedRequests, constrainedSources);
        Require(
            static_cast<bool>(constrainedCatalog),
            "constrained primitive catalog fixture builds");
        Require(
            constrainedCatalog.catalog.Counters().primitiveShapeOwners == 1u &&
                constrainedCatalog.catalog.Counters().primitiveSerializedReadyOwners ==
                    0u &&
                constrainedCatalog.catalog.Counters().primitiveBoxOwners == 1u,
            "constrained primitive remains typed but not serialized-ready");
        const auto constrainedInventory = ogc::BuildCollisionAuthoringInventory(
            physical.value, constrainedCatalog.catalog);
        Require(
            static_cast<bool>(constrainedInventory),
            "constrained primitive authoring inventory builds");
        const auto& constrainedAsset = constrainedInventory.inventory.Assets()[0];
        const auto& constrainedOwner = constrainedAsset.owners[0];
        Require(
            constrainedAsset.primitiveSerializedStatus ==
                    ogc::CollisionAuthoringPrimitiveStatus::ownerNotReady &&
                constrainedAsset.soleOwnerPrimitiveKind ==
                    ogc::NifPrimitiveShapeKind::box &&
                constrainedOwner.primitiveChainStatus ==
                    ogc::NifCollisionChainStatus::unsupportedConstraints &&
                constrainedOwner.primitiveSerializedStatus ==
                    ogc::CollisionAuthoringPrimitiveStatus::ownerNotReady &&
                constrainedOwner.hasPrimitiveChain &&
                constrainedOwner.primitiveKind == ogc::NifPrimitiveShapeKind::box &&
                constrainedOwner.primitiveSemanticBlockers !=
                    ogc::NifPrimitiveSemanticBlocker::none &&
                constrainedOwner.primitiveError ==
                    "rigid-body constraint conversion is unsupported" &&
                constrainedAsset.primitiveSemanticBlockers ==
                    constrainedOwner.primitiveSemanticBlockers,
            "constrained primitive preserves raw status, blockers, kind, and error");
        Require(
            constrainedInventory.inventory.Counters().assetsPrimitiveOwnerNotReady ==
                    1u &&
                constrainedInventory.inventory.Counters().assetsPrimitiveBox == 1u &&
                constrainedInventory.inventory.Counters().referencesPrimitiveOwnerNotReady ==
                    1u &&
                constrainedInventory.inventory.Counters().referencesPrimitiveBox == 1u,
            "constrained primitive counters separate typed and ready coverage");
        const auto constrainedRows =
            constrainedInventory.inventory.ReferencesForCell(0u);
        Require(
            constrainedRows.size() == 4u &&
                constrainedRows[0].assetIndex.has_value() &&
                constrainedRows[0].primitiveSerializedStatus ==
                    ogc::CollisionAuthoringPrimitiveStatus::ownerNotReady,
            "constrained primitive status propagates to its bound reference");
        const auto manifestPath =
            std::filesystem::temp_directory_path() /
            "ogc-collision-authoring-primitive-manifest.jsonl";
        std::filesystem::remove(manifestPath);
        WritePrivateReferenceManifest(
            manifestPath, constrainedInventory.inventory);
        std::ifstream manifestInput(manifestPath);
        const std::string manifest(
            std::istreambuf_iterator<char>(manifestInput), {});
        std::filesystem::remove(manifestPath);
        Require(
            manifest.find(
                "\"primitive_chain_status\":\"unsupported-constraints\"") !=
                    std::string::npos &&
                manifest.find(
                    "\"primitive_serialized_status\":\"owner-not-ready\"") !=
                    std::string::npos &&
                manifest.find("\"primitive_kind\":\"box\"") !=
                    std::string::npos &&
                manifest.find(
                    "\"primitive_error\":\"rigid-body constraint conversion is unsupported\"") !=
                    std::string::npos,
            "production private manifest emits raw and aggregate primitive status");

        std::size_t expectedPrimitiveErrorBytes{};
        for (const auto& asset : inventory.inventory.Assets()) {
            for (const auto& owner : asset.owners)
                expectedPrimitiveErrorBytes += owner.primitiveError.capacity();
        }
        Require(
            inventory.inventory.Storage().stringBytes >=
                expectedPrimitiveErrorBytes,
            "primitive errors are included in retained string accounting");

        const auto repeated = ogc::BuildCollisionAuthoringInventory(
            physical.value, catalog.catalog);
        Require(
            repeated &&
                repeated.inventory.Counters().assetsPrimitiveBox ==
                    counters.assetsPrimitiveBox &&
                repeated.inventory.Counters().referencesPrimitiveConvexVertices ==
                    counters.referencesPrimitiveConvexVertices &&
                repeated.inventory.Storage().estimatedOwnedBytes ==
                    inventory.inventory.Storage().estimatedOwnedBytes,
            "primitive authoring propagation is deterministic");

        auto wrongCounterCatalog = catalog.catalog;
        ++wrongCounterCatalog.counters_.primitiveBoxOwners;
        const auto wrongCounter = ogc::BuildCollisionAuthoringInventory(
            physical.value, wrongCounterCatalog);
        Require(
            !wrongCounter &&
                wrongCounter.status ==
                    ogc::CollisionAuthoringInventoryStatus::invalidInput &&
                wrongCounter.inventory.Assets().empty(),
            "primitive counter inconsistency fails before producing output");

        auto wrongStatusCatalog = catalog.catalog;
        wrongStatusCatalog.assets_[0].collisionOwners[0].primitiveStatus =
            ogc::NifCollisionChainStatus::wrongBlockType;
        const auto wrongStatus = ogc::BuildCollisionAuthoringInventory(
            physical.value, wrongStatusCatalog);
        Require(
            !wrongStatus &&
                wrongStatus.status ==
                    ogc::CollisionAuthoringInventoryStatus::invalidInput &&
                wrongStatus.inventory.Assets().empty(),
            "primitive chain/status inconsistency fails transactionally");

        auto wrongKindCatalog = catalog.catalog;
        wrongKindCatalog.assets_[0].collisionOwners[0].primitiveChain->shape =
            ogc::NifSphereShapeRecord{};
        const auto wrongKind = ogc::BuildCollisionAuthoringInventory(
            physical.value, wrongKindCatalog);
        Require(
            !wrongKind &&
                wrongKind.status ==
                    ogc::CollisionAuthoringInventoryStatus::invalidInput &&
                wrongKind.inventory.Assets().empty(),
            "primitive typed-kind counter inconsistency fails closed");

        auto missingChainCatalog = catalog.catalog;
        missingChainCatalog.assets_[0].collisionOwners[0].primitiveChain.reset();
        const auto missingChain = ogc::BuildCollisionAuthoringInventory(
            physical.value, missingChainCatalog);
        Require(
            !missingChain &&
                missingChain.status ==
                    ogc::CollisionAuthoringInventoryStatus::invalidInput &&
                missingChain.inventory.Assets().empty(),
            "serialized-ready primitive without a chain fails closed");

        auto constraintsWithoutChainCatalog = catalog.catalog;
        constraintsWithoutChainCatalog.assets_[0].collisionOwners[0].primitiveChain.reset();
        constraintsWithoutChainCatalog.assets_[0].collisionOwners[0].primitiveStatus =
            ogc::NifCollisionChainStatus::unsupportedConstraints;
        const auto constraintsWithoutChain = ogc::BuildCollisionAuthoringInventory(
            physical.value, constraintsWithoutChainCatalog);
        Require(
            !constraintsWithoutChain &&
                constraintsWithoutChain.status ==
                    ogc::CollisionAuthoringInventoryStatus::invalidInput &&
                constraintsWithoutChain.inventory.Assets().empty(),
            "constraint status without a primitive chain fails closed");

        auto namedMaterialsCatalog = catalog.catalog;
        namedMaterialsCatalog.assets_[0].collisionOwners[0].primitiveChain.reset();
        namedMaterialsCatalog.assets_[0].collisionOwners[0].primitiveStatus =
            ogc::NifCollisionChainStatus::unsupportedNamedMaterials;
        const auto namedMaterials = ogc::BuildCollisionAuthoringInventory(
            physical.value, namedMaterialsCatalog);
        Require(
            !namedMaterials &&
                namedMaterials.status ==
                    ogc::CollisionAuthoringInventoryStatus::invalidInput &&
                namedMaterials.inventory.Assets().empty(),
            "CMSD-only named-material status is rejected for primitive output");

        auto convexPiecesCatalog = catalog.catalog;
        convexPiecesCatalog.assets_[0].collisionOwners[0].primitiveChain.reset();
        convexPiecesCatalog.assets_[0].collisionOwners[0].primitiveStatus =
            ogc::NifCollisionChainStatus::unsupportedConvexPieces;
        const auto convexPieces = ogc::BuildCollisionAuthoringInventory(
            physical.value, convexPiecesCatalog);
        Require(
            !convexPieces &&
                convexPieces.status ==
                    ogc::CollisionAuthoringInventoryStatus::invalidInput &&
                convexPieces.inventory.Assets().empty(),
            "CMSD-only convex-piece status is rejected for primitive output");
    }

    void TestDemandFilteredGeometry()
    {
        Fixture fixture;
        fixture.Add(Type("WRLD"), 0x3Cu);
        for (std::uint32_t cell = 0x100u; cell <= 0x10Au; ++cell)
            fixture.Add(Type("CELL"), cell, 0u, 0u, 0u, InteriorCell());
        fixture.Add(Type("STAT"), 0x400u);
        fixture.Add(Type("NPC_"), 0x401u);
        fixture.Add(Type("STAT"), 0x402u);
        fixture.Add(Type("STAT"), 0x403u);
        fixture.Add(Type("STAT"), 0x404u);
        fixture.Add(Type("STAT"), 0x405u);
        fixture.Add(Type("STAT"), 0x406u);
        fixture.Add(Type("STAT"), 0x407u);
        fixture.Add(Type("STAT"), 0x408u);
        fixture.Add(Type("STAT"), 0x409u);
        fixture.Add(Type("STAT"), 0x40Au);
        fixture.Add(Type("STAT"), 0x40Bu);
        fixture.Add(Type("REFR"), 0x500u, 0u, 0x100u, 9u);
        fixture.Add(Type("ACHR"), 0x501u, 0u, 0x100u, 9u);
        fixture.Add(Type("REFR"), 0x502u, 0u, 0x101u, 8u);
        fixture.Add(Type("REFR"), 0x503u, 0u, 0x102u, 10u);
        fixture.Add(Type("REFR"), 0x504u, 0u, 0x103u, 7u);
        fixture.Add(Type("REFR"), 0x505u, 0u, 0x104u, 8u);
        fixture.Add(Type("REFR"), 0x506u, 0u, 0x104u, 9u);
        fixture.Add(Type("REFR"), 0x507u, 0u, 0x106u, 9u);
        fixture.Add(Type("REFR"), 0x508u, 0u, 0x107u, 9u);
        fixture.Add(Type("REFR"), 0x509u, 0u, 0x108u, 9u);
        fixture.Add(Type("REFR"), 0x50Au, 0u, 0x109u, 9u);
        fixture.Add(Type("REFR"), 0x50Bu, 0u, 0x10Au, 9u);
        fixture.Finalize();

        ogc::PlacedReferenceInventory references;
        references.entries.push_back(
            Reference(fixture, 0x500u, 0x400u, 0x100u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x501u, 0x401u, 0x100u, 9u, true));
        references.entries.push_back(
            Reference(fixture, 0x502u, 0x400u, 0x101u, 8u));
        references.entries.push_back(
            Reference(fixture, 0x503u, 0x402u, 0x102u, 10u));
        references.entries.push_back(
            Reference(fixture, 0x504u, 0x403u, 0x103u, 7u));
        references.entries.push_back(
            Reference(fixture, 0x505u, 0x404u, 0x104u, 8u));
        references.entries.push_back(
            Reference(fixture, 0x506u, 0x405u, 0x104u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x507u, 0x407u, 0x106u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x508u, 0x408u, 0x107u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x509u, 0x409u, 0x108u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x50Au, 0x40Au, 0x109u, 9u));
        references.entries.push_back(
            Reference(fixture, 0x50Bu, 0x40Bu, 0x10Au, 9u));
        const auto graph = ogc::EnableStateAuthoringGraph::Create(
            references, fixture.winners);
        Require(static_cast<bool>(graph), "demand-filter enable graph");
        const auto physical = ogc::PhysicalReferenceIndex::Create(
            std::array<std::span<const std::byte>, 1>{
                std::span<const std::byte>(fixture.plugin) },
            std::array<ogc::PluginIndex, 1>{ fixture.index },
            fixture.resolver,
            fixture.winners,
            references,
            &graph.value);
        Require(static_cast<bool>(physical), "demand-filter physical index");

        auto source = std::make_shared<Source>();
        for (std::uint32_t base = 0x400u; base <= 0x406u; ++base) {
            source->entries.emplace(
                "meshes/demand-" + std::to_string(base) + ".nif",
                Nif(true, DataKind::triangle));
        }
        source->entries.emplace(
            "meshes/zero-structural.nif", Nif(false));
        source->entries.emplace(
            "meshes/multiple-structural.nif",
            Nif(true, DataKind::triangle, true));
        source->entries.emplace(
            "meshes/owner-not-ready-structural.nif",
            Nif(true, DataKind::empty, false, true));
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const std::array requests{
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x400u), "demand-1024.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x401u), "demand-1025.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x402u), "demand-1026.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x403u), "demand-1027.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x404u), "demand-1028.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x405u), "demand-1029.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x406u), "demand-1030.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x408u), "catalog-unavailable-structural.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x409u), "zero-structural.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x40Au), "multiple-structural.nif" },
            ogc::NifCollisionAssetRequest{
                fixture.Id(0x40Bu), "owner-not-ready-structural.nif" } };
        // The source keys above use decimal local IDs so that every request
        // remains distinct while still sharing the same valid synthetic NIF
        // bytes.
        const auto catalog = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(static_cast<bool>(catalog), "demand-filter catalog");
        const auto inventory = ogc::BuildCollisionAuthoringInventory(
            physical.value, catalog.catalog);
        Require(static_cast<bool>(inventory), "demand-filter inventory");
        const auto& counters = inventory.inventory.Counters();
        std::size_t rawDemandedAssets = 0u;
        for (const auto& asset : inventory.inventory.Assets()) {
            if (asset.localGeometryDemanded) ++rawDemandedAssets;
        }
        Require(
            counters.assets == 11u &&
                counters.assetsGeometryDemanded == 5u &&
                counters.assetsGeometryDecodeAttempted == 1u &&
                counters.assetsGeometryDecodeSkippedNotDemanded == 6u &&
                rawDemandedAssets == counters.assetsGeometryDemanded &&
                counters.assetsGeometryDecodeAttempted ==
                    counters.assetsReady + counters.assetsGeometryFailed &&
                counters.assetsReady == 1u &&
                counters.triangles == 1u &&
                counters.inputElements == counters.requestedInputElements &&
                counters.inputBytes == counters.requestedInputBytes &&
                counters.inputElements != 0u,
            "only one eligible asset consumes CMSD work");
        const auto& demandedAsset = inventory.inventory.Assets()[0];
        Require(
            demandedAsset.localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::ready &&
                demandedAsset.localGeometryDemanded &&
                demandedAsset.triangles.size() == 1u,
            "eligible direct-cell asset is materialized");
        for (std::size_t index = 1u; index < 7u; ++index) {
            const auto& asset = inventory.inventory.Assets()[index];
            Require(
                asset.localGeometryStatus ==
                        ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
                    !asset.localGeometryDemanded && asset.triangles.empty(),
                "ineligible or unreferenced valid assets are skipped");
        }
        Require(
            inventory.inventory.Assets()[7].localGeometryDemanded &&
                inventory.inventory.Assets()[7].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::catalogUnavailable &&
                inventory.inventory.Assets()[8].localGeometryDemanded &&
                inventory.inventory.Assets()[8].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::zeroCollisionOwners &&
                inventory.inventory.Assets()[9].localGeometryDemanded &&
                inventory.inventory.Assets()[9].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::multipleCollisionOwners &&
                inventory.inventory.Assets()[10].localGeometryDemanded &&
                inventory.inventory.Assets()[10].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::ownerNotReady,
            "raw demand survives structural asset failures without decode counts");
        const auto demandManifestPath =
            std::filesystem::temp_directory_path() /
            "ogc-collision-authoring-demand-manifest.jsonl";
        std::filesystem::remove(demandManifestPath);
        WritePrivateReferenceManifest(demandManifestPath, inventory.inventory);
        std::ifstream demandManifestInput(demandManifestPath);
        const std::string demandManifest(
            std::istreambuf_iterator<char>(demandManifestInput), {});
        std::filesystem::remove(demandManifestPath);
        Require(
            demandManifest.find("\"local_geometry_demanded\":true") !=
                    std::string::npos &&
            demandManifest.find("\"asset_local_geometry_demanded\":false") !=
                    std::string::npos &&
                demandManifest.find("\"asset_local_geometry_demanded\":true") !=
                    std::string::npos &&
                demandManifest.find("\"asset_local_geometry_status\":\"not-demanded\"") !=
                    std::string::npos,
            "production private manifest exposes local geometry demand state");

        const auto rows = inventory.inventory.ReferencesForCell(0u);
        Require(
            rows.size() == 2u &&
                rows[0].membership ==
                    ogc::CollisionAuthoringMembershipStatus::directCellCandidate &&
                rows[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::ready &&
                rows[0].localGeometryDemanded &&
                rows[1].membership ==
                    ogc::CollisionAuthoringMembershipStatus::unsupportedActorCollision &&
                rows[1].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
                !rows[1].localGeometryDemanded,
            "NPC membership never creates geometry demand");
        const auto persistentRows = inventory.inventory.ReferencesForCell(1u);
        const auto visibleRows = inventory.inventory.ReferencesForCell(2u);
        const auto unsupportedRows = inventory.inventory.ReferencesForCell(3u);
        const auto blockedRows = inventory.inventory.ReferencesForCell(4u);
        const auto missingRows = inventory.inventory.ReferencesForCell(6u);
        Require(
                persistentRows[0].membership ==
                    ogc::CollisionAuthoringMembershipStatus::persistentAttachmentUnknown &&
                persistentRows[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::ready &&
                !persistentRows[0].localGeometryDemanded &&
                visibleRows[0].membership ==
                    ogc::CollisionAuthoringMembershipStatus::visibleDistantAttachmentUnknown &&
                visibleRows[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
                unsupportedRows[0].membership ==
                    ogc::CollisionAuthoringMembershipStatus::unsupportedGroup &&
                unsupportedRows[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
                blockedRows[0].membership ==
                    ogc::CollisionAuthoringMembershipStatus::persistentAttachmentUnknown &&
                blockedRows[1].membership ==
                    ogc::CollisionAuthoringMembershipStatus::blockedCell &&
                blockedRows[1].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
                !blockedRows[1].localGeometryDemanded &&
                missingRows[0].assetIndex == std::nullopt &&
                missingRows[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::catalogUnavailable &&
                !missingRows[0].localGeometryDemanded,
            "membership blockers remain independent from demand filtering");
        Require(
            inventory.inventory.ReferencesForCell(7u)[0].localGeometryDemanded &&
                inventory.inventory.ReferencesForCell(7u)[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::catalogUnavailable &&
                inventory.inventory.ReferencesForCell(8u)[0].localGeometryDemanded &&
                inventory.inventory.ReferencesForCell(8u)[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::zeroCollisionOwners &&
                inventory.inventory.ReferencesForCell(9u)[0].localGeometryDemanded &&
                inventory.inventory.ReferencesForCell(9u)[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::multipleCollisionOwners &&
                inventory.inventory.ReferencesForCell(10u)[0].localGeometryDemanded &&
                inventory.inventory.ReferencesForCell(10u)[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::ownerNotReady,
            "bound direct candidates retain raw demand through structural failures");

        auto hugeCatalog = ogc::BuildNifCollisionAssetCatalog(
            std::array<ogc::NifCollisionAssetRequest, 1>{
                ogc::NifCollisionAssetRequest{
                    fixture.Id(0x406u), "demand-1030.nif" } },
            sources);
        Require(static_cast<bool>(hugeCatalog), "huge demand catalog");
        auto& hugeData = hugeCatalog.catalog.assets_[0]
                             .collisionOwners[0].chain->compressedMeshData;
        hugeData.chunks.emplace_back();
        hugeData.chunks[0].vertices.resize(
            ogc::kMaximumCollisionAuthoringInputElements + 1u);
        const auto skippedHuge = ogc::BuildCollisionAuthoringInventory(
            physical.value, hugeCatalog.catalog);
        Require(
            skippedHuge &&
                skippedHuge.inventory.Assets()[0].localGeometryStatus ==
                    ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
                skippedHuge.inventory.Counters().inputElements == 0u &&
                skippedHuge.inventory.Counters().triangles == 0u,
            "over-cap undemanded geometry is skipped without consuming budget");

        Fixture demandFixture;
        demandFixture.Add(Type("WRLD"), 0x3Cu);
        demandFixture.Add(
            Type("CELL"), 0x100u, 0u, 0u, 0u, InteriorCell());
        demandFixture.Add(Type("STAT"), 0x406u);
        demandFixture.Add(Type("REFR"), 0x500u, 0u, 0x100u, 9u);
        demandFixture.Finalize();
        ogc::PlacedReferenceInventory demandReferences;
        demandReferences.entries.push_back(
            Reference(demandFixture, 0x500u, 0x406u, 0x100u, 9u));
        const auto demandGraph = ogc::EnableStateAuthoringGraph::Create(
            demandReferences, demandFixture.winners);
        Require(static_cast<bool>(demandGraph), "huge demand enable graph");
        const auto demandPhysical = ogc::PhysicalReferenceIndex::Create(
            std::array<std::span<const std::byte>, 1>{
                std::span<const std::byte>(demandFixture.plugin) },
            std::array<ogc::PluginIndex, 1>{ demandFixture.index },
            demandFixture.resolver,
            demandFixture.winners,
            demandReferences,
            &demandGraph.value);
        Require(static_cast<bool>(demandPhysical), "huge demand physical index");
        auto demandHugeCatalog = ogc::BuildNifCollisionAssetCatalog(
            std::array<ogc::NifCollisionAssetRequest, 1>{
                ogc::NifCollisionAssetRequest{
                    demandFixture.Id(0x406u), "demand-1030.nif" } },
            sources);
        Require(static_cast<bool>(demandHugeCatalog), "demanded huge catalog");
        auto& demandHugeData = demandHugeCatalog.catalog.assets_[0]
                                   .collisionOwners[0].chain->compressedMeshData;
        demandHugeData.chunks.emplace_back();
        demandHugeData.chunks[0].vertices.resize(
            ogc::kMaximumCollisionAuthoringInputElements + 1u);
        const auto demandedHuge = ogc::BuildCollisionAuthoringInventory(
            demandPhysical.value, demandHugeCatalog.catalog);
        Require(
            !demandedHuge &&
                demandedHuge.status ==
                    ogc::CollisionAuthoringInventoryStatus::resourceLimit &&
                demandedHuge.inventory.Assets().empty(),
            "the same over-cap chain fails when directly demanded");

        const auto repeated = ogc::BuildCollisionAuthoringInventory(
            physical.value, catalog.catalog);
        Require(
            repeated &&
                repeated.inventory.Counters().assetsGeometryDemanded ==
                    counters.assetsGeometryDemanded &&
                repeated.inventory.Counters().assetsGeometryDecodeAttempted ==
                    counters.assetsGeometryDecodeAttempted &&
                repeated.inventory.Counters().assetsGeometryDecodeSkippedNotDemanded ==
                    counters.assetsGeometryDecodeSkippedNotDemanded &&
                repeated.inventory.Storage().estimatedOwnedBytes ==
                    inventory.inventory.Storage().estimatedOwnedBytes,
            "demand filtering is deterministic and retained storage is exact");
    }
}

int main()
{
    TestDemandFilteredGeometry();
    TestPrimitiveAuthoringPropagation();
    {
        std::array arguments{
            const_cast<char*>("offline_nif_collision_asset_select"),
            const_cast<char*>("--cell-scene-census"),
            const_cast<char*>("--asset-source"),
            const_cast<char*>("loose=assets"),
            const_cast<char*>("fixture.esm") };
        Arguments parsed;
        std::string error;
        Require(
            ParseArguments(
                static_cast<int>(arguments.size()),
                arguments.data(),
                parsed,
                error) &&
                parsed.cellSceneCensus && !parsed.catalogOnly &&
                HelpText().find("--cell-scene-census") != std::string::npos,
            "cell-scene census CLI mode is explicit and documented");
        parsed.catalogOnly = true;
        Require(
            !ValidateModeCompatibility(parsed, error),
            "cell-scene census cannot be silently skipped by catalog-only mode");
    }
    Fixture fixture;
    fixture.Add(Type("WRLD"), 0x3Cu);
    fixture.Add(Type("CELL"), 0x100u, 0u, 0u, 0u, InteriorCell());
    fixture.Add(Type("CELL"), 0x101u, 0u, 0u, 0u, InteriorCell());
    fixture.Add(Type("STAT"), 0x200u);
    fixture.Add(Type("STAT"), 0x201u);
    fixture.Add(Type("NPC_"), 0x202u);
    fixture.Add(Type("STAT"), 0x203u);
    fixture.Add(Type("STAT"), 0x204u);
    fixture.Add(Type("STAT"), 0x205u);
    fixture.Add(Type("STAT"), 0x206u);
    fixture.Add(Type("STAT"), 0x207u);
    fixture.Add(Type("STAT"), 0x208u);
    fixture.Add(Type("STAT"), 0x209u);
    fixture.Add(Type("STAT"), 0x20Au);
    fixture.Add(Type("STAT"), 0x20Bu);
    fixture.Add(Type("STAT"), 0x20Cu);
    fixture.Add(Type("STAT"), 0x20Eu);
    fixture.Add(Type("REFR"), 0x300u, 0u, 0x100u, 8u);
    fixture.Add(Type("REFR"), 0x301u, 0u, 0x100u, 9u);
    fixture.Add(Type("REFR"), 0x302u, 0u, 0x100u, 10u);
    fixture.Add(Type("REFR"), 0x303u, 0u, 0x100u, 7u);
    fixture.Add(Type("ACHR"), 0x304u, 0u, 0x100u, 9u);
    fixture.Add(Type("REFR"), 0x305u, 0u, 0x101u, 9u);
    fixture.Add(Type("REFR"), 0x306u, 0u, 0x101u, 9u);
    fixture.Add(Type("REFR"), 0x307u, 0u, 0x101u, 9u);
    fixture.Add(Type("REFR"), 0x308u, 0u, 0x101u, 9u);
    fixture.Finalize();

    ogc::PlacedReferenceInventory references;
    references.entries.push_back(Reference(fixture, 0x304u, 0x202u, 0x100u, 9u, true));
    references.entries.push_back(Reference(fixture, 0x303u, 0x200u, 0x100u, 7u));
    references.entries.push_back(Reference(fixture, 0x302u, 0x200u, 0x100u, 10u));
    references.entries.push_back(Reference(fixture, 0x301u, 0x201u, 0x100u, 9u, false, true));
    references.entries.push_back(Reference(fixture, 0x300u, 0x200u, 0x100u, 8u));
    references.entries.push_back(Reference(fixture, 0x305u, 0x20Eu, 0x101u, 9u));
    references.entries.push_back(Reference(fixture, 0x306u, 0x200u, 0x101u, 9u));
    references.entries.push_back(Reference(fixture, 0x307u, 0x20Au, 0x101u, 9u));
    references.entries.push_back(Reference(fixture, 0x308u, 0x20Bu, 0x101u, 9u));

    const auto pluginViews = std::array<std::span<const std::byte>, 1>{
        std::span<const std::byte>(fixture.plugin) };
    const auto graph = ogc::EnableStateAuthoringGraph::Create(
        references, fixture.winners);
    Require(static_cast<bool>(graph), "enable graph");
    const auto physical = ogc::PhysicalReferenceIndex::Create(
        pluginViews,
        std::array<ogc::PluginIndex, 1>{ fixture.index },
        fixture.resolver,
        fixture.winners,
        references,
        &graph.value);
    Require(static_cast<bool>(physical), "physical index");

    Require(
        physical.value.Counters().unsupportedChildGroupReferences == 1u,
        "physical index counts unknown direct groups");
    const auto physicalCell = physical.value.CellAt(0u);
    Require(
        physicalCell &&
            ogc::HasPhysicalReferenceBlocker(
                physicalCell->rawBlockers,
                ogc::PhysicalReferenceBlocker::unsupportedChildGroup),
        "physical index preserves unknown-group raw blocker");

    auto source = std::make_shared<Source>();
    source->entries.emplace(
        "meshes/ready.nif", Nif(true, DataKind::triangle));
    source->entries.emplace("meshes/zero.nif", Nif(false));
    source->entries.emplace("meshes/wrong-chain.nif", Nif(true, DataKind::empty, false, true));
    source->entries.emplace(
        "meshes/transform.nif", Nif(true, DataKind::unsupportedTransform));
    source->entries.emplace(
        "meshes/reference.nif", Nif(true, DataKind::unsupportedReference));
    source->entries.emplace(
        "meshes/malformed.nif", Nif(true, DataKind::malformed));
    source->entries.emplace(
        "meshes/invalid-index.nif", Nif(true, DataKind::invalidIndex));
    source->entries.emplace(
        "meshes/multiple-owners.nif",
        Nif(true, DataKind::triangle, true));
    source->entries.emplace(
        "meshes/degenerate.nif", Nif(true, DataKind::degenerate));
    source->entries.emplace(
        "meshes/triangle-a.nif", Nif(true, DataKind::triangle));
    source->entries.emplace(
        "meshes/triangle-b.nif", Nif(true, DataKind::triangle));
    source->entries.emplace(
        "meshes/empty-owner.nif", Nif(true, DataKind::empty));
    const std::array<ogc::AssetSourcePtr, 1> sources{ source };
    const std::array requests{
        ogc::NifCollisionAssetRequest{ fixture.Id(0x200u), "ready.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x201u), "zero.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x202u), "missing.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x204u), "wrong-chain.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x205u), "transform.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x206u), "reference.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x207u), "malformed.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x208u), "invalid-index.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x209u), "multiple-owners.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x20Cu), "degenerate.nif" },
    };
    const auto catalog = ogc::BuildNifCollisionAssetCatalog(requests, sources);
    Require(static_cast<bool>(catalog), "collision catalog");
    const auto inventory = ogc::BuildCollisionAuthoringInventory(
        physical.value, catalog.catalog);
    Require(static_cast<bool>(inventory), "collision authoring inventory");
    std::size_t expectedOwnerBytes = 0u;
    std::size_t expectedStringBytes = 0u;
    std::size_t expectedTriangleBytes = 0u;
    for (const auto& asset : inventory.inventory.Assets()) {
        expectedOwnerBytes +=
            asset.owners.capacity() * sizeof(ogc::CollisionAuthoringOwner);
        expectedStringBytes += asset.normalizedModelPath.capacity();
        expectedStringBytes += asset.catalogError.capacity();
        expectedStringBytes += asset.assetSha256.capacity();
        expectedStringBytes += asset.localGeometryError.capacity();
        expectedTriangleBytes +=
            asset.triangles.capacity() * sizeof(ogc::CollisionTriangle);
        for (const auto& owner : asset.owners) {
            expectedStringBytes += owner.error.capacity();
            expectedStringBytes += owner.primitiveError.capacity();
        }
    }
    const auto& storage = inventory.inventory.Storage();
    Require(
        storage.assetEntryBytes ==
                inventory.inventory.Assets().size() *
                    sizeof(ogc::CollisionAuthoringAsset) &&
            storage.cellEntryBytes ==
                inventory.inventory.Cells().size() *
                    sizeof(ogc::CollisionAuthoringCell) &&
            storage.referenceEntryBytes ==
                inventory.inventory.Counters().references *
                    sizeof(ogc::CollisionAuthoringReference) &&
            storage.ownerEntryBytes == expectedOwnerBytes &&
            storage.stringBytes == expectedStringBytes &&
            storage.triangleBytes == expectedTriangleBytes &&
            storage.estimatedOwnedBytes == storage.assetEntryBytes +
                storage.ownerEntryBytes + storage.cellEntryBytes +
                storage.referenceEntryBytes + storage.stringBytes +
                storage.triangleBytes,
        "storage categories equal retained vector/string capacities");
    Require(
        inventory.inventory.Assets().size() == requests.size() &&
            inventory.inventory.Assets()[0].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::ready &&
            inventory.inventory.Assets()[1].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::zeroCollisionOwners &&
            inventory.inventory.Assets()[2].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::catalogUnavailable &&
            inventory.inventory.Assets()[3].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::ownerNotReady &&
            inventory.inventory.Assets()[4].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
            inventory.inventory.Assets()[5].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
            inventory.inventory.Assets()[6].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
            inventory.inventory.Assets()[7].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::notDemanded &&
            inventory.inventory.Assets()[8].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::multipleCollisionOwners &&
            inventory.inventory.Assets()[9].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::notDemanded,
        "local asset statuses preserve all conservative failure classes");
    Require(
        inventory.inventory.Assets()[0].primitiveSerializedStatus ==
                ogc::CollisionAuthoringPrimitiveStatus::ownerNotReady &&
            inventory.inventory.Assets()[1].primitiveSerializedStatus ==
                ogc::CollisionAuthoringPrimitiveStatus::zeroCollisionOwners &&
            inventory.inventory.Assets()[2].primitiveSerializedStatus ==
                ogc::CollisionAuthoringPrimitiveStatus::catalogUnavailable &&
            inventory.inventory.Assets()[8].primitiveSerializedStatus ==
                ogc::CollisionAuthoringPrimitiveStatus::multipleCollisionOwners &&
            inventory.inventory.Assets()[0].owners[0].primitiveSerializedStatus ==
                ogc::CollisionAuthoringPrimitiveStatus::ownerNotReady,
        "MOPP-only, unavailable, zero-owner, and ambiguous primitive statuses stay explicit");
    Require(
        inventory.inventory.Assets()[0].triangles.size() == 1u &&
            inventory.inventory.Assets()[0].semanticBlockers !=
                ogc::NifCollisionSemanticBlocker::none &&
            inventory.inventory.Assets()[0].owners[0].semanticBlockers !=
                ogc::NifCollisionSemanticBlocker::none &&
            inventory.inventory.Assets()[4].decoderStatus ==
                ogc::NifCompressedMeshGeometryStatus::invalidInput &&
            inventory.inventory.Assets()[5].decoderStatus ==
                ogc::NifCompressedMeshGeometryStatus::invalidInput &&
            inventory.inventory.Assets()[6].decoderStatus ==
                ogc::NifCompressedMeshGeometryStatus::invalidInput &&
            inventory.inventory.Assets()[7].decoderStatus ==
                ogc::NifCompressedMeshGeometryStatus::invalidInput &&
            inventory.inventory.Assets()[8].owners.size() == 2u &&
            inventory.inventory.Assets()[9].decoderStatus ==
                ogc::NifCompressedMeshGeometryStatus::invalidInput &&
            !inventory.inventory.Assets()[3].owners[0].hasChain &&
            inventory.inventory.Assets()[3].owners[0].chainStatus ==
                ogc::NifCollisionChainStatus::wrongBlockType,
        "decoder status, triangle output, and owner multiplicity are retained");
    const auto rows = inventory.inventory.ReferencesForCell(0u);
    Require(rows.size() == 5u, "all direct rows including unknown groups are retained");
    const auto missingBindingRows = inventory.inventory.ReferencesForCell(1u);
    Require(
        missingBindingRows.size() == 4u &&
            missingBindingRows[0].assetIndex == std::nullopt &&
            missingBindingRows[0].primitiveSerializedStatus ==
                ogc::CollisionAuthoringPrimitiveStatus::catalogUnavailable,
        "missing primitive asset binding remains explicit on the reference");
    Require(
        rows[0].reference == fixture.Id(0x300u) &&
            rows[0].membership ==
                ogc::CollisionAuthoringMembershipStatus::persistentAttachmentUnknown &&
            rows[1].membership ==
                ogc::CollisionAuthoringMembershipStatus::blockedCell &&
            rows[2].membership ==
                ogc::CollisionAuthoringMembershipStatus::visibleDistantAttachmentUnknown &&
            rows[3].membership ==
                ogc::CollisionAuthoringMembershipStatus::unsupportedGroup &&
            rows[4].membership ==
                ogc::CollisionAuthoringMembershipStatus::unsupportedActorCollision &&
            inventory.inventory.ReferencesForCell(1u).size() == 4u &&
            inventory.inventory.ReferencesForCell(1u)[0].membership ==
                ogc::CollisionAuthoringMembershipStatus::directCellCandidate,
        "membership classification is conservative and deterministic");
    Require(
            inventory.inventory.Counters().referencesMissingAssetBinding == 3u &&
            inventory.inventory.Counters().referencesUnavailableAsset == 1u &&
            inventory.inventory.Counters().directCellCandidates == 4u &&
            inventory.inventory.Counters().unsupportedGroups == 1u &&
            inventory.inventory.Counters().assetsUnsupportedTransforms == 0u &&
            inventory.inventory.Counters().assetsUnsupportedReferences == 0u &&
            inventory.inventory.Counters().assetsMalformedGeometry == 0u &&
            inventory.inventory.Counters().assetsInvalidGeometryIndices == 0u &&
            inventory.inventory.Counters().assetsDegenerateGeometry == 0u &&
            inventory.inventory.Counters().assetsGeometryDemanded == 1u &&
            inventory.inventory.Counters().assetsGeometryDecodeAttempted == 1u &&
            inventory.inventory.Counters().assetsGeometryDecodeSkippedNotDemanded == 5u,
        "binding and membership diagnostics are explicit");
    Require(
        inventory.inventory.Counters().assetsPrimitiveOwnerNotReady == 7u,
        "primitive owner-not-ready count is explicit");
    Require(
        inventory.inventory.Counters().assetsPrimitiveZeroOwners == 1u,
        "primitive zero-owner count is explicit");
    Require(
        inventory.inventory.Counters().assetsPrimitiveCatalogUnavailable == 1u,
        "primitive catalog-unavailable count is explicit");
    Require(
        inventory.inventory.Counters().assetsPrimitiveMultipleOwners == 1u,
        "primitive multiple-owner count is explicit");
    Require(
            inventory.inventory.Counters().referencesPrimitiveOwnerNotReady == 4u,
        "primitive reference owner-not-ready count is explicit");
    Require(
        inventory.inventory.Counters().referencesPrimitiveCatalogUnavailable == 1u,
        "primitive reference catalog-unavailable count is explicit");
    Require(
            inventory.inventory.Counters().referencesPrimitiveMissingAssetBinding == 3u,
        "primitive reference missing-binding count is explicit");

    auto limits = ogc::CollisionAuthoringInventoryLimits{};
    limits.maximumReferences = 1u;
    const auto limited = ogc::BuildCollisionAuthoringInventory(
        physical.value, catalog.catalog, limits);
    Require(
        !limited && limited.status ==
            ogc::CollisionAuthoringInventoryStatus::resourceLimit,
        "caller reference cap fails closed without partial output");
    auto byteLimits = ogc::CollisionAuthoringInventoryLimits{};
    byteLimits.maximumRetainedBytes =
        inventory.inventory.Storage().estimatedOwnedBytes - 1u;
    const auto byteLimited = ogc::BuildCollisionAuthoringInventory(
        physical.value, catalog.catalog, byteLimits);
    Require(
        !byteLimited && byteLimited.status ==
            ogc::CollisionAuthoringInventoryStatus::resourceLimit,
        "caller aggregate retained-byte cap fails closed");
    auto cellLimits = ogc::CollisionAuthoringInventoryLimits{};
    cellLimits.maximumCells = 1u;
    const auto cellLimited = ogc::BuildCollisionAuthoringInventory(
        physical.value, catalog.catalog, cellLimits);
    Require(
        !cellLimited && cellLimited.status ==
            ogc::CollisionAuthoringInventoryStatus::resourceLimit,
        "caller cell cap fails closed");

    auto assetLimits = ogc::CollisionAuthoringInventoryLimits{};
    assetLimits.maximumAssets = 2u;
    const auto assetLimited = ogc::BuildCollisionAuthoringInventory(
        physical.value, catalog.catalog, assetLimits);
    Require(
        !assetLimited && assetLimited.status ==
            ogc::CollisionAuthoringInventoryStatus::resourceLimit,
        "caller asset cap fails closed");

    const std::array twoTriangleRequests{
        ogc::NifCollisionAssetRequest{ fixture.Id(0x20Au), "triangle-a.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x20Bu), "triangle-b.nif" },
    };
    const auto twoTriangleCatalog = BuildNifCollisionAssetCatalog(
        twoTriangleRequests, sources);
    Require(static_cast<bool>(twoTriangleCatalog), "two-ready-asset catalog");
    const auto twoReady = BuildCollisionAuthoringInventory(
        physical.value, twoTriangleCatalog.catalog);
    Require(static_cast<bool>(twoReady), "two-ready-asset inventory");
    Require(twoReady.inventory.Counters().triangles == 2u,
        "two-ready-asset inventory retains both triangles");
    const auto ownerAttachments =
        ogc::BuildNifCollisionOwnerAttachmentIndex(
            twoReady.inventory, twoTriangleCatalog.catalog);
    Require(
        ownerAttachments && ownerAttachments.index.Entries().size() == 2u &&
            ownerAttachments.index.Entries()[0].assetIndex == 0u &&
            ownerAttachments.index.Entries()[1].assetIndex == 1u &&
            ownerAttachments.index.Counters().evaluated == 2u &&
            ownerAttachments.index.Counters().normalizedOwnerSpaceReady == 2u &&
            ownerAttachments.index.Counters().triangles == 2u &&
            ownerAttachments.index.Counters().rowsWithSemanticBlockers == 2u &&
            (ownerAttachments.index.Counters().combinedSemanticBlockerMask &
                static_cast<std::uint32_t>(
                    ogc::NifCollisionSemanticBlocker::worldTransformCompositionUnknown)) != 0u &&
            ownerAttachments.index.Entries()[0].attachment.semanticBlockers !=
                ogc::NifCollisionSemanticBlocker::none,
        "owner attachment evaluates each distinct asset once in catalog order");
    Require(
        ownerAttachments.index.Entries()[0].attachment.pathStatus ==
                ogc::NifCollisionOwnerPathStatus::complete &&
            ownerAttachments.index.Entries()[1].attachment.pathStatus ==
                ogc::NifCollisionOwnerPathStatus::complete,
        "ready owner rows expose their complete retained path status");
    Require(
        ownerAttachments.index.Storage().estimatedOwnedBytes ==
            ownerAttachments.index.Storage().entryBytes +
                ownerAttachments.index.Storage().pathBytes +
                ownerAttachments.index.Storage().triangleBytes +
                ownerAttachments.index.Storage().stringBytes,
        "owner attachment storage includes vector and owned error capacities");
    const auto mixedOwnerAttachments =
        ogc::BuildNifCollisionOwnerAttachmentIndex(
            inventory.inventory, catalog.catalog);
    Require(
        mixedOwnerAttachments &&
            mixedOwnerAttachments.index.Entries().size() == requests.size() &&
            mixedOwnerAttachments.index.Entries()[0].attachment.status ==
                ogc::NifCollisionOwnerAttachmentStatus::normalizedOwnerSpaceReady &&
            mixedOwnerAttachments.index.Entries()[1].attachment.status ==
                ogc::NifCollisionOwnerAttachmentStatus::localGeometryUnavailable &&
            mixedOwnerAttachments.index.Entries()[1].attachment.geometryDigest.empty() &&
            mixedOwnerAttachments.index.Counters().localGeometryUnavailable > 0u &&
            mixedOwnerAttachments.index.Entries()[8].attachment.semanticBlockers ==
                inventory.inventory.Assets()[8].semanticBlockers,
        "non-ready local geometry remains explicit and does not receive a digest");

    auto placementInventoryLimits = ogc::CollisionAuthoringInventoryLimits{};
    placementInventoryLimits.retainPhysicalPlacementBits = true;
    const auto placementInventory = ogc::BuildCollisionAuthoringInventory(
        physical.value, catalog.catalog, placementInventoryLimits);
    Require(
        placementInventory &&
            placementInventory.inventory.Storage().placementBitsBytes != 0u &&
            placementInventory.inventory.PhysicalPlacementBitsForCell(0u).size() == 5u,
        "placement mode retains exact raw DATA/XSCL provenance");
    auto placementOwnerLimits = ogc::NifCollisionOwnerAttachmentLimits{};
    placementOwnerLimits.retainAssetContentProvenance = true;
    const auto placementOwners = ogc::BuildNifCollisionOwnerAttachmentIndex(
        placementInventory.inventory, catalog.catalog, placementOwnerLimits);
    Require(
        placementOwners &&
            placementOwners.index.Provenances().size() ==
                placementInventory.inventory.Assets().size() &&
            placementOwners.index.Storage().provenanceBytes ==
                placementOwners.index.Provenances().size() *
                    sizeof(ogc::NifCollisionOwnerAttachmentProvenance) &&
            placementOwners.index.Storage().estimatedOwnedBytes ==
                placementOwners.index.Storage().entryBytes +
                    placementOwners.index.Storage().provenanceBytes +
                    placementOwners.index.Storage().pathBytes +
                    placementOwners.index.Storage().triangleBytes +
                    placementOwners.index.Storage().stringBytes,
        "placement owner index accounts optional exact provenance capacity");
    const auto defaultPlacementOwners =
        ogc::BuildNifCollisionOwnerAttachmentIndex(
            placementInventory.inventory, catalog.catalog);
    Require(
        defaultPlacementOwners &&
            defaultPlacementOwners.index.Provenances().empty(),
        "owner content provenance remains opt-in for existing private mode");
    const auto missingPlacementProvenance =
        ogc::BuildNifCollisionReferencePlacementIndex(
            physical.value,
            placementInventory.inventory,
            defaultPlacementOwners.index);
    Require(
        !missingPlacementProvenance &&
            missingPlacementProvenance.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::invalidInput,
        "placement rejects owner indexes without exact content provenance");
    const auto placementIndex =
        ogc::BuildNifCollisionReferencePlacementIndex(
            physical.value,
            placementInventory.inventory,
            placementOwners.index);
    Require(
        placementIndex && placementIndex.index.Rows().size() == 9u &&
            placementIndex.index.Rows()[0].reference == fixture.Id(0x300u) &&
            placementIndex.index.Rows()[1].reference == fixture.Id(0x301u) &&
            placementIndex.index.Rows()[5].reference == fixture.Id(0x305u) &&
            placementIndex.index.Rows()[6].reference == fixture.Id(0x306u) &&
            placementIndex.index.Rows()[8].reference == fixture.Id(0x308u),
        "placement index preserves canonical CELL/reference order");
    const auto& placementRows = placementIndex.index.Rows();
    Require(
        placementRows[0].status ==
                ogc::NifCollisionReferencePlacementStatus::unsupportedMembership &&
            placementRows[1].status ==
                ogc::NifCollisionReferencePlacementStatus::physicalBlocked &&
            placementRows[2].status ==
                ogc::NifCollisionReferencePlacementStatus::unsupportedMembership &&
            placementRows[3].status ==
                ogc::NifCollisionReferencePlacementStatus::unsupportedMembership &&
            placementRows[4].status ==
                ogc::NifCollisionReferencePlacementStatus::unsupportedMembership &&
            placementRows[5].status ==
                ogc::NifCollisionReferencePlacementStatus::assetUnavailable &&
            placementRows[6].status ==
                ogc::NifCollisionReferencePlacementStatus::
                    normalizedReferenceSpaceReady &&
            placementRows[7].status ==
                ogc::NifCollisionReferencePlacementStatus::assetUnavailable &&
            placementRows[8].status ==
                ogc::NifCollisionReferencePlacementStatus::assetUnavailable &&
            placementRows[0].ownerSemanticBlockers !=
                ogc::NifCollisionSemanticBlocker::none &&
            placementRows[1].rawPhysicalBlockers !=
                ogc::PhysicalReferenceBlocker::none &&
            placementRows[1].effectivePhysicalBlockers !=
                ogc::PhysicalReferenceBlocker::none &&
            !placementRows[1].geometryDigest &&
            placementRows[1].bounds == std::nullopt,
        "placement index keeps unsupported classes, blockers, and null geometry");
    Require(
        placementIndex.index.Storage().stringBytes == 0u &&
            placementIndex.index.Storage().digestBytes == 0u &&
            placementIndex.index.Storage().estimatedOwnedBytes ==
                placementIndex.index.Storage().rowBytes,
        "placement summaries retain fixed diagnostics without per-row allocations");
    auto compactStringLimits =
        ogc::NifCollisionReferencePlacementIndexLimits{};
    compactStringLimits.maximumStrings = 1u;
    const auto compactStringPlacement =
        ogc::BuildNifCollisionReferencePlacementIndex(
            physical.value,
            placementInventory.inventory,
            placementOwners.index,
            compactStringLimits);
    Require(
        compactStringPlacement &&
            compactStringPlacement.index.Rows().size() == placementRows.size() &&
            compactStringPlacement.index.Storage().stringBytes == 0u,
        "one-byte string policy retains the complete compact summary");
    const auto placementJson =
        ogc::SerializeNifCollisionReferencePlacementJsonl(placementIndex.index);
    Require(
        placementJson && placementJson.jsonl.find(
            "\"geometry_sha256\":null") != std::string::npos &&
            placementJson.jsonl.find("\"raw_placement_bits\"") !=
                std::string::npos &&
            placementJson.jsonl.find(
                "\"native_refr_rotation_bits\":null") !=
                std::string::npos &&
            placementJson.jsonl.find(
                "\"rotation_contract\":\"native-refr-transform-f32-v1\"") !=
                std::string::npos &&
            placementJson.jsonl.find(
                "\"error\":\"reference membership is not a direct CELL candidate\"") !=
                std::string::npos,
        "placement JSONL serializes deterministic non-ready rows");
    const auto ownerDigestBefore =
        placementOwners.index.Entries()[0].attachment.geometryDigest;
    const auto ownerVertexBefore =
        placementOwners.index.Entries()[0].attachment.triangles[0].vertices[1];
    const auto ownerPlaced = ogc::PlaceNifCollisionReference(
        physical.value.CellAt(1u)->directReferences[0],
        placementOwners.index.Entries()[0].attachment);
    Require(
        ownerPlaced &&
            placementOwners.index.Entries()[0].attachment.geometryDigest ==
                ownerDigestBefore &&
            placementOwners.index.Entries()[0].attachment.triangles[0].vertices[1] ==
                ownerVertexBefore,
        "per-reference placement does not mutate shared owner geometry");

    auto shiftedReferences = references;
    shiftedReferences.entries[4].record->transform->position[0] = 1.0F;
    const auto shiftedGraph = ogc::EnableStateAuthoringGraph::Create(
        shiftedReferences, fixture.winners);
    Require(static_cast<bool>(shiftedGraph), "shifted transform enable graph");
    const auto shiftedPhysical = ogc::PhysicalReferenceIndex::Create(
        pluginViews,
        std::array<ogc::PluginIndex, 1>{ fixture.index },
        fixture.resolver,
        fixture.winners,
        shiftedReferences,
        &shiftedGraph.value);
    Require(static_cast<bool>(shiftedPhysical), "shifted transform physical index");
    const auto rawMismatch =
        ogc::BuildNifCollisionReferencePlacementIndex(
            shiftedPhysical.value,
            placementInventory.inventory,
            placementOwners.index);
    Require(
        !rawMismatch &&
            rawMismatch.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::invalidInput,
        "placement rejects exact raw DATA/XSCL transform mismatch");

    auto baseMismatchReferences = references;
    baseMismatchReferences.entries[4].record->baseFormId = 0x201u;
    baseMismatchReferences.entries[4].base =
        ogc::FormKey{ "synthetic.esm", 0x201u };
    baseMismatchReferences.entries[4].baseType = Type("STAT");
    const auto baseMismatchGraph = ogc::EnableStateAuthoringGraph::Create(
        baseMismatchReferences, fixture.winners);
    Require(static_cast<bool>(baseMismatchGraph), "base mismatch enable graph");
    const auto baseMismatchPhysical = ogc::PhysicalReferenceIndex::Create(
        pluginViews,
        std::array<ogc::PluginIndex, 1>{ fixture.index },
        fixture.resolver,
        fixture.winners,
        baseMismatchReferences,
        &baseMismatchGraph.value);
    Require(static_cast<bool>(baseMismatchPhysical), "base mismatch physical index");
    const auto baseMismatch =
        ogc::BuildNifCollisionReferencePlacementIndex(
            baseMismatchPhysical.value,
            placementInventory.inventory,
            placementOwners.index);
    Require(
        !baseMismatch &&
            baseMismatch.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::invalidInput,
        "placement rejects reference/base identity mismatch");

    auto cellMismatchReferences = references;
    cellMismatchReferences.entries[4].record->cellFormId = 0x101u;
    cellMismatchReferences.entries[4].cell =
        ogc::FormKey{ "synthetic.esm", 0x101u };
    const auto cellMismatchGraph = ogc::EnableStateAuthoringGraph::Create(
        cellMismatchReferences, fixture.winners);
    Require(static_cast<bool>(cellMismatchGraph), "CELL mismatch enable graph");
    const auto cellMismatchPhysical = ogc::PhysicalReferenceIndex::Create(
        pluginViews,
        std::array<ogc::PluginIndex, 1>{ fixture.index },
        fixture.resolver,
        fixture.winners,
        cellMismatchReferences,
        &cellMismatchGraph.value);
    Require(static_cast<bool>(cellMismatchPhysical), "CELL mismatch physical index");
    const auto cellMismatch =
        ogc::BuildNifCollisionReferencePlacementIndex(
            cellMismatchPhysical.value,
            placementInventory.inventory,
            placementOwners.index);
    Require(
        !cellMismatch &&
            cellMismatch.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::invalidInput,
        "placement rejects CELL identity and bucket mismatch");

    auto alternateSource = std::make_shared<Source>(*source);
    alternateSource->entries["meshes/ready.nif"].push_back(std::byte{ 1 });
    const std::array<ogc::AssetSourcePtr, 1> alternateSources{
        alternateSource };
    const auto alternateCatalog =
        ogc::BuildNifCollisionAssetCatalog(requests, alternateSources);
    Require(static_cast<bool>(alternateCatalog), "alternate content catalog");
    auto alternateInventoryLimits = ogc::CollisionAuthoringInventoryLimits{};
    alternateInventoryLimits.retainPhysicalPlacementBits = true;
    const auto alternateInventory = ogc::BuildCollisionAuthoringInventory(
        physical.value, alternateCatalog.catalog, alternateInventoryLimits);
    Require(static_cast<bool>(alternateInventory), "alternate content inventory");
    auto alternateOwnerLimits = ogc::NifCollisionOwnerAttachmentLimits{};
    alternateOwnerLimits.retainAssetContentProvenance = true;
    const auto alternateOwners = ogc::BuildNifCollisionOwnerAttachmentIndex(
        alternateInventory.inventory,
        alternateCatalog.catalog,
        alternateOwnerLimits);
    Require(static_cast<bool>(alternateOwners), "alternate content owner index");
    const auto ownerContentMismatch =
        ogc::BuildNifCollisionReferencePlacementIndex(
            physical.value,
            placementInventory.inventory,
            alternateOwners.index);
    Require(
        !ownerContentMismatch &&
            ownerContentMismatch.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::invalidInput,
        "placement rejects unrelated owner content provenance");

    auto referenceCap = ogc::NifCollisionReferencePlacementIndexLimits{};
    referenceCap.maximumReferences = 1u;
    const auto referenceLimited =
        ogc::BuildNifCollisionReferencePlacementIndex(
            physical.value, placementInventory.inventory,
            placementOwners.index, referenceCap);
    Require(
        !referenceLimited &&
            referenceLimited.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::resourceLimit,
        "placement reference cap fails transactionally");
    auto perReferenceCap = ogc::NifCollisionReferencePlacementIndexLimits{};
    perReferenceCap.maximumTrianglesPerReference = 0u;
    const auto perReferenceLimited =
        ogc::BuildNifCollisionReferencePlacementIndex(
            physical.value, placementInventory.inventory,
            placementOwners.index, perReferenceCap);
    Require(
        !perReferenceLimited &&
            perReferenceLimited.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::resourceLimit,
        "placement per-reference triangle cap is enforced");
    auto retainedCap = ogc::NifCollisionReferencePlacementIndexLimits{};
    retainedCap.maximumRetainedBytes =
        placementIndex.index.Storage().rowBytes - 1u;
    const auto retainedLimited =
        ogc::BuildNifCollisionReferencePlacementIndex(
            physical.value, placementInventory.inventory,
            placementOwners.index, retainedCap);
    Require(
        !retainedLimited &&
            retainedLimited.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::resourceLimit,
        "placement retained summary cap fails transactionally");

    auto mismatchedPlacementOwners = placementOwners.index;
    const auto mismatchedPlacement =
        ogc::BuildNifCollisionReferencePlacementIndex(
            physical.value,
            placementInventory.inventory,
            mismatchedPlacementOwners);
    Require(
        static_cast<bool>(mismatchedPlacement),
        "same owner index content remains reusable without mutation");

    Fixture readyFixture;
    readyFixture.Add(Type("WRLD"), 0x3Cu);
    readyFixture.Add(Type("CELL"), 0x100u, 0u, 0u, 0u, InteriorCell());
    readyFixture.Add(Type("STAT"), 0x200u);
    readyFixture.Add(Type("REFR"), 0x300u, 0u, 0x100u, 9u);
    readyFixture.Finalize();
    ogc::PlacedReferenceInventory readyReferences;
    readyReferences.entries.push_back(
        Reference(readyFixture, 0x300u, 0x200u, 0x100u, 9u));
    const auto readyGraph = ogc::EnableStateAuthoringGraph::Create(
        readyReferences, readyFixture.winners);
    Require(static_cast<bool>(readyGraph), "ready placement enable graph");
    const auto readyPhysical = ogc::PhysicalReferenceIndex::Create(
        std::array<std::span<const std::byte>, 1>{
            std::span<const std::byte>(readyFixture.plugin) },
        std::array<ogc::PluginIndex, 1>{ readyFixture.index },
        readyFixture.resolver,
        readyFixture.winners,
        readyReferences,
        &readyGraph.value);
    Require(static_cast<bool>(readyPhysical), "ready placement physical index");
    const std::array readyRequests{
        ogc::NifCollisionAssetRequest{ readyFixture.Id(0x200u), "ready.nif" } };
    const auto readyCatalog = ogc::BuildNifCollisionAssetCatalog(
        readyRequests, sources);
    Require(static_cast<bool>(readyCatalog), "ready placement catalog");
    auto readyLimits = ogc::CollisionAuthoringInventoryLimits{};
    readyLimits.retainPhysicalPlacementBits = true;
    const auto readyInventory = ogc::BuildCollisionAuthoringInventory(
        readyPhysical.value, readyCatalog.catalog, readyLimits);
    Require(static_cast<bool>(readyInventory), "ready placement inventory");
    auto readyOwnerLimits = ogc::NifCollisionOwnerAttachmentLimits{};
    readyOwnerLimits.retainAssetContentProvenance = true;
    const auto readyOwners = ogc::BuildNifCollisionOwnerAttachmentIndex(
        readyInventory.inventory, readyCatalog.catalog, readyOwnerLimits);
    Require(static_cast<bool>(readyOwners), "ready placement owner index");
    const auto readyPlacement =
        ogc::BuildNifCollisionReferencePlacementIndex(
            readyPhysical.value,
            readyInventory.inventory,
            readyOwners.index);
    Require(
        readyPlacement && readyPlacement.index.Rows().size() == 1u &&
            readyPlacement.index.Rows()[0].status ==
                ogc::NifCollisionReferencePlacementStatus::
                    normalizedReferenceSpaceReady &&
            readyPlacement.index.Rows()[0].bounds.has_value() &&
            readyPlacement.index.Rows()[0].geometryDigest.has_value() &&
            readyPlacement.index.Rows()[0].triangleCount == 1u,
        "direct ready placement retains bounded summary geometry metadata");
    const auto readyJson =
        ogc::SerializeNifCollisionReferencePlacementJsonl(readyPlacement.index);
    const auto readyJsonAgain =
        ogc::SerializeNifCollisionReferencePlacementJsonl(readyPlacement.index);
    Require(
        readyJson && readyJsonAgain && readyJson.jsonl == readyJsonAgain.jsonl &&
            readyJson.jsonl.find("\"geometry_sha256\":\"") !=
                std::string::npos &&
            readyJson.jsonl.find("\"aabb\":{") != std::string::npos &&
            readyJson.jsonl.find(
                "\"convention\":\"normalized-reference-space-v2-native-refr-rotation-transpose\"") !=
                std::string::npos &&
            readyJson.jsonl.find(
                "\"native_refr_rotation_bits\":[\"0x3f800000\"") !=
                std::string::npos,
        "ready placement JSONL is deterministic with digest and AABB");
    auto tinyJsonLimits = ogc::NifCollisionReferencePlacementJsonLimits{};
    tinyJsonLimits.maximumBytes = readyJson.jsonl.size() - 1u;
    const auto tinyJson =
        ogc::SerializeNifCollisionReferencePlacementJsonl(
            readyPlacement.index, tinyJsonLimits);
    Require(
        !tinyJson && tinyJson.jsonl.empty() &&
            tinyJson.status ==
                ogc::NifCollisionReferencePlacementJsonStatus::resourceLimit,
        "placement JSON logical cap is transactional");

    Fixture sharedFixture;
    sharedFixture.Add(Type("WRLD"), 0x3Cu);
    sharedFixture.Add(Type("CELL"), 0x100u, 0u, 0u, 0u, InteriorCell());
    sharedFixture.Add(Type("STAT"), 0x200u);
    sharedFixture.Add(Type("REFR"), 0x300u, 0u, 0x100u, 9u);
    sharedFixture.Add(Type("REFR"), 0x301u, 0u, 0x100u, 9u);
    sharedFixture.Finalize();
    ogc::PlacedReferenceInventory sharedReferences;
    sharedReferences.entries.push_back(
        Reference(sharedFixture, 0x301u, 0x200u, 0x100u, 9u));
    sharedReferences.entries.push_back(
        Reference(sharedFixture, 0x300u, 0x200u, 0x100u, 9u));
    sharedReferences.entries[0].record->transform->position[1] = 3.0F;
    sharedReferences.entries[1].record->transform->position[0] = 2.0F;
    const auto sharedGraph = ogc::EnableStateAuthoringGraph::Create(
        sharedReferences, sharedFixture.winners);
    Require(static_cast<bool>(sharedGraph), "shared-asset enable graph");
    const auto sharedPhysical = ogc::PhysicalReferenceIndex::Create(
        std::array<std::span<const std::byte>, 1>{
            std::span<const std::byte>(sharedFixture.plugin) },
        std::array<ogc::PluginIndex, 1>{ sharedFixture.index },
        sharedFixture.resolver,
        sharedFixture.winners,
        sharedReferences,
        &sharedGraph.value);
    Require(static_cast<bool>(sharedPhysical), "shared-asset physical index");
    const std::array sharedRequests{
        ogc::NifCollisionAssetRequest{ sharedFixture.Id(0x200u), "ready.nif" } };
    const auto sharedCatalog = ogc::BuildNifCollisionAssetCatalog(
        sharedRequests, sources);
    Require(static_cast<bool>(sharedCatalog), "shared-asset catalog");
    auto sharedInventoryLimits = ogc::CollisionAuthoringInventoryLimits{};
    sharedInventoryLimits.retainPhysicalPlacementBits = true;
    const auto sharedInventory = ogc::BuildCollisionAuthoringInventory(
        sharedPhysical.value, sharedCatalog.catalog, sharedInventoryLimits);
    Require(static_cast<bool>(sharedInventory), "shared-asset inventory");
    auto sharedOwnerLimits = ogc::NifCollisionOwnerAttachmentLimits{};
    sharedOwnerLimits.retainAssetContentProvenance = true;
    const auto sharedOwners = ogc::BuildNifCollisionOwnerAttachmentIndex(
        sharedInventory.inventory, sharedCatalog.catalog, sharedOwnerLimits);
    Require(static_cast<bool>(sharedOwners), "shared-asset owner index");
    auto blockedCellReferenceLimit = ogc::NifCollisionCellSceneLimits{};
    blockedCellReferenceLimit.maximumReferences = 1u;
    const auto blockedBeforeLimit = ogc::BuildNifCollisionDirectCellScene(
        0u,
        sharedPhysical.value,
        sharedInventory.inventory,
        sharedOwners.index,
        sharedFixture.winners,
        blockedCellReferenceLimit);
    Require(
        !blockedBeforeLimit && blockedBeforeLimit.triangles.empty() &&
            blockedBeforeLimit.bodies.empty() &&
            blockedBeforeLimit.counters.references == 2u &&
            blockedBeforeLimit.status ==
                ogc::NifCollisionCellSceneStatus::unsupportedCellIdentity,
        "unsupported CELL identity takes precedence over irrelevant reference cap");
    const auto physicalBlockedInventory = ogc::BuildCollisionAuthoringInventory(
        physical.value, catalog.catalog, sharedInventoryLimits);
    Require(static_cast<bool>(physicalBlockedInventory),
        "physical-blocker scene inventory");
    const auto physicalBlockedOwners = ogc::BuildNifCollisionOwnerAttachmentIndex(
        physicalBlockedInventory.inventory, catalog.catalog, sharedOwnerLimits);
    Require(static_cast<bool>(physicalBlockedOwners),
        "physical-blocker scene owner index");
    const auto physicalBlockedBeforeLimit =
        ogc::BuildNifCollisionDirectCellScene(
            0u,
            physical.value,
            physicalBlockedInventory.inventory,
            physicalBlockedOwners.index,
            fixture.winners,
            blockedCellReferenceLimit);
    Require(
        !physicalBlockedBeforeLimit &&
            physicalBlockedBeforeLimit.triangles.empty() &&
            physicalBlockedBeforeLimit.bodies.empty() &&
            physicalBlockedBeforeLimit.counters.references >
                blockedCellReferenceLimit.maximumReferences &&
            physicalBlockedBeforeLimit.status ==
                ogc::NifCollisionCellSceneStatus::incompleteDirectReferences &&
            physicalBlockedBeforeLimit.referenceStatus ==
                ogc::NifCollisionReferencePlacementStatus::physicalBlocked,
        "physical CELL blocker takes precedence over irrelevant reference cap");
    const auto sharedOwnerDigest =
        sharedOwners.index.Entries()[0].attachment.geometryDigest;
    const auto sharedOwnerVertex =
        sharedOwners.index.Entries()[0].attachment.triangles[0].vertices[1];
    const auto sharedPlacement = ogc::BuildNifCollisionReferencePlacementIndex(
        sharedPhysical.value, sharedInventory.inventory, sharedOwners.index);
    Require(
        sharedPlacement && sharedPlacement.index.Rows().size() == 2u &&
            sharedPlacement.index.Rows()[0].reference == sharedFixture.Id(0x300u) &&
            sharedPlacement.index.Rows()[1].reference == sharedFixture.Id(0x301u) &&
            sharedPlacement.index.Rows()[0].status ==
                ogc::NifCollisionReferencePlacementStatus::
                    normalizedReferenceSpaceReady &&
            sharedPlacement.index.Rows()[1].status ==
                ogc::NifCollisionReferencePlacementStatus::
                    normalizedReferenceSpaceReady &&
            sharedPlacement.index.Rows()[0].geometryDigest !=
                sharedPlacement.index.Rows()[1].geometryDigest &&
            sharedPlacement.index.Rows()[0].bounds !=
                sharedPlacement.index.Rows()[1].bounds &&
            sharedPlacement.index.Counters().work == 2u &&
            sharedPlacement.index.Counters().transformedTriangles == 2u &&
            sharedOwners.index.Entries()[0].attachment.geometryDigest ==
                sharedOwnerDigest &&
            sharedOwners.index.Entries()[0].attachment.triangles[0].vertices[1] ==
                sharedOwnerVertex,
        "two references sharing one asset transform independently in canonical order");

    Fixture sceneFixture;
    sceneFixture.Add(Type("WRLD"), 0x3Cu);
    sceneFixture.Add(
        Type("CELL"), 0x100u, 0x3Cu, 0u, 0u, ExteriorCell());
    sceneFixture.Add(Type("STAT"), 0x200u);
    sceneFixture.Add(Type("REFR"), 0x300u, 0x3Cu, 0x100u, 9u);
    sceneFixture.Add(Type("REFR"), 0x301u, 0x3Cu, 0x100u, 9u);
    sceneFixture.Finalize();
    ogc::PlacedReferenceInventory sceneReferences;
    sceneReferences.entries.push_back(
        Reference(sceneFixture, 0x301u, 0x200u, 0x100u, 9u));
    sceneReferences.entries.push_back(
        Reference(sceneFixture, 0x300u, 0x200u, 0x100u, 9u));
    for (auto& entry : sceneReferences.entries) {
        entry.record->worldspaceFormId = 0x3Cu;
        entry.worldspace = ogc::FormKey{ "synthetic.esm", 0x3Cu };
    }
    sceneReferences.entries[0].record->transform->position[1] = 3.0F;
    sceneReferences.entries[1].record->transform->position[0] = 2.0F;
    const auto sceneGraph = ogc::EnableStateAuthoringGraph::Create(
        sceneReferences, sceneFixture.winners);
    Require(static_cast<bool>(sceneGraph), "direct-slice enable graph");
    const auto scenePhysical = ogc::PhysicalReferenceIndex::Create(
        std::array<std::span<const std::byte>, 1>{
            std::span<const std::byte>(sceneFixture.plugin) },
        std::array<ogc::PluginIndex, 1>{ sceneFixture.index },
        sceneFixture.resolver,
        sceneFixture.winners,
        sceneReferences,
        &sceneGraph.value);
    Require(static_cast<bool>(scenePhysical), "direct-slice physical index");
    const auto defaultSceneInventory = ogc::BuildCollisionAuthoringInventory(
        scenePhysical.value, sharedCatalog.catalog, sharedInventoryLimits);
    Require(
        defaultSceneInventory &&
            !defaultSceneInventory.inventory.Assets()[0].localGeometryDemanded &&
            !defaultSceneInventory.inventory.ReferencesForCell(0u)[0]
                 .localGeometryDemanded,
        "native-merge-unknown geometry remains undemanded outside explicit direct-slice mode");
    sharedInventoryLimits.demandNormalizedDirectSlices = true;
    const auto sceneInventory = ogc::BuildCollisionAuthoringInventory(
        scenePhysical.value, sharedCatalog.catalog, sharedInventoryLimits);
    Require(static_cast<bool>(sceneInventory), "direct-slice inventory");
    const auto sceneOwners = ogc::BuildNifCollisionOwnerAttachmentIndex(
        sceneInventory.inventory, sharedCatalog.catalog, sharedOwnerLimits);
    Require(static_cast<bool>(sceneOwners), "direct-slice owner index");
    const auto sceneCell = ogc::BuildNifCollisionDirectCellScene(
        0u,
        scenePhysical.value,
        sceneInventory.inventory,
        sceneOwners.index,
        sceneFixture.winners);
    Require(
        sceneCell && sceneCell.bodies.size() == 2u &&
            sceneCell.triangles.size() == 2u &&
            sceneCell.counters.directCandidates == 2u &&
            sceneCell.counters.normalizedReferences == 2u &&
            sceneCell.counters.excludedNonDirectReferences == 0u &&
            sceneCell.bodies[0].bodyId != sceneCell.bodies[1].bodyId &&
            sceneCell.triangles[0].key != sceneCell.triangles[1].key &&
            sceneCell.triangles[0].key.body == sceneCell.bodies[0].bodyId &&
            sceneCell.triangles[1].key.body == sceneCell.bodies[1].bodyId &&
            !sceneCell.nativeSceneComplete &&
            sceneCell.unresolvedPhysicalBlockers ==
                ogc::PhysicalReferenceBlocker::largeReferenceMergeUnknown &&
            sceneCell.identity.coordinates ==
                std::array<std::int32_t, 2>{ 1, 2 },
        "exterior direct slice merges distinct reference body identities without claiming native completeness");
    ogc::NormalizedCollisionSceneProvider sceneProvider;
    const std::array sceneDefinitions{ sceneCell.Definition() };
    Require(
        static_cast<bool>(sceneProvider.Build(sceneDefinitions)) &&
            sceneProvider.SceneCount() == 1u,
        "direct collision slice feeds the normalized BVH provider");
    auto oneTriangleCellLimit = ogc::NifCollisionCellSceneLimits{};
    oneTriangleCellLimit.maximumTriangles = 1u;
    const auto limitedCellScene = ogc::BuildNifCollisionDirectCellScene(
        0u,
        scenePhysical.value,
        sceneInventory.inventory,
        sceneOwners.index,
        sceneFixture.winners,
        oneTriangleCellLimit);
    Require(
        !limitedCellScene && limitedCellScene.triangles.empty() &&
            limitedCellScene.bodies.empty() &&
            limitedCellScene.status ==
                ogc::NifCollisionCellSceneStatus::resourceLimit,
        "direct-slice aggregate triangle limit is transactional");
    auto candidateReferenceLimit = ogc::NifCollisionCellSceneLimits{};
    candidateReferenceLimit.maximumReferences = 1u;
    const auto limitedCandidateReferences = ogc::BuildNifCollisionDirectCellScene(
        0u,
        scenePhysical.value,
        sceneInventory.inventory,
        sceneOwners.index,
        sceneFixture.winners,
        candidateReferenceLimit);
    Require(
        !limitedCandidateReferences &&
            limitedCandidateReferences.triangles.empty() &&
            limitedCandidateReferences.bodies.empty() &&
            limitedCandidateReferences.counters.references == 2u &&
            limitedCandidateReferences.status ==
                ogc::NifCollisionCellSceneStatus::resourceLimit,
        "eligible oversized CELL still refuses before geometry allocation");
    const auto mismatchedCellScene = ogc::BuildNifCollisionDirectCellScene(
        0u,
        scenePhysical.value,
        sceneInventory.inventory,
        alternateOwners.index,
        sceneFixture.winners);
    Require(
        !mismatchedCellScene && mismatchedCellScene.triangles.empty() &&
            mismatchedCellScene.bodies.empty() &&
            mismatchedCellScene.status ==
                ogc::NifCollisionCellSceneStatus::invalidInput,
        "direct-slice builder rejects unrelated owner content provenance");
    auto layerSource = std::make_shared<Source>(*source);
    layerSource->entries["meshes/ready.nif"] = Nif(
        true,
        DataKind::triangle,
        false,
        false,
        false,
        "bhkBoxShape",
        false,
        64u);
    const std::array<ogc::AssetSourcePtr, 1> layerSources{ layerSource };
    const auto layerCatalog = ogc::BuildNifCollisionAssetCatalog(
        sharedRequests, layerSources);
    Require(static_cast<bool>(layerCatalog), "unsupported-layer catalog");
    const auto layerInventory = ogc::BuildCollisionAuthoringInventory(
        scenePhysical.value, layerCatalog.catalog, sharedInventoryLimits);
    Require(static_cast<bool>(layerInventory), "unsupported-layer inventory");
    const auto layerOwners = ogc::BuildNifCollisionOwnerAttachmentIndex(
        layerInventory.inventory, layerCatalog.catalog, sharedOwnerLimits);
    Require(static_cast<bool>(layerOwners), "unsupported-layer owner index");
    const auto unsupportedLayerScene = ogc::BuildNifCollisionDirectCellScene(
        0u,
        scenePhysical.value,
        layerInventory.inventory,
        layerOwners.index,
        sceneFixture.winners);
    Require(
        !unsupportedLayerScene && unsupportedLayerScene.triangles.empty() &&
            unsupportedLayerScene.bodies.empty() &&
            unsupportedLayerScene.status ==
                ogc::NifCollisionCellSceneStatus::unsupportedCollisionLayer,
        "serialized collision layers outside provider metadata fail transactionally");

    auto zeroScaleReferences = sharedReferences;
    zeroScaleReferences.entries[1].record->declaredScale = 0.0F;
    const auto zeroScaleGraph = ogc::EnableStateAuthoringGraph::Create(
        zeroScaleReferences, sharedFixture.winners);
    Require(static_cast<bool>(zeroScaleGraph), "zero-scale enable graph");
    const auto zeroScalePhysical = ogc::PhysicalReferenceIndex::Create(
        std::array<std::span<const std::byte>, 1>{
            std::span<const std::byte>(sharedFixture.plugin) },
        std::array<ogc::PluginIndex, 1>{ sharedFixture.index },
        sharedFixture.resolver,
        sharedFixture.winners,
        zeroScaleReferences,
        &zeroScaleGraph.value);
    Require(static_cast<bool>(zeroScalePhysical), "zero-scale physical index");
    auto zeroScaleInventoryLimits = ogc::CollisionAuthoringInventoryLimits{};
    zeroScaleInventoryLimits.retainPhysicalPlacementBits = true;
    const auto zeroScaleInventory = ogc::BuildCollisionAuthoringInventory(
        zeroScalePhysical.value, sharedCatalog.catalog,
        zeroScaleInventoryLimits);
    Require(static_cast<bool>(zeroScaleInventory), "zero-scale inventory");
    const auto zeroScalePlacement =
        ogc::BuildNifCollisionReferencePlacementIndex(
            zeroScalePhysical.value,
            zeroScaleInventory.inventory,
            sharedOwners.index);
    Require(
        zeroScalePlacement && zeroScalePlacement.index.Rows().size() == 2u &&
            zeroScalePlacement.index.Rows()[0].status ==
                ogc::NifCollisionReferencePlacementStatus::zeroScale &&
            zeroScalePlacement.index.Rows()[1].status ==
                ogc::NifCollisionReferencePlacementStatus::
                    normalizedReferenceSpaceReady &&
            zeroScalePlacement.index.Counters().work == 2u &&
            zeroScalePlacement.index.Counters().transformedTriangles == 1u,
        "zero-scale semantic failure remains a row and consumes attempted work");
    auto narrowWork = ogc::NifCollisionReferencePlacementIndexLimits{};
    narrowWork.maximumWork = 1u;
    const auto narrowWorkResult =
        ogc::BuildNifCollisionReferencePlacementIndex(
            zeroScalePhysical.value,
            zeroScaleInventory.inventory,
            sharedOwners.index,
            narrowWork);
    Require(
        !narrowWorkResult &&
            narrowWorkResult.status ==
                ogc::NifCollisionReferencePlacementIndexStatus::resourceLimit,
        "aggregate attempted work cap fails after semantic row transactionally");

    const std::array swappedRequests{
        ogc::NifCollisionAssetRequest{ fixture.Id(0x20Au), "triangle-b.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x20Bu), "triangle-a.nif" },
    };
    const auto swappedCatalog = BuildNifCollisionAssetCatalog(
        swappedRequests, sources);
    Require(static_cast<bool>(swappedCatalog), "swapped identity catalog");
    const auto mismatchedOwnerAttachments =
        ogc::BuildNifCollisionOwnerAttachmentIndex(
            twoReady.inventory, swappedCatalog.catalog);
    Require(
        !mismatchedOwnerAttachments &&
            mismatchedOwnerAttachments.status ==
                ogc::NifCollisionOwnerAttachmentIndexStatus::invalidInput &&
            mismatchedOwnerAttachments.assetIndex == 0u,
        "owner attachment rejects an unrelated same-sized catalog");

    auto aggregateTriangleLimits = ogc::CollisionAuthoringInventoryLimits{};
    aggregateTriangleLimits.maximumTriangles = 1u;
    const auto aggregateTriangleLimited = BuildCollisionAuthoringInventory(
        physical.value, twoTriangleCatalog.catalog, aggregateTriangleLimits);
    Require(
        !aggregateTriangleLimited && aggregateTriangleLimited.status ==
            ogc::CollisionAuthoringInventoryStatus::resourceLimit &&
            aggregateTriangleLimited.assetIndex == 1u,
        "second asset receives only the remaining aggregate triangle budget");

    auto aggregateInputLimits = ogc::CollisionAuthoringInventoryLimits{};
    aggregateInputLimits.maximumInputElements = 4u;
    const auto aggregateInputLimited = BuildCollisionAuthoringInventory(
        physical.value, twoTriangleCatalog.catalog, aggregateInputLimits);
    Require(
        !aggregateInputLimited && aggregateInputLimited.status ==
            ogc::CollisionAuthoringInventoryStatus::resourceLimit &&
            aggregateInputLimited.assetIndex == 1u,
        "aggregate input-element cap fails before the second decode");

    auto aggregateInputBytesLimits = ogc::CollisionAuthoringInventoryLimits{};
    aggregateInputBytesLimits.maximumInputBytes = 64u;
    const auto aggregateInputBytesLimited = BuildCollisionAuthoringInventory(
        physical.value, twoTriangleCatalog.catalog,
        aggregateInputBytesLimits);
    Require(
        !aggregateInputBytesLimited && aggregateInputBytesLimited.status ==
            ogc::CollisionAuthoringInventoryStatus::resourceLimit &&
            aggregateInputBytesLimited.assetIndex == 1u,
        "aggregate input-byte cap fails before the second decode");

    auto aggregateRetainedLimits = ogc::CollisionAuthoringInventoryLimits{};
    aggregateRetainedLimits.maximumRetainedBytes =
        twoReady.inventory.Storage().estimatedOwnedBytes -
        sizeof(ogc::CollisionTriangle);
    const auto aggregateRetainedLimited = BuildCollisionAuthoringInventory(
        physical.value, twoTriangleCatalog.catalog, aggregateRetainedLimits);
    Require(
        !aggregateRetainedLimited && aggregateRetainedLimited.status ==
            ogc::CollisionAuthoringInventoryStatus::resourceLimit &&
            aggregateRetainedLimited.assetIndex == 1u,
        "second asset receives only the remaining aggregate retained bytes");

    const std::array triangleThenEmptyRequests{
        ogc::NifCollisionAssetRequest{ fixture.Id(0x20Au), "triangle-a.nif" },
        ogc::NifCollisionAssetRequest{ fixture.Id(0x20Eu), "empty-owner.nif" },
    };
    const auto triangleThenEmptyCatalog = BuildNifCollisionAssetCatalog(
        triangleThenEmptyRequests, sources);
    Require(
        static_cast<bool>(triangleThenEmptyCatalog),
        "triangle-then-empty catalog");
    const auto triangleThenEmptyDefault = BuildCollisionAuthoringInventory(
        physical.value, triangleThenEmptyCatalog.catalog);
    Require(
        static_cast<bool>(triangleThenEmptyDefault),
        "triangle-then-empty default inventory");
    auto triangleThenEmptyLimits = ogc::CollisionAuthoringInventoryLimits{};
    triangleThenEmptyLimits.maximumTriangles = 1u;
    triangleThenEmptyLimits.maximumRetainedBytes =
        triangleThenEmptyDefault.inventory.Storage().estimatedOwnedBytes;
    const auto triangleThenEmpty = BuildCollisionAuthoringInventory(
        physical.value, triangleThenEmptyCatalog.catalog,
        triangleThenEmptyLimits);
    Require(
        static_cast<bool>(triangleThenEmpty) &&
            triangleThenEmpty.inventory.Counters().triangles == 1u &&
            triangleThenEmpty.inventory.Assets()[0].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::ready &&
            triangleThenEmpty.inventory.Assets()[1].localGeometryStatus ==
                ogc::CollisionAuthoringLocalGeometryStatus::ready &&
            triangleThenEmpty.inventory.Assets()[1].triangles.empty(),
        "empty CMSD succeeds with zero remaining triangle and retained budgets");

    Fixture emptyFixture;
    emptyFixture.Add(Type("WRLD"), 0x3Cu);
    emptyFixture.Finalize();
    ogc::PlacedReferenceInventory emptyReferences;
    const auto emptyGraph = ogc::EnableStateAuthoringGraph::Create(
        emptyReferences, emptyFixture.winners);
    Require(static_cast<bool>(emptyGraph), "empty enable graph");
    const auto emptyPhysical = ogc::PhysicalReferenceIndex::Create(
        std::array<std::span<const std::byte>, 1>{
            std::span<const std::byte>(emptyFixture.plugin) },
        std::array<ogc::PluginIndex, 1>{ emptyFixture.index },
        emptyFixture.resolver,
        emptyFixture.winners,
        emptyReferences,
        &emptyGraph.value);
    Require(static_cast<bool>(emptyPhysical), "empty physical index");
    const std::array<ogc::NifCollisionAssetRequest, 0> noRequests{};
    const auto emptyCatalog = BuildNifCollisionAssetCatalog(
        noRequests, sources);
    Require(static_cast<bool>(emptyCatalog), "empty collision catalog");
    const auto emptyInventory = BuildCollisionAuthoringInventory(
        emptyPhysical.value, emptyCatalog.catalog);
    Require(
        static_cast<bool>(emptyInventory) &&
            emptyInventory.inventory.Assets().empty() &&
            emptyInventory.inventory.Cells().empty() &&
            emptyInventory.inventory.Counters().references == 0u,
        "empty physical and catalog inputs produce an empty inventory");

    Fixture globalFixture = fixture;
    globalFixture.Add(Type("REFR"), 0x309u, 0u, 0u, 9u);
    globalFixture.Finalize();
    auto globalReferences = references;
    auto globalEntry = Reference(globalFixture, 0x309u, 0x200u, 0u, 9u);
    globalEntry.status = ogc::PlacedReferenceInventoryStatus::malformedPayload;
    globalEntry.record.reset();
    globalEntry.cell.reset();
    globalReferences.entries.push_back(std::move(globalEntry));
    const auto globalGraph = ogc::EnableStateAuthoringGraph::Create(
        globalReferences, globalFixture.winners);
    Require(static_cast<bool>(globalGraph), "global blocker enable graph");
    const auto globalPhysical = ogc::PhysicalReferenceIndex::Create(
        std::array<std::span<const std::byte>, 1>{
            std::span<const std::byte>(globalFixture.plugin) },
        std::array<ogc::PluginIndex, 1>{ globalFixture.index },
        globalFixture.resolver,
        globalFixture.winners,
        globalReferences,
        &globalGraph.value);
    Require(static_cast<bool>(globalPhysical), "global blocker physical index");
    const auto globalInventory = BuildCollisionAuthoringInventory(
        globalPhysical.value, catalog.catalog);
    Require(static_cast<bool>(globalInventory), "global blocker inventory");
    const auto globalCell = globalInventory.inventory.CellAt(1u);
    Require(
        globalCell && !ogc::HasPhysicalReferenceBlocker(
            globalCell->rawBlockers,
            ogc::PhysicalReferenceBlocker::incompleteDirectInventory) &&
            ogc::HasPhysicalReferenceBlocker(
                globalCell->effectiveBlockers,
                ogc::PhysicalReferenceBlocker::incompleteDirectInventory) &&
            globalInventory.inventory.ReferencesForCell(1u)[0].membership ==
                ogc::CollisionAuthoringMembershipStatus::blockedCell,
        "global blockers remain separate from raw bucket blockers");
    std::cout << "CollisionAuthoringInventoryTests: all tests passed\n";
}
