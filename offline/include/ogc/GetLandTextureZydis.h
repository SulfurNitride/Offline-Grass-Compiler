#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc::land_texture_zydis
{
    inline constexpr std::size_t kIntervalSize = 349u;
    inline constexpr std::string_view kIntervalSha256 =
        "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e";
    inline constexpr std::size_t kMaximumInstructions = 512u;
    inline constexpr std::size_t kMaximumEdges = 1024u;
    inline constexpr std::size_t kMaximumDirectCalls = 128u;
    inline constexpr std::size_t kMaximumTerminals = 128u;
    inline constexpr std::size_t kMaximumResultBytes = 64u * 1024u;

    enum class FailureReason : std::uint8_t
    {
        none,
        input_size,
        expected_hash,
        input_not_sealed,
        input_read,
        decoder_initialization,
        instruction_cap,
        worklist_cap,
        decode_failed,
        instruction_overlap,
        branch_overflow,
        branch_out_of_range,
        branch_target_not_boundary,
        indirect_call,
        far_call,
        indirect_jump,
        far_jump,
        unresolved_transfer,
        privileged_transfer,
        transaction_instruction,
        unsupported_control_flow,
    };

    enum class OperandKind : std::uint8_t
    {
        register_operand,
        memory_operand,
        pointer_operand,
        immediate_operand,
    };

    enum class InstructionCategory : std::uint8_t
    {
        ordinary,
        conditional_branch,
        unconditional_branch,
        direct_call,
        near_return,
    };

    enum class EdgeKind : std::uint8_t
    {
        conditional_taken,
        fallthrough,
        unconditional_target,
        call_target,
        call_fallthrough,
    };

    enum class TerminalKind : std::uint8_t
    {
        near_return,
        external_tail_jump,
    };

    struct Instruction
    {
        std::size_t offset{};
        std::size_t length{};
        InstructionCategory category{ InstructionCategory::ordinary };
        std::vector<OperandKind> operands;
    };

    struct Edge
    {
        std::size_t from{};
        std::size_t to{};
        EdgeKind kind{ EdgeKind::fallthrough };
    };

    struct DirectCall
    {
        std::size_t offset{};
        std::size_t length{};
        std::int64_t targetOffset{};
        bool inRange{};
    };

    struct Terminal
    {
        std::size_t offset{};
        TerminalKind kind{ TerminalKind::near_return };
        std::int64_t targetOffset{};
    };

    struct Result
    {
        bool complete{};
        FailureReason failure{ FailureReason::none };
        std::size_t failureOffset{};
        std::size_t claimedByteCount{};
        std::size_t unclaimedByteCount{};
        std::vector<Instruction> instructions;
        std::vector<Edge> edges;
        std::vector<DirectCall> directCalls;
        std::vector<Terminal> terminals;
    };

    // Decode is an unbound worker for project-authored synthetic vectors; the
    // production descriptor boundary below re-authenticates actual bytes.
    [[nodiscard]] Result Decode(
        std::span<const std::byte> bytes,
        std::string_view expectedSha256);

    // Read, hash, and validate one inherited, sealed descriptor. No pathname
    // is accepted by this interface.
    [[nodiscard]] Result DecodeDescriptor(
        int descriptor,
        std::size_t expectedSize,
        std::string_view expectedSha256);

    [[nodiscard]] std::string Serialize(const Result& result);
    [[nodiscard]] std::string FailureName(FailureReason reason);
}
