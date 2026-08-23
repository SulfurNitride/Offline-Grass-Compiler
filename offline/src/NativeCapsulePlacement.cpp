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

        constexpr std::array<std::uint32_t, 9>
            kPositiveZQuarterTurnOwnerBits{
                0u, 0xBF800000u, 0u,
                0x3F800000u, 0u, 0u,
                0u, 0u, 0x3F800000u };

        constexpr std::array<std::uint32_t, 9>
            kPositiveZQuarterTurnMotionBits{
                0x33800000u, 0x3F7FFFFFu, 0u,
                0xBF7FFFFFu, 0x33800000u, 0u,
                0u, 0u, 0x3F800000u };

        template <std::size_t Size>
        [[nodiscard]] bool Finite(const std::array<float, Size>& values) noexcept
        {
            return std::ranges::all_of(values, [](float value) {
                return std::isfinite(value);
            });
        }
        [[nodiscard]] bool ExactBits(
            const std::array<float, 9>& values,
            const std::array<std::uint32_t, 9>& expected) noexcept
        {
            for (std::size_t index = 0u; index < expected.size(); ++index) {
                if (std::bit_cast<std::uint32_t>(values[index]) !=
                    expected[index]) {
                    return false;
                }
            }
            return true;
        }
    }

    NativeCapsulePlacementResult EvaluateNativeCapsulePlacementCandidate(
        const NativeCapsulePlacementInput& input) noexcept
    {
        NativeCapsulePlacementResult result;
        if (!Finite(input.vertexA) || !Finite(input.vertexB) ||
            !Finite(input.serializedRigidTranslation) ||
            !Finite(input.ownerWorldRotation) ||
            !std::isfinite(input.radius)) {
            return result;
        }
        if (!(input.radius > 0.0F)) {
            result.status = NativeCapsulePlacementStatus::invalidRadius;
            return result;
        }
        const std::array<std::uint32_t, 9>* motionRotationBits = nullptr;
        if (ExactBits(input.ownerWorldRotation, kIdentityRotationBits)) {
            motionRotationBits = &kIdentityRotationBits;
        } else if (ExactBits(
                       input.ownerWorldRotation,
                       kPositiveZQuarterTurnOwnerBits)) {
            motionRotationBits = &kPositiveZQuarterTurnMotionBits;
        } else {
            result.status =
                NativeCapsulePlacementStatus::unsupportedOwnerRotation;
            return result;
        }
        result.vertexA = input.vertexA;
        result.vertexB = input.vertexB;
        result.radius = input.radius;
        for (std::size_t index = 0u; index < motionRotationBits->size();
             ++index) {
            result.rigidMotionRotation[index] =
                std::bit_cast<float>((*motionRotationBits)[index]);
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
