#pragma once

#include "ogc/nif/NifBlockDirectory.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ogc
{
    // Conservative allocation policy, not a limit asserted by the NIF format.
    inline constexpr std::uint32_t kMaximumNifCollisionArrayElements =
        1024u * 1024u;
    inline constexpr std::uint32_t kMaximumNifCollisionChunkElements =
        256u * 1024u;
    inline constexpr std::size_t kMaximumNifCollisionOwnedBytes =
        4u * 1024u * 1024u;

    enum class NifMeshDataStatus : std::uint8_t
    {
        ready,
        invalidBlockReference,
        wrongBlockType,
        truncatedBlock,
        excessiveCount,
        decodedStorageLimit,
        arithmeticOverflow,
        nonFiniteFloat,
        trailingBlockBytes,
    };

    struct NifCollisionFilter
    {
        std::uint8_t layer{};
        std::uint8_t flagsAndParts{};
        std::uint16_t group{};
    };

    using NifCollisionVector4 = std::array<float, 4>;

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

    // Parses one bhkCompressedMeshShapeData block: every array is read in
    // full, and a block with bytes missing or left over is refused.
    [[nodiscard]] NifMeshDataStatus DecodeSseCompressedMeshDataBlock(
        const NifBlockDirectory& directory,
        std::uint32_t blockIndex,
        NifCompressedMeshDataRecord& record,
        std::size_t maximumOwnedBytes = kMaximumNifCollisionOwnedBytes);
}
