#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ogc
{
    inline constexpr std::string_view kNativeCapsulePlacementCandidateContract =
        "ae-1.6.1170-capsule-owner-identity-rotation-serialized-rigid-translation-placement-candidate-v2";

    enum class NativeCapsulePlacementStatus : std::uint8_t
    {
        ready,
        nonFiniteInput,
        invalidRadius,
        unsupportedOwnerRotation,
    };

    struct NativeCapsulePlacementInput
    {
        std::array<float, 4> vertexA{};
        std::array<float, 4> vertexB{};
        float radius{};
        std::array<float, 4> serializedRigidTranslation{};
        // Ni row-major owner-world rotation. Only exact identity is currently
        // inside the bounded native-equivalent placement domain.
        std::array<float, 9> ownerWorldRotation{};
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

    // Mixed-source bounded candidate established by controlled native output:
    // unchanged local capsule fields, copied serialized rigid translation XYZ,
    // and exact identity owner-world rotation producing identity motion
    // rotation. Serialized rigid quaternion is deliberately not an input. It
    // is not a general owner transform/composition or scene-placement contract.
    [[nodiscard]] NativeCapsulePlacementResult
        EvaluateNativeCapsulePlacementCandidate(
            const NativeCapsulePlacementInput& input) noexcept;
}
