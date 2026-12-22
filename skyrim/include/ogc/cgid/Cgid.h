#pragma once

#include "ogc/records/GrassRecords.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr float kCgidGroupBoundsPadding = 30.0F;

    [[nodiscard]] constexpr std::uint32_t ComputeCgidInstanceAux(
        std::uint32_t sourceGeometryAux,
        std::uint32_t instanceCount) noexcept
    {
        return sourceGeometryAux * instanceCount;
    }

    struct CgidPatch
    {
        std::array<float, 3> center{};
        std::array<float, 3> halfExtent{};
        std::uint32_t instanceAux{};
        std::uint32_t halfwordStride{};
        std::vector<std::uint16_t> packedWords;

        [[nodiscard]] std::size_t InstanceCount() const noexcept
        {
            return halfwordStride == 0 ? 0 :
                packedWords.size() / halfwordStride;
        }
    };

    struct CgidGrassType
    {
        std::string modelPath;
        float wavePeriod{};
        std::uint32_t runtimeFormId{};
        std::uint8_t uniformScale{};
        std::uint8_t fitToSlope{};
        std::uint8_t vertexLighting{};
        std::vector<CgidPatch> patches;
    };

    struct CgidFile
    {
        std::vector<CgidGrassType> grassTypes;
    };

    template <class T>
    struct CgidResult
    {
        T value;
        std::string error;
        std::size_t errorOffset{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    [[nodiscard]] CgidResult<CgidFile> DecodeCgid(
        std::span<const std::byte> bytes);
    [[nodiscard]] CgidResult<std::uint32_t> ComputeCgidGroupCapacity(
        std::uint16_t triangleCount,
        std::uint16_t vertexCount);
    [[nodiscard]] CgidResult<std::vector<CgidPatch>>
        BuildCgidPatchesForFlushedBatch(
            std::span<const std::uint16_t> packedWords,
            std::uint32_t halfwordStride,
            std::uint32_t maxInstancesPerGroup,
            std::array<float, 2> blockOrigin,
            std::uint32_t sourceGeometryAux);
    [[nodiscard]] CgidGrassType BuildCgidGrassType(
        const GrassRecord& grass,
        std::uint32_t runtimeFormId);
    [[nodiscard]] CgidResult<std::size_t> MeasureCgid(
        const CgidFile& file);
    [[nodiscard]] CgidResult<std::vector<std::byte>> EncodeCgid(
        const CgidFile& file);
}
