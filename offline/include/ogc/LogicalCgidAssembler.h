#pragma once

#include "ogc/BaseLandCompiler.h"
#include "ogc/Cgid.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace ogc
{
    inline constexpr std::size_t kNgioDuplicateTypeThresholdBytes = 0x20000;

    struct GrassGeometryMetadata
    {
        FormKey grass;
        std::uint16_t triangleCount{};
        std::uint16_t vertexCount{};
    };

    enum class CgidTriangleTotalPolicy
    {
        canonicalZero,
    };

    enum class LogicalCgidAssemblyStatus
    {
        ready,
        invalidPlacement,
        invalidInput,
        missingGeometry,
        invalidGeometry,
        parameterBatchTooLarge,
        patchConstructionFailed,
    };

    struct LogicalCgidAssemblyCounters
    {
        std::size_t grassTypes{};
        std::size_t duplicateGrassTypes{};
        std::size_t patches{};
        std::uint64_t instances{};
        std::size_t measuredBytes{};
    };

    struct LogicalCgidAssemblyResult
    {
        LogicalCgidAssemblyStatus status{
            LogicalCgidAssemblyStatus::invalidInput
        };
        CgidFile file;
        LogicalCgidAssemblyCounters counters;
        std::string error;
        std::size_t parameterBatchIndex{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == LogicalCgidAssemblyStatus::ready;
        }
    };

    [[nodiscard]] LogicalCgidAssemblyResult AssembleNgioLogicalCgid(
        const BaseLandCompileResult& placement,
        std::span<const GrassGeometryMetadata> geometry,
        const std::array<std::int32_t, 2>& cellCoordinates,
        CgidTriangleTotalPolicy triangleTotalPolicy);
}
