#pragma once

#include "ogc/NifBlockDirectory.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace ogc
{
    struct NifSceneGraphResult;

    inline constexpr std::uint32_t kNifNoReference = 0xFFFFFFFFu;
    // Conservative aggregate decoded-metadata policy, not a NIF format limit.
    inline constexpr std::size_t kMaximumNifSceneGraphStorageBytes =
        8u * 1024u * 1024u;

    enum class NifSceneGraphStatus : std::uint8_t
    {
        ready,
        invalidDirectory,
        invalidStringReference,
        invalidBlockReference,
        excessiveReferenceCount,
        decodedStorageLimit,
        allocationFailure,
        truncatedNodePayload,
        nonFiniteTransform,
        nonFiniteNodeSuffix,
        zeroScaleTransform,
        singularRotationTransform,
        trailingNodePayload,
        invalidChildReferenceType,
        multipleParents,
        duplicateRoot,
        rootHasParent,
        childCycle,
        incompleteUnsupportedTraversal,
    };

    enum class NifSceneNodeKind : std::uint8_t
    {
        niNode,
        bsFadeNode,
        bsLeafAnimNode,
        bsTreeNode,
        niBone,
        bsBlastNode,
        bsDamageStage,
        bsMultiBoundNode,
        bsOrderedNode,
        bsValueNode,
        niBillboardNode,
        niSwitchNode,
        unsupportedKnownNode,
    };

    enum class NifSceneBlockStatus : std::uint8_t
    {
        decodedNode,
        decodedAvObjectPrefixLeaf,
        decodedNodePrefixUnsupportedSuffix,
        unsupportedBlockType,
    };

    struct NifSceneTransform
    {
        std::array<float, 3> translation{};
        // Serialized row-major Matrix3 order.
        std::array<float, 9> rotation{};
        float scale{};
    };

    struct NifSceneAvObject
    {
        std::uint32_t nameStringIndex{ kNifNoReference };
        std::vector<std::uint32_t> extraDataReferences;
        std::uint32_t controllerReference{ kNifNoReference };
        std::uint32_t flags{};
        NifSceneTransform transform;
        std::uint32_t collisionReference{ kNifNoReference };
    };

    struct NifSceneRangeNodeSuffix
    {
        std::uint8_t minimum{};
        std::uint8_t maximum{};
        std::uint8_t current{};
    };

    struct NifSceneMultiBoundNodeSuffix
    {
        // Auxiliary BSMultiBound reference, not a NiNode child/topology edge.
        std::uint32_t multiBoundReference{ kNifNoReference };
        std::uint32_t cullingMode{};
    };

    struct NifSceneOrderedNodeSuffix
    {
        std::array<float, 4> alphaSortBound{};
        // Raw serialized bool byte; no runtime truth-value policy is inferred.
        std::uint8_t isStaticBound{};
    };

    struct NifSceneValueNodeSuffix
    {
        std::int32_t value{};
        std::uint8_t valueFlags{};
    };

    struct NifSceneBillboardNodeSuffix
    {
        std::uint16_t billboardMode{};
    };

    struct NifSceneSwitchNodeSuffix
    {
        std::uint16_t flags{};
        // Raw selector scalar, not a block reference or topology edge.
        std::uint32_t index{};
    };

    using NifSceneNodeSuffix = std::variant<
        NifSceneRangeNodeSuffix,
        NifSceneMultiBoundNodeSuffix,
        NifSceneOrderedNodeSuffix,
        NifSceneValueNodeSuffix,
        NifSceneBillboardNodeSuffix,
        NifSceneSwitchNodeSuffix>;

    struct NifSceneNode
    {
        NifSceneNodeKind kind{ NifSceneNodeKind::niNode };
        std::vector<std::uint32_t> childReferences;
        std::vector<std::uint32_t> effectReferences;
        // Present only for BSTreeNode; empty for the other supported nodes.
        std::vector<std::uint32_t> treeBoneReferences1;
        std::vector<std::uint32_t> treeBoneReferences2;
        // Present for the seven exact canonical-SSE raw subtype layouts. Block
        // status distinguishes exact nodes from unsupported subtype suffixes.
        std::optional<NifSceneNodeSuffix> suffix;
    };

    struct NifSceneBlock
    {
        std::uint32_t index{};
        std::uint16_t typeIndex{};
        NifBlockExtent extent;
        NifSceneBlockStatus status{ NifSceneBlockStatus::unsupportedBlockType };
        std::optional<NifSceneAvObject> avObject;
        std::optional<NifSceneNode> node;
    };

    enum class NifSceneIncompleteReason : std::uint8_t
    {
        unsupportedRoot,
        unsupportedChild,
    };

    struct NifSceneIncompleteReference
    {
        NifSceneIncompleteReason reason{ NifSceneIncompleteReason::unsupportedChild };
        std::uint32_t sourceBlockIndex{ kNifNoReference };
        std::uint32_t targetBlockIndex{};
    };

    class NifSceneGraph
    {
    public:
        [[nodiscard]] std::span<const std::string> BlockTypes() const noexcept;
        [[nodiscard]] std::span<const std::string> Strings() const noexcept;
        [[nodiscard]] std::span<const NifSceneBlock> Blocks() const noexcept;
        [[nodiscard]] std::span<const std::uint32_t> RootIndices() const noexcept;
        // One entry per block; kNifNoReference means no child-array parent.
        [[nodiscard]] std::span<const std::uint32_t> ParentIndices() const noexcept;
        // One byte per block. Only childReferences participate in reachability.
        [[nodiscard]] std::span<const std::uint8_t> ReachableFromRoots() const noexcept;
        [[nodiscard]] std::span<const NifSceneIncompleteReference>
            IncompleteReferences() const noexcept;
        // Relational prefix/parent traversal completeness only. This does not
        // validate AV-object leaf suffixes, interpret node subtype behavior, or
        // imply collision, asset, or scene readiness.
        [[nodiscard]] bool RelationallyComplete() const noexcept;
        [[nodiscard]] const NifSceneBlock* Block(std::size_t index) const noexcept;
        [[nodiscard]] std::size_t InputSize() const noexcept;

    private:
        friend struct NifSceneGraphResult;
        friend NifSceneGraphResult DecodeNifSceneGraph(
            const NifBlockDirectory& directory);

        std::vector<std::string> blockTypes_;
        std::vector<std::string> strings_;
        std::vector<NifSceneBlock> blocks_;
        std::vector<std::uint32_t> rootIndices_;
        std::vector<std::uint32_t> parentIndices_;
        std::vector<std::uint8_t> reachableFromRoots_;
        std::vector<NifSceneIncompleteReference> incompleteReferences_;
        std::size_t inputSize_{};
    };

    struct NifSceneGraphResult
    {
        NifSceneGraphStatus status{ NifSceneGraphStatus::invalidDirectory };
        NifSceneGraph graph;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifSceneGraphStatus::ready;
        }
    };

    // Decodes the common canonical-SSE NiAVObject prefix for the 43 registered
    // AV-object descendants and the common NiNode child/effect arrays for all
    // 19 registered nodes. Twelve node subtype suffixes are fully bounded; the
    // remaining node subtype layouts and all leaf payloads remain opaque.
    // Raw suffix decoding does not interpret visibility, selection, billboard,
    // ordering, value, multibound-culling, collision, or scene semantics.
    [[nodiscard]] NifSceneGraphResult DecodeNifSceneGraph(
        const NifBlockDirectory& directory);
}
