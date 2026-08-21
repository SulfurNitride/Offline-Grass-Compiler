#pragma once

#include <cstddef>
#include <span>

namespace grass_oracle::refr_control_flow
{
    inline constexpr std::size_t kMaximumFunctionBytes = 256u * 1024u;

    struct ScanResult
    {
        bool complete{};
        bool truncated{};
        bool rangeCapped{};
        bool unsafe{};
    };

    // This is intentionally a conservative opcode-prefix scan, not an x86
    // decoder. Any possible unconditional/tail transfer marks the exact
    // target incomplete until instruction boundaries and destinations are
    // independently proven. E8 is retained for the direct-callee pass.
    // FF /2 and /3 calls are also unresolved data-flow edges.
    ScanResult Scan(std::span<const std::byte> bytes);
}
