#include "ogc/NifSceneGraph.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <new>
#include <string_view>
#include <type_traits>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kMaximumReferences = 1024u * 1024u;

        class StorageBudget
        {
        public:
            [[nodiscard]] NifSceneGraphStatus Consume(
                std::size_t bytes) noexcept
            {
                if (bytes > kMaximumNifSceneGraphStorageBytes - used_) {
                    return NifSceneGraphStatus::decodedStorageLimit;
                }
                used_ += bytes;
                return NifSceneGraphStatus::ready;
            }

        private:
            std::size_t used_{};
        };

        [[nodiscard]] NifSceneGraphResult Failure(
            NifSceneGraphStatus status,
            std::string error)
        {
            return { status, {}, std::move(error) };
        }

        [[nodiscard]] bool IsKnownNonAvObjectType(
            std::string_view type) noexcept
        {
            constexpr std::array values{
                std::string_view("NiCollisionObject"),
                std::string_view("bhkBallAndSocketConstraint"),
                std::string_view("bhkBallSocketConstraintChain"),
                std::string_view("bhkBreakableConstraint"),
                std::string_view("bhkBoxShape"),
                std::string_view("bhkCapsuleShape"),
                std::string_view("bhkCollisionObject"),
                std::string_view("bhkCompressedMeshShape"),
                std::string_view("bhkCompressedMeshShapeData"),
                std::string_view("bhkConvexTransformShape"),
                std::string_view("bhkConvexVerticesShape"),
                std::string_view("bhkHingeConstraint"),
                std::string_view("bhkLimitedHingeConstraint"),
                std::string_view("bhkListShape"),
                std::string_view("bhkMoppBvTreeShape"),
                std::string_view("bhkNiTriStripsShape"),
                std::string_view("bhkRagdollConstraint"),
                std::string_view("bhkRigidBody"),
                std::string_view("bhkRigidBodyT"),
                std::string_view("bhkSPCollisionObject"),
                std::string_view("bhkSimpleShapePhantom"),
                std::string_view("bhkSphereShape"),
                std::string_view("bhkTransformShape"),
            };
            for (const auto candidate : values) {
                if (candidate == type) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] bool MultiplyChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left != 0u &&
                right > (std::numeric_limits<std::size_t>::max)() / left) {
                return false;
            }
            result = left * right;
            return true;
        }

        class Cursor
        {
        public:
            explicit Cursor(std::span<const std::byte> bytes) : bytes_(bytes) {}

            template <class T>
            [[nodiscard]] bool Read(T& value) noexcept
            {
                static_assert(std::is_unsigned_v<T>);
                if (Remaining() < sizeof(T)) {
                    return false;
                }
                value = 0;
                for (std::size_t index = 0; index < sizeof(T); ++index) {
                    value |= static_cast<T>(
                        std::to_integer<unsigned char>(bytes_[position_ + index]))
                        << (index * 8u);
                }
                position_ += sizeof(T);
                return true;
            }

            [[nodiscard]] std::size_t Remaining() const noexcept
            {
                return bytes_.size() - position_;
            }

            [[nodiscard]] bool AtEnd() const noexcept
            {
                return position_ == bytes_.size();
            }

        private:
            std::span<const std::byte> bytes_;
            std::size_t position_{};
        };

        [[nodiscard]] bool ValidBlockReference(
            std::uint32_t reference,
            std::size_t blockCount) noexcept
        {
            return reference == kNifNoReference || reference < blockCount;
        }

        [[nodiscard]] NifSceneGraphStatus ReadBlockReference(
            Cursor& cursor,
            std::size_t blockCount,
            std::uint32_t& reference) noexcept
        {
            if (!cursor.Read(reference)) {
                return NifSceneGraphStatus::truncatedNodePayload;
            }
            return ValidBlockReference(reference, blockCount) ?
                NifSceneGraphStatus::ready :
                NifSceneGraphStatus::invalidBlockReference;
        }

        [[nodiscard]] NifSceneGraphStatus ReadBlockReferences(
            Cursor& cursor,
            std::size_t blockCount,
            std::vector<std::uint32_t>& references,
            StorageBudget& budget)
        {
            std::uint32_t count{};
            if (!cursor.Read(count)) {
                return NifSceneGraphStatus::truncatedNodePayload;
            }
            if (count > kMaximumReferences) {
                return NifSceneGraphStatus::excessiveReferenceCount;
            }
            std::size_t referenceBytes{};
            if (!MultiplyChecked(count, sizeof(std::uint32_t), referenceBytes) ||
                referenceBytes > cursor.Remaining()) {
                return NifSceneGraphStatus::truncatedNodePayload;
            }
            const auto budgetStatus = budget.Consume(referenceBytes);
            if (budgetStatus != NifSceneGraphStatus::ready) {
                return budgetStatus;
            }
            references.clear();
            references.reserve(count);
            for (std::uint32_t index = 0; index < count; ++index) {
                std::uint32_t reference{};
                const auto status = ReadBlockReference(
                    cursor,
                    blockCount,
                    reference);
                if (status != NifSceneGraphStatus::ready) {
                    return status;
                }
                references.push_back(reference);
            }
            return NifSceneGraphStatus::ready;
        }

        [[nodiscard]] NifSceneGraphStatus ReadFloat(
            Cursor& cursor,
            float& value) noexcept
        {
            std::uint32_t bits{};
            if (!cursor.Read(bits)) {
                return NifSceneGraphStatus::truncatedNodePayload;
            }
            value = std::bit_cast<float>(bits);
            return std::isfinite(value) ?
                NifSceneGraphStatus::ready :
                NifSceneGraphStatus::nonFiniteTransform;
        }

        [[nodiscard]] NifSceneGraphStatus ReadSuffixFloat(
            Cursor& cursor,
            float& value) noexcept
        {
            std::uint32_t bits{};
            if (!cursor.Read(bits)) {
                return NifSceneGraphStatus::truncatedNodePayload;
            }
            value = std::bit_cast<float>(bits);
            return std::isfinite(value) ?
                NifSceneGraphStatus::ready :
                NifSceneGraphStatus::nonFiniteNodeSuffix;
        }

        [[nodiscard]] std::optional<NifSceneNodeKind> NodeKind(
            std::string_view type) noexcept
        {
            if (type == "NiNode") {
                return NifSceneNodeKind::niNode;
            }
            if (type == "BSFadeNode") {
                return NifSceneNodeKind::bsFadeNode;
            }
            if (type == "BSLeafAnimNode") {
                return NifSceneNodeKind::bsLeafAnimNode;
            }
            if (type == "BSTreeNode") {
                return NifSceneNodeKind::bsTreeNode;
            }
            if (type == "NiBone") {
                return NifSceneNodeKind::niBone;
            }
            if (type == "BSBlastNode") {
                return NifSceneNodeKind::bsBlastNode;
            }
            if (type == "BSDamageStage") {
                return NifSceneNodeKind::bsDamageStage;
            }
            if (type == "BSMultiBoundNode") {
                return NifSceneNodeKind::bsMultiBoundNode;
            }
            if (type == "BSOrderedNode") {
                return NifSceneNodeKind::bsOrderedNode;
            }
            if (type == "BSValueNode") {
                return NifSceneNodeKind::bsValueNode;
            }
            if (type == "NiBillboardNode") {
                return NifSceneNodeKind::niBillboardNode;
            }
            if (type == "NiSwitchNode") {
                return NifSceneNodeKind::niSwitchNode;
            }
            return std::nullopt;
        }

        template <std::size_t Size>
        [[nodiscard]] bool Contains(
            const std::array<std::string_view, Size>& values,
            std::string_view value) noexcept
        {
            for (const auto candidate : values) {
                if (candidate == value) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] bool IsKnownAvObjectLeaf(
            std::string_view type) noexcept
        {
            constexpr std::array values{
                std::string_view("BSGeometry"),
                std::string_view("BSLODTriShape"),
                std::string_view("BSSegmentedTriShape"),
                std::string_view("BSStripParticleSystem"),
                std::string_view("NiAmbientLight"),
                std::string_view("NiAutoNormalParticles"),
                std::string_view("NiCamera"),
                std::string_view("NiDirectionalLight"),
                std::string_view("NiLines"),
                std::string_view("NiMeshParticleSystem"),
                std::string_view("NiParticleMeshes"),
                std::string_view("NiParticleSystem"),
                std::string_view("NiParticles"),
                std::string_view("NiPointLight"),
                std::string_view("NiRotatingParticles"),
                std::string_view("NiScreenElements"),
                std::string_view("NiSpotLight"),
                std::string_view("NiTextureEffect"),
                std::string_view("NiTriShape"),
                std::string_view("NiTriStrips"),
                std::string_view("BSTriShape"),
                std::string_view("BSSubIndexTriShape"),
                std::string_view("BSMeshLODTriShape"),
                std::string_view("BSDynamicTriShape"),
            };
            return Contains(values, type);
        }

        [[nodiscard]] bool IsKnownUnsupportedAvObjectNode(
            std::string_view type) noexcept
        {
            constexpr std::array values{
                std::string_view("BSDebrisNode"),
                std::string_view("BSDistantObjectInstancedNode"),
                std::string_view("BSFaceGenNiNode"),
                std::string_view("BSMasterParticleSystem"),
                std::string_view("BSWeakReferenceNode"),
                std::string_view("NiLODNode"),
                std::string_view("NiSortAdjustNode"),
            };
            return Contains(values, type);
        }

        [[nodiscard]] NifSceneGraphStatus DecodeAvObject(
            Cursor& cursor,
            std::size_t stringCount,
            std::size_t blockCount,
            NifSceneAvObject& object,
            StorageBudget& budget)
        {
            if (!cursor.Read(object.nameStringIndex)) {
                return NifSceneGraphStatus::truncatedNodePayload;
            }
            if (object.nameStringIndex != kNifNoReference &&
                object.nameStringIndex >= stringCount) {
                return NifSceneGraphStatus::invalidStringReference;
            }
            auto status = ReadBlockReferences(
                cursor,
                blockCount,
                object.extraDataReferences,
                budget);
            if (status != NifSceneGraphStatus::ready) {
                return status;
            }
            status = ReadBlockReference(
                cursor,
                blockCount,
                object.controllerReference);
            if (status != NifSceneGraphStatus::ready ||
                !cursor.Read(object.flags)) {
                return status == NifSceneGraphStatus::ready ?
                    NifSceneGraphStatus::truncatedNodePayload : status;
            }
            for (auto& value : object.transform.translation) {
                status = ReadFloat(cursor, value);
                if (status != NifSceneGraphStatus::ready) {
                    return status;
                }
            }
            for (auto& value : object.transform.rotation) {
                status = ReadFloat(cursor, value);
                if (status != NifSceneGraphStatus::ready) {
                    return status;
                }
            }
            status = ReadFloat(cursor, object.transform.scale);
            if (status != NifSceneGraphStatus::ready) {
                return status;
            }
            if (object.transform.scale == 0.0F) {
                return NifSceneGraphStatus::zeroScaleTransform;
            }
            const auto& matrix = object.transform.rotation;
            const double determinant =
                static_cast<double>(matrix[0]) *
                    (static_cast<double>(matrix[4]) * matrix[8] -
                     static_cast<double>(matrix[5]) * matrix[7]) -
                static_cast<double>(matrix[1]) *
                    (static_cast<double>(matrix[3]) * matrix[8] -
                     static_cast<double>(matrix[5]) * matrix[6]) +
                static_cast<double>(matrix[2]) *
                    (static_cast<double>(matrix[3]) * matrix[7] -
                     static_cast<double>(matrix[4]) * matrix[6]);
            if (determinant == 0.0) {
                return NifSceneGraphStatus::singularRotationTransform;
            }
            return ReadBlockReference(
                cursor,
                blockCount,
                object.collisionReference);
        }

        [[nodiscard]] NifSceneGraphStatus DecodeNode(
            std::span<const std::byte> bytes,
            NifSceneNodeKind kind,
            std::size_t stringCount,
            std::size_t blockCount,
            NifSceneAvObject& object,
            NifSceneNode& node,
            bool requireExactSuffix,
            StorageBudget& budget)
        {
            node.kind = kind;
            Cursor cursor(bytes);
            auto status = DecodeAvObject(
                cursor,
                stringCount,
                blockCount,
                object,
                budget);
            if (status != NifSceneGraphStatus::ready) {
                return status;
            }
            status = ReadBlockReferences(
                cursor,
                blockCount,
                node.childReferences,
                budget);
            if (status != NifSceneGraphStatus::ready) {
                return status;
            }
            status = ReadBlockReferences(
                cursor,
                blockCount,
                node.effectReferences,
                budget);
            if (status != NifSceneGraphStatus::ready) {
                return status;
            }
            if (kind == NifSceneNodeKind::bsTreeNode) {
                status = ReadBlockReferences(
                    cursor,
                    blockCount,
                    node.treeBoneReferences1,
                    budget);
                if (status != NifSceneGraphStatus::ready) {
                    return status;
                }
                status = ReadBlockReferences(
                    cursor,
                    blockCount,
                    node.treeBoneReferences2,
                    budget);
                if (status != NifSceneGraphStatus::ready) {
                    return status;
                }
            }
            if (kind == NifSceneNodeKind::bsBlastNode ||
                kind == NifSceneNodeKind::bsDamageStage) {
                NifSceneRangeNodeSuffix suffix;
                if (!cursor.Read(suffix.minimum) || !cursor.Read(suffix.maximum) ||
                    !cursor.Read(suffix.current)) {
                    return NifSceneGraphStatus::truncatedNodePayload;
                }
                node.suffix = suffix;
            } else if (kind == NifSceneNodeKind::bsMultiBoundNode) {
                NifSceneMultiBoundNodeSuffix suffix;
                status = ReadBlockReference(
                    cursor,
                    blockCount,
                    suffix.multiBoundReference);
                if (status != NifSceneGraphStatus::ready) {
                    return status;
                }
                if (!cursor.Read(suffix.cullingMode)) {
                    return NifSceneGraphStatus::truncatedNodePayload;
                }
                node.suffix = suffix;
            } else if (kind == NifSceneNodeKind::bsOrderedNode) {
                NifSceneOrderedNodeSuffix suffix;
                for (auto& value : suffix.alphaSortBound) {
                    status = ReadSuffixFloat(cursor, value);
                    if (status != NifSceneGraphStatus::ready) {
                        return status;
                    }
                }
                if (!cursor.Read(suffix.isStaticBound)) {
                    return NifSceneGraphStatus::truncatedNodePayload;
                }
                node.suffix = suffix;
            } else if (kind == NifSceneNodeKind::bsValueNode) {
                NifSceneValueNodeSuffix suffix;
                std::uint32_t valueBits{};
                if (!cursor.Read(valueBits) || !cursor.Read(suffix.valueFlags)) {
                    return NifSceneGraphStatus::truncatedNodePayload;
                }
                suffix.value = std::bit_cast<std::int32_t>(valueBits);
                node.suffix = suffix;
            } else if (kind == NifSceneNodeKind::niBillboardNode) {
                NifSceneBillboardNodeSuffix suffix;
                if (!cursor.Read(suffix.billboardMode)) {
                    return NifSceneGraphStatus::truncatedNodePayload;
                }
                node.suffix = suffix;
            } else if (kind == NifSceneNodeKind::niSwitchNode) {
                NifSceneSwitchNodeSuffix suffix;
                if (!cursor.Read(suffix.flags) || !cursor.Read(suffix.index)) {
                    return NifSceneGraphStatus::truncatedNodePayload;
                }
                node.suffix = suffix;
            }
            if (!requireExactSuffix) {
                return NifSceneGraphStatus::ready;
            }
            return cursor.AtEnd() ?
                NifSceneGraphStatus::ready :
                NifSceneGraphStatus::trailingNodePayload;
        }

        [[nodiscard]] std::string DecodeError(
            NifSceneGraphStatus status,
            std::size_t blockIndex,
            std::string_view type)
        {
            std::string reason;
            switch (status) {
            case NifSceneGraphStatus::invalidStringReference:
                reason = "invalid string reference";
                break;
            case NifSceneGraphStatus::invalidBlockReference:
                reason = "invalid block reference";
                break;
            case NifSceneGraphStatus::excessiveReferenceCount:
                reason = "reference count exceeds the safety limit";
                break;
            case NifSceneGraphStatus::decodedStorageLimit:
                reason = "aggregate decoded scene metadata exceeds the safety limit";
                break;
            case NifSceneGraphStatus::allocationFailure:
                reason = "scene metadata allocation failed";
                break;
            case NifSceneGraphStatus::truncatedNodePayload:
                reason = "node payload is truncated";
                break;
            case NifSceneGraphStatus::nonFiniteTransform:
                reason = "node transform contains a non-finite float";
                break;
            case NifSceneGraphStatus::nonFiniteNodeSuffix:
                reason = "node subtype suffix contains a non-finite float";
                break;
            case NifSceneGraphStatus::zeroScaleTransform:
                reason = "node transform scale is zero";
                break;
            case NifSceneGraphStatus::singularRotationTransform:
                reason = "node transform rotation is exactly singular";
                break;
            case NifSceneGraphStatus::trailingNodePayload:
                reason = "node payload has an unsupported trailing layout";
                break;
            case NifSceneGraphStatus::ready:
            case NifSceneGraphStatus::invalidDirectory:
            case NifSceneGraphStatus::invalidChildReferenceType:
            case NifSceneGraphStatus::multipleParents:
            case NifSceneGraphStatus::duplicateRoot:
            case NifSceneGraphStatus::rootHasParent:
            case NifSceneGraphStatus::childCycle:
            case NifSceneGraphStatus::incompleteUnsupportedTraversal:
                reason = "invalid node payload";
                break;
            }
            return "NIF block " + std::to_string(blockIndex) + " (" +
                std::string(type) + "): " + reason;
        }
    }

    std::span<const std::string> NifSceneGraph::BlockTypes() const noexcept
    {
        return blockTypes_;
    }

    std::span<const std::string> NifSceneGraph::Strings() const noexcept
    {
        return strings_;
    }

    std::span<const NifSceneBlock> NifSceneGraph::Blocks() const noexcept
    {
        return blocks_;
    }

    std::span<const std::uint32_t> NifSceneGraph::RootIndices() const noexcept
    {
        return rootIndices_;
    }

    std::span<const std::uint32_t> NifSceneGraph::ParentIndices() const noexcept
    {
        return parentIndices_;
    }

    std::span<const std::uint8_t> NifSceneGraph::ReachableFromRoots() const noexcept
    {
        return reachableFromRoots_;
    }

    std::span<const NifSceneIncompleteReference>
        NifSceneGraph::IncompleteReferences() const noexcept
    {
        return incompleteReferences_;
    }

    bool NifSceneGraph::RelationallyComplete() const noexcept
    {
        return inputSize_ != 0u && incompleteReferences_.empty();
    }

    const NifSceneBlock* NifSceneGraph::Block(std::size_t index) const noexcept
    {
        return index < blocks_.size() ? &blocks_[index] : nullptr;
    }

    std::size_t NifSceneGraph::InputSize() const noexcept
    {
        return inputSize_;
    }

    NifSceneGraphResult DecodeNifSceneGraph(
        const NifBlockDirectory& directory)
    {
        try {
        if (directory.InputSize() == 0u) {
            return Failure(
                NifSceneGraphStatus::invalidDirectory,
                "NIF scene graph requires a successfully decoded directory");
        }
        NifSceneGraph graph;
        StorageBudget budget;
        const auto consumeProduct = [&budget](
                                        std::size_t count,
                                        std::size_t elementSize) {
            std::size_t bytes{};
            if (!MultiplyChecked(count, elementSize, bytes)) {
                return NifSceneGraphStatus::decodedStorageLimit;
            }
            return budget.Consume(bytes);
        };
        auto budgetStatus = consumeProduct(
            directory.BlockTypes().size(), sizeof(std::string));
        if (budgetStatus == NifSceneGraphStatus::ready) {
            for (const auto& value : directory.BlockTypes()) {
                budgetStatus = budget.Consume(value.size() + 1u);
                if (budgetStatus != NifSceneGraphStatus::ready) break;
            }
        }
        if (budgetStatus == NifSceneGraphStatus::ready) {
            budgetStatus = consumeProduct(
                directory.Strings().size(), sizeof(std::string));
        }
        if (budgetStatus == NifSceneGraphStatus::ready) {
            for (const auto& value : directory.Strings()) {
                budgetStatus = budget.Consume(value.size() + 1u);
                if (budgetStatus != NifSceneGraphStatus::ready) break;
            }
        }
        if (budgetStatus == NifSceneGraphStatus::ready) {
            budgetStatus = consumeProduct(
                directory.RootIndices().size(), sizeof(std::uint32_t));
        }
        if (budgetStatus == NifSceneGraphStatus::ready) {
            budgetStatus = consumeProduct(
                directory.Blocks().size(), sizeof(NifSceneBlock));
        }
        // Persistent parent/reachability arrays plus temporary root, visit,
        // path, and pending traversal arrays are all bounded before allocation.
        if (budgetStatus == NifSceneGraphStatus::ready) {
            constexpr std::size_t kPerBlockTraversalBytes =
                sizeof(std::uint32_t) * 3u + sizeof(std::uint8_t) * 3u;
            budgetStatus = consumeProduct(
                directory.Blocks().size(), kPerBlockTraversalBytes);
        }
        if (budgetStatus != NifSceneGraphStatus::ready) {
            return Failure(
                budgetStatus,
                "NIF scene graph fixed metadata exceeds the safety limit");
        }
        graph.blockTypes_.assign(
            directory.BlockTypes().begin(),
            directory.BlockTypes().end());
        graph.strings_.assign(
            directory.Strings().begin(),
            directory.Strings().end());
        graph.rootIndices_.assign(
            directory.RootIndices().begin(),
            directory.RootIndices().end());
        graph.inputSize_ = directory.InputSize();
        graph.blocks_.reserve(directory.Blocks().size());

        for (std::size_t index = 0; index < directory.Blocks().size(); ++index) {
            const auto view = directory.Block(index);
            const auto& extent = directory.Blocks()[index];
            if (!view || extent.typeIndex >= graph.blockTypes_.size() ||
                view->typeIndex != extent.typeIndex ||
                view->type != graph.blockTypes_[extent.typeIndex] ||
                view->dataOffset != extent.dataOffset ||
                view->bytes.size() != extent.dataSize) {
                return Failure(
                    NifSceneGraphStatus::invalidDirectory,
                    "NIF directory contains an inconsistent block view");
            }

            NifSceneBlock block{
                static_cast<std::uint32_t>(index),
                extent.typeIndex,
                extent,
                NifSceneBlockStatus::unsupportedBlockType,
                std::nullopt,
                std::nullopt,
            };
            const auto kind = NodeKind(view->type);
            if (kind) {
                NifSceneAvObject object;
                NifSceneNode node;
                const auto status = DecodeNode(
                    view->bytes,
                    *kind,
                    graph.strings_.size(),
                    directory.Blocks().size(),
                    object,
                    node,
                    true,
                    budget);
                if (status != NifSceneGraphStatus::ready) {
                    return Failure(status, DecodeError(status, index, view->type));
                }
                block.status = NifSceneBlockStatus::decodedNode;
                block.avObject = std::move(object);
                block.node = std::move(node);
            } else if (IsKnownUnsupportedAvObjectNode(view->type)) {
                NifSceneAvObject object;
                NifSceneNode node;
                const auto status = DecodeNode(
                    view->bytes,
                    NifSceneNodeKind::unsupportedKnownNode,
                    graph.strings_.size(),
                    directory.Blocks().size(),
                    object,
                    node,
                    false,
                    budget);
                if (status != NifSceneGraphStatus::ready) {
                    return Failure(status, DecodeError(status, index, view->type));
                }
                block.status =
                    NifSceneBlockStatus::decodedNodePrefixUnsupportedSuffix;
                block.avObject = std::move(object);
                block.node = std::move(node);
            } else if (IsKnownAvObjectLeaf(view->type)) {
                Cursor cursor(view->bytes);
                NifSceneAvObject object;
                const auto status = DecodeAvObject(
                    cursor,
                    graph.strings_.size(),
                    directory.Blocks().size(),
                    object,
                    budget);
                if (status != NifSceneGraphStatus::ready) {
                    return Failure(status, DecodeError(status, index, view->type));
                }
                block.status = NifSceneBlockStatus::decodedAvObjectPrefixLeaf;
                block.avObject = std::move(object);
            }
            graph.blocks_.push_back(std::move(block));
        }

        graph.parentIndices_.assign(graph.blocks_.size(), kNifNoReference);
        for (const auto& block : graph.blocks_) {
            if (!block.node) {
                continue;
            }
            for (const auto child : block.node->childReferences) {
                if (child == kNifNoReference) {
                    continue;
                }
                const auto& target = graph.blocks_[child];
                if (!target.avObject) {
                    const auto& type = graph.blockTypes_[target.typeIndex];
                    if (IsKnownNonAvObjectType(type)) {
                        return Failure(
                            NifSceneGraphStatus::invalidChildReferenceType,
                            "NIF node child reference targets known non-NiAVObject " +
                                type + " block " + std::to_string(child));
                    }
                    budgetStatus = budget.Consume(
                        sizeof(NifSceneIncompleteReference));
                    if (budgetStatus != NifSceneGraphStatus::ready) {
                        return Failure(
                            budgetStatus,
                            "NIF scene graph incomplete-reference metadata "
                            "exceeds the safety limit");
                    }
                    graph.incompleteReferences_.push_back({
                        NifSceneIncompleteReason::unsupportedChild,
                        block.index,
                        child,
                    });
                    continue;
                }
                if (child == block.index) {
                    return Failure(
                        NifSceneGraphStatus::childCycle,
                        "NIF node child reference is self-referential");
                }
                auto& parent = graph.parentIndices_[child];
                if (parent != kNifNoReference) {
                    return Failure(
                        NifSceneGraphStatus::multipleParents,
                        "NIF node has more than one child-array parent occurrence");
                }
                parent = block.index;
                if (target.status ==
                    NifSceneBlockStatus::decodedNodePrefixUnsupportedSuffix) {
                    budgetStatus = budget.Consume(
                        sizeof(NifSceneIncompleteReference));
                    if (budgetStatus != NifSceneGraphStatus::ready) {
                        return Failure(
                            budgetStatus,
                            "NIF scene graph incomplete-reference metadata "
                            "exceeds the safety limit");
                    }
                    graph.incompleteReferences_.push_back({
                        NifSceneIncompleteReason::unsupportedChild,
                        block.index,
                        child,
                    });
                }
            }
        }

        std::vector<std::uint8_t> rootSeen(graph.blocks_.size(), 0u);
        for (const auto root : graph.rootIndices_) {
            if (root >= graph.blocks_.size()) {
                return Failure(
                    NifSceneGraphStatus::invalidDirectory,
                    "NIF directory contains an invalid root index");
            }
            if (rootSeen[root] != 0u) {
                return Failure(
                    NifSceneGraphStatus::duplicateRoot,
                    "NIF footer repeats a root index");
            }
            rootSeen[root] = 1u;
            if (graph.parentIndices_[root] != kNifNoReference) {
                return Failure(
                    NifSceneGraphStatus::rootHasParent,
                    "NIF root also has a child-array parent");
            }
            if (!graph.blocks_[root].avObject) {
                budgetStatus = budget.Consume(
                    sizeof(NifSceneIncompleteReference));
                if (budgetStatus != NifSceneGraphStatus::ready) {
                    return Failure(
                        budgetStatus,
                        "NIF scene graph incomplete-reference metadata exceeds "
                        "the safety limit");
                }
                graph.incompleteReferences_.push_back({
                    NifSceneIncompleteReason::unsupportedRoot,
                    kNifNoReference,
                    root,
                });
            } else if (graph.blocks_[root].status ==
                NifSceneBlockStatus::decodedNodePrefixUnsupportedSuffix) {
                budgetStatus = budget.Consume(
                    sizeof(NifSceneIncompleteReference));
                if (budgetStatus != NifSceneGraphStatus::ready) {
                    return Failure(
                        budgetStatus,
                        "NIF scene graph incomplete-reference metadata exceeds "
                        "the safety limit");
                }
                graph.incompleteReferences_.push_back({
                    NifSceneIncompleteReason::unsupportedRoot,
                    kNifNoReference,
                    root,
                });
            }
        }

        std::vector<std::uint8_t> visit(graph.blocks_.size(), 0u);
        std::vector<std::uint32_t> path;
        path.reserve(graph.blocks_.size());
        for (const auto& block : graph.blocks_) {
            if (!block.node || visit[block.index] != 0u) {
                continue;
            }
            path.clear();
            auto current = block.index;
            while (current != kNifNoReference && visit[current] == 0u) {
                visit[current] = 1u;
                path.push_back(current);
                current = graph.parentIndices_[current];
            }
            if (current != kNifNoReference && visit[current] == 1u) {
                return Failure(
                    NifSceneGraphStatus::childCycle,
                    "NIF node child-reference graph contains a cycle");
            }
            for (const auto visited : path) {
                visit[visited] = 2u;
            }
        }

        graph.reachableFromRoots_.assign(graph.blocks_.size(), 0u);
        std::vector<std::uint32_t> pending(
            graph.rootIndices_.begin(),
            graph.rootIndices_.end());
        pending.reserve(graph.blocks_.size());
        while (!pending.empty()) {
            const auto current = pending.back();
            pending.pop_back();
            if (graph.reachableFromRoots_[current] != 0u) {
                continue;
            }
            graph.reachableFromRoots_[current] = 1u;
            const auto& block = graph.blocks_[current];
            if (!block.node) {
                continue;
            }
            for (const auto child : block.node->childReferences) {
                if (child != kNifNoReference) {
                    pending.push_back(child);
                }
            }
        }
        std::erase_if(
            graph.incompleteReferences_,
            [&graph](const NifSceneIncompleteReference& reference) {
                return reference.sourceBlockIndex != kNifNoReference &&
                    graph.reachableFromRoots_[reference.sourceBlockIndex] == 0u;
            });
        if (!graph.RelationallyComplete()) {
            return {
                NifSceneGraphStatus::incompleteUnsupportedTraversal,
                std::move(graph),
                "NIF traversal reaches or roots an unsupported block layout",
            };
        }
        return { NifSceneGraphStatus::ready, std::move(graph), {} };
        } catch (const std::bad_alloc&) {
            return { NifSceneGraphStatus::allocationFailure, {}, {} };
        }
    }
}
