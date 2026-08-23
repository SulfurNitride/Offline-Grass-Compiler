#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace grass_oracle::refr_control_flow
{
    inline constexpr std::size_t kMaximumInstructionBytes = 15u;
    inline constexpr std::size_t kMaximumFunctionBytes = 256u * 1024u;

    inline constexpr std::size_t kMaximumInstructions = 65536u;
    inline constexpr std::size_t kMaximumWorklistEntries = 131072u;
    inline constexpr std::size_t kMaximumDirectCalls = 8192u;
    inline constexpr std::size_t kMaximumDirectTailJumps = 8192u;

    enum class FailureReason : std::uint8_t
    {
        none,
        empty_range,
        range_capped,
        instruction_cap,
        worklist_cap,
        call_cap,
        tail_jump_cap,
        decoder_initialization,
        decode_failed,
        instruction_overlap,
        branch_overflow,
        branch_out_of_range,
        branch_target_not_boundary,
        indirect_call,
        far_call,
        indirect_jump,
        far_jump,
        far_return,
        unresolved_transfer,
        privileged_transfer,
        unsupported_control_flow,
    };

    struct DirectCall
    {
        std::size_t offset{};
        std::size_t length{};
        std::int32_t displacement{};
        std::int64_t destinationOffset{};
        bool inRange{};
    };

    struct DirectTailJump
    {
        std::size_t offset{};
        std::size_t length{};
        std::int32_t displacement{};
        std::int64_t destinationOffset{};
    };

    struct ScanResult
    {
        bool complete{};
        bool truncated{};
        bool rangeCapped{};
        bool unsafe{};
        FailureReason reason{ FailureReason::none };
        std::vector<DirectCall> directCalls;
        std::vector<DirectTailJump> directTailJumps;
    };

    enum class EntryJumpKind : std::uint8_t
    {
        notJump,
        directRelative,
        unsupported,
        decodeFailed,
    };

    struct EntryJumpResult
    {
        EntryJumpKind kind{ EntryJumpKind::decodeFailed };
        std::uint8_t length{};
        std::int32_t displacement{};
    };

    // Decode exactly the first x86-64 instruction. Only a short or near,
    // immediate-relative unconditional jump is accepted as a resolvable
    // entry thunk; indirect/far jumps remain explicitly unsupported.
    [[nodiscard]] EntryJumpResult DecodeEntryJump(
        std::span<const std::byte> bytes);

    // Decode only instructions reachable from range offset zero in x86-64 long
    // mode. Completeness is a proof of those reachable paths, not arbitrary
    // decoding of padding or other unreachable bytes in the unwind range.
    // Relative calls and unconditional tail jumps are reported even when
    // their destinations leave this range; callers may resolve those
    // destinations through a bounded closure. Conditional branches remain
    // complete only when both paths stay inside this exact range.
    [[nodiscard]] ScanResult Scan(std::span<const std::byte> bytes);

    // Checked signed address arithmetic shared by the bounded native closure.
    [[nodiscard]] std::optional<std::uintptr_t> AddSignedAddress(
        std::uintptr_t base,
        std::int64_t offset) noexcept;
}
