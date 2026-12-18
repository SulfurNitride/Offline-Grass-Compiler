#pragma once

#include "ogc/SetRotationNumericBridge.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ogc
{
    inline constexpr std::string_view kNativeOwnerRotationBridgeContract =
        "native-owner-rotation-to-set-rotation-bridge-v2";

    enum class NativeOwnerRotationBridgeStatus : std::uint8_t
    {
        numericReady,
        unsupportedOwnerRotation,
        bridgeRefused,
    };

    struct NativeOwnerRotationBridgeInput
    {
        std::array<std::uint32_t, 9> ownerWorldRotationBits{};
    };

    struct NativeOwnerRotationBridgeResult
    {
        NativeOwnerRotationBridgeStatus status{
            NativeOwnerRotationBridgeStatus::unsupportedOwnerRotation};
        std::array<std::uint32_t, 4> sourceQuaternionWords{};
        SetRotationNumericBridgeStatus bridgeStatus{
            SetRotationNumericBridgeStatus::inputWordInvalid};
        std::array<std::uint32_t, 9> motionRotationWords{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NativeOwnerRotationBridgeStatus::numericReady;
        }
    };

    static_assert(std::is_standard_layout_v<NativeOwnerRotationBridgeInput>);
    static_assert(std::is_standard_layout_v<NativeOwnerRotationBridgeResult>);
    static_assert(std::is_trivially_copyable_v<NativeOwnerRotationBridgeInput>);
    static_assert(std::is_trivially_copyable_v<NativeOwnerRotationBridgeResult>);
    static_assert(sizeof(NativeOwnerRotationBridgeInput::ownerWorldRotationBits) ==
                  36);
    static_assert(sizeof(NativeOwnerRotationBridgeResult::sourceQuaternionWords) ==
                  16);
    static_assert(sizeof(NativeOwnerRotationBridgeResult::motionRotationWords) ==
                  36);

    // This is the bounded, isolated source-to-arithmetic seam. It recognizes
    // only the two capsule matrices and the one public trace-positive
    // discriminator matrix established by the controlled evidence. The latter
    // is evaluated with the authenticated reciprocal trace-positive operation
    // order, then routed through the owned numeric bridge. This remains an
    // exact-matrix diagnostic seam, not a general matrix conversion or native
    // hkpMotion/engine contract.
    [[nodiscard]] NativeOwnerRotationBridgeResult
        EvaluateNativeOwnerRotationBridge(
            NativeOwnerRotationBridgeInput input) noexcept;
}
