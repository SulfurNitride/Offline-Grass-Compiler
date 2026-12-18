#include "ogc/NativeOwnerRotationBridge.h"

#include <array>
#include <cstdint>
#include <cstdio>

namespace
{
    constexpr std::array<std::uint32_t, 9> kControlledOwnerBits{
        0x3DCCF3BFu, 0xBF7EB702u, 0u,
        0x3F7EB702u, 0x3DCCF3BFu, 0u,
        0u, 0u, 0x3F800000u };

    [[nodiscard]] std::uint64_t Fnv1a(
        const std::array<std::uint32_t, 4>& quaternion,
        const std::array<std::uint32_t, 9>& motion) noexcept
    {
        std::uint64_t digest = 1469598103934665603ull;
        auto consume = [&digest](const std::uint32_t word) {
            for (unsigned byte = 0u; byte < 4u; ++byte) {
                digest ^= (word >> (byte * 8u)) & 0xFFu;
                digest *= 1099511628211ull;
            }
        };
        for (const std::uint32_t word : quaternion) {
            consume(word);
        }
        for (const std::uint32_t word : motion) {
            consume(word);
        }
        return digest;
    }
}

int main(const int argc, char**) noexcept
{
    if (argc != 1) {
        std::fprintf(stderr, "owner-rotation-probe-usage-refused\n");
        return 64;
    }
    const ogc::NativeOwnerRotationBridgeResult result =
        ogc::EvaluateNativeOwnerRotationBridge(
            ogc::NativeOwnerRotationBridgeInput{ kControlledOwnerBits });
    if (result.status != ogc::NativeOwnerRotationBridgeStatus::numericReady) {
        std::fprintf(stderr, "owner-rotation-probe-refused\n");
        return 1;
    }
    std::printf(
        "owner-rotation-bridge-parity schema=1 accepted=1 "
        "quaternion_lanes=4 motion_lanes=9 comparison_digest=%016llx\n",
        static_cast<unsigned long long>(Fnv1a(
            result.sourceQuaternionWords, result.motionRotationWords)));
    return 0;
}
