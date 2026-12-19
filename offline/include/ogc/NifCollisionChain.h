#pragma once

#include "ogc/NifBlockDirectory.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ogc
{
    // Conservative allocation policy, not a limit asserted by the NIF format.
    inline constexpr std::uint32_t kMaximumNifCollisionArrayElements =
        1024u * 1024u;
    inline constexpr std::uint32_t kMaximumNifCollisionChunkElements =
        256u * 1024u;
    inline constexpr std::uint32_t kMaximumNifMoppBytes = 1024u * 1024u;
    inline constexpr std::size_t kMaximumNifCollisionOwnedBytes =
        4u * 1024u * 1024u;
    // A caller-narrowable policy for each independently serialized
    // bhkConvexVerticesShape vector. This is not a NIF format limit.
    inline constexpr std::uint32_t kMaximumNifPrimitiveVertexElements =
        256u * 1024u;

    enum class NifCollisionChainStatus : std::uint8_t
    {
        serializedReady,
        invalidDirectory,
        invalidSceneGraph,
        invalidOwner,
        ownerNotReachable,
        absentCollisionAttachment,
        nullRequiredReference,
        invalidBlockReference,
        cyclicRequiredReference,
        wrongBlockType,
        truncatedBlock,
        excessiveCount,
        decodedStorageLimit,
        arithmeticOverflow,
        nonFiniteFloat,
        invalidBoolean,
        trailingBlockBytes,
        unsupportedConstraints,
        unsupportedNamedMaterials,
        unsupportedConvexPieces,
        unsupportedPrimitiveShapeTopology,
        unsupportedPrimitiveShape,
    };

    enum class NifCollisionSemanticBlocker : std::uint32_t
    {
        none = 0u,
        filterConversionUnknown = 1u << 0u,
        rigidBodyUnitConversionUnknown = 1u << 1u,
        moppExecutionUnknown = 1u << 2u,
        compressedMeshReconstructionUnknown = 1u << 3u,
        chunkConversionUnknown = 1u << 4u,
        materialConversionUnknown = 1u << 5u,
        worldTransformCompositionUnknown = 1u << 6u,
        targetBodyAssociationUnknown = 1u << 7u,
    };

    enum class NifPrimitiveSemanticBlocker : std::uint32_t
    {
        none = 0u,
        filterConversionUnknown = 1u << 0u,
        rigidBodyUnitConversionUnknown = 1u << 1u,
        primitiveConversionUnknown = 1u << 2u,
        materialConversionUnknown = 1u << 3u,
        worldTransformCompositionUnknown = 1u << 4u,
        targetBodyAssociationUnknown = 1u << 5u,
        sceneMembershipUnknown = 1u << 6u,
        querySemanticsUnknown = 1u << 7u,
        nativeNumericEquivalenceUnknown = 1u << 8u,
    };

    [[nodiscard]] constexpr NifPrimitiveSemanticBlocker operator|(
        NifPrimitiveSemanticBlocker left,
        NifPrimitiveSemanticBlocker right) noexcept
    {
        return static_cast<NifPrimitiveSemanticBlocker>(
            static_cast<std::uint32_t>(left) |
            static_cast<std::uint32_t>(right));
    }

    [[nodiscard]] constexpr NifCollisionSemanticBlocker operator|(
        NifCollisionSemanticBlocker left,
        NifCollisionSemanticBlocker right) noexcept
    {
        return static_cast<NifCollisionSemanticBlocker>(
            static_cast<std::uint32_t>(left) |
            static_cast<std::uint32_t>(right));
    }

    struct NifCollisionFilter
    {
        std::uint8_t layer{};
        std::uint8_t flagsAndParts{};
        std::uint16_t group{};
    };

    struct NifCollisionProperty
    {
        std::array<std::uint32_t, 3> values{};
    };

    using NifCollisionVector4 = std::array<float, 4>;
    using NifCollisionVector3 = std::array<float, 3>;

    struct NifCollisionObjectRecord
    {
        std::uint32_t blockIndex{};
        std::uint32_t targetPointerReference{};
        // Serialized graph fact only: when the target pointer is non-null,
        // the decoder records whether that AV block is root-reachable. This
        // does not imply runtime ownership, attachment, or scene membership.
        bool targetPointerReachableAvObject{};
        std::uint16_t flags{};
        std::uint32_t bodyChildReference{};
    };

    struct NifRigidBodyRecord
    {
        std::uint32_t blockIndex{};
        std::string type;
        std::uint32_t shapeChildReference{};
        NifCollisionFilter collisionFilter;
        std::int32_t worldUnknownInteger{};
        std::uint8_t broadPhaseType{};
        std::array<std::uint8_t, 3> broadPhaseOpaque{};
        NifCollisionProperty worldProperty;
        std::uint8_t collisionResponse{};
        std::uint8_t unusedByte1{};
        std::uint16_t processContactCallbackDelay{};
        std::uint32_t rigidUnknownInteger{};
        NifCollisionFilter collisionFilterCopy;
        std::array<std::uint16_t, 6> opaqueShorts{};
        NifCollisionVector4 translation{};
        NifCollisionVector4 rotation{};
        NifCollisionVector4 linearVelocity{};
        NifCollisionVector4 angularVelocity{};
        std::array<float, 12> inertia{};
        NifCollisionVector4 center{};
        std::array<float, 11> scalarProperties{};
        std::uint8_t motionSystem{};
        std::uint8_t deactivatorType{};
        std::uint8_t solverDeactivation{};
        std::uint8_t qualityType{};
        std::uint8_t autoRemoveLevel{};
        std::uint8_t responseModifierFlag{};
        std::uint8_t shapeKeysInContactPointProperties{};
        bool forceCollideOntoPpu{};
        std::array<std::uint32_t, 3> opaqueIntegers{};
        std::vector<std::uint32_t> constraintChildReferences;
        std::uint16_t bodyFlags{};
    };

    struct NifMoppRecord
    {
        std::uint32_t blockIndex{};
        std::uint32_t shapeChildReference{};
        std::uint32_t userData{};
        std::uint32_t shapeCollection{};
        std::uint32_t code{};
        float scale{};
        NifCollisionVector4 offset{};
        std::uint8_t buildType{};
        std::vector<std::byte> opaqueData;
    };

    struct NifCompressedMeshShapeRecord
    {
        std::uint32_t blockIndex{};
        std::uint32_t targetPointerReference{};
        std::uint32_t userData{};
        float radius{};
        // Opaque serialized bits: stock uses 0xFFFFFFFF as a sentinel.
        std::uint32_t unknownFloatBits{};
        NifCollisionVector4 scaling{};
        float radius2{};
        NifCollisionVector4 scaling2{};
        std::uint32_t dataChildReference{};
    };

    struct NifCompressedMeshMaterial
    {
        std::uint32_t material{};
        NifCollisionFilter filter;
    };

    struct NifCompressedMeshTransform
    {
        NifCollisionVector4 translation{};
        NifCollisionVector4 rotation{};
    };

    struct NifCompressedMeshBigTriangle
    {
        std::array<std::uint16_t, 3> vertices{};
        std::uint32_t material{};
        std::uint16_t weldingInfo{};
    };

    struct NifCompressedMeshChunk
    {
        NifCollisionVector4 translation{};
        std::uint32_t materialIndex{};
        std::uint16_t reference{};
        std::uint16_t transformIndex{};
        std::vector<std::uint16_t> vertices;
        std::vector<std::uint16_t> indices;
        std::vector<std::uint16_t> strips;
        std::vector<std::uint16_t> weldingInformation;
    };

    struct NifCompressedMeshDataRecord
    {
        std::uint32_t blockIndex{};
        std::array<std::uint32_t, 4> bitFields{};
        float error{};
        NifCollisionVector4 aabbMinimum{};
        NifCollisionVector4 aabbMaximum{};
        std::uint8_t weldingType{};
        std::uint8_t materialType{};
        std::vector<std::uint32_t> materials32;
        std::vector<std::uint32_t> materials16;
        std::vector<std::uint32_t> materials8;
        std::vector<NifCompressedMeshMaterial> materials;
        std::uint32_t namedMaterialCount{};
        std::vector<NifCompressedMeshTransform> transforms;
        std::vector<NifCollisionVector4> bigVertices;
        std::vector<NifCompressedMeshBigTriangle> bigTriangles;
        std::vector<NifCompressedMeshChunk> chunks;
        std::uint32_t convexPieceCount{};
    };

    struct NifSerializedCollisionChain
    {
        std::uint32_t ownerBlockIndex{};
        NifCollisionObjectRecord collisionObject;
        NifRigidBodyRecord rigidBody;
        NifMoppRecord mopp;
        NifCompressedMeshShapeRecord compressedMeshShape;
        NifCompressedMeshDataRecord compressedMeshData;
        NifCollisionSemanticBlocker semanticBlockers{
            NifCollisionSemanticBlocker::none };
    };

    struct NifBoxShapeRecord
    {
        std::uint32_t blockIndex{};
        std::uint32_t material{};
        float radius{};
        std::uint64_t opaquePadding{};
        NifCollisionVector3 dimensions{};
        float radius2{};
    };

    struct NifSphereShapeRecord
    {
        std::uint32_t blockIndex{};
        std::uint32_t material{};
        float radius{};
    };

    struct NifCapsuleShapeRecord
    {
        std::uint32_t blockIndex{};
        std::uint32_t material{};
        float radius{};
        std::uint64_t opaquePadding{};
        NifCollisionVector3 point1{};
        float radius1{};
        NifCollisionVector3 point2{};
        float radius2{};
    };

    struct NifConvexVerticesShapeRecord
    {
        std::uint32_t blockIndex{};
        std::uint32_t material{};
        float radius{};
        std::array<std::uint32_t, 3> vertsProperty{};
        std::array<std::uint32_t, 3> normalsProperty{};
        std::vector<NifCollisionVector4> verts;
        std::vector<NifCollisionVector4> normals;
    };

    enum class NifPrimitiveShapeKind : std::uint8_t
    {
        box,
        sphere,
        capsule,
        convexVertices,
    };

    using NifPrimitiveShape = std::variant<
        NifBoxShapeRecord,
        NifSphereShapeRecord,
        NifCapsuleShapeRecord,
        NifConvexVerticesShapeRecord>;

    struct NifSerializedPrimitiveCollisionChain
    {
        std::uint32_t ownerBlockIndex{};
        NifCollisionObjectRecord collisionObject;
        NifRigidBodyRecord rigidBody;
        NifPrimitiveShape shape;
        NifPrimitiveSemanticBlocker semanticBlockers{
            NifPrimitiveSemanticBlocker::none };
    };

    struct NifPrimitiveCollisionDecodeLimits
    {
        std::size_t maximumOwnedBytes{ kMaximumNifCollisionOwnedBytes };
        std::uint32_t maximumVertexElements{
            kMaximumNifPrimitiveVertexElements };
    };

    struct NifPrimitiveCollisionChainResult
    {
        NifCollisionChainStatus status{
            NifCollisionChainStatus::invalidDirectory };
        std::optional<NifSerializedPrimitiveCollisionChain> chain;
        std::string error;

        // True means exact serialized framing of the rigid-body prefix and
        // direct primitive leaf only. No native geometry/query readiness is
        // implied; semantic blockers remain mandatory.
        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifCollisionChainStatus::serializedReady;
        }
    };

    // The primitive decoder has one intentional semantic failure that retains
    // a completely decoded typed chain: unsupported rigid-body constraints.
    // Every other decoder failure is chainless; CMSD-only statuses are not
    // valid primitive results.
    [[nodiscard]] bool IsValidSerializedPrimitiveCollisionResult(
        NifCollisionChainStatus status,
        bool hasChain) noexcept;

    struct NifCollisionChainResult
    {
        NifCollisionChainStatus status{ NifCollisionChainStatus::invalidDirectory };
        std::optional<NifSerializedCollisionChain> chain;
        std::string error;

        // True means exact serialized framing only. Semantic blockers remain
        // mandatory and no collision/query readiness is implied.
        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifCollisionChainStatus::serializedReady;
        }
    };

    [[nodiscard]] NifCollisionChainResult DecodeSseSerializedCollisionChain(
        const NifBlockDirectory& directory,
        std::uint32_t ownerBlockIndex);

    // Parses one bhkCompressedMeshShapeData block on its own, with the same
    // framing rules as the chain decoder. For callers that walk shape trees
    // themselves (stage 2 Match NGIO scene).
    [[nodiscard]] NifCollisionChainStatus DecodeSseCompressedMeshDataBlock(
        const NifBlockDirectory& directory,
        std::uint32_t blockIndex,
        NifCompressedMeshDataRecord& record,
        std::size_t maximumOwnedBytes = kMaximumNifCollisionOwnedBytes);

    [[nodiscard]] NifPrimitiveCollisionChainResult
        DecodeSseSerializedPrimitiveCollisionChain(
            const NifBlockDirectory& directory,
            std::uint32_t ownerBlockIndex,
            const NifPrimitiveCollisionDecodeLimits& limits = {});
}
