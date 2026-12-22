#pragma once

#include "ogc/grass/BaseLandCompiler.h"
#include "ogc/cgid/Cgid.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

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

    // Which writer owns grass-type (shape) selection. The stock engine keeps one
    // shape per GRAS and its AddInstances skips any append that would reach the
    // 0x40000-byte quadrant staging bound. NGIO-NG with Extend-grass-count=true
    // (pinned cae68b63 src/Hooks.cpp:340-382) instead opens a duplicate shape
    // once staging reaches 0x20000 bytes.
    enum class CgidTypeDuplicationPolicy
    {
        stockEngine,
        ngioExtendGrassCount,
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
        std::size_t skippedAppendBatches{};
        std::uint64_t skippedAppendInstances{};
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
        CgidTriangleTotalPolicy triangleTotalPolicy,
        CgidTypeDuplicationPolicy duplicationPolicy =
            CgidTypeDuplicationPolicy::stockEngine);

    [[nodiscard]] std::string_view CgidTypeDuplicationPolicyText(
        CgidTypeDuplicationPolicy policy) noexcept;
}
