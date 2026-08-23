#include "ogc/NativeCapsulePlacement.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cfloat>
#include <cstddef>
#include <cmath>
#include <limits>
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
            !Finite(input.ownerWorldRotation) ||
            !Finite(input.ownerWorldTranslation) ||
            !std::isfinite(input.radius) ||
            !std::isfinite(input.ownerWorldScale) ||
            !std::isfinite(input.havokWorldScale)) {
            return result;
        }
        if (!(input.radius > 0.0F)) {
            result.status = NativeCapsulePlacementStatus::invalidRadius;
            return result;
        }
        if (!(input.havokWorldScale > 0.0F)) {
            result.status = NativeCapsulePlacementStatus::invalidWorldScale;
            return result;
        }
        for (std::size_t index = 0u; index < kIdentityRotationBits.size();
             ++index) {
            if (std::bit_cast<std::uint32_t>(input.ownerWorldRotation[index]) !=
                kIdentityRotationBits[index]) {
                result.status =
                    NativeCapsulePlacementStatus::unsupportedOwnerRotation;
                return result;
            }
        }
        if (std::bit_cast<std::uint32_t>(input.ownerWorldScale) !=
            0x3F800000u) {
            result.status = NativeCapsulePlacementStatus::unsupportedOwnerScale;
            return result;
        }
        if constexpr (!std::numeric_limits<float>::is_iec559 ||
                      FLT_EVAL_METHOD != 0) {
            result.status =
                NativeCapsulePlacementStatus::unsupportedFloatEnvironment;
            return result;
        }
        result.vertexA = input.vertexA;
        result.vertexB = input.vertexB;
        result.radius = input.radius;
        result.rigidMotionRotation = input.ownerWorldRotation;
        for (std::size_t axis = 0u; axis < result.rigidMotionTranslation.size();
             ++axis) {
            result.rigidMotionTranslation[axis] =
                input.ownerWorldTranslation[axis] * input.havokWorldScale;
        }
        result.status = NativeCapsulePlacementStatus::ready;
        return result;
    }
}
