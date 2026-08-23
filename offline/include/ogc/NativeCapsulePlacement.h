#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ogc
{
    inline constexpr std::string_view kNativeCapsulePlacementCandidateContract =
        "ae-1.6.1170-capsule-owner-identity-or-positive-z-quarter-turn-serialized-rigid-translation-placement-candidate-v3";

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
        // Ni row-major owner-world rotation. Only exact identity and the exact
        // positive-Z quarter turn are inside the bounded native-equivalent
        // placement domain.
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
    // and two exact owner-world rotation inputs producing their captured
    // native motion rotations. Serialized rigid quaternion is deliberately
    // not an input. This is not a general matrix conversion, owner transform/
    // composition, or scene-placement contract.
    [[nodiscard]] NativeCapsulePlacementResult
        EvaluateNativeCapsulePlacementCandidate(
            const NativeCapsulePlacementInput& input) noexcept;
}
