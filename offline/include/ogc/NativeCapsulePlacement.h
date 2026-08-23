#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ogc
{
    inline constexpr std::string_view kNativeCapsulePlacementCandidateContract =
        "ae-1.6.1170-capsule-identity-owner-placement-candidate-v1";

    enum class NativeCapsulePlacementStatus : std::uint8_t
    {
        ready,
        nonFiniteInput,
        invalidRadius,
        invalidWorldScale,
        unsupportedOwnerRotation,
        unsupportedOwnerScale,
        unsupportedFloatEnvironment,
    };

    struct NativeCapsulePlacementInput
    {
        std::array<float, 4> vertexA{};
        std::array<float, 4> vertexB{};
        float radius{};
        std::array<float, 9> ownerWorldRotation{};
        std::array<float, 3> ownerWorldTranslation{};
        float ownerWorldScale{ 1.0F };
        float havokWorldScale{};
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

    // Bounded candidate for the one exact owner-placement domain established
    // by the translated DLC1 fixture: identity owner rotation, unit owner
    // scale, unchanged local capsule fields, and component-wise binary32
    // owner translation times the native Havok world scale. It is not a
    // general NIF/Havok transform or scene-placement contract.
    [[nodiscard]] NativeCapsulePlacementResult
        EvaluateNativeCapsulePlacementCandidate(
            const NativeCapsulePlacementInput& input) noexcept;
}
