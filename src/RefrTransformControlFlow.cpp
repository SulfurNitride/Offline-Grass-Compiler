#include "RefrTransformControlFlow.h"

#include <cstdint>

namespace grass_oracle::refr_control_flow
{
    ScanResult Scan(std::span<const std::byte> bytes)
    {
        if (bytes.empty()) {
            return ScanResult{ false, true, false, true };
        }
        if (bytes.size() > kMaximumFunctionBytes) {
            return ScanResult{ false, false, true, true };
        }

        ScanResult result{ true, false, false };
        for (std::size_t offset = 0u; offset < bytes.size(); ++offset) {
            const auto opcode = std::to_integer<std::uint8_t>(bytes[offset]);
            switch (opcode) {
            case 0xE8u:  // CALL rel32; resolved by the direct-callee pass.
                if (bytes.size() - offset < 5u) {
                    result.complete = false;
                    result.truncated = true;
                    result.unsafe = true;
                }
                break;
            case 0xE9u:  // JMP rel32; destination needs instruction proof.
                result.complete = false;
                result.unsafe = true;
                if (bytes.size() - offset < 5u) {
                    result.truncated = true;
                }
                break;
            case 0xEBu:  // JMP rel8; destination needs instruction proof.
                result.complete = false;
                result.unsafe = true;
                if (bytes.size() - offset < 2u) {
                    result.truncated = true;
                }
                break;
            case 0xFFu:
                if (bytes.size() - offset < 2u) {
                    result.complete = false;
                    result.truncated = true;
                    result.unsafe = true;
                    break;
                }
                // /2 CALL r/m64, /3 CALL far m16:64, /4 JMP r/m64, and
                // /5 JMP far m16:64.
                // Without ModRM/SIB decoding, all are incomplete evidence.
                {
                    const auto modrm = std::to_integer<std::uint8_t>(
                        bytes[offset + 1u]);
                    const auto group = static_cast<std::uint8_t>(
                        (modrm >> 3u) & 0x07u);
                    if (group == 2u || group == 3u || group == 4u || group == 5u) {
                        result.complete = false;
                        result.unsafe = true;
                    }
                }
                break;
            default:
                break;
            }
        }
        return result;
    }
}
