#include "ogc/NativeOwnerRotationBridge.h"

#include <array>
#include <cstddef>

namespace ogc
{
    namespace
    {
        constexpr std::array<std::uint32_t, 9> kIdentityOwnerBits{
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };

        constexpr std::array<std::uint32_t, 9>
            kPositiveZQuarterTurnOwnerBits{
                0u, 0xBF800000u, 0u,
                0x3F800000u, 0u, 0u,
                0u, 0u, 0x3F800000u };

        constexpr std::array<std::uint32_t, 4> kIdentityQuaternionWords{
            0u, 0u, 0u, 0x3F800000u };

        constexpr std::array<std::uint32_t, 4>
            kPositiveZQuarterTurnQuaternionWords{
                0u, 0u, 0x3F3504F3u, 0x3F3504F3u };

        constexpr std::array<std::uint32_t, 9>
            kTracePositiveControlledOwnerBits{
                0x3DCCF3BFu, 0xBF7EB702u, 0u,
                0x3F7EB702u, 0x3DCCF3BFu, 0u,
                0u, 0u, 0x3F800000u };


        [[nodiscard]] bool ExactBits(
            const std::array<std::uint32_t, 9>& actual,
            const std::array<std::uint32_t, 9>& expected) noexcept
        {
            return actual == expected;
        }

        [[nodiscard]] bool PaddingIsPositiveZero(
            const std::array<std::uint32_t, 12>& output) noexcept
        {
            return output[3] == 0u && output[7] == 0u && output[11] == 0u;
        }

        void CopyMotionColumns(
            const std::array<std::uint32_t, 12>& bridgeOutput,
            std::array<std::uint32_t, 9>& motionOutput) noexcept
        {
            constexpr std::array<std::size_t, 9> kMotionWordIndices{
                0u, 1u, 2u, 4u, 5u, 6u, 8u, 9u, 10u };
            for (std::size_t index = 0u; index < kMotionWordIndices.size();
                 ++index) {
                motionOutput[index] = bridgeOutput[kMotionWordIndices[index]];
            }
        }

        [[nodiscard]] NativeOwnerRotationBridgeResult
            EvaluateTracePositiveControlledMatrix(
                const std::array<std::uint32_t, 9>& matrix) noexcept
        {
            NativeOwnerRotationBridgeResult result;
            std::uint32_t traceFirst = 0u;
            std::uint32_t trace = 0u;
            std::uint32_t term = 0u;
            std::uint32_t root = 0u;
            std::uint32_t reciprocalS = 0u;
            std::uint32_t xSkew = 0u;
            std::uint32_t ySkew = 0u;
            std::uint32_t zSkew = 0u;
            std::uint32_t x = 0u;
            std::uint32_t y = 0u;
            std::uint32_t z = 0u;
            std::uint32_t w = 0u;

            auto status = EvaluateSetRotationBinary32Add(
                matrix[0], matrix[4], traceFirst);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Add(
                traceFirst, matrix[8], trace);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            if ((trace & 0x80000000u) != 0u ||
                (trace & 0x7FFFFFFFu) == 0u) {
                result.bridgeStatus =
                    SetRotationNumericBridgeStatus::internalInvariantFailure;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Add(trace, 0x3F800000u, term);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Sqrt(term, root);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Div(0x3F000000u, root, reciprocalS);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Sub(matrix[7], matrix[5], xSkew);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Sub(matrix[2], matrix[6], ySkew);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Sub(matrix[3], matrix[1], zSkew);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Mul(xSkew, reciprocalS, x);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Mul(ySkew, reciprocalS, y);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Mul(zSkew, reciprocalS, z);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            status = EvaluateSetRotationBinary32Mul(root, 0x3F000000u, w);
            if (status != SetRotationNumericBridgeStatus::numericReady) {
                result.bridgeStatus = status;
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }

            const std::array<std::uint32_t, 4> quaternion{x, y, z, w};
            const SetRotationNumericBridgeResult bridge =
                EvaluateSetRotationNumericBridge(
                    SetRotationNumericBridgeInput{ quaternion });
            result.bridgeStatus = bridge.status;
            if (!bridge || !PaddingIsPositiveZero(bridge.outputWords)) {
                if (bridge && !PaddingIsPositiveZero(bridge.outputWords)) {
                    result.bridgeStatus =
                        SetRotationNumericBridgeStatus::internalInvariantFailure;
                }
                result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
                return result;
            }
            result.sourceQuaternionWords = quaternion;
            CopyMotionColumns(bridge.outputWords, result.motionRotationWords);
            result.status = NativeOwnerRotationBridgeStatus::numericReady;
            return result;
        }
    }

    NativeOwnerRotationBridgeResult EvaluateNativeOwnerRotationBridge(
        NativeOwnerRotationBridgeInput input) noexcept
    {
        NativeOwnerRotationBridgeResult result;
        const std::array<std::uint32_t, 4>* quaternionWords = nullptr;
        if (ExactBits(input.ownerWorldRotationBits, kIdentityOwnerBits)) {
            quaternionWords = &kIdentityQuaternionWords;
        } else if (ExactBits(
                       input.ownerWorldRotationBits,
                       kPositiveZQuarterTurnOwnerBits)) {
            quaternionWords = &kPositiveZQuarterTurnQuaternionWords;
        } else if (ExactBits(
                       input.ownerWorldRotationBits,
                       kTracePositiveControlledOwnerBits)) {
            return EvaluateTracePositiveControlledMatrix(
                input.ownerWorldRotationBits);
        } else {
            return result;
        }

        const SetRotationNumericBridgeResult bridge =
            EvaluateSetRotationNumericBridge(SetRotationNumericBridgeInput{
                *quaternionWords });
        result.bridgeStatus = bridge.status;
        if (!bridge) {
            result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
            return result;
        }
        if (!PaddingIsPositiveZero(bridge.outputWords)) {
            result.bridgeStatus =
                SetRotationNumericBridgeStatus::internalInvariantFailure;
            result.status = NativeOwnerRotationBridgeStatus::bridgeRefused;
            return result;
        }
        result.sourceQuaternionWords = *quaternionWords;
        CopyMotionColumns(bridge.outputWords, result.motionRotationWords);
        result.status = NativeOwnerRotationBridgeStatus::numericReady;
        return result;
    }
}
