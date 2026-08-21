#include "ogc/NifBlockDirectory.h"
#include "ogc/NifCollisionChain.h"
#include "ogc/NifSceneGraph.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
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
    std::size_t Append(std::vector<std::byte>& bytes, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        const auto offset = bytes.size();
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (value >> (index * 8u)) & static_cast<T>(0xFFu)));
        }
        return offset;
    }

    template <class T>
    void Write(std::vector<std::byte>& bytes, std::size_t offset, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        Require(offset <= bytes.size() && sizeof(T) <= bytes.size() - offset,
            "synthetic write is in bounds");
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes[offset + index] = static_cast<std::byte>(
                (value >> (index * 8u)) & static_cast<T>(0xFFu));
        }
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view text)
    {
        for (const auto character : text)
            bytes.push_back(static_cast<std::byte>(character));
    }

    void AppendSizedText(std::vector<std::byte>& bytes, std::string_view text)
    {
        Append(bytes, static_cast<std::uint32_t>(text.size()));
        AppendText(bytes, text);
    }

    std::size_t AppendFloat(std::vector<std::byte>& bytes, float value)
    {
        return Append(bytes, std::bit_cast<std::uint32_t>(value));
    }

    void AppendVector4(
        std::vector<std::byte>& bytes,
        float first,
        std::vector<std::size_t>* offsets = nullptr)
    {
        for (std::uint32_t index = 0; index < 4u; ++index) {
            const auto offset = AppendFloat(bytes, first + static_cast<float>(index));
            if (offsets) offsets->push_back(offset);
        }
    }

    void AppendCountedU16(
        std::vector<std::byte>& bytes,
        std::initializer_list<std::uint16_t> values)
    {
        Append(bytes, static_cast<std::uint32_t>(values.size()));
        for (const auto value : values) Append(bytes, value);
    }

    struct PayloadSet
    {
        std::vector<std::byte> owner;
        std::vector<std::byte> rigid;
        std::vector<std::byte> shape;
        std::vector<std::byte> collision;
        std::vector<std::byte> data;
        std::vector<std::byte> mopp;
        std::vector<std::byte> otherOwner;
        std::size_t ownerCollisionOffset{};
        std::size_t collisionTargetOffset{};
        std::size_t collisionBodyOffset{};
        std::size_t rigidShapeOffset{};
        std::size_t rigidConstraintCountOffset{};
        std::size_t rigidBooleanOffset{};
        std::size_t rigidFloatOffset{};
        std::size_t shapeTargetOffset{};
        std::size_t shapeDataOffset{};
        std::size_t shapeFloatOffset{};
        std::size_t moppShapeOffset{};
        std::size_t moppFloatOffset{};
        std::size_t dataFloatOffset{};
        std::size_t dataMat32CountOffset{};
        std::size_t dataNamedCountOffset{};
        std::size_t dataChunkVerticesCountOffset{};
        std::size_t dataConvexCountOffset{};
    };

    std::vector<std::byte> BuildNode(std::uint32_t collision)
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        AppendFloat(bytes, 1.0F);
        AppendFloat(bytes, 2.0F);
        AppendFloat(bytes, 3.0F);
        constexpr std::array rotation{
            1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F };
        for (const auto value : rotation) AppendFloat(bytes, value);
        AppendFloat(bytes, 1.0F);
        Append(bytes, collision);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    PayloadSet BuildPayloads()
    {
        PayloadSet result;
        result.owner = BuildNode(3u);
        result.ownerCollisionOffset = 68u;
        result.otherOwner = BuildNode(ogc::kNifNoReference);

        result.collisionTargetOffset = Append(result.collision, std::uint32_t{ 6u });
        Append(result.collision, std::uint16_t{ 0x1234u });
        result.collisionBodyOffset = Append(result.collision, std::uint32_t{ 1u });

        result.rigidShapeOffset = Append(result.rigid, std::uint32_t{ 5u });
        Append(result.rigid, std::uint8_t{ 1u });
        Append(result.rigid, std::uint8_t{ 2u });
        Append(result.rigid, std::uint16_t{ 0x0304u });
        Append(result.rigid, std::uint32_t{ 0xFFFFFFF9u });
        Append(result.rigid, std::uint8_t{ 5u });
        Append(result.rigid, std::uint8_t{ 6u });
        Append(result.rigid, std::uint8_t{ 7u });
        Append(result.rigid, std::uint8_t{ 8u });
        Append(result.rigid, std::uint32_t{ 9u });
        Append(result.rigid, std::uint32_t{ 10u });
        Append(result.rigid, std::uint32_t{ 11u });
        Append(result.rigid, std::uint8_t{ 12u });
        Append(result.rigid, std::uint8_t{ 13u });
        Append(result.rigid, std::uint16_t{ 14u });
        Append(result.rigid, std::uint32_t{ 15u });
        Append(result.rigid, std::uint8_t{ 16u });
        Append(result.rigid, std::uint8_t{ 17u });
        Append(result.rigid, std::uint16_t{ 18u });
        for (std::uint16_t value = 19u; value < 25u; ++value)
            Append(result.rigid, value);
        std::vector<std::size_t> rigidFloats;
        AppendVector4(result.rigid, 25.0F, &rigidFloats);
        AppendVector4(result.rigid, 29.0F, &rigidFloats);
        AppendVector4(result.rigid, 33.0F, &rigidFloats);
        AppendVector4(result.rigid, 37.0F, &rigidFloats);
        for (std::uint32_t index = 0; index < 12u; ++index)
            rigidFloats.push_back(AppendFloat(result.rigid, 41.0F + index));
        AppendVector4(result.rigid, 53.0F, &rigidFloats);
        for (std::uint32_t index = 0; index < 11u; ++index)
            rigidFloats.push_back(AppendFloat(result.rigid, 57.0F + index));
        result.rigidFloatOffset = rigidFloats.front();
        for (std::uint8_t value = 68u; value < 75u; ++value)
            Append(result.rigid, value);
        result.rigidBooleanOffset = Append(result.rigid, std::uint8_t{ 1u });
        Append(result.rigid, std::uint32_t{ 76u });
        Append(result.rigid, std::uint32_t{ 77u });
        Append(result.rigid, std::uint32_t{ 78u });
        result.rigidConstraintCountOffset = Append(result.rigid, std::uint32_t{ 0u });
        Append(result.rigid, std::uint16_t{ 0xCAFEu });
        Require(result.rigid.size() == 250u, "rigid payload is canonical size");

        result.moppShapeOffset = Append(result.mopp, std::uint32_t{ 2u });
        Append(result.mopp, std::uint32_t{ 0x11111111u });
        Append(result.mopp, std::uint32_t{ 0x22222222u });
        Append(result.mopp, std::uint32_t{ 0x33333333u });
        result.moppFloatOffset = AppendFloat(result.mopp, 4.5F);
        Append(result.mopp, std::uint32_t{ 3u });
        AppendVector4(result.mopp, 5.0F);
        Append(result.mopp, std::uint8_t{ 2u });
        Append(result.mopp, std::uint8_t{ 0xA1u });
        Append(result.mopp, std::uint8_t{ 0xB2u });
        Append(result.mopp, std::uint8_t{ 0xC3u });

        result.shapeTargetOffset = Append(result.shape, std::uint32_t{ 0u });
        Append(result.shape, std::uint32_t{ 0x44444444u });
        result.shapeFloatOffset = AppendFloat(result.shape, 0.5F);
        AppendFloat(result.shape, 1.5F);
        AppendVector4(result.shape, 2.0F);
        AppendFloat(result.shape, 6.0F);
        AppendVector4(result.shape, 7.0F);
        result.shapeDataOffset = Append(result.shape, std::uint32_t{ 4u });
        Require(result.shape.size() == 56u, "compressed shape canonical size");

        for (std::uint32_t value = 1u; value <= 4u; ++value)
            Append(result.data, value);
        result.dataFloatOffset = AppendFloat(result.data, 0.25F);
        AppendVector4(result.data, -4.0F);
        AppendVector4(result.data, 4.0F);
        Append(result.data, std::uint8_t{ 5u });
        Append(result.data, std::uint8_t{ 6u });
        result.dataMat32CountOffset = Append(result.data, std::uint32_t{ 1u });
        Append(result.data, std::uint32_t{ 0x12345678u });
        Append(result.data, std::uint32_t{ 1u });
        Append(result.data, std::uint32_t{ 0x0001FFFFu });
        Append(result.data, std::uint32_t{ 1u });
        Append(result.data, std::uint32_t{ 0x000001FFu });
        Append(result.data, std::uint32_t{ 1u });
        Append(result.data, std::uint32_t{ 0xABCDEF01u });
        Append(result.data, std::uint8_t{ 7u });
        Append(result.data, std::uint8_t{ 8u });
        Append(result.data, std::uint16_t{ 9u });
        result.dataNamedCountOffset = Append(result.data, std::uint32_t{ 0u });
        Append(result.data, std::uint32_t{ 1u });
        AppendVector4(result.data, 10.0F);
        AppendVector4(result.data, 14.0F);
        Append(result.data, std::uint32_t{ 1u });
        AppendVector4(result.data, 18.0F);
        Append(result.data, std::uint32_t{ 1u });
        Append(result.data, std::uint16_t{ 1u });
        Append(result.data, std::uint16_t{ 2u });
        Append(result.data, std::uint16_t{ 3u });
        Append(result.data, std::uint32_t{ 0x1234FEDCu });
        Append(result.data, std::uint16_t{ 4u });
        Append(result.data, std::uint32_t{ 1u });
        AppendVector4(result.data, 22.0F);
        Append(result.data, std::uint32_t{ 23u });
        Append(result.data, std::uint16_t{ 24u });
        Append(result.data, std::uint16_t{ 25u });
        result.dataChunkVerticesCountOffset = result.data.size();
        AppendCountedU16(result.data, { 26u });
        AppendCountedU16(result.data, { 27u, 28u });
        AppendCountedU16(result.data, { 29u, 30u, 31u });
        AppendCountedU16(result.data, { 32u, 33u, 34u, 35u });
        result.dataConvexCountOffset = Append(result.data, std::uint32_t{ 0u });
        return result;
    }

    std::vector<std::byte> BuildNif(
        const PayloadSet& payloads,
        std::string rigidType = "bhkRigidBody",
        bool unsupportedOtherRoot = false)
    {
        std::vector<std::string> types{
            "NiNode", std::move(rigidType), "bhkCompressedMeshShape",
            "bhkCollisionObject", "bhkCompressedMeshShapeData",
            "bhkMoppBvTreeShape" };
        if (unsupportedOtherRoot) types.emplace_back("BSWeakReferenceNode");
        const std::vector<std::vector<std::byte>> blocks{
            payloads.owner, payloads.rigid, payloads.shape, payloads.collision,
            payloads.data, payloads.mopp, payloads.otherOwner };
        const std::array<std::uint16_t, 7> typeIndices{
            0u, 1u, 2u, 3u, 4u, 5u,
            static_cast<std::uint16_t>(unsupportedOtherRoot ? 6u : 0u) };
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
        for (const auto type : typeIndices) Append(bytes, type);
        for (const auto& block : blocks)
            Append(bytes, static_cast<std::uint32_t>(block.size()));
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        for (const auto& block : blocks)
            bytes.insert(bytes.end(), block.begin(), block.end());
        Append(bytes, std::uint32_t{ 2u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 6u });
        return bytes;
    }

    ogc::NifCollisionChainResult Decode(
        const PayloadSet& payloads,
        std::string rigidType = "bhkRigidBody",
        bool unsupportedOtherRoot = false)
    {
        const auto bytes = BuildNif(
            payloads, std::move(rigidType), unsupportedOtherRoot);
        const auto directory = ogc::DecodeSseNifBlockDirectory(bytes);
        Require(static_cast<bool>(directory), "synthetic directory decodes");
        const auto graph = ogc::DecodeNifSceneGraph(directory.directory);
        Require(
            graph.status == ogc::NifSceneGraphStatus::ready ||
                graph.status ==
                    ogc::NifSceneGraphStatus::incompleteUnsupportedTraversal,
            "synthetic relational graph decodes or remains explicitly incomplete");
        return ogc::DecodeSseSerializedCollisionChain(
            directory.directory, 0u);
    }

    struct PrimitivePayloadSet
    {
        std::vector<std::byte> owner;
        std::vector<std::byte> collision;
        std::vector<std::byte> rigid;
        std::vector<std::byte> shape;
        std::string shapeType;
        std::size_t rigidShapeOffset{};
    };

    std::vector<std::byte> BuildPrimitiveShape(std::string_view shapeType)
    {
        std::vector<std::byte> bytes;
        Append(bytes, std::uint32_t{ 0x11223344u }); // material
        AppendFloat(bytes, 1.25F); // bhkConvexShape radius
        if (shapeType == "bhkBoxShape") {
            Append(bytes, std::uint64_t{ 0x8877665544332211ull });
            AppendFloat(bytes, 2.0F);
            AppendFloat(bytes, 3.0F);
            AppendFloat(bytes, 4.0F);
            AppendFloat(bytes, 5.0F);
        } else if (shapeType == "bhkSphereShape") {
            // The exact direct sphere leaf has no additional fields.
        } else if (shapeType == "bhkCapsuleShape") {
            Append(bytes, std::uint64_t{ 0x0102030405060708ull });
            AppendFloat(bytes, 2.0F);
            AppendFloat(bytes, 3.0F);
            AppendFloat(bytes, 4.0F);
            AppendFloat(bytes, 0.5F);
            AppendFloat(bytes, 5.0F);
            AppendFloat(bytes, 6.0F);
            AppendFloat(bytes, 7.0F);
            AppendFloat(bytes, 0.75F);
        } else if (shapeType == "bhkConvexVerticesShape") {
            for (std::uint32_t value = 1u; value <= 6u; ++value)
                Append(bytes, value);
            Append(bytes, std::uint32_t{ 2u });
            AppendVector4(bytes, 10.0F);
            AppendVector4(bytes, 20.0F);
            Append(bytes, std::uint32_t{ 1u });
            AppendVector4(bytes, 30.0F);
        }
        return bytes;
    }

    PrimitivePayloadSet BuildPrimitivePayloads(
        std::string shapeType = "bhkBoxShape",
        std::string rigidType = "bhkRigidBody")
    {
        PrimitivePayloadSet result;
        result.shapeType = std::move(shapeType);
        result.owner = BuildNode(2u);
        Append(result.collision, ogc::kNifNoReference);
        Append(result.collision, std::uint16_t{ 0x2468u });
        Append(result.collision, std::uint32_t{ 4u });
        result.rigid = BuildPayloads().rigid;
        result.rigidShapeOffset = 0u;
        Write(result.rigid, result.rigidShapeOffset, std::uint32_t{ 6u });
        result.shape = BuildPrimitiveShape(result.shapeType);
        (void)rigidType;
        return result;
    }

    std::vector<std::byte> BuildPrimitiveNif(
        const PrimitivePayloadSet& payloads,
        std::string rigidType = "bhkRigidBody",
        std::string shapeType = {})
    {
        if (shapeType.empty()) shapeType = payloads.shapeType;
        const std::vector<std::string> types{
            "NiNode", "bhkCollisionObject", std::move(rigidType), shapeType };
        const std::vector<std::vector<std::byte>> blocks{
            payloads.owner,
            BuildNode(ogc::kNifNoReference),
            payloads.collision,
            BuildNode(ogc::kNifNoReference),
            payloads.rigid,
            BuildNode(ogc::kNifNoReference),
            payloads.shape,
        };
        const std::array<std::uint16_t, 7> typeIndices{
            0u, 0u, 1u, 0u, 2u, 0u, 3u };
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

    ogc::NifPrimitiveCollisionChainResult DecodePrimitive(
        const PrimitivePayloadSet& payloads,
        std::string rigidType = "bhkRigidBody",
        std::string shapeType = {})
    {
        const auto bytes = BuildPrimitiveNif(
            payloads, std::move(rigidType), std::move(shapeType));
        const auto directory = ogc::DecodeSseNifBlockDirectory(bytes);
        Require(
            static_cast<bool>(directory),
            "synthetic primitive directory decodes");
        return ogc::DecodeSseSerializedPrimitiveCollisionChain(
            directory.directory, 0u);
    }

    void RequireStatus(
        const PayloadSet& payloads,
        ogc::NifCollisionChainStatus status,
        const char* message)
    {
        const auto result = Decode(payloads);
        Require(!result && result.status == status && !result.error.empty(), message);
    }

    void TestCompleteChainAndRawWidths()
    {
        for (const auto* rigidType : { "bhkRigidBody", "bhkRigidBodyT" }) {
            const auto result = Decode(BuildPayloads(), rigidType);
            Require(result && result.chain, "both rigid-body names decode");
            const auto& chain = *result.chain;
            Require(
                chain.ownerBlockIndex == 0u &&
                    chain.collisionObject.blockIndex == 3u &&
                    chain.rigidBody.blockIndex == 1u &&
                    chain.mopp.blockIndex == 5u &&
                    chain.compressedMeshShape.blockIndex == 2u &&
                    chain.compressedMeshData.blockIndex == 4u,
                "nonadjacent chain indices and type order are preserved");
            Require(
                chain.collisionObject.targetPointerReference == 6u &&
                    chain.compressedMeshShape.targetPointerReference == 0u &&
                    chain.rigidBody.type == rigidType,
                "pointer refs remain distinct and rigid subtype is retained");
            Require(
                chain.rigidBody.worldUnknownInteger == -7 &&
                    chain.rigidBody.forceCollideOntoPpu &&
                    chain.rigidBody.bodyFlags == 0xCAFEu,
                "rigid fixed fields retain signed, Boolean, and suffix widths");
            Require(
                chain.mopp.opaqueData ==
                    (std::vector<std::byte>{ std::byte{ 0xA1 },
                                             std::byte{ 0xB2 },
                                             std::byte{ 0xC3 } }),
                "MOPP bytes remain opaque and owned");
            const auto& data = chain.compressedMeshData;
            Require(
                data.materials16 == std::vector<std::uint32_t>{ 0x0001FFFFu } &&
                    data.materials8 == std::vector<std::uint32_t>{ 0x000001FFu } &&
                    data.materials.size() == 1u && data.transforms.size() == 1u &&
                    data.bigVertices.size() == 1u && data.bigTriangles.size() == 1u &&
                    data.chunks.size() == 1u,
                "serialized material widths and all raw CMSD arrays are retained");
            Require(
                data.bigTriangles[0].material == 0x1234FEDCu &&
                    data.chunks[0].vertices.size() == 1u &&
                    data.chunks[0].indices.size() == 2u &&
                    data.chunks[0].strips.size() == 3u &&
                    data.chunks[0].weldingInformation.size() == 4u,
                "big-triangle and nested chunk widths remain exact");
            Require(
                chain.semanticBlockers != ogc::NifCollisionSemanticBlocker::none,
                "serialized readiness retains mandatory semantic blockers");
        }

        auto opaqueSentinel = BuildPayloads();
        Write(opaqueSentinel.shape, 12u, std::uint32_t{ 0xFFFFFFFFu });
        const auto sentinelResult = Decode(opaqueSentinel);
        Require(
            sentinelResult && sentinelResult.chain &&
                sentinelResult.chain->compressedMeshShape.unknownFloatBits ==
                    0xFFFFFFFFu,
            "opaque compressed-shape unknown bits retain the stock NaN sentinel");
    }

    void TestReferenceAndOwnerValidation()
    {
        auto absent = BuildPayloads();
        Write(absent.owner, absent.ownerCollisionOffset, ogc::kNifNoReference);
        RequireStatus(absent, ogc::NifCollisionChainStatus::absentCollisionAttachment,
            "null owner collision attachment is absent");

        auto nullChild = BuildPayloads();
        Write(nullChild.rigid, nullChild.rigidShapeOffset, ogc::kNifNoReference);
        RequireStatus(nullChild, ogc::NifCollisionChainStatus::nullRequiredReference,
            "null required child fails");

        auto invalid = BuildPayloads();
        Write(invalid.shape, invalid.shapeDataOffset, std::uint32_t{ 99u });
        RequireStatus(invalid, ogc::NifCollisionChainStatus::invalidBlockReference,
            "out-of-range required child fails");

        auto wrong = BuildPayloads();
        Write(wrong.rigid, wrong.rigidShapeOffset, std::uint32_t{ 4u });
        RequireStatus(wrong, ogc::NifCollisionChainStatus::wrongBlockType,
            "wrong child type fails");

        auto cycle = BuildPayloads();
        Write(cycle.collision, cycle.collisionBodyOffset, std::uint32_t{ 3u });
        RequireStatus(cycle, ogc::NifCollisionChainStatus::cyclicRequiredReference,
            "self/cyclic chain index fails before type inference");

        auto nullPointer = BuildPayloads();
        Write(nullPointer.shape, nullPointer.shapeTargetOffset, ogc::kNifNoReference);
        Write(
            nullPointer.collision,
            nullPointer.collisionTargetOffset,
            ogc::kNifNoReference);
        const auto nullPointerResult = Decode(nullPointer);
        Require(
            nullPointerResult && nullPointerResult.chain &&
                nullPointerResult.chain->collisionObject.targetPointerReference ==
                    ogc::kNifNoReference &&
                nullPointerResult.chain->compressedMeshShape.targetPointerReference ==
                    ogc::kNifNoReference,
            "nullable pointer refs are preserved and not treated as child refs");

        const auto unrelatedIncomplete = Decode(
            BuildPayloads(), "bhkRigidBody", true);
        Require(
            unrelatedIncomplete && unrelatedIncomplete.chain,
            "unrelated reachable opaque node suffix does not reject an exact owner chain");

        const auto bytes = BuildNif(BuildPayloads());
        const auto directory = ogc::DecodeSseNifBlockDirectory(bytes);
        const auto graph = ogc::DecodeNifSceneGraph(directory.directory);
        Require(directory && graph, "owner validation fixture decodes");
        const auto invalidOwner = ogc::DecodeSseSerializedCollisionChain(
            directory.directory, 3u);
        Require(
            !invalidOwner &&
                invalidOwner.status == ogc::NifCollisionChainStatus::invalidOwner,
            "explicit owner must be a decoded AV prefix");
        const ogc::NifBlockDirectory emptyDirectory;
        const auto badGraph = ogc::DecodeSseSerializedCollisionChain(
            emptyDirectory, 0u);
        Require(
            !badGraph &&
                badGraph.status == ogc::NifCollisionChainStatus::invalidDirectory,
            "default directory fails before internal relational decoding");
    }

    void TestStrictPayloadFailures()
    {
        const auto complete = BuildPayloads();
        for (std::size_t selected = 0; selected < 5u; ++selected) {
            const auto* payload = selected == 0u ? &complete.collision :
                selected == 1u ? &complete.rigid : selected == 2u ? &complete.mopp :
                selected == 3u ? &complete.shape : &complete.data;
            for (std::size_t size = 0; size < payload->size(); ++size) {
                auto truncated = complete;
                auto* target = selected == 0u ? &truncated.collision :
                    selected == 1u ? &truncated.rigid :
                    selected == 2u ? &truncated.mopp :
                    selected == 3u ? &truncated.shape : &truncated.data;
                target->resize(size);
                const auto result = Decode(truncated);
                Require(
                    !result && result.status !=
                        ogc::NifCollisionChainStatus::serializedReady,
                    "every strict chain-block prefix fails");
            }
            auto trailing = complete;
            auto* target = selected == 0u ? &trailing.collision :
                selected == 1u ? &trailing.rigid :
                selected == 2u ? &trailing.mopp :
                selected == 3u ? &trailing.shape : &trailing.data;
            target->push_back(std::byte{ 0 });
            RequireStatus(trailing, ogc::NifCollisionChainStatus::trailingBlockBytes,
                "each chain block rejects trailing bytes");
        }

        for (const auto selector : { 0u, 1u, 2u, 3u }) {
            auto nonFinite = complete;
            auto* bytes = selector == 0u ? &nonFinite.rigid :
                selector == 1u ? &nonFinite.mopp :
                selector == 2u ? &nonFinite.shape : &nonFinite.data;
            const auto offset = selector == 0u ? nonFinite.rigidFloatOffset :
                selector == 1u ? nonFinite.moppFloatOffset :
                selector == 2u ? nonFinite.shapeFloatOffset :
                                  nonFinite.dataFloatOffset;
            Write(*bytes, offset, std::bit_cast<std::uint32_t>(
                std::numeric_limits<float>::infinity()));
            RequireStatus(nonFinite, ogc::NifCollisionChainStatus::nonFiniteFloat,
                "non-finite scene-use float fails in every payload family");
        }

        auto badBoolean = complete;
        Write(badBoolean.rigid, badBoolean.rigidBooleanOffset, std::uint8_t{ 2u });
        RequireStatus(badBoolean, ogc::NifCollisionChainStatus::invalidBoolean,
            "invalid serialized Boolean encoding fails");

        auto excessive = complete;
        Write(excessive.data, excessive.dataMat32CountOffset,
            std::uint32_t{ ogc::kMaximumNifCollisionArrayElements + 1u });
        RequireStatus(excessive, ogc::NifCollisionChainStatus::excessiveCount,
            "excessive vector count fails before allocation");

        auto excessiveMopp = complete;
        Write(excessiveMopp.mopp, 20u,
            std::uint32_t{ ogc::kMaximumNifMoppBytes + 1u });
        RequireStatus(
            excessiveMopp,
            ogc::NifCollisionChainStatus::excessiveCount,
            "MOPP byte count above the conservative policy fails before allocation");

        auto excessiveChunk = complete;
        Write(
            excessiveChunk.data,
            excessiveChunk.dataChunkVerticesCountOffset,
            std::uint32_t{ ogc::kMaximumNifCollisionChunkElements + 1u });
        RequireStatus(
            excessiveChunk,
            ogc::NifCollisionChainStatus::excessiveCount,
            "nested chunk vector uses the tighter conservative element cap");

        auto aggregate = complete;
        Write(aggregate.mopp, 20u, ogc::kMaximumNifMoppBytes);
        aggregate.mopp.resize(41u + ogc::kMaximumNifMoppBytes, std::byte{ 0 });
        constexpr std::uint32_t kLargeMaterialCount = 800000u;
        Write(
            aggregate.data,
            aggregate.dataMat32CountOffset,
            kLargeMaterialCount);
        aggregate.data.insert(
            aggregate.data.begin() +
                static_cast<std::ptrdiff_t>(aggregate.dataMat32CountOffset + 8u),
            static_cast<std::size_t>(kLargeMaterialCount - 1u) * 4u,
            std::byte{ 0 });
        RequireStatus(
            aggregate,
            ogc::NifCollisionChainStatus::decodedStorageLimit,
            "aggregate owned-storage budget prevents independent-vector amplification");
    }

    void TestExplicitUnsupportedSemanticCounts()
    {
        auto constraints = BuildPayloads();
        Write(constraints.rigid, constraints.rigidConstraintCountOffset,
            std::uint32_t{ 1u });
        constraints.rigid.insert(
            constraints.rigid.end() - 2,
            { std::byte{ 4 }, std::byte{ 0 }, std::byte{ 0 }, std::byte{ 0 } });
        const auto constraintResult = Decode(constraints);
        Require(
            !constraintResult && constraintResult.chain &&
                constraintResult.status ==
                    ogc::NifCollisionChainStatus::unsupportedConstraints,
            "nonzero constraints preserve decoded chain and return unsupported");

        auto named = BuildPayloads();
        Write(named.data, named.dataNamedCountOffset, std::uint32_t{ 1u });
        const auto namedResult = Decode(named);
        Require(
            !namedResult && namedResult.chain &&
                namedResult.status ==
                    ogc::NifCollisionChainStatus::unsupportedNamedMaterials,
            "nonzero named-material count returns precise unsupported status");

        auto convex = BuildPayloads();
        Write(convex.data, convex.dataConvexCountOffset, std::uint32_t{ 1u });
        const auto convexResult = Decode(convex);
        Require(
            !convexResult && convexResult.chain &&
                convexResult.status ==
                    ogc::NifCollisionChainStatus::unsupportedConvexPieces,
            "nonzero convex-piece count returns precise unsupported status");
    }

    void TestDirectPrimitiveShapes()
    {
        for (const auto* rigidType : { "bhkRigidBody", "bhkRigidBodyT" }) {
            for (const auto* shapeType : {
                     "bhkBoxShape", "bhkSphereShape", "bhkCapsuleShape",
                     "bhkConvexVerticesShape" }) {
                const auto result = DecodePrimitive(
                    BuildPrimitivePayloads(shapeType, rigidType), rigidType);
                Require(
                    result && result.chain,
                    "each exact direct primitive and rigid subtype decodes");
                const auto& chain = *result.chain;
                Require(
                    chain.ownerBlockIndex == 0u &&
                        chain.collisionObject.blockIndex == 2u &&
                        chain.rigidBody.blockIndex == 4u &&
                        chain.rigidBody.type == rigidType,
                    "primitive chain preserves non-adjacent prefix indices and subtype");
                Require(
                    chain.collisionObject.targetPointerReference ==
                            ogc::kNifNoReference &&
                        chain.semanticBlockers !=
                            ogc::NifPrimitiveSemanticBlocker::none,
                    "primitive nullable pointer and conservative blockers survive");
                if (shapeType == std::string_view("bhkBoxShape")) {
                    const auto* shape = std::get_if<ogc::NifBoxShapeRecord>(
                        &chain.shape);
                    Require(
                        shape != nullptr && shape->blockIndex == 6u &&
                            shape->material == 0x11223344u &&
                            shape->opaquePadding == 0x8877665544332211ull &&
                            shape->dimensions == ogc::NifCollisionVector3{
                                2.0F, 3.0F, 4.0F } &&
                            shape->radius2 == 5.0F,
                        "box base and leaf fields retain exact serialized values");
                } else if (shapeType == std::string_view("bhkSphereShape")) {
                    const auto* shape = std::get_if<ogc::NifSphereShapeRecord>(
                        &chain.shape);
                    Require(
                        shape != nullptr && shape->material == 0x11223344u &&
                            shape->radius == 1.25F,
                        "sphere retains its exact base-only convex payload");
                } else if (shapeType == std::string_view("bhkCapsuleShape")) {
                    const auto* shape = std::get_if<ogc::NifCapsuleShapeRecord>(
                        &chain.shape);
                    Require(
                        shape != nullptr &&
                            shape->opaquePadding == 0x0102030405060708ull &&
                            shape->point1 == ogc::NifCollisionVector3{
                                2.0F, 3.0F, 4.0F } &&
                            shape->radius1 == 0.5F &&
                            shape->point2 == ogc::NifCollisionVector3{
                                5.0F, 6.0F, 7.0F } &&
                            shape->radius2 == 0.75F,
                        "capsule base, padding, endpoints, and radii are exact");
                } else {
                    const auto* shape = std::get_if<
                        ogc::NifConvexVerticesShapeRecord>(&chain.shape);
                    Require(
                        shape != nullptr && shape->vertsProperty[0] == 1u &&
                            shape->vertsProperty[2] == 3u &&
                            shape->normalsProperty[2] == 6u &&
                            shape->verts.size() == 2u &&
                            shape->normals.size() == 1u &&
                            shape->verts[1][0] == 20.0F &&
                            shape->normals[0][3] == 33.0F,
                        "convex-vertices properties and independent vectors are exact");
                }
            }
        }
    }

    void TestPrimitiveMalformedAndUnsupported()
    {
        struct PrimitiveMalformedCase
        {
            std::string_view shapeType;
            std::size_t nonFiniteOffset;
        };
        constexpr std::array cases{
            PrimitiveMalformedCase{ "bhkBoxShape", 16u },
            PrimitiveMalformedCase{ "bhkSphereShape", 4u },
            PrimitiveMalformedCase{ "bhkCapsuleShape", 16u },
            PrimitiveMalformedCase{ "bhkConvexVerticesShape", 36u },
        };
        for (const auto& testCase : cases) {
            const auto complete = BuildPrimitivePayloads(
                std::string(testCase.shapeType));
            for (std::size_t size = 0u; size < complete.shape.size(); ++size) {
                auto truncated = complete;
                truncated.shape.resize(size);
                const auto result = DecodePrimitive(truncated);
                Require(
                    !result && !result.chain && result.status !=
                        ogc::NifCollisionChainStatus::serializedReady,
                    "every direct primitive payload prefix fails closed without a partial chain");
            }
            auto trailing = complete;
            trailing.shape.push_back(std::byte{ 0 });
            const auto trailingResult = DecodePrimitive(trailing);
            Require(
                !trailingResult && !trailingResult.chain &&
                    trailingResult.status ==
                        ogc::NifCollisionChainStatus::trailingBlockBytes,
                "every direct primitive leaf rejects trailing bytes without a partial chain");

            auto nonFinite = complete;
            Write(nonFinite.shape, testCase.nonFiniteOffset,
                std::bit_cast<std::uint32_t>(
                    std::numeric_limits<float>::infinity()));
            const auto nonFiniteResult = DecodePrimitive(nonFinite);
            Require(
                !nonFiniteResult && !nonFiniteResult.chain &&
                    nonFiniteResult.status ==
                        ogc::NifCollisionChainStatus::nonFiniteFloat,
                "every direct primitive leaf rejects representative non-finite fields");
        }

        const auto complete = BuildPrimitivePayloads("bhkConvexVerticesShape");
        auto excessive = complete;
        Write(excessive.shape, 32u,
            std::uint32_t{ ogc::kMaximumNifPrimitiveVertexElements + 1u });
        const auto excessiveResult = DecodePrimitive(excessive);
        Require(
            !excessiveResult && !excessiveResult.chain &&
                excessiveResult.status ==
                ogc::NifCollisionChainStatus::excessiveCount,
            "convex vertex count is bounded before allocation without a partial chain");

        auto narrow = ogc::NifPrimitiveCollisionDecodeLimits{};
        narrow.maximumVertexElements = 1u;
        const auto narrowResult =
            ogc::DecodeSseSerializedPrimitiveCollisionChain(
                ogc::DecodeSseNifBlockDirectory(
                    BuildPrimitiveNif(complete)).directory,
                0u,
                narrow);
        Require(
            !narrowResult && !narrowResult.chain && narrowResult.status ==
                ogc::NifCollisionChainStatus::excessiveCount,
            "caller-narrowed convex vector cap fails closed without a partial chain");

        const auto wrapper = DecodePrimitive(
            BuildPrimitivePayloads("bhkTransformShape"));
        Require(
            !wrapper && wrapper.status ==
                ogc::NifCollisionChainStatus::unsupportedPrimitiveShapeTopology,
            "shape wrappers remain explicit unsupported topology");
        const auto wrong = DecodePrimitive(
            BuildPrimitivePayloads("UnparsedShape"),
            "bhkRigidBody",
            "UnparsedShape");
        Require(
            !wrong && wrong.status == ogc::NifCollisionChainStatus::wrongBlockType,
            "non-Havok shape reference remains wrong-type rather than guessed");

        auto nullShape = complete;
        Write(nullShape.rigid, 0u, ogc::kNifNoReference);
        const auto nullResult = DecodePrimitive(nullShape);
        Require(
            !nullResult && nullResult.status ==
                ogc::NifCollisionChainStatus::nullRequiredReference,
            "null primitive shape reference fails closed");

        auto validTarget = complete;
        Write(validTarget.collision, 0u, std::uint32_t{ 1u });
        const auto validTargetResult = DecodePrimitive(validTarget);
        Require(
            validTargetResult && validTargetResult.chain &&
                validTargetResult.chain->collisionObject.targetPointerReference == 1u,
            "valid AV target pointer remains distinct from child references");
        auto wrongTarget = complete;
        Write(wrongTarget.collision, 0u, std::uint32_t{ 4u });
        const auto wrongTargetResult = DecodePrimitive(wrongTarget);
        Require(
            !wrongTargetResult && wrongTargetResult.status ==
                ogc::NifCollisionChainStatus::wrongBlockType,
            "collision target pointer rejects a non-AV block");
        auto range = complete;
        Write(range.rigid, 0u, std::uint32_t{ 99u });
        const auto rangeResult = DecodePrimitive(range);
        Require(
            !rangeResult && rangeResult.status ==
                ogc::NifCollisionChainStatus::invalidBlockReference,
            "out-of-range primitive child reference fails closed");
        auto cycle = complete;
        Write(cycle.rigid, 0u, std::uint32_t{ 2u });
        const auto cycleResult = DecodePrimitive(cycle);
        Require(
            !cycleResult && cycleResult.status ==
                ogc::NifCollisionChainStatus::cyclicRequiredReference,
            "primitive child cycle fails before shape decoding");

        auto tinyBudget = ogc::NifPrimitiveCollisionDecodeLimits{};
        tinyBudget.maximumOwnedBytes = 1u;
        const auto budgetResult =
            ogc::DecodeSseSerializedPrimitiveCollisionChain(
                ogc::DecodeSseNifBlockDirectory(
                    BuildPrimitiveNif(complete)).directory,
                0u,
                tinyBudget);
        Require(
            !budgetResult && !budgetResult.chain && budgetResult.status ==
                ogc::NifCollisionChainStatus::decodedStorageLimit,
            "caller-narrowed primitive owned budget fails closed without a partial chain");
    }
}

int main()
{
    TestCompleteChainAndRawWidths();
    TestReferenceAndOwnerValidation();
    TestStrictPayloadFailures();
    TestExplicitUnsupportedSemanticCounts();
    TestDirectPrimitiveShapes();
    TestPrimitiveMalformedAndUnsupported();
    std::cout << "All NIF collision-chain tests passed\n";
    return EXIT_SUCCESS;
}
