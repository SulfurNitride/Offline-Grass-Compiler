#include "ogc/NativeCapsulePlacement.h"
#include "ogc/NativeOwnerRotationBridge.h"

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
            !Finite(input.ownerWorldRotation) ||
            !std::isfinite(input.radius)) {
            return result;
        }
        if (!(input.radius > 0.0F)) {
            result.status = NativeCapsulePlacementStatus::invalidRadius;
            return result;
        }
        std::array<std::uint32_t, 9> ownerWorldRotationBits{};
        for (std::size_t index = 0u; index < ownerWorldRotationBits.size();
             ++index) {
            ownerWorldRotationBits[index] =
                std::bit_cast<std::uint32_t>(input.ownerWorldRotation[index]);
        }
        const NativeOwnerRotationBridgeResult ownerRotation =
            EvaluateNativeOwnerRotationBridge(
                NativeOwnerRotationBridgeInput{ ownerWorldRotationBits });
        if (!ownerRotation) {
            result.status =
                NativeCapsulePlacementStatus::unsupportedOwnerRotation;
            return result;
        }
        result.vertexA = input.vertexA;
        result.vertexB = input.vertexB;
        result.radius = input.radius;
        for (std::size_t index = 0u;
             index < ownerRotation.motionRotationWords.size(); ++index) {
            result.rigidMotionRotation[index] =
                std::bit_cast<float>(ownerRotation.motionRotationWords[index]);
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
