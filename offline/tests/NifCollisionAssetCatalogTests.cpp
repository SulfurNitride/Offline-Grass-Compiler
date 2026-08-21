#include "ogc/GrassSettings.h"
#include "ogc/NifCollisionAssetCatalog.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    constexpr std::string_view kHeader =
        "Gamebryo File Format, Version 20.2.0.7\n";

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
        static_assert(std::is_unsigned_v<T>);
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (value >> (index * 8u)) & static_cast<T>(0xFFu)));
        }
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view text)
    {
        for (const auto value : text)
            bytes.push_back(static_cast<std::byte>(value));
    }

    void AppendSizedText(std::vector<std::byte>& bytes, std::string_view text)
    {
        Append(bytes, static_cast<std::uint32_t>(text.size()));
        AppendText(bytes, text);
    }

    void AppendFloat(std::vector<std::byte>& bytes, float value)
    {
        Append(bytes, std::bit_cast<std::uint32_t>(value));
    }

    std::vector<std::byte> BuildNode(
        std::uint32_t collision,
        std::vector<std::uint32_t> children = {},
        float scale = 1.0F)
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        for (std::uint32_t index = 0; index < 3u; ++index)
            AppendFloat(bytes, static_cast<float>(index));
        constexpr std::array rotation{
            1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F };
        for (const auto value : rotation) AppendFloat(bytes, value);
        AppendFloat(bytes, scale);
        Append(bytes, collision);
        Append(bytes, static_cast<std::uint32_t>(children.size()));
        for (const auto child : children) Append(bytes, child);
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    std::vector<std::byte> BuildCollision()
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint16_t{ 1u });
        Append(bytes, std::uint32_t{ 3u });
        return bytes;
    }

    std::vector<std::byte> BuildRigid()
    {
        std::vector<std::byte> bytes(250u, std::byte{ 0 });
        bytes[0] = std::byte{ 4 };
        return bytes;
    }

    std::vector<std::byte> BuildMopp()
    {
        std::vector<std::byte> bytes;
        Append(bytes, std::uint32_t{ 5u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        AppendFloat(bytes, 1.0F);
        Append(bytes, std::uint32_t{ 0u });
        for (std::uint32_t index = 0; index < 4u; ++index) AppendFloat(bytes, 0.0F);
        Append(bytes, std::uint8_t{ 2u });
        return bytes;
    }

    std::vector<std::byte> BuildShape()
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        AppendFloat(bytes, 0.1F);
        Append(bytes, std::uint32_t{ 0xFFFFFFFFu });
        for (std::uint32_t index = 0; index < 4u; ++index) AppendFloat(bytes, 1.0F);
        AppendFloat(bytes, 0.1F);
        for (std::uint32_t index = 0; index < 4u; ++index) AppendFloat(bytes, 1.0F);
        Append(bytes, std::uint32_t{ 6u });
        return bytes;
    }

    std::vector<std::byte> BuildPrimitiveBoxShape()
    {
        std::vector<std::byte> bytes;
        Append(bytes, std::uint32_t{ 0x11223344u });
        AppendFloat(bytes, 1.25F);
        Append(bytes, std::uint64_t{ 0x8877665544332211ull });
        AppendFloat(bytes, 2.0F);
        AppendFloat(bytes, 3.0F);
        AppendFloat(bytes, 4.0F);
        AppendFloat(bytes, 5.0F);
        return bytes;
    }

    std::vector<std::byte> BuildPrimitiveSphereShape()
    {
        std::vector<std::byte> bytes;
        Append(bytes, std::uint32_t{ 0x22334455u });
        AppendFloat(bytes, 2.25F);
        return bytes;
    }

    std::vector<std::byte> BuildPrimitiveCapsuleShape()
    {
        std::vector<std::byte> bytes;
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
        return bytes;
    }

    std::vector<std::byte> BuildPrimitiveConvexVerticesShape()
    {
        std::vector<std::byte> bytes;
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
        return bytes;
    }

    std::vector<std::byte> BuildData(bool unsupportedNamedMaterial = false)
    {
        std::vector<std::byte> bytes;
        for (std::uint32_t index = 0; index < 4u; ++index) Append(bytes, index);
        AppendFloat(bytes, 0.0F);
        for (std::uint32_t index = 0; index < 8u; ++index) AppendFloat(bytes, 0.0F);
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        for (std::uint32_t index = 0; index < 4u; ++index)
            Append(bytes, std::uint32_t{ 0u });
        Append(bytes, unsupportedNamedMaterial ? std::uint32_t{ 1u } : 0u);
        for (std::uint32_t index = 0; index < 5u; ++index)
            Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    std::vector<std::byte> BuildNif(
        bool attachment,
        bool wrongChain = false,
        bool unrelatedIncomplete = false,
        bool unsupportedNamedMaterial = false,
        bool invalidGraph = false,
        bool primitiveShape = false,
        std::string primitiveType = "bhkBoxShape")
    {
        std::vector<std::string> types{
            "NiNode", "bhkCollisionObject", "bhkRigidBody",
            "bhkMoppBvTreeShape", "bhkCompressedMeshShape",
            "bhkCompressedMeshShapeData" };
        if (unrelatedIncomplete) types.emplace_back("BSWeakReferenceNode");
        if (primitiveShape) types.push_back(primitiveType);
        const auto collisionReference = !attachment ? ogc::kNifNoReference :
            wrongChain ? 3u : 2u;
        auto rigid = BuildRigid();
        if (primitiveShape) rigid[0] = std::byte{ 5u };
        std::vector<std::vector<std::byte>> blocks{
            BuildNode(
                ogc::kNifNoReference,
                { 1u },
                invalidGraph ? 0.0F : 1.0F),
            BuildNode(collisionReference),
            BuildCollision(),
            std::move(rigid),
            BuildMopp(),
            primitiveShape ?
                primitiveType == "bhkBoxShape" ?
                    BuildPrimitiveBoxShape() :
                primitiveType == "bhkSphereShape" ?
                    BuildPrimitiveSphereShape() :
                primitiveType == "bhkCapsuleShape" ?
                    BuildPrimitiveCapsuleShape() :
                BuildPrimitiveConvexVerticesShape() :
                BuildShape(),
            BuildData(unsupportedNamedMaterial),
        };
        std::vector<std::uint16_t> typeIndices{
            0u, 0u, 1u, 2u, 3u,
            static_cast<std::uint16_t>(primitiveShape ? 6u : 4u), 5u };
        std::vector<std::uint32_t> roots{ 0u };
        if (unrelatedIncomplete) {
            blocks.push_back(BuildNode(ogc::kNifNoReference));
            typeIndices.push_back(
                static_cast<std::uint16_t>(primitiveShape ? 7u : 6u));
            roots.push_back(7u);
        }

        std::vector<std::byte> bytes;
        AppendText(bytes, kHeader);
        Append(bytes, std::uint32_t{ 0x14020007u });
        Append(bytes, std::uint8_t{ 1u });
        Append(bytes, std::uint32_t{ 12u });
        Append(bytes, static_cast<std::uint32_t>(blocks.size()));
        Append(bytes, std::uint32_t{ 100u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, static_cast<std::uint16_t>(types.size()));
        for (const auto& type : types) AppendSizedText(bytes, type);
        for (const auto value : typeIndices) Append(bytes, value);
        for (const auto& block : blocks)
            Append(bytes, static_cast<std::uint32_t>(block.size()));
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        for (const auto& block : blocks)
            bytes.insert(bytes.end(), block.begin(), block.end());
        Append(bytes, static_cast<std::uint32_t>(roots.size()));
        for (const auto root : roots) Append(bytes, root);
        return bytes;
    }

    class CountingSource final : public ogc::AssetSource
    {
    public:
        std::string name;
        std::map<std::string, std::vector<std::byte>> entries;
        std::set<std::string> errors;
        std::set<std::string> invalidStatuses;
        mutable std::map<std::string, std::size_t> reads;

        [[nodiscard]] ogc::AssetReadResult Read(
            std::string_view virtualPath) const override
        {
            const std::string path(virtualPath);
            ++reads[path];
            if (invalidStatuses.contains(path)) {
                return {
                    static_cast<ogc::AssetReadStatus>(0xFFu),
                    path,
                    {},
                    {},
                    {},
                };
            }
            if (errors.contains(path)) {
                return {
                    ogc::AssetReadStatus::error,
                    path,
                    {},
                    { ogc::AssetSourceKind::inMemory, name, name + ":" + path },
                    "synthetic source error",
                };
            }
            const auto found = entries.find(path);
            if (found == entries.end()) {
                return {
                    ogc::AssetReadStatus::notFound,
                    path,
                    {},
                    { ogc::AssetSourceKind::inMemory, name, {} },
                    {},
                };
            }
            return {
                ogc::AssetReadStatus::found,
                path,
                found->second,
                { ogc::AssetSourceKind::inMemory, name, name + ":" + path },
                {},
            };
        }
    };

    std::shared_ptr<CountingSource> Source(std::string name)
    {
        auto source = std::make_shared<CountingSource>();
        source->name = std::move(name);
        return source;
    }

    void TestDedupOrderingChildOwnerAndProvenance()
    {
        const auto valid = BuildNif(true);
        const auto empty = BuildNif(false);
        auto first = Source("first");
        first->entries.emplace("meshes/b.nif", valid);
        first->entries.emplace("meshes/a.nif", empty);
        auto second = Source("second");
        second->entries.emplace("meshes/b.nif", std::vector<std::byte>{});
        const std::array<ogc::AssetSourcePtr, 2> sources{ first, second };
        const std::vector<ogc::NifCollisionAssetRequest> requests{
            { { 10u }, "B.NIF" },
            { { 11u }, "meshes/a.nif" },
            { { 12u }, "meshes\\b.nif" },
        };
        const auto result = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(static_cast<bool>(result), "deduplicated catalog builds");
        const auto& catalog = result.catalog;
        Require(
            catalog.Assets().size() == 2u && catalog.Bindings().size() == 3u &&
                catalog.Assets()[0].normalizedModelPath == "meshes/b.nif" &&
                catalog.Assets()[1].normalizedModelPath == "meshes/a.nif" &&
                catalog.Bindings()[0].assetIndex == 0u &&
                catalog.Bindings()[1].assetIndex == 1u &&
                catalog.Bindings()[2].assetIndex == 0u,
            "first-seen canonical asset and request binding order is deterministic");
        Require(
            first->reads["meshes/b.nif"] == 1u &&
                first->reads["meshes/a.nif"] == 1u && second->reads.empty(),
            "each unique winning path is read once and first source wins");
        const auto& attached = catalog.Assets()[0];
        Require(
            attached.status == ogc::NifCollisionAssetStatus::decoded &&
                attached.provenance &&
                attached.provenance->sourceName == "first" &&
                attached.assetBytes == valid.size() &&
                attached.assetSha256 == ogc::ComputeSha256(valid) &&
                attached.reachableAvObjectCount == 2u &&
                attached.collisionOwners.size() == 1u &&
                attached.collisionOwners[0].ownerBlockIndex == 1u &&
                attached.collisionOwners[0].status ==
                    ogc::NifCollisionChainStatus::serializedReady &&
                attached.collisionOwners[0].chain &&
                attached.collisionOwners[0].primitiveStatus ==
                    ogc::NifCollisionChainStatus::unsupportedPrimitiveShapeTopology &&
                !attached.collisionOwners[0].primitiveChain &&
                attached.collisionOwners[0].pathStatus ==
                    ogc::NifCollisionOwnerPathStatus::complete &&
                attached.collisionOwners[0].rootToOwnerPath.size() == 2u &&
                attached.collisionOwners[0].rootToOwnerPath[0].blockIndex == 0u &&
                attached.collisionOwners[0].rootToOwnerPath[0].parentBlockIndex ==
                    ogc::kNifNoReference &&
                attached.collisionOwners[0].rootToOwnerPath[1].blockIndex == 1u &&
                attached.collisionOwners[0].rootToOwnerPath[1].parentBlockIndex == 0u,
            "child-only collision owner, SHA, provenance, and owned chain survive");
        Require(
            catalog.Assets()[1].status ==
                    ogc::NifCollisionAssetStatus::decoded &&
                catalog.Assets()[1].collisionOwners.empty(),
            "zero attachments are an explicit valid decoded asset");
        Require(
            catalog.Counters().requests == 3u &&
                catalog.Counters().distinctAssets == 2u &&
                catalog.Counters().collisionOwners == 1u &&
                catalog.Counters().serializedReadyOwners == 1u &&
                catalog.Counters().primitiveShapeOwners == 0u &&
                catalog.Counters().primitiveUnsupportedShapeOwners == 1u &&
                catalog.Storage().serializedChainLogicalBytes > 0u &&
                catalog.Storage().estimatedOwnedBytes >
                    catalog.Storage().serializedChainLogicalBytes,
            "counters and logical/estimated storage are exposed");
        Require(
            catalog.Storage().estimatedOwnedBytes ==
                    catalog.Storage().bindingBytes +
                        catalog.Storage().assetEntryBytes +
                        catalog.Storage().ownerEntryBytes +
                        catalog.Storage().ownerPathElementBytes +
                        catalog.Storage().stringBytes +
                        catalog.Storage().serializedChainLogicalBytes +
                        catalog.Storage().primitiveChainLogicalBytes +
                        catalog.Storage().primitiveShapeElementBytes,
            "reported aggregate storage equals every accounted output category");
        std::size_t expectedPathBytes = 0u;
        for (const auto& assetEntry : catalog.Assets()) {
            for (const auto& owner : assetEntry.collisionOwners) {
                expectedPathBytes += owner.rootToOwnerPath.capacity() *
                    sizeof(ogc::NifCollisionOwnerPathElement);
            }
        }
        Require(
            catalog.Storage().ownerPathElementBytes == expectedPathBytes,
            "catalog path storage reports actual retained path capacity");

        const auto repeated = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(
            repeated && repeated.catalog.Bindings().size() ==
                    catalog.Bindings().size() &&
                repeated.catalog.Assets().size() == catalog.Assets().size() &&
                repeated.catalog.Counters().collisionOwners ==
                    catalog.Counters().collisionOwners &&
                repeated.catalog.Storage().estimatedOwnedBytes ==
                    catalog.Storage().estimatedOwnedBytes &&
                repeated.catalog.Assets()[0].assetSha256 ==
                    catalog.Assets()[0].assetSha256 &&
                repeated.catalog.Assets()[0].collisionOwners[0].status ==
                    catalog.Assets()[0].collisionOwners[0].status,
            "repeating the same request set preserves catalog ordering and accounting");
    }

    void TestPrimitiveCatalogJoinAndCounters()
    {
        auto source = Source("primitive");
        source->entries.emplace(
            "meshes/primitive-box.nif",
            BuildNif(true, false, false, false, false, true, "bhkBoxShape"));
        source->entries.emplace(
            "meshes/primitive-sphere.nif",
            BuildNif(true, false, false, false, false, true, "bhkSphereShape"));
        source->entries.emplace(
            "meshes/primitive-capsule.nif",
            BuildNif(true, false, false, false, false, true, "bhkCapsuleShape"));
        source->entries.emplace(
            "meshes/primitive-convex.nif",
            BuildNif(
                true,
                false,
                false,
                false,
                false,
                true,
                "bhkConvexVerticesShape"));
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const std::array requests{
            ogc::NifCollisionAssetRequest{ { 100u }, "primitive-box.nif" },
            ogc::NifCollisionAssetRequest{ { 101u }, "primitive-sphere.nif" },
            ogc::NifCollisionAssetRequest{
                { 102u }, "primitive-capsule.nif" },
            ogc::NifCollisionAssetRequest{
                { 103u }, "primitive-convex.nif" } };
        const auto result = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(
            static_cast<bool>(result),
            "primitive catalog fixture builds");
        const auto& catalog = result.catalog;
        Require(catalog.Assets().size() == 4u, "each primitive kind is retained");
        for (std::size_t index = 0u; index < catalog.Assets().size(); ++index) {
            const auto& owners = catalog.Assets()[index].collisionOwners;
            Require(owners.size() == 1u, "each primitive fixture has one owner");
            const auto& owner = owners[0];
            Require(
                owner.status == ogc::NifCollisionChainStatus::wrongBlockType &&
                    !owner.chain &&
                    owner.primitiveStatus ==
                        ogc::NifCollisionChainStatus::serializedReady &&
                    owner.primitiveChain,
                "primitive result joins independently without changing the MOPP result");
            Require(
                owner.primitiveChain->collisionObject.blockIndex == 2u &&
                    owner.primitiveChain->rigidBody.blockIndex == 3u,
                "primitive chain retains the existing MOPP-prefix block indices");
        }
        const auto* box = std::get_if<ogc::NifBoxShapeRecord>(
            &catalog.Assets()[0].collisionOwners[0].primitiveChain->shape);
        Require(
            box != nullptr && box->blockIndex == 5u &&
                box->material == 0x11223344u,
            "catalog retains the typed box direct primitive leaf");
        const auto* sphere = std::get_if<ogc::NifSphereShapeRecord>(
            &catalog.Assets()[1].collisionOwners[0].primitiveChain->shape);
        Require(
            sphere != nullptr && sphere->material == 0x22334455u &&
                sphere->radius == 2.25F,
            "catalog retains the typed sphere direct primitive leaf");
        const auto* capsule = std::get_if<ogc::NifCapsuleShapeRecord>(
            &catalog.Assets()[2].collisionOwners[0].primitiveChain->shape);
        Require(
            capsule != nullptr && capsule->material == 0x33445566u &&
                capsule->opaquePadding == 0x0102030405060708ull &&
                capsule->point1 == ogc::NifCollisionVector3{ 4.0F, 5.0F, 6.0F } &&
                capsule->radius1 == 0.75F &&
                capsule->point2 == ogc::NifCollisionVector3{ 7.0F, 8.0F, 9.0F } &&
                capsule->radius2 == 1.25F,
            "catalog retains the typed capsule direct primitive leaf");
        const auto* convexShape = std::get_if<ogc::NifConvexVerticesShapeRecord>(
            &catalog.Assets()[3].collisionOwners[0].primitiveChain->shape);
        Require(
            convexShape != nullptr && convexShape->verts.size() == 2u &&
                convexShape->normals.size() == 1u,
            "catalog retains independent convex vertex and normal vectors");
        Require(
            catalog.Counters().collisionOwners == 4u &&
                catalog.Counters().serializedReadyOwners == 0u &&
                catalog.Counters().primitiveShapeOwners == 4u &&
                catalog.Counters().primitiveSerializedReadyOwners == 4u &&
                catalog.Counters().primitiveBoxOwners == 1u &&
                catalog.Counters().primitiveSphereOwners == 1u &&
                catalog.Counters().primitiveCapsuleOwners == 1u &&
                catalog.Counters().primitiveConvexVerticesOwners == 1u &&
                catalog.Counters().primitiveUnsupportedShapeOwners == 0u &&
                catalog.Storage().primitiveChainLogicalBytes > 0u &&
                catalog.Storage().primitiveShapeElementBytes ==
                    3u * sizeof(ogc::NifCollisionVector4),
            "primitive counters and retained vector capacity accounting are deterministic");
        const auto repeated = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(
            repeated &&
                repeated.catalog.Counters().primitiveBoxOwners == 1u &&
                repeated.catalog.Counters().primitiveSphereOwners == 1u &&
                repeated.catalog.Counters().primitiveCapsuleOwners == 1u &&
                repeated.catalog.Counters().primitiveConvexVerticesOwners == 1u &&
                repeated.catalog.Storage().estimatedOwnedBytes ==
                    catalog.Storage().estimatedOwnedBytes &&
                repeated.catalog.Storage().primitiveChainLogicalBytes ==
                    catalog.Storage().primitiveChainLogicalBytes &&
                repeated.catalog.Storage().primitiveShapeElementBytes ==
                    catalog.Storage().primitiveShapeElementBytes,
            "repeating all primitive kinds preserves deterministic counters and storage");
    }

    void TestLocalizedAssetAndChainOutcomes()
    {
        auto source = Source("only");
        source->entries.emplace("meshes/wrong.nif", BuildNif(true, true));
        source->entries.emplace("meshes/bad.nif",
            std::vector<std::byte>{ std::byte{ 1 }, std::byte{ 2 } });
        source->entries.emplace(
            "meshes/incomplete.nif", BuildNif(true, false, true));
        source->entries.emplace(
            "meshes/unsupported.nif", BuildNif(true, false, false, true));
        source->entries.emplace(
            "meshes/graph.nif", BuildNif(false, false, false, false, true));
        source->errors.insert("meshes/error.nif");
        source->invalidStatuses.insert("meshes/unknown-status.nif");
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const std::vector<ogc::NifCollisionAssetRequest> requests{
            { { 1u }, "wrong.nif" }, { { 2u }, "missing.nif" },
            { { 3u }, "error.nif" }, { { 4u }, "bad.nif" },
            { { 5u }, "incomplete.nif" },
            { { 6u }, "unsupported.nif" },
            { { 7u }, "graph.nif" },
            { { 8u }, "unknown-status.nif" },
        };
        const auto result = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(result && result.catalog.Assets().size() == 8u,
            "localized failures do not abort the catalog");
        const auto& assets = result.catalog.Assets();
        Require(
            assets[0].status == ogc::NifCollisionAssetStatus::decoded &&
                assets[0].collisionOwners.size() == 1u &&
                assets[0].collisionOwners[0].status ==
                    ogc::NifCollisionChainStatus::wrongBlockType &&
                !assets[0].collisionOwners[0].chain,
            "wrong chain remains a localized owner result");
        Require(
            assets[1].status == ogc::NifCollisionAssetStatus::assetNotFound &&
                assets[2].status == ogc::NifCollisionAssetStatus::assetReadFailed &&
                assets[3].status ==
                    ogc::NifCollisionAssetStatus::invalidNifDirectory,
            "miss, source error, and malformed directory remain per-asset");
        Require(
            assets[4].status ==
                    ogc::NifCollisionAssetStatus::sceneGraphIncomplete &&
                assets[4].sceneGraphStatus ==
                    ogc::NifSceneGraphStatus::incompleteUnsupportedTraversal &&
                assets[4].collisionOwners.size() == 1u &&
                assets[4].collisionOwners[0].status ==
                    ogc::NifCollisionChainStatus::serializedReady,
            "unrelated incomplete branch is retained while local owner decodes");
        Require(
            assets[5].status == ogc::NifCollisionAssetStatus::decoded &&
                assets[5].collisionOwners.size() == 1u &&
                assets[5].collisionOwners[0].status ==
                    ogc::NifCollisionChainStatus::unsupportedNamedMaterials &&
                assets[5].collisionOwners[0].chain,
            "exactly framed semantic-unsupported chains remain retained");
        Require(
            assets[6].status ==
                    ogc::NifCollisionAssetStatus::invalidSceneGraph &&
                assets[6].sceneGraphStatus ==
                    ogc::NifSceneGraphStatus::zeroScaleTransform,
            "invalid scene graph remains localized to its asset");
        Require(
            assets[7].status == ogc::NifCollisionAssetStatus::assetReadFailed,
            "an unknown provider status fails closed as a localized read error");
    }

    void TestFatalInputAndAggregateLimits()
    {
        auto source = Source("source");
        source->entries.emplace("meshes/a.nif", BuildNif(true));
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const std::vector<ogc::NifCollisionAssetRequest> duplicate{
            { { 1u }, "a.nif" }, { { 1u }, "a.nif" } };
        const auto duplicateResult =
            ogc::BuildNifCollisionAssetCatalog(duplicate, sources);
        Require(
            !duplicateResult && duplicateResult.status ==
                ogc::NifCollisionAssetCatalogStatus::invalidInput &&
                duplicateResult.requestIndex == 1u,
            "duplicate winning base ID is fatal input");

        const std::array badPath{
            ogc::NifCollisionAssetRequest{ { 2u }, "../bad.nif" } };
        const auto pathResult =
            ogc::BuildNifCollisionAssetCatalog(badPath, sources);
        Require(
            !pathResult && pathResult.status ==
                ogc::NifCollisionAssetCatalogStatus::invalidModelPath,
            "unsafe model path is fatal input");

        const std::array<ogc::AssetSourcePtr, 1> nullSources{
            ogc::AssetSourcePtr{} };
        const auto nullResult =
            ogc::BuildNifCollisionAssetCatalog(badPath, nullSources);
        Require(
            !nullResult && nullResult.status ==
                ogc::NifCollisionAssetCatalogStatus::invalidInput,
            "null ordered source is fatal input before path handling");

        const std::array request{
            ogc::NifCollisionAssetRequest{ { 3u }, "a.nif" } };
        const auto complete =
            ogc::BuildNifCollisionAssetCatalog(request, sources);
        Require(static_cast<bool>(complete),
            "baseline catalog establishes aggregate size");
        auto limits = ogc::NifCollisionAssetCatalogLimits{};
        limits.maximumOwnedBytes =
            complete.catalog.Storage().estimatedOwnedBytes - 1u;
        const auto limited =
            ogc::BuildNifCollisionAssetCatalog(request, sources, limits);
        Require(
            !limited && limited.status ==
                ogc::NifCollisionAssetCatalogStatus::resourceLimit,
            "caller aggregate budget fails closed before retaining excess output");

        const std::vector<ogc::NifCollisionAssetRequest> twoAssets{
            { { 4u }, "a.nif" }, { { 5u }, "other.nif" } };
        auto assetLimits = ogc::NifCollisionAssetCatalogLimits{};
        assetLimits.maximumAssets = 1u;
        const auto tooManyAssets = ogc::BuildNifCollisionAssetCatalog(
            twoAssets,
            sources,
            assetLimits);
        Require(
            !tooManyAssets && tooManyAssets.status ==
                ogc::NifCollisionAssetCatalogStatus::resourceLimit &&
                tooManyAssets.requestIndex == 1u,
            "distinct asset count is bounded independently of the output budget");

        auto pathLimits = ogc::NifCollisionAssetCatalogLimits{};
        pathLimits.maximumPathElementsPerOwner = 1u;
        const auto pathLimited = ogc::BuildNifCollisionAssetCatalog(
            request, sources, pathLimits);
        Require(
            !pathLimited && pathLimited.status ==
                ogc::NifCollisionAssetCatalogStatus::resourceLimit,
            "owner path depth is bounded before retained path allocation");
        auto totalPathLimits = ogc::NifCollisionAssetCatalogLimits{};
        totalPathLimits.maximumPathElementsTotal = 1u;
        const auto totalPathLimited = ogc::BuildNifCollisionAssetCatalog(
            request, sources, totalPathLimits);
        Require(
            !totalPathLimited && totalPathLimited.status ==
                ogc::NifCollisionAssetCatalogStatus::resourceLimit,
            "aggregate owner path element count is bounded across the catalog");
    }

    void TestEmptyProvidersAndCanonicalPathLimit()
    {
        const std::span<const ogc::AssetSourcePtr> noSources;
        const std::vector<ogc::NifCollisionAssetRequest> noRequests;
        const auto empty = ogc::BuildNifCollisionAssetCatalog(
            noRequests,
            noSources);
        Require(
            empty && empty.catalog.Bindings().empty() &&
                empty.catalog.Assets().empty() &&
                empty.catalog.Counters().requests == 0u,
            "an empty request set is a valid empty catalog without providers");

        const std::array request{
            ogc::NifCollisionAssetRequest{ { 20u }, "missing.nif" } };
        const auto missing = ogc::BuildNifCollisionAssetCatalog(
            request,
            noSources);
        Require(
            missing && missing.catalog.Assets().size() == 1u &&
                missing.catalog.Assets()[0].status ==
                    ogc::NifCollisionAssetStatus::assetNotFound,
            "an empty provider list keeps a nonempty request diagnosable");

        auto source = Source("canonical-limit");
        source->entries.emplace("meshes/a.nif", BuildNif(false));
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const std::array shortPath{
            ogc::NifCollisionAssetRequest{ { 21u }, "a.nif" } };
        auto limits = ogc::NifCollisionAssetCatalogLimits{};
        limits.maximumModelPathBytes = shortPath[0].modelPath.size();
        const auto tooLong = ogc::BuildNifCollisionAssetCatalog(
            shortPath,
            sources,
            limits);
        Require(
            !tooLong && tooLong.status ==
                ogc::NifCollisionAssetCatalogStatus::resourceLimit &&
                tooLong.requestIndex == 0u,
            "the bounded path policy includes canonical meshes prefix bytes");

        limits.maximumModelPathBytes = std::string("meshes/a.nif").size();
        const auto exact = ogc::BuildNifCollisionAssetCatalog(
            shortPath,
            sources,
            limits);
        Require(
            exact && exact.catalog.Assets()[0].normalizedModelPath ==
                "meshes/a.nif",
            "the canonical path limit accepts an exact boundary value");
    }
}

int main()
{
    TestDedupOrderingChildOwnerAndProvenance();
    TestPrimitiveCatalogJoinAndCounters();
    TestLocalizedAssetAndChainOutcomes();
    TestFatalInputAndAggregateLimits();
    TestEmptyProvidersAndCanonicalPathLimit();
    std::cout << "All NIF collision asset catalog tests passed\n";
    return EXIT_SUCCESS;
}
