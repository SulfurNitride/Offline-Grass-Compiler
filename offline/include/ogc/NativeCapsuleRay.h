#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ogc
{
    inline constexpr std::string_view kNativeCapsuleRayCandidateContract =
        "ae-1.6.1170-local-capsule-ray-x86-sse-candidate-v1";

    enum class NativeCapsuleRayStatus : std::uint8_t
    {
        ready,
        nonFiniteInput,
        invalidRadius,
        invalidFraction,
        unsupportedArchitecture,
    };

    enum class NativeCapsuleRayHitType : std::uint32_t
    {
        capA = 0u,
        capB = 1u,
        body = 2u,
        none = 0xFFFFFFFFu,
    };

    struct NativeCapsuleRayInput
    {
        std::array<float, 3> vertexA{};
        std::array<float, 3> vertexB{};
        float radius{};
        std::array<float, 3> from{};
        std::array<float, 3> to{};
        float maximumFraction{ 1.0F };
    };

    struct NativeCapsuleRayResult
    {
        NativeCapsuleRayStatus status{
            NativeCapsuleRayStatus::nonFiniteInput };
        bool hit{};
        std::array<float, 3> normal{};
        float fraction{ 1.0F };
        NativeCapsuleRayHitType hitType{ NativeCapsuleRayHitType::none };
        // The observed native normal path executes RCP approximation hardware.
        // This flag prevents the candidate from being mistaken for a CPU-
        // independent deterministic production contract.
        bool hardwareReciprocalSquareRootUsed{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NativeCapsuleRayStatus::ready;
        }
    };

    // Clean-room transcription of the complete observed AE 1.6.1170 local
    // capsule-ray instruction flow. It is a research candidate, not yet a
    // compiler scene backend: only three stock capsule fixtures and nine fixed
    // rays have exact oracle comparisons, and x86 RSQRT approximation may vary
    // across processors.
    [[nodiscard]] NativeCapsuleRayResult EvaluateNativeCapsuleRayCandidate(
        const NativeCapsuleRayInput& input) noexcept;
}
