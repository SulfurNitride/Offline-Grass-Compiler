#include "ogc/GetLandTextureZydis.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <span>
#include <string>
#include <vector>

#if defined(__linux__)
#include <linux/memfd.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace
{
    int failures = 0;

    void Check(bool condition, const char* expression, int line)
    {
        if (!condition) {
            std::cerr << "FAIL line " << line << ": " << expression << '\n';
            ++failures;
        }
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    using ogc::land_texture_zydis::Decode;
    using ogc::land_texture_zydis::FailureReason;
    using ogc::land_texture_zydis::Serialize;
    using ogc::land_texture_zydis::kIntervalSha256;
    using ogc::land_texture_zydis::kIntervalSize;

    std::vector<std::byte> Range(std::initializer_list<std::uint8_t> prefix)
    {
        std::vector<std::byte> bytes(kIntervalSize, std::byte{ 0x90 });
        std::size_t offset = 0u;
        for (const auto value : prefix) {
            bytes[offset++] = static_cast<std::byte>(value);
        }
        return bytes;
    }

    void StraightLineAndReturn()
    {
        auto bytes = Range({ 0x90u, 0xC3u });
        const auto result = Decode(bytes, kIntervalSha256);
        CHECK(result.complete);
        CHECK(result.failure == FailureReason::none);
        CHECK(result.instructions.size() == 2u);
        CHECK(result.instructions[0].offset == 0u);
        CHECK(result.instructions[0].length == 1u);
        CHECK(result.instructions[1].offset == 1u);
        CHECK(result.instructions[1].category ==
            ogc::land_texture_zydis::InstructionCategory::near_return);
        CHECK(result.terminals.size() == 1u);
        CHECK(result.claimedByteCount == 2u);
        CHECK(result.unclaimedByteCount == kIntervalSize - 2u);
    }

    void ConditionalBranchAndCall()
    {
        auto conditional = Range({ 0x75u, 0x01u, 0x90u, 0xC3u });
        const auto branch = Decode(conditional, kIntervalSha256);
        CHECK(branch.complete);
        CHECK(branch.instructions.size() == 3u);
        CHECK(branch.edges.size() == 3u);

        auto call = Range({ 0xE8u, 0x05u, 0x00u, 0x00u, 0x00u, 0xC3u });
        call[10] = std::byte{ 0xC3 };
        const auto callResult = Decode(call, kIntervalSha256);
        CHECK(callResult.complete);
        CHECK(callResult.directCalls.size() == 1u);
        CHECK(callResult.directCalls[0].targetOffset == 10);
        CHECK(callResult.directCalls[0].inRange);
        CHECK(callResult.terminals.size() == 2u);
        CHECK(callResult.instructions.size() == 3u);
    }

    void ExternalCallAndTail()
    {
        // E8 with a target beyond this bounded interval, followed by RET.
        auto call = Range({ 0xE8u, 0xFBu, 0x0Fu, 0x00u, 0x00u, 0xC3u });
        const auto callResult = Decode(call, kIntervalSha256);
        CHECK(callResult.complete);
        CHECK(callResult.directCalls.size() == 1u);
        CHECK(!callResult.directCalls[0].inRange);
        CHECK(callResult.directCalls[0].targetOffset == 0x1000);
        CHECK(callResult.terminals.size() == 1u);

        auto jump = Range({ 0xE9u, 0xFBu, 0x0Fu, 0x00u, 0x00u });
        const auto jumpResult = Decode(jump, kIntervalSha256);
        CHECK(jumpResult.complete);
        CHECK(jumpResult.terminals.size() == 1u);
        CHECK(jumpResult.terminals[0].kind ==
            ogc::land_texture_zydis::TerminalKind::external_tail_jump);
        CHECK(jumpResult.terminals[0].targetOffset == 0x1000);
    }

    void RefusesUnsafeControlFlow()
    {
        auto indirect = Range({ 0xFFu, 0xE0u });
        auto result = Decode(indirect, kIntervalSha256);
        CHECK(!result.complete);
        CHECK(result.failure == FailureReason::indirect_jump);
        CHECK(result.failureOffset == 0u);

        auto middle = Range({ 0xEBu, 0xFFu });
        result = Decode(middle, kIntervalSha256);
        CHECK(!result.complete);
        CHECK(result.failure == FailureReason::branch_target_not_boundary);
        CHECK(result.failureOffset == 1u);

        auto escape = Range({ 0x75u, 0x7Fu });
        result = Decode(escape, kIntervalSha256);
        CHECK(!result.complete);
        CHECK(result.failure == FailureReason::branch_out_of_range);

        auto invalid = Range({ 0x0Fu });
        invalid[0] = std::byte{ 0x0F };
        invalid[1] = std::byte{ 0x0B };
        result = Decode(invalid, kIntervalSha256);
        CHECK(!result.complete);
        CHECK(result.failure == FailureReason::decode_failed ||
            result.failure == FailureReason::privileged_transfer);

        result = Decode(Range({ 0x90u }), "0");
        CHECK(!result.complete);
        CHECK(result.failure == FailureReason::expected_hash);
        result = Decode(std::span<const std::byte>{}, kIntervalSha256);
        CHECK(!result.complete);
        CHECK(result.failure == FailureReason::input_size);
    }

    void SerializerIsBoundedAndPrivateSafe()
    {
        const auto result = Decode(Range({ 0x90u, 0xC3u }), kIntervalSha256);
        const auto json = Serialize(result);
        CHECK(!json.empty());
        CHECK(json.size() <= ogc::land_texture_zydis::kMaximumResultBytes);
        CHECK(json.find("5ae6d9a9") != std::string::npos);
        CHECK(json.find("\"90\"") == std::string::npos);
        CHECK(json.find("path") == std::string::npos);
    }

#if defined(__linux__)
    void SealedDescriptorBoundary()
    {
        const int descriptor = static_cast<int>(syscall(
            SYS_memfd_create, "ogc-test", MFD_CLOEXEC | MFD_ALLOW_SEALING));
        CHECK(descriptor >= 0);
        if (descriptor < 0) return;
        auto bytes = Range({ 0x90u, 0xC3u });
        const auto written = write(descriptor, bytes.data(), bytes.size());
        CHECK(written == static_cast<ssize_t>(bytes.size()));
        const int seals = F_SEAL_WRITE | F_SEAL_GROW | F_SEAL_SHRINK | F_SEAL_SEAL;
        CHECK(fcntl(descriptor, F_ADD_SEALS, seals) == 0);
        const auto result = ogc::land_texture_zydis::DecodeDescriptor(
            descriptor, kIntervalSize, kIntervalSha256);
        // DecodeDescriptor is the production authenticated boundary.  The
        // project-authored vector is intentionally not the canonical image,
        // despite the caller asserting the canonical digest.  It must refuse
        // before handing any facts to the decoder worker.
        CHECK(!result.complete);
        CHECK(result.failure == FailureReason::expected_hash);
        CHECK(result.failureOffset == 0u);
        CHECK(result.instructions.empty());
        CHECK(result.edges.empty());
        CHECK(result.directCalls.empty());
        CHECK(result.terminals.empty());
        CHECK(result.claimedByteCount == 0u);
        CHECK(result.unclaimedByteCount == 0u);
        close(descriptor);

        const int ordinary = static_cast<int>(syscall(
            SYS_memfd_create, "ogc-test", MFD_CLOEXEC | MFD_ALLOW_SEALING));
        CHECK(ordinary >= 0);
        if (ordinary < 0) return;
        CHECK(write(ordinary, bytes.data(), bytes.size()) ==
            static_cast<ssize_t>(bytes.size()));
        const auto refused = ogc::land_texture_zydis::DecodeDescriptor(
            ordinary, kIntervalSize, kIntervalSha256);
        CHECK(!refused.complete);
        CHECK(refused.failure == FailureReason::input_not_sealed);
        close(ordinary);
    }
#endif
}

int main()
{
    StraightLineAndReturn();
    ConditionalBranchAndCall();
    ExternalCallAndTail();
    RefusesUnsafeControlFlow();
    SerializerIsBoundedAndPrivateSafe();
#if defined(__linux__)
    SealedDescriptorBoundary();
#endif
    return failures == 0 ? 0 : 1;
}
