#include "ogc/NifBlockDirectory.h"
#include "ogc/NifSceneGraph.h"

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
    std::size_t AppendLittle(std::vector<std::byte>& bytes, T value)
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
    void WriteLittle(std::vector<std::byte>& bytes, std::size_t offset, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        Require(offset <= bytes.size() && sizeof(T) <= bytes.size() - offset,
            "synthetic write is in bounds");
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes[offset + index] = static_cast<std::byte>(
                (value >> (index * 8u)) & static_cast<T>(0xFFu));
        }
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view value)
    {
        for (const auto character : value) {
            bytes.push_back(static_cast<std::byte>(
                static_cast<unsigned char>(character)));
        }
    }

    void AppendSizedText(std::vector<std::byte>& bytes, std::string_view value)
    {
        AppendLittle(bytes, static_cast<std::uint32_t>(value.size()));
        AppendText(bytes, value);
    }

    void AppendFloat(std::vector<std::byte>& bytes, float value)
    {
        AppendLittle(bytes, std::bit_cast<std::uint32_t>(value));
    }

    struct NodePayload
    {
        std::vector<std::byte> bytes;
        std::size_t nameOffset{};
        std::size_t extraCountOffset{};
        std::size_t extraReferenceOffset{};
        std::size_t controllerOffset{};
        std::array<std::size_t, 13> transformOffsets{};
        std::size_t collisionOffset{};
        std::size_t childCountOffset{};
        std::size_t childReferenceOffset{};
        std::size_t effectCountOffset{};
        std::size_t effectReferenceOffset{};
        std::size_t bone1CountOffset{};
        std::size_t bone1ReferenceOffset{};
        std::size_t bone2CountOffset{};
        std::size_t bone2ReferenceOffset{};
    };

    NodePayload BuildNodePayload(
        bool tree,
        std::uint32_t name,
        std::vector<std::uint32_t> extras,
        std::uint32_t controller,
        std::uint32_t collision,
        std::vector<std::uint32_t> children,
        std::vector<std::uint32_t> effects,
        std::vector<std::uint32_t> bones1 = {},
        std::vector<std::uint32_t> bones2 = {})
    {
        NodePayload result;
        auto& bytes = result.bytes;
        result.nameOffset = AppendLittle(bytes, name);
        result.extraCountOffset = AppendLittle(
            bytes,
            static_cast<std::uint32_t>(extras.size()));
        result.extraReferenceOffset = bytes.size();
        for (const auto reference : extras) {
            AppendLittle(bytes, reference);
        }
        result.controllerOffset = AppendLittle(bytes, controller);
        AppendLittle(bytes, std::uint32_t{ 0x12345678u });
        constexpr std::array transformValues{
            0.25F, 1.25F, 2.25F,
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F,
            2.0F,
        };
        for (std::size_t index = 0; index < result.transformOffsets.size(); ++index) {
            result.transformOffsets[index] = bytes.size();
            AppendFloat(bytes, transformValues[index]);
        }
        result.collisionOffset = AppendLittle(bytes, collision);
        result.childCountOffset = AppendLittle(
            bytes,
            static_cast<std::uint32_t>(children.size()));
        result.childReferenceOffset = bytes.size();
        for (const auto reference : children) {
            AppendLittle(bytes, reference);
        }
        result.effectCountOffset = AppendLittle(
            bytes,
            static_cast<std::uint32_t>(effects.size()));
        result.effectReferenceOffset = bytes.size();
        for (const auto reference : effects) {
            AppendLittle(bytes, reference);
        }
        if (tree) {
            result.bone1CountOffset = AppendLittle(
                bytes,
                static_cast<std::uint32_t>(bones1.size()));
            result.bone1ReferenceOffset = bytes.size();
            for (const auto reference : bones1) {
                AppendLittle(bytes, reference);
            }
            result.bone2CountOffset = AppendLittle(
                bytes,
                static_cast<std::uint32_t>(bones2.size()));
            result.bone2ReferenceOffset = bytes.size();
            for (const auto reference : bones2) {
                AppendLittle(bytes, reference);
            }
        }
        return result;
    }

    std::vector<std::byte> BuildNif(
        const std::vector<std::string>& types,
        const std::vector<std::uint16_t>& typeIndices,
        const std::vector<std::vector<std::byte>>& blocks,
        const std::vector<std::string>& strings,
        const std::vector<std::uint32_t>& roots)
    {
        Require(typeIndices.size() == blocks.size(), "synthetic block tables");
        std::vector<std::byte> bytes;
        AppendText(bytes, kHeader);
        AppendLittle(bytes, std::uint32_t{ 0x14020007u });
        AppendLittle(bytes, std::uint8_t{ 1u });
        AppendLittle(bytes, std::uint32_t{ 12u });
        AppendLittle(bytes, static_cast<std::uint32_t>(blocks.size()));
        AppendLittle(bytes, std::uint32_t{ 100u });
        AppendLittle(bytes, std::uint8_t{ 0u });
        AppendLittle(bytes, std::uint8_t{ 0u });
        AppendLittle(bytes, std::uint8_t{ 0u });
        AppendLittle(bytes, static_cast<std::uint16_t>(types.size()));
        for (const auto& type : types) {
            AppendSizedText(bytes, type);
        }
        for (const auto type : typeIndices) {
            AppendLittle(bytes, type);
        }
        for (const auto& block : blocks) {
            AppendLittle(bytes, static_cast<std::uint32_t>(block.size()));
        }
        AppendLittle(bytes, static_cast<std::uint32_t>(strings.size()));
        std::size_t maximumStringLength{};
        for (const auto& string : strings) {
            maximumStringLength = (std::max)(maximumStringLength, string.size());
        }
        AppendLittle(bytes, static_cast<std::uint32_t>(maximumStringLength));
        for (const auto& string : strings) {
            AppendSizedText(bytes, string);
        }
        AppendLittle(bytes, std::uint32_t{ 0u });
        for (const auto& block : blocks) {
            bytes.insert(bytes.end(), block.begin(), block.end());
        }
        AppendLittle(bytes, static_cast<std::uint32_t>(roots.size()));
        for (const auto root : roots) {
            AppendLittle(bytes, root);
        }
        return bytes;
    }

    ogc::NifSceneGraphResult Decode(
        const std::vector<std::string>& types,
        const std::vector<std::uint16_t>& typeIndices,
        const std::vector<std::vector<std::byte>>& blocks,
        const std::vector<std::string>& strings,
        const std::vector<std::uint32_t>& roots)
    {
        const auto bytes = BuildNif(types, typeIndices, blocks, strings, roots);
        const auto directory = ogc::DecodeSseNifBlockDirectory(bytes);
        Require(static_cast<bool>(directory), "synthetic directory decodes");
        return ogc::DecodeNifSceneGraph(directory.directory);
    }

    void RequireStatus(
        const std::vector<std::byte>& payload,
        std::string type,
        ogc::NifSceneGraphStatus expected,
        const char* message)
    {
        const auto result = Decode(
            { std::move(type) },
            { 0u },
            { payload },
            { "node" },
            { 0u });
        Require(!result && result.status == expected && !result.error.empty(), message);
    }

    void TestAllSupportedNodesAndUnsupportedPreservation()
    {
        const auto fade = BuildNodePayload(
            false,
            0u,
            { 4u },
            4u,
            4u,
            { 1u, 2u },
            { 3u, ogc::kNifNoReference });
        const auto leaf = BuildNodePayload(
            false,
            ogc::kNifNoReference,
            {},
            ogc::kNifNoReference,
            ogc::kNifNoReference,
            {},
            {});
        const auto node = BuildNodePayload(
            false,
            1u,
            {},
            ogc::kNifNoReference,
            ogc::kNifNoReference,
            {},
            {});
        const auto tree = BuildNodePayload(
            true,
            0u,
            {},
            ogc::kNifNoReference,
            4u,
            {},
            {},
            { 2u },
            { ogc::kNifNoReference });
        const std::vector<std::byte> opaque{
            std::byte{ 0xA1 },
            std::byte{ 0xB2 },
            std::byte{ 0xC3 },
        };
        const auto bytes = BuildNif(
            { "BSFadeNode", "BSLeafAnimNode", "NiNode", "BSTreeNode",
              "bhkCollisionObject" },
            { 0u, 1u, 2u, 3u, 4u },
            { fade.bytes, leaf.bytes, node.bytes, tree.bytes, opaque },
            { "root", "branch" },
            { 0u, 3u });
        const auto directory = ogc::DecodeSseNifBlockDirectory(bytes);
        Require(static_cast<bool>(directory), "complete directory decodes");
        const auto result = ogc::DecodeNifSceneGraph(directory.directory);
        Require(static_cast<bool>(result), "all four exact node layouts decode");
        const auto& graph = result.graph;
        Require(
            graph.InputSize() == bytes.size() && graph.Blocks().size() == 5u &&
                graph.BlockTypes().size() == 5u && graph.Strings().size() == 2u &&
                graph.RootIndices().size() == 2u &&
                graph.RootIndices()[0] == 0u && graph.RootIndices()[1] == 3u,
            "graph owns exact directory metadata and roots");
        Require(
            graph.RelationallyComplete() && graph.ParentIndices().size() == 5u &&
                graph.ParentIndices()[0] == ogc::kNifNoReference &&
                graph.ParentIndices()[1] == 0u &&
                graph.ParentIndices()[2] == 0u &&
                graph.ParentIndices()[3] == ogc::kNifNoReference &&
                graph.ParentIndices()[4] == ogc::kNifNoReference &&
                graph.ReachableFromRoots()[0] == 1u &&
                graph.ReachableFromRoots()[1] == 1u &&
                graph.ReachableFromRoots()[2] == 1u &&
                graph.ReachableFromRoots()[3] == 1u &&
                graph.ReachableFromRoots()[4] == 0u,
            "derive parent/reachability only from node child arrays");

        const auto* fadeBlock = graph.Block(0u);
        Require(
            fadeBlock && fadeBlock->avObject && fadeBlock->node &&
                fadeBlock->status == ogc::NifSceneBlockStatus::decodedNode &&
                fadeBlock->node->kind == ogc::NifSceneNodeKind::bsFadeNode &&
                fadeBlock->avObject->nameStringIndex == 0u &&
                fadeBlock->avObject->extraDataReferences ==
                    std::vector<std::uint32_t>{ 4u } &&
                fadeBlock->avObject->controllerReference == 4u &&
                fadeBlock->avObject->collisionReference == 4u &&
                fadeBlock->node->childReferences ==
                    (std::vector<std::uint32_t>{ 1u, 2u }) &&
                fadeBlock->node->effectReferences ==
                    (std::vector<std::uint32_t>{
                        3u, ogc::kNifNoReference }),
            "decode NiObjectNET, NiAVObject, children, effects, and collision");
        Require(
            fadeBlock->avObject->flags == 0x12345678u &&
                fadeBlock->avObject->transform.translation[0] == 0.25F &&
                fadeBlock->avObject->transform.translation[2] == 2.25F &&
                fadeBlock->avObject->transform.rotation[0] == 1.0F &&
                fadeBlock->avObject->transform.rotation[8] == 1.0F &&
                fadeBlock->avObject->transform.scale == 2.0F,
            "preserve exact finite row-major transform fields");
        Require(
            graph.Block(1u) && graph.Block(1u)->node &&
                graph.Block(1u)->node->kind ==
                    ogc::NifSceneNodeKind::bsLeafAnimNode &&
                graph.Block(2u) && graph.Block(2u)->node &&
                graph.Block(2u)->node->kind == ogc::NifSceneNodeKind::niNode,
            "decode suffix-free leaf and ordinary node layouts");
        Require(
            graph.Block(3u) && graph.Block(3u)->node &&
                graph.Block(3u)->node->kind == ogc::NifSceneNodeKind::bsTreeNode &&
                graph.Block(3u)->node->treeBoneReferences1 ==
                    std::vector<std::uint32_t>{ 2u } &&
                graph.Block(3u)->node->treeBoneReferences2 ==
                    std::vector<std::uint32_t>{ ogc::kNifNoReference },
            "decode exact BSTreeNode two-array suffix");
        Require(
            graph.Block(4u) && !graph.Block(4u)->avObject &&
                !graph.Block(4u)->node &&
                graph.Block(4u)->status ==
                    ogc::NifSceneBlockStatus::unsupportedBlockType &&
                graph.Block(4u)->extent.dataSize == opaque.size() &&
                !graph.Block(5u),
            "preserve unsupported block metadata without decoding payload");
    }

    void TestEverySupportedPayloadTruncationFails()
    {
        const auto complete = BuildNodePayload(
            false,
            0u,
            { ogc::kNifNoReference },
            ogc::kNifNoReference,
            ogc::kNifNoReference,
            { ogc::kNifNoReference },
            { ogc::kNifNoReference });
        for (std::size_t size = 0; size < complete.bytes.size(); ++size) {
            const std::vector<std::byte> prefix(
                complete.bytes.begin(),
                complete.bytes.begin() + static_cast<std::ptrdiff_t>(size));
            const auto result = Decode(
                { "BSFadeNode" },
                { 0u },
                { prefix },
                { "node" },
                { 0u });
            Require(
                !result &&
                    result.status != ogc::NifSceneGraphStatus::ready &&
                    !result.error.empty(),
                "every supported-node payload prefix fails explicitly");
        }
    }

    void TestReferenceAndStringValidation()
    {
        const auto complete = BuildNodePayload(
            true,
            0u,
            { 0u },
            0u,
            0u,
            { 0u },
            { 0u },
            { 0u },
            { 0u });

        auto badName = complete.bytes;
        WriteLittle(badName, complete.nameOffset, std::uint32_t{ 1u });
        RequireStatus(
            badName,
            "BSTreeNode",
            ogc::NifSceneGraphStatus::invalidStringReference,
            "reject out-of-range node name string index");

        const std::array referenceOffsets{
            complete.extraReferenceOffset,
            complete.controllerOffset,
            complete.collisionOffset,
            complete.childReferenceOffset,
            complete.effectReferenceOffset,
            complete.bone1ReferenceOffset,
            complete.bone2ReferenceOffset,
        };
        for (const auto offset : referenceOffsets) {
            auto badReference = complete.bytes;
            WriteLittle(badReference, offset, std::uint32_t{ 1u });
            RequireStatus(
                badReference,
                "BSTreeNode",
                ogc::NifSceneGraphStatus::invalidBlockReference,
                "reject every out-of-range node reference category");
        }

        auto excessive = complete.bytes;
        WriteLittle(
            excessive,
            complete.extraCountOffset,
            std::uint32_t{ 1024u * 1024u + 1u });
        RequireStatus(
            excessive,
            "BSTreeNode",
            ogc::NifSceneGraphStatus::excessiveReferenceCount,
            "reject reference count above safety limit before allocation");
    }

    NodePayload PlainNode(std::vector<std::uint32_t> children);

    void TestTransformAndExactSubtypeBounds()
    {
        const auto complete = BuildNodePayload(
            false,
            0u,
            {},
            ogc::kNifNoReference,
            ogc::kNifNoReference,
            {},
            {});
        for (const auto offset : complete.transformOffsets) {
            auto nonFinite = complete.bytes;
            WriteLittle(
                nonFinite,
                offset,
                std::bit_cast<std::uint32_t>(
                    std::numeric_limits<float>::quiet_NaN()));
            RequireStatus(
                nonFinite,
                "NiNode",
                ogc::NifSceneGraphStatus::nonFiniteTransform,
                "reject every non-finite transform component");
        }

        auto trailing = complete.bytes;
        trailing.push_back(std::byte{ 0 });
        RequireStatus(
            trailing,
            "BSLeafAnimNode",
            ogc::NifSceneGraphStatus::trailingNodePayload,
            "reject unproven suffix on suffix-free subtype");

        RequireStatus(
            complete.bytes,
            "BSTreeNode",
            ogc::NifSceneGraphStatus::truncatedNodePayload,
            "require exact two-array BSTreeNode suffix");

        const auto unsupportedNodePayload = PlainNode({});
        const auto unsupported = Decode(
            { "NiLODNode" },
            { 0u },
            { unsupportedNodePayload.bytes },
            {},
            { 0u });
        Require(
            !unsupported &&
                unsupported.status ==
                    ogc::NifSceneGraphStatus::incompleteUnsupportedTraversal &&
                unsupported.graph.Block(0u) &&
                unsupported.graph.Block(0u)->avObject &&
                unsupported.graph.Block(0u)->node &&
                unsupported.graph.Block(0u)->node->kind ==
                    ogc::NifSceneNodeKind::unsupportedKnownNode &&
                unsupported.graph.Block(0u)->status ==
                    ogc::NifSceneBlockStatus::decodedNodePrefixUnsupportedSuffix &&
                unsupported.graph.IncompleteReferences().size() == 1u &&
                unsupported.graph.IncompleteReferences()[0].reason ==
                    ogc::NifSceneIncompleteReason::unsupportedRoot,
            "unsupported known-node root remains explicitly incomplete");

        auto zeroScale = complete.bytes;
        WriteLittle(
            zeroScale,
            complete.transformOffsets[12],
            std::bit_cast<std::uint32_t>(0.0F));
        RequireStatus(
            zeroScale,
            "NiNode",
            ogc::NifSceneGraphStatus::zeroScaleTransform,
            "reject an exactly zero transform scale");

        auto singular = complete.bytes;
        WriteLittle(
            singular,
            complete.transformOffsets[3],
            std::bit_cast<std::uint32_t>(0.0F));
        RequireStatus(
            singular,
            "NiNode",
            ogc::NifSceneGraphStatus::singularRotationTransform,
            "reject an exactly singular rotation without an epsilon rule");
    }

    NodePayload PlainNode(std::vector<std::uint32_t> children)
    {
        return BuildNodePayload(
            false,
            ogc::kNifNoReference,
            {},
            ogc::kNifNoReference,
            ogc::kNifNoReference,
            std::move(children),
            {});
    }

    void TestExactReachedNodeSuffixes()
    {
        for (const std::string type : { "BSBlastNode", "BSDamageStage" }) {
            auto payload = PlainNode({}).bytes;
            AppendLittle(payload, std::uint8_t{ 0x12u });
            AppendLittle(payload, std::uint8_t{ 0xA4u });
            AppendLittle(payload, std::uint8_t{ 0x7Fu });
            const auto result = Decode({ type }, { 0u }, { payload }, {}, { 0u });
            const auto* block = result.graph.Block(0u);
            const auto* suffix = block && block->node && block->node->suffix ?
                std::get_if<ogc::NifSceneRangeNodeSuffix>(
                    &*block->node->suffix) :
                nullptr;
            Require(
                result && result.graph.RelationallyComplete() && block &&
                    block->status == ogc::NifSceneBlockStatus::decodedNode &&
                    suffix && suffix->minimum == 0x12u &&
                    suffix->maximum == 0xA4u && suffix->current == 0x7Fu,
                "decode exact inherited BSRangeNode suffix fields");
            Require(
                block->node->kind ==
                    (type == "BSBlastNode" ?
                        ogc::NifSceneNodeKind::bsBlastNode :
                        ogc::NifSceneNodeKind::bsDamageStage),
                "preserve distinct blast and damage-stage node kinds");
        }

        auto multiBoundPayload = PlainNode({}).bytes;
        AppendLittle(multiBoundPayload, std::uint32_t{ 1u });
        AppendLittle(multiBoundPayload, std::uint32_t{ 0xFEEDC0DEu });
        const auto multiBound = Decode(
            { "BSMultiBoundNode", "BSMultiBound" },
            { 0u, 1u },
            { multiBoundPayload, { std::byte{ 0xA5 } } },
            {},
            { 0u });
        const auto* multiBlock = multiBound.graph.Block(0u);
        const auto* multiSuffix =
            multiBlock && multiBlock->node && multiBlock->node->suffix ?
                std::get_if<ogc::NifSceneMultiBoundNodeSuffix>(
                    &*multiBlock->node->suffix) :
                nullptr;
        Require(
            multiBound && multiBound.graph.RelationallyComplete() && multiSuffix &&
                multiSuffix->multiBoundReference == 1u &&
                multiSuffix->cullingMode == 0xFEEDC0DEu &&
                multiBound.graph.ParentIndices()[1] == ogc::kNifNoReference &&
                multiBound.graph.ReachableFromRoots()[1] == 0u,
            "preserve multibound reference and raw culling mode without an edge");

        auto orderedPayload = PlainNode({}).bytes;
        constexpr std::array orderedValues{ -1.5F, 2.25F, 30.0F, -4.0F };
        for (const auto value : orderedValues) {
            AppendFloat(orderedPayload, value);
        }
        AppendLittle(orderedPayload, std::uint8_t{ 0xA5u });
        const auto ordered = Decode(
            { "BSOrderedNode" }, { 0u }, { orderedPayload }, {}, { 0u });
        const auto* orderedBlock = ordered.graph.Block(0u);
        const auto* orderedSuffix =
            orderedBlock && orderedBlock->node && orderedBlock->node->suffix ?
                std::get_if<ogc::NifSceneOrderedNodeSuffix>(
                    &*orderedBlock->node->suffix) :
                nullptr;
        Require(
            ordered && orderedSuffix &&
                orderedSuffix->alphaSortBound == orderedValues &&
                orderedSuffix->isStaticBound == 0xA5u,
            "decode finite alpha-sort bound and preserve raw bool byte");

        auto valuePayload = PlainNode({}).bytes;
        AppendLittle(
            valuePayload,
            std::bit_cast<std::uint32_t>(std::int32_t{ -1234567 }));
        AppendLittle(valuePayload, std::uint8_t{ 0xF3u });
        const auto value = Decode(
            { "BSValueNode" }, { 0u }, { valuePayload }, {}, { 0u });
        const auto* valueBlock = value.graph.Block(0u);
        const auto* valueSuffix =
            valueBlock && valueBlock->node && valueBlock->node->suffix ?
                std::get_if<ogc::NifSceneValueNodeSuffix>(
                    &*valueBlock->node->suffix) :
                nullptr;
        Require(
            value && valueSuffix && valueSuffix->value == -1234567 &&
                valueSuffix->valueFlags == 0xF3u,
            "decode signed BSValueNode value and preserve unknown flag bits");

        auto billboardPayload = PlainNode({}).bytes;
        AppendLittle(billboardPayload, std::uint16_t{ 0xA55Au });
        const auto billboard = Decode(
            { "NiBillboardNode" }, { 0u }, { billboardPayload }, {}, { 0u });
        const auto* billboardBlock = billboard.graph.Block(0u);
        const auto* billboardSuffix =
            billboardBlock && billboardBlock->node && billboardBlock->node->suffix ?
                std::get_if<ogc::NifSceneBillboardNodeSuffix>(
                    &*billboardBlock->node->suffix) :
                nullptr;
        Require(
            billboard && billboardSuffix &&
                billboardSuffix->billboardMode == 0xA55Au,
            "preserve raw NiBillboardNode mode without an enum rule");

        auto switchPayload = PlainNode({}).bytes;
        AppendLittle(switchPayload, std::uint16_t{ 0x5AA5u });
        AppendLittle(switchPayload, std::uint32_t{ 1u });
        const auto switchNode = Decode(
            { "NiSwitchNode", "NiNode" },
            { 0u, 1u },
            { switchPayload, PlainNode({}).bytes },
            {},
            { 0u });
        const auto* switchBlock = switchNode.graph.Block(0u);
        const auto* switchSuffix =
            switchBlock && switchBlock->node && switchBlock->node->suffix ?
                std::get_if<ogc::NifSceneSwitchNodeSuffix>(
                    &*switchBlock->node->suffix) :
                nullptr;
        Require(
            switchNode && switchSuffix && switchSuffix->flags == 0x5AA5u &&
                switchSuffix->index == 1u &&
                switchNode.graph.ParentIndices()[1] == ogc::kNifNoReference &&
                switchNode.graph.ReachableFromRoots()[1] == 0u,
            "preserve switch fields without treating selector as an edge");
    }

    void TestExactReachedNodeSuffixBounds()
    {
        std::vector<std::pair<std::string, std::vector<std::byte>>> suffixes;
        suffixes.push_back({
            "BSBlastNode",
            { std::byte{ 1 }, std::byte{ 2 }, std::byte{ 3 } },
        });
        suffixes.push_back({
            "BSDamageStage",
            { std::byte{ 4 }, std::byte{ 5 }, std::byte{ 6 } },
        });

        std::vector<std::byte> multiBoundSuffix;
        AppendLittle(multiBoundSuffix, ogc::kNifNoReference);
        AppendLittle(multiBoundSuffix, std::uint32_t{ 4u });
        suffixes.push_back({ "BSMultiBoundNode", multiBoundSuffix });

        std::vector<std::byte> orderedSuffix;
        for (const auto value : { 1.0F, 2.0F, 3.0F, 4.0F }) {
            AppendFloat(orderedSuffix, value);
        }
        AppendLittle(orderedSuffix, std::uint8_t{ 1u });
        suffixes.push_back({ "BSOrderedNode", orderedSuffix });

        std::vector<std::byte> valueSuffix;
        AppendLittle(valueSuffix, std::uint32_t{ 0xFFFFFFFFu });
        AppendLittle(valueSuffix, std::uint8_t{ 3u });
        suffixes.push_back({ "BSValueNode", valueSuffix });

        std::vector<std::byte> billboardSuffix;
        AppendLittle(billboardSuffix, std::uint16_t{ 9u });
        suffixes.push_back({ "NiBillboardNode", billboardSuffix });

        std::vector<std::byte> switchSuffix;
        AppendLittle(switchSuffix, std::uint16_t{ 1u });
        AppendLittle(switchSuffix, std::uint32_t{ 0xFFFFFFFFu });
        suffixes.push_back({ "NiSwitchNode", switchSuffix });

        const auto base = PlainNode({}).bytes;
        for (const auto& [type, suffix] : suffixes) {
            for (std::size_t size = 0; size < suffix.size(); ++size) {
                auto payload = base;
                payload.insert(
                    payload.end(),
                    suffix.begin(),
                    suffix.begin() + static_cast<std::ptrdiff_t>(size));
                RequireStatus(
                    payload,
                    type,
                    ogc::NifSceneGraphStatus::truncatedNodePayload,
                    "reject every strict exact-node suffix prefix");
            }
            auto trailing = base;
            trailing.insert(trailing.end(), suffix.begin(), suffix.end());
            trailing.push_back(std::byte{ 0xCC });
            RequireStatus(
                trailing,
                type,
                ogc::NifSceneGraphStatus::trailingNodePayload,
                "reject bytes after every exact node suffix");
        }

        for (std::size_t component = 0; component < 4u; ++component) {
            auto nonFinite = base;
            nonFinite.insert(
                nonFinite.end(), orderedSuffix.begin(), orderedSuffix.end());
            WriteLittle(
                nonFinite,
                base.size() + component * sizeof(std::uint32_t),
                std::bit_cast<std::uint32_t>(
                    std::numeric_limits<float>::infinity()));
            RequireStatus(
                nonFinite,
                "BSOrderedNode",
                ogc::NifSceneGraphStatus::nonFiniteNodeSuffix,
                "reject every non-finite ordered-node bound component");
        }

        auto invalidMultiBound = base;
        AppendLittle(invalidMultiBound, std::uint32_t{ 1u });
        AppendLittle(invalidMultiBound, std::uint32_t{ 0u });
        RequireStatus(
            invalidMultiBound,
            "BSMultiBoundNode",
            ogc::NifSceneGraphStatus::invalidBlockReference,
            "reject an out-of-range multibound reference");

        auto nullMultiBound = base;
        nullMultiBound.insert(
            nullMultiBound.end(),
            multiBoundSuffix.begin(),
            multiBoundSuffix.end());
        const auto nullResult = Decode(
            { "BSMultiBoundNode" },
            { 0u },
            { nullMultiBound },
            {},
            { 0u });
        const auto* nullBlock = nullResult.graph.Block(0u);
        const auto* nullSuffix =
            nullBlock && nullBlock->node && nullBlock->node->suffix ?
                std::get_if<ogc::NifSceneMultiBoundNodeSuffix>(
                    &*nullBlock->node->suffix) :
                nullptr;
        Require(
            nullResult && nullSuffix &&
                nullSuffix->multiBoundReference == ogc::kNifNoReference,
            "accept the canonical null multibound reference");
    }

    void TestRelationalFailuresAndOrphans()
    {
        const auto parent = PlainNode({ 1u });
        const auto child = PlainNode({});

        const auto selfCycle = Decode(
            { "NiNode" }, { 0u }, { PlainNode({ 0u }).bytes }, {}, {});
        Require(
            !selfCycle &&
                selfCycle.status == ogc::NifSceneGraphStatus::childCycle,
            "reject a self child cycle");

        const auto twoCycle = Decode(
            { "NiNode" },
            { 0u, 0u },
            { PlainNode({ 1u }).bytes, PlainNode({ 0u }).bytes },
            {},
            {});
        Require(
            !twoCycle && twoCycle.status == ogc::NifSceneGraphStatus::childCycle,
            "reject a two-node child cycle");

        const auto multipleParents = Decode(
            { "NiNode" },
            { 0u, 0u, 0u },
            { PlainNode({ 2u }).bytes, PlainNode({ 2u }).bytes, child.bytes },
            {},
            { 0u, 1u });
        Require(
            !multipleParents &&
                multipleParents.status ==
                    ogc::NifSceneGraphStatus::multipleParents,
            "reject multiple child-array parent occurrences");

        const auto rootWithParent = Decode(
            { "NiNode" },
            { 0u, 0u },
            { parent.bytes, child.bytes },
            {},
            { 1u });
        Require(
            !rootWithParent &&
                rootWithParent.status == ogc::NifSceneGraphStatus::rootHasParent,
            "reject a root that also has a child-array parent");

        const auto duplicateRoot = Decode(
            { "NiNode" }, { 0u }, { child.bytes }, {}, { 0u, 0u });
        Require(
            !duplicateRoot &&
                duplicateRoot.status == ogc::NifSceneGraphStatus::duplicateRoot,
            "reject duplicate root indices");

        const std::vector<std::byte> opaque{ std::byte{ 1 } };
        const auto nonAvChild = Decode(
            { "NiNode", "bhkCollisionObject" },
            { 0u, 1u },
            { parent.bytes, opaque },
            {},
            { 0u });
        Require(
            !nonAvChild &&
                nonAvChild.status ==
                    ogc::NifSceneGraphStatus::invalidChildReferenceType,
            "reject a known non-NiAVObject child target");

        const auto unsupportedChild = Decode(
            { "NiNode", "NiLODNode" },
            { 0u, 1u },
            { parent.bytes, PlainNode({}).bytes },
            {},
            { 0u });
        Require(
            !unsupportedChild &&
                unsupportedChild.status ==
                    ogc::NifSceneGraphStatus::incompleteUnsupportedTraversal &&
                unsupportedChild.graph.IncompleteReferences().size() == 1u &&
                unsupportedChild.graph.IncompleteReferences()[0].reason ==
                    ogc::NifSceneIncompleteReason::unsupportedChild &&
                unsupportedChild.graph.IncompleteReferences()[0].sourceBlockIndex ==
                    0u &&
                unsupportedChild.graph.IncompleteReferences()[0].targetBlockIndex ==
                    1u && unsupportedChild.graph.ParentIndices()[1] == 0u &&
                unsupportedChild.graph.ReachableFromRoots()[1] == 1u,
            "unsupported child layout is an explicit incomplete blocker");

        const auto unsupportedTraversal = Decode(
            { "NiNode", "NiLODNode" },
            { 0u, 1u, 0u },
            { parent.bytes, PlainNode({ 2u }).bytes, child.bytes },
            {},
            { 0u });
        Require(
            !unsupportedTraversal &&
                unsupportedTraversal.status ==
                    ogc::NifSceneGraphStatus::incompleteUnsupportedTraversal &&
                unsupportedTraversal.graph.ParentIndices()[1] == 0u &&
                unsupportedTraversal.graph.ParentIndices()[2] == 1u &&
                unsupportedTraversal.graph.ReachableFromRoots()[2] == 1u,
            "known unsupported node still contributes exact child-array edges");

        auto leafPayload = PlainNode({}).bytes;
        leafPayload.push_back(std::byte{ 0xA5 });
        const auto avLeaf = Decode(
            { "NiNode", "BSTriShape" },
            { 0u, 1u },
            { parent.bytes, leafPayload },
            {},
            { 0u });
        Require(
            avLeaf && avLeaf.graph.RelationallyComplete() &&
                avLeaf.graph.Block(1u) &&
                avLeaf.graph.Block(1u)->avObject &&
                !avLeaf.graph.Block(1u)->node &&
                avLeaf.graph.Block(1u)->status ==
                    ogc::NifSceneBlockStatus::decodedAvObjectPrefixLeaf &&
                avLeaf.graph.ParentIndices()[1] == 0u &&
                avLeaf.graph.ReachableFromRoots()[1] == 1u,
            "known AV leaf is a valid child target with a decoded common prefix");

        const auto avLeafRoot = Decode(
            { "BSTriShape" },
            { 0u },
            { leafPayload },
            {},
            { 0u });
        Require(
            avLeafRoot && avLeafRoot.graph.RelationallyComplete() &&
                avLeafRoot.graph.Block(0u)->avObject &&
                !avLeafRoot.graph.Block(0u)->node &&
                avLeafRoot.graph.ReachableFromRoots()[0] == 1u,
            "known AV leaf is a valid complete footer root");

        const auto orphan = Decode(
            { "NiNode" },
            { 0u, 0u },
            { child.bytes, child.bytes },
            {},
            { 0u });
        Require(
            orphan && orphan.graph.RelationallyComplete() &&
                orphan.graph.ParentIndices()[1] == ogc::kNifNoReference &&
                orphan.graph.ReachableFromRoots()[0] == 1u &&
                orphan.graph.ReachableFromRoots()[1] == 0u,
            "retain a valid orphan node as explicitly unreachable");
    }

    void TestAggregateSceneGraphStorageLimit()
    {
        const auto referenceCount = static_cast<std::uint32_t>(
            ogc::kMaximumNifSceneGraphStorageBytes /
                (sizeof(std::uint32_t) * 3u) +
            1u);
        Require(
            referenceCount < 1024u * 1024u,
            "aggregate fixture stays below every per-array reference cap");
        std::vector<std::uint32_t> references(
            referenceCount, ogc::kNifNoReference);
        const auto payload = BuildNodePayload(
            false,
            ogc::kNifNoReference,
            references,
            ogc::kNifNoReference,
            ogc::kNifNoReference,
            references,
            references);
        const auto result = Decode(
            { "NiNode" }, { 0u }, { payload.bytes }, {}, { 0u });
        Require(
            !result && result.status ==
                ogc::NifSceneGraphStatus::decodedStorageLimit,
            "individually valid reference arrays share one graph-wide budget");
    }

    void TestDefaultDirectoryIsNotDecodedInput()
    {
        const ogc::NifBlockDirectory directory;
        const auto result = ogc::DecodeNifSceneGraph(directory);
        Require(
            !result &&
                result.status == ogc::NifSceneGraphStatus::invalidDirectory &&
                !result.error.empty() && !result.graph.RelationallyComplete(),
            "reject a public default directory that did not decode input");
    }

    void TestRegisteredAvObjectClassification()
    {
        const std::array leafTypes{
            "BSGeometry", "BSLODTriShape", "BSSegmentedTriShape",
            "BSStripParticleSystem", "NiAmbientLight", "NiAutoNormalParticles",
            "NiCamera", "NiDirectionalLight", "NiLines",
            "NiMeshParticleSystem", "NiParticleMeshes", "NiParticleSystem",
            "NiParticles", "NiPointLight", "NiRotatingParticles",
            "NiScreenElements", "NiSpotLight", "NiTextureEffect", "NiTriShape",
            "NiTriStrips", "BSTriShape", "BSSubIndexTriShape",
            "BSMeshLODTriShape", "BSDynamicTriShape",
        };
        auto leafPayload = PlainNode({}).bytes;
        leafPayload.push_back(std::byte{ 0xA5 });
        for (const std::string_view type : leafTypes) {
            const auto result = Decode(
                { std::string(type) }, { 0u }, { leafPayload }, {}, { 0u });
            Require(
                result && result.graph.RelationallyComplete() &&
                    result.graph.Block(0u) && result.graph.Block(0u)->avObject &&
                    !result.graph.Block(0u)->node &&
                    result.graph.Block(0u)->status ==
                        ogc::NifSceneBlockStatus::decodedAvObjectPrefixLeaf,
                "all 24 registered AV leaves decode only their common prefix");
        }

        const std::array nodeTypes{
            "BSDebrisNode", "BSDistantObjectInstancedNode", "BSFaceGenNiNode",
            "BSMasterParticleSystem", "BSWeakReferenceNode", "NiLODNode",
            "NiSortAdjustNode",
        };
        const auto nodePayload = PlainNode({}).bytes;
        for (const std::string_view type : nodeTypes) {
            const auto result = Decode(
                { std::string(type) }, { 0u }, { nodePayload }, {}, { 0u });
            Require(
                !result &&
                    result.status ==
                        ogc::NifSceneGraphStatus::incompleteUnsupportedTraversal &&
                    result.graph.Block(0u) && result.graph.Block(0u)->avObject &&
                    result.graph.Block(0u)->node &&
                    result.graph.Block(0u)->status ==
                        ogc::NifSceneBlockStatus::
                            decodedNodePrefixUnsupportedSuffix,
                "the seven remaining registered node subtypes retain child edges but "
                "remain suffix-incomplete");
        }

        const auto bone = Decode(
            { "NiBone" }, { 0u }, { nodePayload }, {}, { 0u });
        Require(
            bone && bone.graph.RelationallyComplete() &&
                bone.graph.Block(0u) && bone.graph.Block(0u)->node &&
                bone.graph.Block(0u)->node->kind == ogc::NifSceneNodeKind::niBone &&
                bone.graph.Block(0u)->status ==
                    ogc::NifSceneBlockStatus::decodedNode,
            "NiBone uses the exact suffix-free NiNode serialization");

        const auto unknownBhk = Decode(
            { "NiNode", "bhkUnknownCustomType" },
            { 0u, 1u },
            { PlainNode({ 1u }).bytes, { std::byte{ 0x01 } } },
            {},
            { 0u });
        Require(
            !unknownBhk &&
                unknownBhk.status ==
                    ogc::NifSceneGraphStatus::incompleteUnsupportedTraversal,
            "unknown bhk-like names remain unresolved rather than inferred non-AV");
    }
}

int main()
{
    TestAllSupportedNodesAndUnsupportedPreservation();
    TestEverySupportedPayloadTruncationFails();
    TestReferenceAndStringValidation();
    TestTransformAndExactSubtypeBounds();
    TestExactReachedNodeSuffixes();
    TestExactReachedNodeSuffixBounds();
    TestRelationalFailuresAndOrphans();
    TestAggregateSceneGraphStorageLimit();
    TestDefaultDirectoryIsNotDecodedInput();
    TestRegisteredAvObjectClassification();
    std::cout << "All NIF scene-graph tests passed\n";
    return EXIT_SUCCESS;
}
