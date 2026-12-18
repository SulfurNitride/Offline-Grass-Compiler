#include "ogc/GrassSettings.h"
#include "ogc/NifCollisionAssetCatalog.h"
#include "ogc/NifNestedCapsulePlacementDiagnostic.h"
#include "ogc/NifNativeCapsulePlacementDiagnostic.h"
#include "ogc/NifPrimitiveChainOwnerIdentity.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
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
        float scale = 1.0F,
        std::array<float, 9> rotation = {
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F },
        std::array<float, 3> translation = { 0.0F, 1.0F, 2.0F })
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        for (const auto value : translation) AppendFloat(bytes, value);
        for (const auto value : rotation) AppendFloat(bytes, value);
        AppendFloat(bytes, scale);
        Append(bytes, collision);
        Append(bytes, static_cast<std::uint32_t>(children.size()));
        for (const auto child : children) Append(bytes, child);
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    std::vector<std::byte> BuildCollision(
        std::uint32_t bodyReference = 3u,
        std::uint32_t targetPointerReference = ogc::kNifNoReference)
    {
        std::vector<std::byte> bytes;
        Append(bytes, targetPointerReference);
        Append(bytes, std::uint16_t{ 1u });
        Append(bytes, bodyReference);
        return bytes;
    }

    std::vector<std::byte> BuildRigid(
        std::uint32_t translationWBits = 0u)
    {
        std::vector<std::byte> bytes(250u, std::byte{ 0 });
        bytes[0] = std::byte{ 4 };
        for (std::size_t index = 0u; index < sizeof(translationWBits); ++index)
            bytes[52u + 12u + index] = static_cast<std::byte>(
                (translationWBits >> (index * 8u)) & 0xFFu);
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

    std::vector<std::byte> BuildPrimitiveCapsuleShape(
        bool matchingRadii = false,
        std::optional<std::uint32_t> radiusBits = std::nullopt,
        std::optional<std::uint32_t> radius1Bits = std::nullopt,
        std::optional<std::uint32_t> radius2Bits = std::nullopt)
    {
        const auto radius = radiusBits.value_or(0x40500000u);
        const auto radius1 = radius1Bits.value_or(
            matchingRadii ? 0x40500000u : 0x3F400000u);
        const auto radius2 = radius2Bits.value_or(
            matchingRadii ? 0x40500000u : 0x3FA00000u);
        std::vector<std::byte> bytes;
        Append(bytes, std::uint32_t{ 0x33445566u });
        Append(bytes, radius);
        Append(bytes, std::uint64_t{ 0x0102030405060708ull });
        AppendFloat(bytes, 4.0F);
        AppendFloat(bytes, 5.0F);
        AppendFloat(bytes, 6.0F);
        Append(bytes, radius1);
        AppendFloat(bytes, 7.0F);
        AppendFloat(bytes, 8.0F);
        AppendFloat(bytes, 9.0F);
        Append(bytes, radius2);
        return bytes;
    }

    std::vector<std::byte> BuildNestedPrimitiveCapsuleNif(
        std::array<float, 9> ancestorRotation,
        std::array<float, 9> ownerRotation,
        float ancestorScale = 1.0F,
        float ownerScale = 1.0F,
        std::array<float, 3> ancestorTranslation = {},
        std::array<float, 3> ownerTranslation = {},
        std::uint32_t targetPointerReference = ogc::kNifNoReference)
    {
        const std::vector<std::string> types{
            "NiNode", "bhkCollisionObject", "bhkRigidBody",
            "bhkCapsuleShape" };
        auto rigid = BuildRigid();
        rigid[0] = std::byte{ 5u };
        std::vector<std::vector<std::byte>> blocks{
            BuildNode(
                ogc::kNifNoReference, { 1u }, 1.0F,
                { 1.0F, 0.0F, 0.0F,
                  0.0F, 1.0F, 0.0F,
                  0.0F, 0.0F, 1.0F }, {}),
            BuildNode(
                ogc::kNifNoReference, { 2u }, ancestorScale,
                ancestorRotation, ancestorTranslation),
            BuildNode(
                3u, {}, ownerScale, ownerRotation, ownerTranslation),
            BuildCollision(4u, targetPointerReference),
            std::move(rigid),
            BuildPrimitiveCapsuleShape(true) };
        const std::vector<std::uint16_t> typeIndices{ 0u, 0u, 0u, 1u, 2u, 3u };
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
        Append(bytes, std::uint32_t{ 1u });
        Append(bytes, std::uint32_t{ 0u });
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
        std::string primitiveType = "bhkBoxShape",
        bool matchingCapsuleRadii = false,
        std::array<float, 9> ownerRotation = {
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F },
        std::array<float, 9> rootRotation = {
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F },
        bool multipleOwners = false,
        std::uint32_t rigidTranslationWBits = 0u,
        std::optional<std::uint32_t> capsuleRadiusBits = std::nullopt,
        std::optional<std::uint32_t> capsuleRadius1Bits = std::nullopt,
        std::optional<std::uint32_t> capsuleRadius2Bits = std::nullopt,
        std::uint32_t targetPointerReference = ogc::kNifNoReference)
    {
        std::vector<std::string> types{
            "NiNode", "bhkCollisionObject", "bhkRigidBody",
            "bhkMoppBvTreeShape", "bhkCompressedMeshShape",
            "bhkCompressedMeshShapeData" };
        if (unrelatedIncomplete && !multipleOwners)
            types.emplace_back("BSWeakReferenceNode");
        if (primitiveShape) types.push_back(primitiveType);
        const auto collisionReference = !attachment ? ogc::kNifNoReference :
            wrongChain ? 3u : 2u;
        auto rigid = BuildRigid(rigidTranslationWBits);
        if (primitiveShape) rigid[0] = std::byte{ 5u };
        std::vector<std::vector<std::byte>> blocks{
            BuildNode(
                ogc::kNifNoReference,
                multipleOwners ? std::vector<std::uint32_t>{ 1u, 7u } :
                    std::vector<std::uint32_t>{ 1u },
                invalidGraph ? 0.0F : 1.0F, rootRotation),
            BuildNode(collisionReference, {}, 1.0F, ownerRotation),
            BuildCollision(3u, targetPointerReference),
            std::move(rigid),
            BuildMopp(),
            primitiveShape ?
                primitiveType == "bhkBoxShape" ?
                    BuildPrimitiveBoxShape() :
            primitiveType == "bhkSphereShape" ?
                    BuildPrimitiveSphereShape() :
                primitiveType == "bhkCapsuleShape" ?
                    BuildPrimitiveCapsuleShape(
                        matchingCapsuleRadii,
                        capsuleRadiusBits,
                        capsuleRadius1Bits,
                        capsuleRadius2Bits) :
                BuildPrimitiveConvexVerticesShape() :
                BuildShape(),
            BuildData(unsupportedNamedMaterial),
        };
        std::vector<std::uint16_t> typeIndices{
            0u, 0u, 1u, 2u, 3u,
            static_cast<std::uint16_t>(primitiveShape ? 6u : 4u), 5u };
        std::vector<std::uint32_t> roots{ 0u };
        if (unrelatedIncomplete) {
            blocks.push_back(BuildNode(
                multipleOwners ? collisionReference : ogc::kNifNoReference));
            typeIndices.push_back(
                multipleOwners ? std::uint16_t{ 0u } :
                    static_cast<std::uint16_t>(primitiveShape ? 7u : 6u));
            if (!multipleOwners) roots.push_back(7u);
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

    void TestCatalogDerivedNativeCapsulePlacementDiagnostic()
    {
        constexpr std::array<float, 9> identity{
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> positiveZQuarterTurn{
            0.0F, -1.0F, 0.0F,
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> tracePositive{
            std::bit_cast<float>(0x3DCCF3BFu),
            std::bit_cast<float>(0xBF7EB702u), 0.0F,
            std::bit_cast<float>(0x3F7EB702u),
            std::bit_cast<float>(0x3DCCF3BFu), 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> unsupported{
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, -1.0F };
        auto source = Source("placement-diagnostic");
        source->entries.emplace(
            "meshes/identity-capsule.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, identity));
        source->entries.emplace(
            "meshes/z90-capsule.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, positiveZQuarterTurn));
        source->entries.emplace(
            "meshes/trace-capsule.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, tracePositive));
        source->entries.emplace(
            "meshes/box.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkBoxShape", false, identity));
        source->entries.emplace(
            "meshes/invalid-radius.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", false, identity));
        source->entries.emplace(
            "meshes/unsupported-ancestor.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, identity, unsupported));
        source->entries.emplace(
            "meshes/unsupported-owner.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, unsupported, identity));
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const std::array requests{
            ogc::NifCollisionAssetRequest{ { 300u }, "identity-capsule.nif" },
            ogc::NifCollisionAssetRequest{ { 301u }, "z90-capsule.nif" },
            ogc::NifCollisionAssetRequest{ { 302u }, "trace-capsule.nif" },
            ogc::NifCollisionAssetRequest{ { 303u }, "box.nif" },
            ogc::NifCollisionAssetRequest{ { 304u }, "invalid-radius.nif" },
            ogc::NifCollisionAssetRequest{
                { 305u }, "unsupported-ancestor.nif" },
            ogc::NifCollisionAssetRequest{ { 306u }, "unsupported-owner.nif" } };
        const auto catalog = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(static_cast<bool>(catalog), "placement diagnostic parser fixture builds");
        const auto diagnostic =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(catalog.catalog);
        Require(
            diagnostic && diagnostic.index.Entries().size() == 7u,
            "catalog-derived placement index builds in catalog order");
        Require(
            diagnostic.index.Counters().assets == 7u &&
                diagnostic.index.Counters().ready == 3u &&
                diagnostic.index.Counters().readyWithSemanticBlockers == 3u &&
                diagnostic.index.Counters().ready <=
                    diagnostic.index.Counters().readyWithSemanticBlockers &&
                diagnostic.index.Counters().primitiveShapeUnsupported == 1u &&
                diagnostic.index.Counters().invalidCapsule == 1u &&
                diagnostic.index.Counters().unsupportedAncestorTransform == 1u &&
                diagnostic.index.Counters().unsupportedOwnerRotation == 1u &&
                diagnostic.index.Counters().refused == 4u &&
                static_cast<std::uint32_t>(
                    diagnostic.index.Counters().combinedSemanticBlockerMask) ==
                    0x1FFu,
            "placement diagnostic counts ready and typed refusal entries");
        for (std::size_t index = 0u;
             index < diagnostic.index.Entries().size(); ++index) {
            const auto& entry = diagnostic.index.Entries()[index];
            const auto& owner = catalog.catalog.Assets()[index].collisionOwners;
            if (!owner.empty() && owner.front().primitiveChain) {
                Require(
                    static_cast<std::uint32_t>(entry.primitiveSemanticBlockers) ==
                        0x1FFu,
                    "primitive semantic blockers survive every diagnostic entry");
            } else {
                Require(
                    entry.primitiveSemanticBlockers ==
                        ogc::NifPrimitiveSemanticBlocker::none,
                    "chainless diagnostic refusal carries no blocker mask");
            }
        }
        for (std::size_t index = 0u; index < 3u; ++index) {
            const auto& owner = catalog.catalog.Assets()[index].collisionOwners[0];
            const auto& chain = *owner.primitiveChain;
            const auto* capsule =
                std::get_if<ogc::NifCapsuleShapeRecord>(&chain.shape);
            Require(capsule != nullptr, "placement fixture retains capsule shape");
            ogc::NativeCapsulePlacementInput input;
            input.vertexA = { capsule->point1[0], capsule->point1[1],
                              capsule->point1[2], 0.0F };
            input.vertexB = { capsule->point2[0], capsule->point2[1],
                              capsule->point2[2], 0.0F };
            input.radius = capsule->radius;
            input.serializedRigidTranslation = chain.rigidBody.translation;
            input.ownerWorldRotation =
                owner.rootToOwnerPath.back().transform.rotation;
            const auto direct =
                ogc::EvaluateNativeCapsulePlacementCandidate(input);
            Require(
                direct && diagnostic.index.Entries()[index].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::ready &&
                    diagnostic.index.Entries()[index].primitiveSemanticBlockers !=
                        ogc::NifPrimitiveSemanticBlocker::none &&
                    diagnostic.index.Entries()[index].placement.status ==
                        direct.status &&
                    diagnostic.index.Entries()[index].placement.vertexA ==
                        direct.vertexA &&
                    diagnostic.index.Entries()[index].placement.vertexB ==
                        direct.vertexB &&
                    diagnostic.index.Entries()[index].placement.radius ==
                        direct.radius &&
                    diagnostic.index.Entries()[index].placement.rigidMotionRotation ==
                        direct.rigidMotionRotation &&
                    diagnostic.index.Entries()[index].placement.rigidMotionTranslation ==
                        direct.rigidMotionTranslation,
                "catalog placement routes exact fields through direct candidate");
        }
        Require(
            diagnostic.index.Entries()[3].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::
                        primitiveShapeUnsupported &&
                !diagnostic.index.Entries()[3].placement &&
                diagnostic.index.Entries()[3].placement.vertexA ==
                    std::array<float, 4>{} &&
                diagnostic.index.Entries()[3].placement.rigidMotionRotation ==
                    std::array<float, 9>{},
            "unsupported primitive has no derived placement output");
        Require(
            diagnostic.index.Entries()[4].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::invalidCapsule &&
            diagnostic.index.Entries()[5].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::
                        unsupportedAncestorTransform &&
                diagnostic.index.Entries()[6].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::
                        unsupportedOwnerRotation &&
                !diagnostic.index.Entries()[4].placement &&
                !diagnostic.index.Entries()[5].placement &&
                !diagnostic.index.Entries()[6].placement,
            "invalid capsule, nonidentity ancestor, and owner refuse without output");
        const auto repeated =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(catalog.catalog);
        Require(
            repeated &&
                repeated.index.Counters().ready == diagnostic.index.Counters().ready &&
                repeated.index.Counters().refused ==
                    diagnostic.index.Counters().refused &&
                repeated.index.Storage().estimatedOwnedBytes ==
                    diagnostic.index.Storage().estimatedOwnedBytes,
            "repeated catalog placement evaluation is deterministic");
        auto limited = ogc::NifNativeCapsulePlacementDiagnosticLimits{};
        limited.maximumAssets = 1u;
        const auto limitedResult =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(catalog.catalog, limited);
        Require(
            !limitedResult && limitedResult.status ==
                ogc::NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit,
            "placement diagnostic asset limit fails transactionally");
        auto pathLimited = ogc::NifNativeCapsulePlacementDiagnosticLimits{};
        pathLimited.maximumPathElements = 1u;
        const auto pathLimitedResult =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(
                catalog.catalog, pathLimited);
        Require(
            pathLimitedResult &&
                pathLimitedResult.index.Counters().ready == 0u &&
                pathLimitedResult.index.Counters().primitiveShapeUnsupported == 1u &&
                pathLimitedResult.index.Counters().ownerPathMalformed == 6u,
            "placement diagnostic path depth is caller-bounded without partial output");
        auto invalidLimits = ogc::NifNativeCapsulePlacementDiagnosticLimits{};
        invalidLimits.maximumRetainedBytes = 0u;
        const auto invalidLimitsResult =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(
                catalog.catalog, invalidLimits);
        Require(
            !invalidLimitsResult && invalidLimitsResult.status ==
                ogc::NifNativeCapsulePlacementDiagnosticBuildStatus::invalidInput,
            "placement diagnostic rejects disabled retention limits");
        auto storageLimited = ogc::NifNativeCapsulePlacementDiagnosticLimits{};
        storageLimited.maximumRetainedBytes =
            (diagnostic.index.Entries().size() - 1u) *
            sizeof(ogc::NifNativeCapsulePlacementDiagnosticEntry);
        const auto storageLimitedResult =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(
                catalog.catalog, storageLimited);
        Require(
            !storageLimitedResult && storageLimitedResult.status ==
                ogc::NifNativeCapsulePlacementDiagnosticBuildStatus::resourceLimit &&
                storageLimitedResult.index.Entries().empty(),
            "placement diagnostic retention budget refuses before partial allocation");
    }

    void TestCapsuleTargetOwnerIdentityContract()
    {
        constexpr std::array<float, 9> identity{
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> z90{
            0.0F, -1.0F, 0.0F,
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> zMinus90{
            0.0F, 1.0F, 0.0F,
            -1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        auto source = Source("target-owner-identity");
        source->entries.emplace(
            "meshes/direct-null-target.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, identity, identity, false, 0u,
                std::nullopt, std::nullopt, std::nullopt,
                ogc::kNifNoReference));
        source->entries.emplace(
            "meshes/direct-owner-target.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, identity, identity, false, 0u,
                std::nullopt, std::nullopt, std::nullopt, 1u));
        source->entries.emplace(
            "meshes/direct-other-target.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, identity, identity, false, 0u,
                std::nullopt, std::nullopt, std::nullopt, 0u));
        source->entries.emplace(
            "meshes/nested-null-target.nif",
            BuildNestedPrimitiveCapsuleNif(
                z90, zMinus90, 1.0F, 1.0F, {}, {},
                ogc::kNifNoReference));
        source->entries.emplace(
            "meshes/nested-owner-target.nif",
            BuildNestedPrimitiveCapsuleNif(
                z90, zMinus90, 1.0F, 1.0F, {}, {}, 2u));
        source->entries.emplace(
            "meshes/nested-other-target.nif",
            BuildNestedPrimitiveCapsuleNif(
                z90, zMinus90, 1.0F, 1.0F, {}, {}, 1u));
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const std::array directRequests{
            ogc::NifCollisionAssetRequest{ { 1200u }, "direct-null-target.nif" },
            ogc::NifCollisionAssetRequest{ { 1201u }, "direct-owner-target.nif" },
            ogc::NifCollisionAssetRequest{ { 1202u }, "direct-other-target.nif" } };
        const auto directCatalog = ogc::BuildNifCollisionAssetCatalog(
            directRequests, sources);
        Require(static_cast<bool>(directCatalog),
            "direct target-owner parser fixture builds");
        const auto direct = ogc::BuildNifNativeCapsulePlacementDiagnostic(
            directCatalog.catalog);
        Require(
            direct && direct.index.Counters().ready == 2u &&
                direct.index.Counters().targetOwnerMismatch == 1u &&
                direct.index.Counters().invalidBlockIdentity == 0u &&
                direct.index.Counters().capsuleTargetNull == 1u &&
                direct.index.Counters().capsuleTargetOwner == 1u &&
                direct.index.Counters().capsuleTargetOtherReachableAvObject == 1u &&
                direct.index.Counters().capsuleTargetOtherAvObject == 0u &&
                direct.index.Counters().refused == 1u,
            "direct null and exact-owner targets are admitted and other targets refuse precisely");
        Require(
            direct.index.Entries()[0].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::ready &&
                direct.index.Entries()[1].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::ready &&
                direct.index.Entries()[2].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::targetOwnerMismatch &&
                direct.index.Entries()[2].placement.vertexA ==
                    std::array<float, 4>{} &&
                direct.index.Entries()[2].placement.rigidMotionRotation ==
                    std::array<float, 9>{},
            "direct target-owner refusal has no derived placement output");

        const std::array nestedRequests{
            ogc::NifCollisionAssetRequest{ { 1210u }, "nested-null-target.nif" },
            ogc::NifCollisionAssetRequest{ { 1211u }, "nested-owner-target.nif" },
            ogc::NifCollisionAssetRequest{ { 1212u }, "nested-other-target.nif" } };
        const auto nestedCatalog = ogc::BuildNifCollisionAssetCatalog(
            nestedRequests, sources);
        Require(static_cast<bool>(nestedCatalog),
            "nested target-owner parser fixture builds");
        const auto nested = ogc::BuildNifNestedCapsulePlacementDiagnostic(
            nestedCatalog.catalog);
        Require(
            nested && nested.index.Counters().ready == 2u &&
                nested.index.Counters().targetOwnerMismatch == 1u &&
                nested.index.Counters().invalidBlockIdentity == 0u &&
                nested.index.Counters().capsuleTargetNull == 1u &&
                nested.index.Counters().capsuleTargetOwner == 1u &&
                nested.index.Counters().capsuleTargetOtherReachableAvObject == 1u &&
                nested.index.Counters().capsuleTargetOtherAvObject == 0u &&
                nested.index.Counters().refused == 1u,
            "nested null and exact-owner targets are admitted and other targets refuse precisely");
        Require(
            nested.index.Entries()[0].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::ready &&
                nested.index.Entries()[1].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::ready &&
                nested.index.Entries()[2].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::targetOwnerMismatch &&
                !nested.index.Entries()[2].composedTransform &&
                nested.index.Entries()[2].placement.vertexA ==
                    std::array<float, 4>{} &&
                nested.index.Entries()[2].placement.rigidMotionRotation ==
                    std::array<float, 9>{},
            "nested target-owner refusal has no derived placement or composition");

        const auto& parsedOwner = directCatalog.catalog.Assets()[0].collisionOwners[0];
        Require(static_cast<bool>(parsedOwner.primitiveChain),
            "target-owner fixture retains primitive chain");
        const auto& parsedChain = *parsedOwner.primitiveChain;
        using IdentityStatus = ogc::NifPrimitiveChainOwnerIdentityStatus;
        Require(
            ogc::ValidateNifPrimitiveChainOwnerIdentity(
                parsedOwner, parsedChain, 5u) == IdentityStatus::valid,
            "shared owner identity validator admits parsed null target");
        auto exactOwnerChain = parsedChain;
        exactOwnerChain.collisionObject.targetPointerReference =
            parsedOwner.ownerBlockIndex;
        Require(
            ogc::ValidateNifPrimitiveChainOwnerIdentity(
                parsedOwner, exactOwnerChain, 5u) == IdentityStatus::valid,
            "shared owner identity validator admits exact parsed owner target");
        auto otherTargetChain = parsedChain;
        otherTargetChain.collisionObject.targetPointerReference = 0u;
        Require(
            ogc::ValidateNifPrimitiveChainOwnerIdentity(
                parsedOwner, otherTargetChain, 5u) ==
                IdentityStatus::targetOwnerMismatch,
            "shared owner identity validator distinguishes another AV target");

        const auto expectBlockRefusal = [&](auto mutate,
                                            const char* message,
                                            std::uint32_t shapeBlock = 5u) {
            auto mutated = parsedChain;
            mutate(mutated);
            Require(
                ogc::ValidateNifPrimitiveChainOwnerIdentity(
                    parsedOwner, mutated, shapeBlock) ==
                    IdentityStatus::invalidBlockIdentity,
                message);
        };
        expectBlockRefusal(
            [&](auto& chain) { chain.collisionObject.blockIndex =
                parsedOwner.ownerBlockIndex; },
            "collision/owner block alias refuses");
        expectBlockRefusal(
            [&](auto& chain) { chain.rigidBody.blockIndex =
                parsedOwner.ownerBlockIndex; },
            "rigid/owner block alias refuses");
        expectBlockRefusal(
            [](auto&) {}, "owner/shape block alias refuses",
            parsedOwner.ownerBlockIndex);
        expectBlockRefusal(
            [&](auto& chain) { chain.collisionObject.blockIndex =
                chain.rigidBody.blockIndex; },
            "collision/rigid block alias refuses");
        expectBlockRefusal(
            [&](auto& chain) { chain.rigidBody.blockIndex = 5u; },
            "rigid/shape block alias refuses");
        expectBlockRefusal(
            [&](auto& chain) { chain.collisionObject.blockIndex = 5u; },
            "collision/shape block alias refuses");
        expectBlockRefusal(
            [&](auto& chain) { chain.ownerBlockIndex = 0u; },
            "chain owner block mismatch refuses");
        expectBlockRefusal(
            [&](auto& chain) { chain.collisionObject.bodyChildReference = 4u; },
            "collision body edge mismatch refuses");
        expectBlockRefusal(
            [&](auto& chain) { chain.rigidBody.shapeChildReference = 4u; },
            "rigid shape edge mismatch refuses");
    }

    void TestNestedCapsulePlacementDiagnostic()
    {
        constexpr std::array<float, 9> identity{
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> z90{
            0.0F, -1.0F, 0.0F,
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> zMinus90{
            0.0F, 1.0F, 0.0F,
            -1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> x90{
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, -1.0F,
            0.0F, 1.0F, 0.0F };
        constexpr std::array<float, 9> xInverseTimesZ90{
            0.0F, -1.0F, 0.0F,
            0.0F, 0.0F, 1.0F,
            -1.0F, 0.0F, 0.0F };
        constexpr std::array<float, 9> reflection{
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, -1.0F };
        const auto negativeZero = [&] {
            auto value = identity;
            value[1] = std::bit_cast<float>(0x80000000u);
            return value;
        }();

        auto source = Source("nested-placement-diagnostic");
        source->entries.emplace(
            "meshes/nested-cancel.nif",
            BuildNestedPrimitiveCapsuleNif(z90, zMinus90));
        source->entries.emplace(
            "meshes/nested-z90.nif",
            BuildNestedPrimitiveCapsuleNif(x90, xInverseTimesZ90));
        source->entries.emplace(
            "meshes/nested-reversed.nif",
            BuildNestedPrimitiveCapsuleNif(xInverseTimesZ90, x90));
        source->entries.emplace(
            "meshes/nested-identity-only.nif",
            BuildNestedPrimitiveCapsuleNif(identity, identity));
        source->entries.emplace(
            "meshes/nested-negative-zero.nif",
            BuildNestedPrimitiveCapsuleNif(negativeZero, identity));
        source->entries.emplace(
            "meshes/nested-reflection.nif",
            BuildNestedPrimitiveCapsuleNif(reflection, identity));
        source->entries.emplace(
            "meshes/nested-translation.nif",
            BuildNestedPrimitiveCapsuleNif(
                z90, zMinus90, 1.0F, 1.0F, { 1.0F, 0.0F, 0.0F }));
        source->entries.emplace(
            "meshes/nested-scale.nif",
            BuildNestedPrimitiveCapsuleNif(z90, zMinus90, 2.0F));
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        std::vector<ogc::NifCollisionAssetRequest> requests{
            ogc::NifCollisionAssetRequest{ { 700u }, "nested-cancel.nif" },
            ogc::NifCollisionAssetRequest{ { 701u }, "nested-z90.nif" },
            ogc::NifCollisionAssetRequest{ { 702u }, "nested-reversed.nif" },
            ogc::NifCollisionAssetRequest{
                { 703u }, "nested-identity-only.nif" },
            ogc::NifCollisionAssetRequest{
                { 704u }, "nested-negative-zero.nif" },
            ogc::NifCollisionAssetRequest{ { 705u }, "nested-reflection.nif" },
            ogc::NifCollisionAssetRequest{
                { 706u }, "nested-translation.nif" },
            ogc::NifCollisionAssetRequest{ { 707u }, "nested-scale.nif" } };
        const auto Matrix = [](const std::array<std::uint32_t, 9>& words) {
            std::array<float, 9> result{};
            for (std::size_t index = 0u; index < words.size(); ++index)
                result[index] = std::bit_cast<float>(words[index]);
            return result;
        };
        constexpr std::array<std::uint32_t, 9> z90Words{
            0u, 0xBF800000u, 0u,
            0x3F800000u, 0u, 0u,
            0u, 0u, 0x3F800000u };
        const std::size_t mutationStart = requests.size();
        std::uint32_t mutationId = 800u;
        for (std::size_t word = 0u; word < z90Words.size(); ++word) {
            for (std::size_t bit = 0u; bit < 32u; ++bit) {
                auto mutated = z90Words;
                mutated[word] ^= std::uint32_t{ 1u } << bit;
                const auto name = "meshes/nested-z90-mutation-" +
                    std::to_string(word) + "-" + std::to_string(bit) + ".nif";
                source->entries.emplace(
                    name,
                    BuildNestedPrimitiveCapsuleNif(
                        Matrix(mutated), xInverseTimesZ90));
                requests.push_back({ { mutationId++ }, name });
            }
        }
        const auto catalog = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(static_cast<bool>(catalog), "nested parser fixture builds");
        const auto diagnostic =
            ogc::BuildNifNestedCapsulePlacementDiagnostic(catalog.catalog);
        Require(
            diagnostic && diagnostic.index.Entries().size() == requests.size(),
            "nested diagnostic evaluates parser-backed assets in order");
        const auto& entries = diagnostic.index.Entries();
        const auto RefusalCounterSum = [](
            const ogc::NifNestedCapsulePlacementDiagnosticCounters& counters) {
            return counters.assetUnavailable + counters.ownerCountMismatch +
                counters.ownerChainNotReady + counters.primitiveChainNotReady +
                counters.primitiveShapeUnsupported + counters.ownerPathUnavailable +
                counters.ownerPathMalformed + counters.nonNestedPath +
                counters.unsupportedPathTransform + counters.sharedCompositionFailure +
                counters.unsupportedComposedRotation + counters.invalidBlockIdentity +
                counters.targetOwnerMismatch +
                counters.invalidCapsule + counters.invalidRigidTranslation +
                counters.placementRefused;
        };
        Require(
            diagnostic.index.Counters().assets ==
                    diagnostic.index.Counters().ready +
                        diagnostic.index.Counters().refused &&
                RefusalCounterSum(diagnostic.index.Counters()) ==
                    diagnostic.index.Counters().refused,
            "nested main counters partition assets and typed refusals exactly");
        Require(
            entries[0].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::ready &&
                entries[1].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::ready &&
                entries[0].composedTransform && entries[1].composedTransform &&
                entries[0].composedTransform->rotation ==
                    std::array<double, 9>{
                        1.0, 0.0, 0.0,
                        0.0, 1.0, 0.0,
                        0.0, 0.0, 1.0 } &&
                entries[1].composedTransform->rotation ==
                    std::array<double, 9>{
                        0.0, -1.0, 0.0,
                        1.0, 0.0, 0.0,
                        0.0, 0.0, 1.0 },
            "nested exact parent-local composition reaches identity and +Z90");
        Require(
            entries[0].primitiveSemanticBlockers !=
                    ogc::NifPrimitiveSemanticBlocker::none &&
                entries[0].placement && entries[1].placement &&
                entries[0].placement.vertexA == entries[1].placement.vertexA &&
                entries[0].placement.radius == entries[1].placement.radius,
            "ready nested values preserve direct capsule fields and blockers");
        Require(
            entries[2].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::
                        unsupportedComposedRotation &&
                entries[3].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::nonNestedPath &&
                entries[4].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::
                        unsupportedPathTransform &&
                entries[5].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::
                        unsupportedPathTransform &&
                entries[6].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::
                        unsupportedPathTransform &&
                entries[7].status ==
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::
                        unsupportedPathTransform,
            "reversed, identity-only, signed-domain, translation, and scale gates refuse");
        for (std::size_t index = mutationStart; index < entries.size(); ++index) {
            Require(
                entries[index].status !=
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::ready,
                "each one-bit mutation of an accepted nested path matrix refuses");
        }
        for (const auto& entry : entries) {
            if (entry.status !=
                ogc::NifNestedCapsulePlacementDiagnosticStatus::ready) {
                Require(
                    !entry.composedTransform && !entry.placement &&
                        entry.placement.vertexA == std::array<float, 4>{} &&
                        entry.placement.vertexB == std::array<float, 4>{} &&
                        entry.placement.radius == 0.0F &&
                        entry.placement.rigidMotionRotation ==
                            std::array<float, 9>{} &&
                        entry.placement.rigidMotionTranslation ==
                            std::array<float, 3>{},
                    "nested refusal has no derived placement or composition");
            } else {
                Require(
                    entry.composedTransform &&
                        entry.primitiveSemanticBlockers !=
                            ogc::NifPrimitiveSemanticBlocker::none,
                    "nested ready entry retains its primitive semantic blockers");
            }
        }
        const auto& firstOwner = catalog.catalog.Assets()[0].collisionOwners[0];
        const auto shared = ogc::ComposeNifNormalizedOwnerTransform(
            firstOwner.rootToOwnerPath, 4096u);
        Require(
            shared && entries[0].composedTransform &&
                shared.transform.rotation == entries[0].composedTransform->rotation &&
                shared.transform.translation ==
                    entries[0].composedTransform->translation,
            "nested diagnostic and owner attachment use the shared composition seam");
        const auto repeated =
            ogc::BuildNifNestedCapsulePlacementDiagnostic(catalog.catalog);
        Require(
            repeated && repeated.index.Counters().ready ==
                    diagnostic.index.Counters().ready &&
                repeated.index.Counters().assets ==
                    repeated.index.Counters().ready +
                        repeated.index.Counters().refused &&
                RefusalCounterSum(repeated.index.Counters()) ==
                    repeated.index.Counters().refused &&
                repeated.index.Counters().combinedSemanticBlockerMask ==
                    diagnostic.index.Counters().combinedSemanticBlockerMask &&
                repeated.index.Storage().estimatedOwnedBytes ==
                    diagnostic.index.Storage().estimatedOwnedBytes,
            "nested diagnostic aggregates are deterministic");
        auto pathLimited = ogc::NifNestedCapsulePlacementDiagnosticLimits{};
        pathLimited.maximumPathElements = 2u;
        const auto limited = ogc::BuildNifNestedCapsulePlacementDiagnostic(
            catalog.catalog, pathLimited);
        Require(
            limited && limited.index.Counters().ownerPathMalformed ==
                requests.size() - limited.index.Counters().assetUnavailable &&
                limited.index.Counters().ownerPathMalformed +
                    limited.index.Counters().assetUnavailable == requests.size() &&
                limited.index.Counters().assets ==
                    limited.index.Counters().ready +
                        limited.index.Counters().refused &&
                RefusalCounterSum(limited.index.Counters()) ==
                    limited.index.Counters().refused,
            "nested diagnostic applies caller path limits transactionally");
        if (limited) {
            for (const auto& entry : limited.index.Entries()) {
                if (entry.status !=
                    ogc::NifNestedCapsulePlacementDiagnosticStatus::ready) {
                    Require(
                        !entry.composedTransform && !entry.placement &&
                            entry.placement.vertexA == std::array<float, 4>{} &&
                            entry.placement.vertexB == std::array<float, 4>{} &&
                            entry.placement.radius == 0.0F &&
                            entry.placement.rigidMotionRotation ==
                                std::array<float, 9>{} &&
                            entry.placement.rigidMotionTranslation ==
                                std::array<float, 3>{},
                        "path-limited refusal has no derived placement or composition");
                }
            }
        }
    }

    void TestNestedDiagnosticTypedRefusalLanes()
    {
        constexpr std::array<float, 9> z90{
            0.0F, -1.0F, 0.0F,
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> zMinus90{
            0.0F, 1.0F, 0.0F,
            -1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        constexpr std::array<float, 9> x90{
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, -1.0F,
            0.0F, 1.0F, 0.0F };
        constexpr std::size_t laneCount = 15u;
        auto source = Source("nested-typed-refusal-lanes");
        std::vector<ogc::NifCollisionAssetRequest> requests;
        for (std::size_t index = 0u; index < laneCount; ++index) {
            const auto name = "meshes/nested-lane-" + std::to_string(index) +
                ".nif";
            source->entries.emplace(
                name, BuildNestedPrimitiveCapsuleNif(z90, zMinus90));
            requests.push_back({ { static_cast<std::uint32_t>(900u + index) },
                name });
        }
        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        auto catalog = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(static_cast<bool>(catalog), "typed nested refusal fixture builds");

        // BuildNifCollisionAssetCatalog intentionally exposes immutable spans.
        // This test mutates only the project-owned decoded metadata in a local
        // catalog result to exercise public diagnostic status lanes that the
        // byte parser cannot construct without weakening its graph gates.
        const auto MutableAsset = [&](std::size_t index)
            -> ogc::NifCollisionAssetEntry& {
            return const_cast<ogc::NifCollisionAssetEntry&>(
                catalog.catalog.Assets()[index]);
        };
        MutableAsset(1u).status = ogc::NifCollisionAssetStatus::assetNotFound;
        MutableAsset(2u).collisionOwners.clear();
        MutableAsset(3u).collisionOwners[0].status =
            ogc::NifCollisionChainStatus::invalidOwner;
        MutableAsset(4u).collisionOwners[0].primitiveStatus =
            ogc::NifCollisionChainStatus::invalidOwner;
        MutableAsset(4u).collisionOwners[0].primitiveChain.reset();
        MutableAsset(5u).collisionOwners[0].primitiveChain->shape =
            ogc::NifBoxShapeRecord{};
        MutableAsset(6u).collisionOwners[0].pathStatus =
            ogc::NifCollisionOwnerPathStatus::unavailable;
        MutableAsset(6u).collisionOwners[0].rootToOwnerPath.clear();
        MutableAsset(7u).collisionOwners[0].rootToOwnerPath.resize(
            ogc::kMaximumNifCollisionAssetCatalogPathElementsPerOwner + 1u);
        MutableAsset(8u).collisionOwners[0].rootToOwnerPath.resize(1u);
        MutableAsset(9u).collisionOwners[0].rootToOwnerPath[0].transform.scale =
            2.0F;
        MutableAsset(10u).collisionOwners[0].rootToOwnerPath[2].transform.rotation =
            x90;
        auto& invalidIdentityOwner = MutableAsset(11u).collisionOwners[0];
        auto* invalidIdentityCapsule = std::get_if<ogc::NifCapsuleShapeRecord>(
            &invalidIdentityOwner.primitiveChain->shape);
        Require(invalidIdentityCapsule != nullptr,
            "identity refusal lane retains a capsule record");
        invalidIdentityCapsule->blockIndex = invalidIdentityOwner.ownerBlockIndex;
        auto& invalidCapsuleOwner = MutableAsset(12u).collisionOwners[0];
        auto* invalidCapsule = std::get_if<ogc::NifCapsuleShapeRecord>(
            &invalidCapsuleOwner.primitiveChain->shape);
        Require(invalidCapsule != nullptr,
            "capsule refusal lane retains a capsule record");
        invalidCapsule->radius = 0.0F;
        MutableAsset(13u).collisionOwners[0].primitiveChain->rigidBody.translation[3] =
            std::bit_cast<float>(0x80000000u);
        MutableAsset(14u).collisionOwners[0].primitiveChain->semanticBlockers =
            ogc::NifPrimitiveSemanticBlocker::none;

        const auto diagnostic =
            ogc::BuildNifNestedCapsulePlacementDiagnostic(catalog.catalog);
        Require(
            diagnostic && diagnostic.index.Entries().size() == laneCount,
            "typed nested refusal lanes evaluate in catalog order");
        using Status = ogc::NifNestedCapsulePlacementDiagnosticStatus;
        const std::array expected{
            Status::ready,
            Status::assetUnavailable,
            Status::ownerCountMismatch,
            Status::ownerChainNotReady,
            Status::primitiveChainNotReady,
            Status::primitiveShapeUnsupported,
            Status::ownerPathUnavailable,
            Status::ownerPathMalformed,
            Status::nonNestedPath,
            Status::unsupportedPathTransform,
            Status::unsupportedComposedRotation,
            Status::invalidBlockIdentity,
            Status::invalidCapsule,
            Status::invalidRigidTranslation,
            Status::placementRefused };
        for (std::size_t index = 0u; index < expected.size(); ++index) {
            Require(
                diagnostic.index.Entries()[index].status == expected[index],
                "each constructible nested refusal lane retains its public status");
        }
        const auto& counters = diagnostic.index.Counters();
        const auto typedRefusals = counters.assetUnavailable +
            counters.ownerCountMismatch + counters.ownerChainNotReady +
            counters.primitiveChainNotReady + counters.primitiveShapeUnsupported +
            counters.ownerPathUnavailable + counters.ownerPathMalformed +
            counters.nonNestedPath + counters.unsupportedPathTransform +
            counters.sharedCompositionFailure + counters.unsupportedComposedRotation +
            counters.invalidBlockIdentity + counters.targetOwnerMismatch +
            counters.invalidCapsule +
            counters.invalidRigidTranslation + counters.placementRefused;
        Require(
            counters.assets == counters.ready + counters.refused &&
                typedRefusals == counters.refused && counters.ready == 1u &&
                counters.refused == laneCount - 1u,
            "typed nested counters partition every refusal lane exactly");
        // Exact signed-permutation, positive-zero, unit-scale inputs are
        // finite by construction, so sharedCompositionFailure is a defensive
        // unreachable status under the strict admission gate.
        Require(
            counters.sharedCompositionFailure == 0u,
            "shared composition failure remains defensive under the exact gate");
        Require(
            counters.assetUnavailable == 1u && counters.ownerCountMismatch == 1u &&
                counters.ownerChainNotReady == 1u &&
                counters.primitiveChainNotReady == 1u &&
                counters.primitiveShapeUnsupported == 1u &&
                counters.ownerPathUnavailable == 1u &&
                counters.ownerPathMalformed == 1u && counters.nonNestedPath == 1u &&
                counters.unsupportedPathTransform == 1u &&
                counters.unsupportedComposedRotation == 1u &&
                counters.invalidBlockIdentity == 1u && counters.invalidCapsule == 1u &&
                counters.invalidRigidTranslation == 1u &&
                counters.placementRefused == 1u,
            "nested typed counters expose one occurrence of every constructible lane");
        for (std::size_t index = 0u; index < laneCount; ++index) {
            const auto& entry = diagnostic.index.Entries()[index];
            if (entry.status == Status::ready) {
                Require(
                    entry.composedTransform && entry.placement &&
                        entry.primitiveSemanticBlockers !=
                            ogc::NifPrimitiveSemanticBlocker::none,
                    "typed ready lane retains composition, placement, and blockers");
            } else {
                Require(
                    !entry.composedTransform && !entry.placement &&
                        entry.placement.vertexA == std::array<float, 4>{} &&
                        entry.placement.vertexB == std::array<float, 4>{} &&
                        entry.placement.radius == 0.0F &&
                        entry.placement.rigidMotionRotation ==
                            std::array<float, 9>{} &&
                        entry.placement.rigidMotionTranslation ==
                            std::array<float, 3>{},
                    "typed refusal lane has no derived placement or composition");
            }
        }
    }

    void TestCatalogPlacementExactRotationGateAndRefusals()
    {
        constexpr std::array<std::uint32_t, 9> traceWords{
            0x3DCCF3BFu, 0xBF7EB702u, 0u,
            0x3F7EB702u, 0x3DCCF3BFu, 0u,
            0u, 0u, 0x3F800000u };
        constexpr std::array<std::uint32_t, 9> identityWords{
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };

        const auto Matrix = [](const std::array<std::uint32_t, 9>& words) {
            std::array<float, 9> result{};
            for (std::size_t index = 0u; index < words.size(); ++index)
                result[index] = std::bit_cast<float>(words[index]);
            return result;
        };
        auto source = Source("placement-exact-gate");
        std::vector<ogc::NifCollisionAssetRequest> requests;
        std::uint32_t nextId = 1000u;
        const auto AddMatrix = [&](std::string name,
                                   const std::array<std::uint32_t, 9>& words) {
            source->entries.emplace(
                name,
                BuildNif(
                    true, false, false, false, false, true,
                    "bhkCapsuleShape", true, Matrix(words)));
            requests.push_back({ { nextId++ }, std::move(name) });
        };

        // Every input bit is checked through the actual NIF parser and catalog
        // before reaching the adapter's exact three-matrix gate.
        const std::size_t firstMutation = requests.size();
        for (std::size_t word = 0u; word < traceWords.size(); ++word) {
            for (std::size_t bit = 0u; bit < 32u; ++bit) {
                auto mutated = traceWords;
                mutated[word] ^= std::uint32_t{ 1u } << bit;
                AddMatrix(
                    "meshes/trace-mutation-" + std::to_string(word) + "-" +
                        std::to_string(bit) + ".nif",
                    mutated);
            }
        }
        const std::size_t firstExtra = requests.size();
        auto negativeZero = traceWords;
        negativeZero[2] = 0x80000000u;
        AddMatrix("meshes/trace-negative-zero.nif", negativeZero);
        auto transposed = traceWords;
        transposed = { traceWords[0], traceWords[3], traceWords[6],
                       traceWords[1], traceWords[4], traceWords[7],
                       traceWords[2], traceWords[5], traceWords[8] };
        AddMatrix("meshes/trace-transposed.nif", transposed);
        auto arbitrary = identityWords;
        arbitrary[0] = 0x40000000u;
        AddMatrix("meshes/trace-arbitrary-finite.nif", arbitrary);
        auto nonFinite = identityWords;
        nonFinite[0] = 0x7F800000u;
        AddMatrix("meshes/trace-nonfinite.nif", nonFinite);

        source->entries.emplace(
            "meshes/trace-no-owner.nif",
            BuildNif(
                false, false, false, false, false, true,
                "bhkCapsuleShape", true, Matrix(traceWords)));
        requests.push_back({ { nextId++ }, "meshes/trace-no-owner.nif" });
        source->entries.emplace(
            "meshes/trace-no-primitive.nif", BuildNif(true));
        requests.push_back({ { nextId++ }, "meshes/trace-no-primitive.nif" });
        source->entries.emplace(
            "meshes/trace-wrong-chain.nif", BuildNif(true, true));
        requests.push_back({ { nextId++ }, "meshes/trace-wrong-chain.nif" });
        source->entries.emplace(
            "meshes/trace-multiple-owners.nif",
            BuildNif(
                true, false, true, false, false, true,
                "bhkCapsuleShape", true, Matrix(identityWords),
                Matrix(identityWords), true));
        requests.push_back({ { nextId++ }, "meshes/trace-multiple-owners.nif" });
        source->entries.emplace(
            "meshes/trace-negative-zero-translation-w.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, Matrix(identityWords),
                Matrix(identityWords), false, 0x80000000u));
        requests.push_back({ { nextId++ }, "meshes/trace-negative-zero-translation-w.nif" });
        source->entries.emplace(
            "meshes/trace-nonzero-translation-w.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, Matrix(identityWords),
                Matrix(identityWords), false, 0x3F800000u));
        requests.push_back({ { nextId++ }, "meshes/trace-nonzero-translation-w.nif" });
        source->entries.emplace(
            "meshes/trace-infinite-translation-w.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, Matrix(identityWords),
                Matrix(identityWords), false, 0x7F800000u));
        requests.push_back({ { nextId++ }, "meshes/trace-infinite-translation-w.nif" });
        source->entries.emplace(
            "meshes/trace-zero-radius.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, Matrix(identityWords),
                Matrix(identityWords), false, 0u, 0u, 0x40500000u,
                0x40500000u));
        requests.push_back({ { nextId++ }, "meshes/trace-zero-radius.nif" });
        source->entries.emplace(
            "meshes/trace-negative-radius.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, Matrix(identityWords),
                Matrix(identityWords), false, 0u, 0xBF800000u,
                0xBF800000u, 0xBF800000u));
        requests.push_back({ { nextId++ }, "meshes/trace-negative-radius.nif" });
        source->entries.emplace(
            "meshes/trace-infinite-radius.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, Matrix(identityWords),
                Matrix(identityWords), false, 0u, 0x7F800000u,
                0x40500000u, 0x40500000u));
        requests.push_back({ { nextId++ }, "meshes/trace-infinite-radius.nif" });
        source->entries.emplace(
            "meshes/trace-radius1-mismatch.nif",
            BuildNif(
                true, false, false, false, false, true,
                "bhkCapsuleShape", true, Matrix(identityWords),
                Matrix(identityWords), false, 0u, 0x40500000u,
                0x3F800000u, 0x40500000u));
        requests.push_back({ { nextId++ }, "meshes/trace-radius1-mismatch.nif" });

        const std::array<ogc::AssetSourcePtr, 1> sources{ source };
        const auto catalog = ogc::BuildNifCollisionAssetCatalog(requests, sources);
        Require(
            catalog && catalog.catalog.Assets().size() == requests.size(),
            "exact rotation-gate parser fixture builds all bounded mutations");
        const auto diagnostic =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(catalog.catalog);
        Require(
            diagnostic && diagnostic.index.Entries().size() == requests.size(),
            "exact rotation-gate adapter evaluates every catalog entry");
        const auto& entries = diagnostic.index.Entries();
        Require(
            diagnostic.index.Counters().ready == 0u &&
                diagnostic.index.Counters().readyWithSemanticBlockers == 0u &&
                diagnostic.index.Counters().refused == requests.size(),
            "all one-bit and adversarial rotations refuse without readiness");
        for (std::size_t index = 0u; index < entries.size(); ++index) {
            const auto& entry = entries[index];
            Require(
                !entry.placement && entry.placement.vertexA ==
                        std::array<float, 4>{} &&
                    entry.placement.vertexB == std::array<float, 4>{} &&
                    entry.placement.radius == 0.0F &&
                    entry.placement.rigidMotionRotation ==
                        std::array<float, 9>{} &&
                    entry.placement.rigidMotionTranslation ==
                        std::array<float, 3>{},
                "every refused rotation has zero derived placement data");
            const auto& owners = catalog.catalog.Assets()[index].collisionOwners;
            if (owners.size() == 1u && owners.front().primitiveChain) {
                Require(
                    static_cast<std::uint32_t>(
                        entry.primitiveSemanticBlockers) == 0x1FFu,
                    "rotation refusal preserves primitive semantic blockers");
            }
        }
        for (std::size_t index = firstMutation;
             index < firstMutation + 9u * 32u; ++index) {
            Require(
                entries[index].status !=
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::ready,
                "each of the 288 matrix bit mutations is refused");
        }
        Require(
            entries[firstExtra].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::unsupportedOwnerRotation &&
                entries[firstExtra].primitiveSemanticBlockers !=
                    ogc::NifPrimitiveSemanticBlocker::none,
            "explicit negative-zero owner lane is refused and annotated");
        Require(
            entries[firstExtra + 1u].status !=
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::ready &&
                entries[firstExtra + 2u].status !=
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::ready &&
                entries[firstExtra + 3u].status !=
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::ready,
            "transpose, arbitrary finite, and nonfinite matrices refuse");
        Require(
            entries[firstExtra + 4u].primitiveSemanticBlockers ==
                ogc::NifPrimitiveSemanticBlocker::none,
            "zero-owner gate is chainless");
        Require(
            entries[firstExtra + 5u].primitiveSemanticBlockers ==
                ogc::NifPrimitiveSemanticBlocker::none,
            "primitive gate is chainless");
        Require(
            entries[firstExtra + 6u].primitiveSemanticBlockers ==
                ogc::NifPrimitiveSemanticBlocker::none,
            "wrong chain gate is chainless");
        Require(
            entries[firstExtra + 7u].primitiveSemanticBlockers !=
                ogc::NifPrimitiveSemanticBlocker::none,
            "multiple-owner gate retains typed blocker state");
        Require(
            entries[firstExtra + 11u].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::invalidCapsule &&
                entries[firstExtra + 12u].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::invalidCapsule &&
                entries[firstExtra + 14u].status ==
                    ogc::NifNativeCapsulePlacementDiagnosticStatus::invalidCapsule,
            "zero, negative, and unequal capsule radii are typed refusals");
        const auto repeated =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(catalog.catalog);
        Require(
            repeated && repeated.index.Counters().assets ==
                    diagnostic.index.Counters().assets &&
                repeated.index.Counters().refused ==
                    diagnostic.index.Counters().refused &&
                repeated.index.Counters().combinedSemanticBlockerMask ==
                    diagnostic.index.Counters().combinedSemanticBlockerMask,
            "repeated exact-gate evaluation preserves deterministic aggregates");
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
    TestCatalogDerivedNativeCapsulePlacementDiagnostic();
    TestCapsuleTargetOwnerIdentityContract();
    TestNestedCapsulePlacementDiagnostic();
    TestNestedDiagnosticTypedRefusalLanes();
    TestCatalogPlacementExactRotationGateAndRefusals();
    TestLocalizedAssetAndChainOutcomes();
    TestFatalInputAndAggregateLimits();
    TestEmptyProvidersAndCanonicalPathLimit();
    std::cout << "All NIF collision asset catalog tests passed\n";
    return EXIT_SUCCESS;
}
