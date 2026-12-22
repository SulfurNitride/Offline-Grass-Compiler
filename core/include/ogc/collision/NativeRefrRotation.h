#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ogc
{
    inline constexpr std::string_view kNativeRefrRotationContract =
        "native-refr-transform-f32-v1";

    enum class NativeRefrRotationStatus : std::uint8_t
    {
        ready,
        nonFiniteInput,
        argumentOutOfSupportedDomain,
    };

    struct NativeRefrTrigResult
    {
        NativeRefrRotationStatus status{
            NativeRefrRotationStatus::nonFiniteInput };
        std::uint32_t sinBits{};
        std::uint32_t cosBits{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NativeRefrRotationStatus::ready;
        }
    };

    struct NativeRefrRotationResult
    {
        NativeRefrRotationStatus status{
            NativeRefrRotationStatus::nonFiniteInput };
        std::array<std::uint32_t, 9> matrixBits{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NativeRefrRotationStatus::ready;
        }
    };

    // Clean-room binary32 implementation of the bounded native helper contract
    // promoted by ADR-0027. Inputs and outputs are bits so signed zero and every
    // rounding boundary remain observable. Large/table argument reduction is
    // intentionally unsupported and fails closed.
    [[nodiscard]] NativeRefrTrigResult EvaluateNativeRefrSinCos(
        std::uint32_t angleBits) noexcept;

    // Constructs the captured right-associated matrix
    // Rx(-x) * (Ry(-y) * Rz(-z)).
    [[nodiscard]] NativeRefrRotationResult BuildNativeRefrRotation(
        const std::array<std::uint32_t, 3>& angleBits) noexcept;
}
