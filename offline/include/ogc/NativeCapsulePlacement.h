#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ogc
{
    inline constexpr std::string_view kNativeCapsulePlacementCandidateContract =
        "ae-1.6.1170-capsule-serialized-rigid-identity-rotation-placement-candidate-v1";

    enum class NativeCapsulePlacementStatus : std::uint8_t
    {
        ready,
        nonFiniteInput,
        invalidRadius,
        unsupportedRigidRotation,
    };

    struct NativeCapsulePlacementInput
    {
        std::array<float, 4> vertexA{};
        std::array<float, 4> vertexB{};
        float radius{};
        std::array<float, 4> serializedRigidTranslation{};
        std::array<float, 4> serializedRigidRotation{};
    };

    struct NativeCapsulePlacementResult
    {
        NativeCapsulePlacementStatus status{
            NativeCapsulePlacementStatus::nonFiniteInput };
        std::array<float, 4> vertexA{};
        std::array<float, 4> vertexB{};
        float radius{};
        std::array<float, 9> rigidMotionRotation{};
        std::array<float, 3> rigidMotionTranslation{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NativeCapsulePlacementStatus::ready;
        }
    };

    // Bounded candidate for the exact serialized-rigid placement domain
    // established by the translated zero-XYZ-quaternion fixture corpus:
    // unchanged local capsule fields, copied rigid translation XYZ, and a
    // positive-W quaternion with exact zero XYZ producing identity motion
    // rotation. It is not a general quaternion, NIF/Havok transform, owner
    // composition, or scene-placement contract.
    [[nodiscard]] NativeCapsulePlacementResult
        EvaluateNativeCapsulePlacementCandidate(
            const NativeCapsulePlacementInput& input) noexcept;
}
