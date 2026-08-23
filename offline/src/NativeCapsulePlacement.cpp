#include "ogc/NativeCapsulePlacement.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cmath>
#include <ranges>

namespace ogc
{
    namespace
    {
        constexpr std::array<std::uint32_t, 9> kIdentityRotationBits{
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };

        template <std::size_t Size>
        [[nodiscard]] bool Finite(const std::array<float, Size>& values) noexcept
        {
            return std::ranges::all_of(values, [](float value) {
                return std::isfinite(value);
            });
        }
    }

    NativeCapsulePlacementResult EvaluateNativeCapsulePlacementCandidate(
        const NativeCapsulePlacementInput& input) noexcept
    {
        NativeCapsulePlacementResult result;
        if (!Finite(input.vertexA) || !Finite(input.vertexB) ||
            !Finite(input.serializedRigidTranslation) ||
            !Finite(input.serializedRigidRotation) ||
            !std::isfinite(input.radius)) {
            return result;
        }
        if (!(input.radius > 0.0F)) {
            result.status = NativeCapsulePlacementStatus::invalidRadius;
            return result;
        }
        if (std::bit_cast<std::uint32_t>(
                input.serializedRigidRotation[0]) != 0u ||
            std::bit_cast<std::uint32_t>(
                input.serializedRigidRotation[1]) != 0u ||
            std::bit_cast<std::uint32_t>(
                input.serializedRigidRotation[2]) != 0u ||
            !(input.serializedRigidRotation[3] > 0.0F)) {
            result.status =
                NativeCapsulePlacementStatus::unsupportedRigidRotation;
            return result;
        }
        result.vertexA = input.vertexA;
        result.vertexB = input.vertexB;
        result.radius = input.radius;
        for (std::size_t index = 0u; index < kIdentityRotationBits.size();
             ++index) {
            result.rigidMotionRotation[index] =
                std::bit_cast<float>(kIdentityRotationBits[index]);
        }
        for (std::size_t axis = 0u; axis < result.rigidMotionTranslation.size();
             ++axis) {
            result.rigidMotionTranslation[axis] =
                input.serializedRigidTranslation[axis];
        }
        result.status = NativeCapsulePlacementStatus::ready;
        return result;
    }
}
