#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ogc
{
    static_assert(sizeof(std::uint32_t) == 4);

    inline constexpr std::string_view kSetRotationNumericBridgeContract =
        "set-rotation-numeric-bridge-f32-v2";
    inline constexpr std::string_view kSetRotationNumericBridgeNumericSpecSha256 =
        "12a96df3bd6f87ac21aa922cad99f6d20609b3b33f3f9005b62dc7a6f3eb57aa";
    inline constexpr std::string_view kSetRotationNumericBridgeCertificateSha256 =
        "98fb98a414ffcca4b163bd473c1fc8fe8e2b885a81a1dbbeb69c05a127340eed";

    enum class SetRotationNumericBridgeStatus : std::uint8_t
    {
        numericReady,
        inputWordInvalid,
        inputNonFinite,
        inputNonzeroSubnormal,
        inputComponentOutOfSupportedDomain,
        intermediateNonFinite,
        intermediateNonzeroSubnormal,
        arithmeticOverflow,
        outputEnvelopeExceeded,
        internalInvariantFailure,
    };

    struct SetRotationNumericBridgeInput
    {
        std::array<std::uint32_t, 4> words{};
    };

    struct SetRotationNumericBridgeResult
    {
        SetRotationNumericBridgeStatus status{
            SetRotationNumericBridgeStatus::inputWordInvalid};
        std::array<std::uint32_t, 12> outputWords{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == SetRotationNumericBridgeStatus::numericReady;
        }
    };

    static_assert(std::is_standard_layout_v<SetRotationNumericBridgeInput>);
    static_assert(std::is_standard_layout_v<SetRotationNumericBridgeResult>);
    static_assert(sizeof(SetRotationNumericBridgeInput::words) == 16);
    static_assert(sizeof(SetRotationNumericBridgeResult::outputWords) == 48);
    static_assert(std::is_trivially_copyable_v<SetRotationNumericBridgeInput>);
    static_assert(std::is_trivially_copyable_v<SetRotationNumericBridgeResult>);

    // This is a disconnected numeric-only seam.  The input is copied into an
    // owned four-word value and the twelve-word output is a separate local
    // value returned by value.  There is no caller-supplied output pointer,
    // so input/output lifetime and non-aliasing are properties of the API.
    // It does not model a native object, a SetRotation call, or side effects.
    [[nodiscard]] SetRotationNumericBridgeResult EvaluateSetRotationNumericBridge(
        SetRotationNumericBridgeInput input) noexcept;

    // These exact binary32 primitives are shared by the bounded owner-rotation
    // diagnostic. They use the same integer nearest-even implementation as the
    // 40-instruction bridge graph and have no host floating-point dependency.
    [[nodiscard]] SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Add(
        std::uint32_t left, std::uint32_t right, std::uint32_t& output) noexcept;
    [[nodiscard]] SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Sub(
        std::uint32_t left, std::uint32_t right, std::uint32_t& output) noexcept;
    [[nodiscard]] SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Mul(
        std::uint32_t left, std::uint32_t right, std::uint32_t& output) noexcept;
    [[nodiscard]] SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Div(
        std::uint32_t left, std::uint32_t right, std::uint32_t& output) noexcept;
    [[nodiscard]] SetRotationNumericBridgeStatus EvaluateSetRotationBinary32Sqrt(
        std::uint32_t input, std::uint32_t& output) noexcept;
}
