#include "ogc/GetLandTextureZydis.h"

#include <Zydis/Zydis.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <queue>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(__linux__)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ogc::land_texture_zydis
{
    namespace
    {
        // This bounded implementation is deliberately local to the sealed
        // descriptor boundary.  The production path hashes exactly the
        // already-read 349-byte interval; it never hashes or reopens a
        // caller pathname and it does not shell out to a digest utility.
        constexpr std::array<std::uint32_t, 64> kSha256RoundConstants{
            0x428A2F98u, 0x71374491u, 0xB5C0FBCFu, 0xE9B5DBA5u,
            0x3956C25Bu, 0x59F111F1u, 0x923F82A4u, 0xAB1C5ED5u,
            0xD807AA98u, 0x12835B01u, 0x243185BEu, 0x550C7DC3u,
            0x72BE5D74u, 0x80DEB1FEu, 0x9BDC06A7u, 0xC19BF174u,
            0xE49B69C1u, 0xEFBE4786u, 0x0FC19DC6u, 0x240CA1CCu,
            0x2DE92C6Fu, 0x4A7484AAu, 0x5CB0A9DCu, 0x76F988DAu,
            0x983E5152u, 0xA831C66Du, 0xB00327C8u, 0xBF597FC7u,
            0xC6E00BF3u, 0xD5A79147u, 0x06CA6351u, 0x14292967u,
            0x27B70A85u, 0x2E1B2138u, 0x4D2C6DFCu, 0x53380D13u,
            0x650A7354u, 0x766A0ABBu, 0x81C2C92Eu, 0x92722C85u,
            0xA2BFE8A1u, 0xA81A664Bu, 0xC24B8B70u, 0xC76C51A3u,
            0xD192E819u, 0xD6990624u, 0xF40E3585u, 0x106AA070u,
            0x19A4C116u, 0x1E376C08u, 0x2748774Cu, 0x34B0BCB5u,
            0x391C0CB3u, 0x4ED8AA4Au, 0x5B9CCA4Fu, 0x682E6FF3u,
            0x748F82EEu, 0x78A5636Fu, 0x84C87814u, 0x8CC70208u,
            0x90BEFFFAu, 0xA4506CEBu, 0xBEF9A3F7u, 0xC67178F2u,
        };

        constexpr std::uint32_t RotateRight(std::uint32_t value, unsigned count)
        {
            return (value >> count) | (value << (32u - count));
        }

        void HashBlock(std::array<std::uint32_t, 8>& state,
            const std::array<std::uint8_t, 64>& block)
        {
            std::array<std::uint32_t, 64> schedule{};
            for (std::size_t index = 0u; index < 16u; ++index) {
                const auto base = index * 4u;
                schedule[index] =
                    (static_cast<std::uint32_t>(block[base]) << 24u) |
                    (static_cast<std::uint32_t>(block[base + 1u]) << 16u) |
                    (static_cast<std::uint32_t>(block[base + 2u]) << 8u) |
                    static_cast<std::uint32_t>(block[base + 3u]);
            }
            for (std::size_t index = 16u; index < schedule.size(); ++index) {
                const auto s0 = RotateRight(schedule[index - 15u], 7u) ^
                    RotateRight(schedule[index - 15u], 18u) ^
                    (schedule[index - 15u] >> 3u);
                const auto s1 = RotateRight(schedule[index - 2u], 17u) ^
                    RotateRight(schedule[index - 2u], 19u) ^
                    (schedule[index - 2u] >> 10u);
                schedule[index] = schedule[index - 16u] + s0 +
                    schedule[index - 7u] + s1;
            }

            auto a = state[0];
            auto b = state[1];
            auto c = state[2];
            auto d = state[3];
            auto e = state[4];
            auto f = state[5];
            auto g = state[6];
            auto h = state[7];
            for (std::size_t index = 0u; index < schedule.size(); ++index) {
                const auto sum1 = RotateRight(e, 6u) ^ RotateRight(e, 11u) ^
                    RotateRight(e, 25u);
                const auto choice = (e & f) ^ ((~e) & g);
                const auto temp1 = h + sum1 + choice +
                    kSha256RoundConstants[index] + schedule[index];
                const auto sum0 = RotateRight(a, 2u) ^ RotateRight(a, 13u) ^
                    RotateRight(a, 22u);
                const auto majority = (a & b) ^ (a & c) ^ (b & c);
                const auto temp2 = sum0 + majority;
                h = g;
                g = f;
                f = e;
                e = d + temp1;
                d = c;
                c = b;
                b = a;
                a = temp1 + temp2;
            }
            state[0] += a;
            state[1] += b;
            state[2] += c;
            state[3] += d;
            state[4] += e;
            state[5] += f;
            state[6] += g;
            state[7] += h;
        }

        std::string Sha256(std::span<const std::byte> bytes)
        {
            std::array<std::uint32_t, 8> state{
                0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au,
                0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u,
            };
            std::array<std::uint8_t, 64> block{};
            std::size_t offset = 0u;
            while (bytes.size() - offset >= block.size()) {
                for (std::size_t index = 0u; index < block.size(); ++index) {
                    block[index] = std::to_integer<std::uint8_t>(
                        bytes[offset + index]);
                }
                HashBlock(state, block);
                offset += block.size();
            }

            block.fill(0u);
            const auto remaining = bytes.size() - offset;
            for (std::size_t index = 0u; index < remaining; ++index) {
                block[index] = std::to_integer<std::uint8_t>(
                    bytes[offset + index]);
            }
            block[remaining] = 0x80u;
            const auto bitLength = static_cast<std::uint64_t>(bytes.size()) * 8u;
            if (remaining >= 56u) {
                HashBlock(state, block);
                block.fill(0u);
            }
            for (std::size_t index = 0u; index < 8u; ++index) {
                block[63u - index] = static_cast<std::uint8_t>(
                    bitLength >> (index * 8u));
            }
            HashBlock(state, block);

            constexpr char kHex[] = "0123456789abcdef";
            std::string digest;
            digest.reserve(64u);
            for (const auto word : state) {
                for (unsigned shift = 28u;; shift -= 4u) {
                    digest.push_back(kHex[(word >> shift) & 0x0Fu]);
                    if (shift == 0u) break;
                }
            }
            return digest;
        }

        struct Working
        {
            Result result{ true, FailureReason::none, 0u, 0u, 0u, {}, {}, {}, {} };
            std::vector<int> owners;
            std::vector<bool> queued;
            std::queue<std::size_t> worklist;
        };

        void Fail(Working& state, FailureReason reason, std::size_t offset)
        {
            if (!state.result.complete) {
                return;
            }
            state.result.complete = false;
            state.result.failure = reason;
            state.result.failureOffset = offset;
            state.result.claimedByteCount = 0u;
            state.result.unclaimedByteCount = 0u;
            state.result.instructions.clear();
            state.result.edges.clear();
            state.result.directCalls.clear();
            state.result.terminals.clear();
        }

        bool Queue(Working& state, std::size_t offset)
        {
            if (offset >= state.owners.size()) {
                Fail(state, FailureReason::branch_out_of_range, offset);
                return false;
            }
            const auto owner = state.owners[offset];
            if (owner >= 0 && static_cast<std::size_t>(owner) != offset) {
                Fail(state, FailureReason::branch_target_not_boundary, offset);
                return false;
            }
            if (state.queued[offset]) {
                return true;
            }
            if (state.worklist.size() >= kMaximumInstructions) {
                Fail(state, FailureReason::worklist_cap, offset);
                return false;
            }
            state.queued[offset] = true;
            state.worklist.push(offset);
            return true;
        }

        bool AddEdge(Working& state, std::size_t from, std::size_t to, EdgeKind kind)
        {
            if (state.result.edges.size() >= kMaximumEdges) {
                Fail(state, FailureReason::unsupported_control_flow, from);
                return false;
            }
            state.result.edges.push_back(Edge{ from, to, kind });
            return true;
        }

        bool AddTerminal(
            Working& state, std::size_t offset, TerminalKind kind,
            std::int64_t targetOffset)
        {
            if (state.result.terminals.size() >= kMaximumTerminals) {
                Fail(state, FailureReason::unsupported_control_flow, offset);
                return false;
            }
            state.result.terminals.push_back(Terminal{ offset, kind, targetOffset });
            return true;
        }

        bool AddRelative(
            std::size_t offset, std::size_t length, std::int64_t displacement,
            std::int64_t& destination)
        {
            if (offset > static_cast<std::size_t>(
                    std::numeric_limits<std::int64_t>::max()) ||
                length > static_cast<std::size_t>(
                    std::numeric_limits<std::int64_t>::max()) - offset) {
                return false;
            }
            const auto next = static_cast<std::int64_t>(offset + length);
            if ((displacement > 0 &&
                 next > std::numeric_limits<std::int64_t>::max() - displacement) ||
                (displacement < 0 &&
                 next < std::numeric_limits<std::int64_t>::min() - displacement)) {
                return false;
            }
            destination = next + displacement;
            return true;
        }

        bool IsRelativeImmediate(
            const ZydisDecodedInstruction& instruction,
            const ZydisDecodedOperand* operands)
        {
            return instruction.operand_count_visible == 1u &&
                operands[0].type == ZYDIS_OPERAND_TYPE_IMMEDIATE &&
                operands[0].imm.is_relative;
        }

        bool IsDangerous(const ZydisDecodedInstruction& instruction)
        {
            if ((instruction.attributes & ZYDIS_ATTRIB_IS_PRIVILEGED) != 0u) {
                return true;
            }
            switch (instruction.meta.category) {
            case ZYDIS_CATEGORY_INTERRUPT:
            case ZYDIS_CATEGORY_SGX:
            case ZYDIS_CATEGORY_SYSCALL:
            case ZYDIS_CATEGORY_SYSRET:
            case ZYDIS_CATEGORY_SYSTEM:
            case ZYDIS_CATEGORY_UINTR:
                return true;
            default:
                break;
            }
            switch (instruction.mnemonic) {
            case ZYDIS_MNEMONIC_UD0:
            case ZYDIS_MNEMONIC_UD1:
            case ZYDIS_MNEMONIC_UD2:
            case ZYDIS_MNEMONIC_IRET:
            case ZYDIS_MNEMONIC_IRETD:
            case ZYDIS_MNEMONIC_IRETQ:
            case ZYDIS_MNEMONIC_RSM:
                return true;
            default:
                return false;
            }
        }

        bool OperandKinds(
            const ZydisDecodedInstruction& instruction,
            const ZydisDecodedOperand* operands,
            std::vector<OperandKind>& output)
        {
            if (instruction.operand_count_visible > ZYDIS_MAX_OPERAND_COUNT) {
                return false;
            }
            output.clear();
            output.reserve(instruction.operand_count_visible);
            for (std::uint8_t index = 0u;
                 index < instruction.operand_count_visible; ++index) {
                switch (operands[index].type) {
                case ZYDIS_OPERAND_TYPE_REGISTER:
                    output.push_back(OperandKind::register_operand);
                    break;
                case ZYDIS_OPERAND_TYPE_MEMORY:
                    output.push_back(OperandKind::memory_operand);
                    break;
                case ZYDIS_OPERAND_TYPE_POINTER:
                    output.push_back(OperandKind::pointer_operand);
                    break;
                case ZYDIS_OPERAND_TYPE_IMMEDIATE:
                    output.push_back(OperandKind::immediate_operand);
                    break;
                default:
                    return false;
                }
            }
            return true;
        }

        bool IsShortOrNear(ZydisBranchType type)
        {
            return type == ZYDIS_BRANCH_TYPE_SHORT ||
                type == ZYDIS_BRANCH_TYPE_NEAR;
        }

        bool IsConditional(const ZydisDecodedInstruction& instruction)
        {
            return instruction.meta.category == ZYDIS_CATEGORY_COND_BR;
        }

        bool IsNearReturn(const ZydisDecodedInstruction& instruction)
        {
            return instruction.meta.category == ZYDIS_CATEGORY_RET &&
                instruction.mnemonic == ZYDIS_MNEMONIC_RET &&
                instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_NEAR;
        }

        std::string Number(std::int64_t value)
        {
            char buffer[32]{};
            const auto converted = std::to_chars(
                std::begin(buffer), std::end(buffer), value);
            return converted.ec == std::errc{} ?
                std::string(buffer, converted.ptr) : std::string{};
        }

        std::string SizeNumber(std::size_t value)
        {
            return Number(static_cast<std::int64_t>(value));
        }

        std::string Quote(std::string_view value)
        {
            std::string result;
            result.reserve(value.size() + 2u);
            result.push_back('"');
            result.append(value);
            result.push_back('"');
            return result;
        }

        std::string OperandName(OperandKind kind)
        {
            switch (kind) {
            case OperandKind::register_operand: return "register";
            case OperandKind::memory_operand: return "memory";
            case OperandKind::pointer_operand: return "pointer";
            case OperandKind::immediate_operand: return "immediate";
            }
            return "invalid";
        }

        std::string CategoryName(InstructionCategory category)
        {
            switch (category) {
            case InstructionCategory::ordinary: return "ordinary";
            case InstructionCategory::conditional_branch: return "conditional-branch";
            case InstructionCategory::unconditional_branch: return "unconditional-branch";
            case InstructionCategory::direct_call: return "direct-call";
            case InstructionCategory::near_return: return "near-return";
            }
            return "invalid";
        }

        std::string EdgeName(EdgeKind kind)
        {
            switch (kind) {
            case EdgeKind::conditional_taken: return "conditional-taken";
            case EdgeKind::fallthrough: return "fallthrough";
            case EdgeKind::unconditional_target: return "unconditional-target";
            case EdgeKind::call_target: return "call-target";
            case EdgeKind::call_fallthrough: return "call-fallthrough";
            }
            return "invalid";
        }

        std::string TerminalName(TerminalKind kind)
        {
            switch (kind) {
            case TerminalKind::near_return: return "near-return";
            case TerminalKind::external_tail_jump: return "external-tail-jump";
            }
            return "invalid";
        }
    }

    std::string FailureName(FailureReason reason)
    {
        switch (reason) {
        case FailureReason::none: return "none";
        case FailureReason::input_size: return "input-size";
        case FailureReason::expected_hash: return "expected-hash";
        case FailureReason::input_not_sealed: return "input-not-sealed";
        case FailureReason::input_read: return "input-read";
        case FailureReason::decoder_initialization: return "decoder-initialization";
        case FailureReason::instruction_cap: return "instruction-cap";
        case FailureReason::worklist_cap: return "worklist-cap";
        case FailureReason::decode_failed: return "decode-failed";
        case FailureReason::instruction_overlap: return "instruction-overlap";
        case FailureReason::branch_overflow: return "branch-overflow";
        case FailureReason::branch_out_of_range: return "branch-out-of-range";
        case FailureReason::branch_target_not_boundary: return "branch-target-not-boundary";
        case FailureReason::indirect_call: return "indirect-call";
        case FailureReason::far_call: return "far-call";
        case FailureReason::indirect_jump: return "indirect-jump";
        case FailureReason::far_jump: return "far-jump";
        case FailureReason::unresolved_transfer: return "unresolved-transfer";
        case FailureReason::privileged_transfer: return "privileged-transfer";
        case FailureReason::transaction_instruction: return "transaction-instruction";
        case FailureReason::unsupported_control_flow: return "unsupported-control-flow";
        }
        return "unsupported-control-flow";
    }

    Result Decode(std::span<const std::byte> bytes, std::string_view expectedSha256)
    {
        Result invalid{};
        invalid.complete = false;
        if (bytes.size() != kIntervalSize) {
            invalid.failure = FailureReason::input_size;
            invalid.failureOffset = bytes.size();
            return invalid;
        }
        if (expectedSha256 != kIntervalSha256) {
            invalid.failure = FailureReason::expected_hash;
            return invalid;
        }

        ZydisDecoder decoder{};
        if (!ZYAN_SUCCESS(ZydisDecoderInit(
                &decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64))) {
            invalid.failure = FailureReason::decoder_initialization;
            return invalid;
        }

        Working state{};
        state.owners.assign(bytes.size(), -1);
        state.queued.assign(bytes.size(), false);
        Queue(state, 0u);
        while (state.result.complete && !state.worklist.empty()) {
            const auto offset = state.worklist.front();
            state.worklist.pop();
            if (state.result.instructions.size() >= kMaximumInstructions) {
                Fail(state, FailureReason::instruction_cap, offset);
                break;
            }
            if (offset >= bytes.size()) {
                Fail(state, FailureReason::branch_out_of_range, offset);
                break;
            }
            if (state.owners[offset] >= 0 &&
                static_cast<std::size_t>(state.owners[offset]) != offset) {
                Fail(state, FailureReason::branch_target_not_boundary, offset);
                break;
            }

            ZydisDecodedInstruction instruction{};
            ZydisDecodedOperand operands[ZYDIS_MAX_OPERAND_COUNT]{};
            const auto status = ZydisDecoderDecodeFull(
                &decoder, bytes.data() + offset, bytes.size() - offset,
                &instruction, operands);
            if (!ZYAN_SUCCESS(status) || instruction.length == 0u ||
                instruction.length > bytes.size() - offset) {
                Fail(state, FailureReason::decode_failed, offset);
                break;
            }
            const auto length = static_cast<std::size_t>(instruction.length);
            const auto end = offset + length;
            for (std::size_t index = offset; index < end; ++index) {
                if (state.owners[index] >= 0 &&
                    static_cast<std::size_t>(state.owners[index]) != offset) {
                    Fail(state, FailureReason::instruction_overlap, offset);
                    break;
                }
            }
            if (!state.result.complete) {
                break;
            }
            std::vector<OperandKind> operandKinds;
            if (!OperandKinds(instruction, operands, operandKinds)) {
                Fail(state, FailureReason::unsupported_control_flow, offset);
                break;
            }
            for (std::size_t index = offset; index < end; ++index) {
                state.owners[index] = static_cast<int>(offset);
            }

            InstructionCategory category = InstructionCategory::ordinary;
            if (IsNearReturn(instruction)) {
                category = InstructionCategory::near_return;
            } else if (IsConditional(instruction)) {
                category = InstructionCategory::conditional_branch;
            } else if (instruction.meta.category == ZYDIS_CATEGORY_UNCOND_BR) {
                category = InstructionCategory::unconditional_branch;
            } else if (instruction.meta.category == ZYDIS_CATEGORY_CALL) {
                category = InstructionCategory::direct_call;
            } else if (instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NONE) {
                Fail(state, FailureReason::unsupported_control_flow, offset);
                break;
            }
            if (instruction.mnemonic == ZYDIS_MNEMONIC_XBEGIN ||
                instruction.mnemonic == ZYDIS_MNEMONIC_XEND) {
                Fail(state, FailureReason::transaction_instruction, offset);
                break;
            }
            if (instruction.mnemonic == ZYDIS_MNEMONIC_XABORT) {
                Fail(state, FailureReason::unresolved_transfer, offset);
                break;
            }
            if (IsDangerous(instruction)) {
                Fail(state, FailureReason::privileged_transfer, offset);
                break;
            }
            state.result.instructions.push_back(
                Instruction{ offset, length, category, std::move(operandKinds) });

            if (category == InstructionCategory::near_return) {
                if (!AddTerminal(state, offset, TerminalKind::near_return, 0)) {
                    break;
                }
                continue;
            }
            if (category == InstructionCategory::direct_call) {
                if (instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_FAR) {
                    Fail(state, FailureReason::far_call, offset);
                    break;
                }
                if (instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NEAR ||
                    !IsRelativeImmediate(instruction, operands)) {
                    Fail(state, FailureReason::indirect_call, offset);
                    break;
                }
                std::int64_t target{};
                if (!AddRelative(offset, length, operands[0].imm.value.s, target)) {
                    Fail(state, FailureReason::branch_overflow, offset);
                    break;
                }
                const bool inRange = target >= 0 && target <
                    static_cast<std::int64_t>(bytes.size());
                if (state.result.directCalls.size() >= kMaximumDirectCalls) {
                    Fail(state, FailureReason::unsupported_control_flow, offset);
                    break;
                }
                state.result.directCalls.push_back(
                    DirectCall{ offset, length, target, inRange });
                if (!AddEdge(state, offset, end, EdgeKind::call_fallthrough)) {
                    break;
                }
                if (!Queue(state, end)) {
                    break;
                }
                if (inRange) {
                    const auto destination = static_cast<std::size_t>(target);
                    if (!AddEdge(state, offset, destination, EdgeKind::call_target) ||
                        !Queue(state, destination)) {
                        break;
                    }
                }
                continue;
            }
            if (category == InstructionCategory::conditional_branch) {
                if (instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_FAR) {
                    Fail(state, FailureReason::far_jump, offset);
                    break;
                }
                if (!IsShortOrNear(instruction.meta.branch_type) ||
                    !IsRelativeImmediate(instruction, operands)) {
                    Fail(state, FailureReason::indirect_jump, offset);
                    break;
                }
                std::int64_t target{};
                if (!AddRelative(offset, length, operands[0].imm.value.s, target)) {
                    Fail(state, FailureReason::branch_overflow, offset);
                    break;
                }
                if (target < 0 || target >= static_cast<std::int64_t>(bytes.size())) {
                    Fail(state, FailureReason::branch_out_of_range, offset);
                    break;
                }
                const auto destination = static_cast<std::size_t>(target);
                if (!AddEdge(state, offset, destination, EdgeKind::conditional_taken) ||
                    !Queue(state, destination) ||
                    !AddEdge(state, offset, end, EdgeKind::fallthrough) ||
                    !Queue(state, end)) {
                    break;
                }
                continue;
            }
            if (category == InstructionCategory::unconditional_branch) {
                if (instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_FAR) {
                    Fail(state, FailureReason::far_jump, offset);
                    break;
                }
                if (!IsShortOrNear(instruction.meta.branch_type) ||
                    !IsRelativeImmediate(instruction, operands)) {
                    Fail(state, FailureReason::indirect_jump, offset);
                    break;
                }
                std::int64_t target{};
                if (!AddRelative(offset, length, operands[0].imm.value.s, target)) {
                    Fail(state, FailureReason::branch_overflow, offset);
                    break;
                }
                if (target < 0 || target >= static_cast<std::int64_t>(bytes.size())) {
                    if (!AddTerminal(
                            state, offset, TerminalKind::external_tail_jump, target)) {
                        break;
                    }
                    continue;
                }
                const auto destination = static_cast<std::size_t>(target);
                if (!AddEdge(state, offset, destination, EdgeKind::unconditional_target) ||
                    !Queue(state, destination)) {
                    break;
                }
                continue;
            }
            if (IsDangerous(instruction)) {
                Fail(state, FailureReason::privileged_transfer, offset);
                break;
            }
            if (end >= bytes.size()) {
                Fail(state, FailureReason::branch_out_of_range, offset);
                break;
            }
            if (!AddEdge(state, offset, end, EdgeKind::fallthrough) ||
                !Queue(state, end)) {
                break;
            }
        }

        if (!state.result.complete) {
            return state.result;
        }
        std::sort(state.result.instructions.begin(), state.result.instructions.end(),
            [](const Instruction& left, const Instruction& right) {
                return left.offset < right.offset;
            });
        std::sort(state.result.edges.begin(), state.result.edges.end(),
            [](const Edge& left, const Edge& right) {
                if (left.from != right.from) return left.from < right.from;
                if (left.to != right.to) return left.to < right.to;
                return static_cast<int>(left.kind) < static_cast<int>(right.kind);
            });
        std::sort(state.result.directCalls.begin(), state.result.directCalls.end(),
            [](const DirectCall& left, const DirectCall& right) {
                return left.offset < right.offset;
            });
        std::sort(state.result.terminals.begin(), state.result.terminals.end(),
            [](const Terminal& left, const Terminal& right) {
                return left.offset < right.offset;
            });
        state.result.claimedByteCount = static_cast<std::size_t>(std::count_if(
            state.owners.begin(), state.owners.end(), [](int owner) { return owner >= 0; }));
        state.result.unclaimedByteCount = bytes.size() - state.result.claimedByteCount;
        return state.result;
    }

    Result DecodeDescriptor(
        int descriptor, std::size_t expectedSize, std::string_view expectedSha256)
    {
#if !defined(__linux__)
        (void)descriptor;
        (void)expectedSize;
        (void)expectedSha256;
        Result result{};
        result.failure = FailureReason::input_not_sealed;
        return result;
#else
        if (expectedSize != kIntervalSize) {
            Result result{};
            result.failure = FailureReason::input_size;
            result.failureOffset = expectedSize;
            return result;
        }
        if (expectedSha256 != kIntervalSha256) {
            Result result{};
            result.failure = FailureReason::expected_hash;
            return result;
        }
        Result invalid{};
        invalid.failure = FailureReason::input_read;
        if (descriptor < 0) {
            return invalid;
        }
        struct stat info{};
        if (fstat(descriptor, &info) != 0 || !S_ISREG(info.st_mode) ||
            info.st_size != static_cast<off_t>(kIntervalSize)) {
            invalid.failure = FailureReason::input_size;
            return invalid;
        }
#if defined(F_GET_SEALS) && defined(F_SEAL_WRITE) && defined(F_SEAL_GROW) && \
    defined(F_SEAL_SHRINK) && defined(F_SEAL_SEAL)
        const int required = F_SEAL_WRITE | F_SEAL_GROW | F_SEAL_SHRINK | F_SEAL_SEAL;
        const int seals = fcntl(descriptor, F_GET_SEALS);
        if (seals < 0 || (seals & required) != required) {
            invalid.failure = FailureReason::input_not_sealed;
            return invalid;
        }
#else
        invalid.failure = FailureReason::input_not_sealed;
        return invalid;
#endif
        std::vector<std::byte> bytes(kIntervalSize);
        std::size_t offset = 0u;
        while (offset < bytes.size()) {
            const auto count = pread(
                descriptor, bytes.data() + offset, bytes.size() - offset,
                static_cast<off_t>(offset));
            if (count <= 0) {
                invalid.failure = FailureReason::input_read;
                invalid.failureOffset = offset;
                return invalid;
            }
            offset += static_cast<std::size_t>(count);
        }
        std::byte extra{};
        if (pread(descriptor, &extra, 1u, static_cast<off_t>(kIntervalSize)) > 0) {
            invalid.failure = FailureReason::input_size;
            invalid.failureOffset = kIntervalSize;
            return invalid;
        }
        // Decode() is intentionally an unbound worker for project-authored
        // unit vectors.  The production descriptor boundary must bind the
        // actual sealed bytes, not merely trust the caller's digest string.
        const auto actualSha256 = Sha256(bytes);
        if (actualSha256 != kIntervalSha256 || actualSha256 != expectedSha256) {
            invalid.failure = FailureReason::expected_hash;
            invalid.failureOffset = 0u;
            return invalid;
        }
        return Decode(bytes, actualSha256);
#endif
    }

    std::string Serialize(const Result& result)
    {
        std::string output;
        output.reserve(kMaximumResultBytes);
        output += "{\"schema\":1,\"event\":\"tes-get-land-texture-zydis-ir\",\"runtime\":\"1.6.1170.0\",\"interval_size\":";
        output += SizeNumber(kIntervalSize);
        output += ",\"interval_sha256\":";
        output += Quote(kIntervalSha256);
        output += ",\"status\":";
        output += Quote(result.complete ? "complete" : "refused");
        output += ",\"failure\":";
        if (result.complete) {
            output += "null";
        } else {
            output += "{\"reason\":";
            output += Quote(FailureName(result.failure));
            output += ",\"offset\":";
            output += SizeNumber(result.failureOffset);
            output += "}";
        }
        output += ",\"reachable\":{\"instruction_count\":";
        output += SizeNumber(result.instructions.size());
        output += ",\"claimed_byte_count\":";
        output += SizeNumber(result.claimedByteCount);
        output += ",\"unclaimed_byte_count\":";
        output += SizeNumber(result.unclaimedByteCount);
        output += ",\"instructions\":[";
        for (std::size_t index = 0u; index < result.instructions.size(); ++index) {
            if (index != 0u) output.push_back(',');
            const auto& item = result.instructions[index];
            output += "{\"offset\":" + SizeNumber(item.offset) +
                ",\"length\":" + SizeNumber(item.length) +
                ",\"category\":" + Quote(CategoryName(item.category)) +
                ",\"operand_kinds\":[";
            for (std::size_t operand = 0u; operand < item.operands.size(); ++operand) {
                if (operand != 0u) output.push_back(',');
                output += Quote(OperandName(item.operands[operand]));
            }
            output += "]}";
        }
        output += "],\"edges\":[";
        for (std::size_t index = 0u; index < result.edges.size(); ++index) {
            if (index != 0u) output.push_back(',');
            const auto& edge = result.edges[index];
            output += "[" + SizeNumber(edge.from) + "," + SizeNumber(edge.to) +
                "," + Quote(EdgeName(edge.kind)) + "]";
        }
        output += "],\"direct_calls\":[";
        for (std::size_t index = 0u; index < result.directCalls.size(); ++index) {
            if (index != 0u) output.push_back(',');
            const auto& call = result.directCalls[index];
            output += "{\"offset\":" + SizeNumber(call.offset) +
                ",\"length\":" + SizeNumber(call.length) +
                ",\"target_offset\":" + Number(call.targetOffset) +
                ",\"in_range\":" + (call.inRange ? "true" : "false") + "}";
        }
        output += "],\"terminals\":[";
        for (std::size_t index = 0u; index < result.terminals.size(); ++index) {
            if (index != 0u) output.push_back(',');
            const auto& terminal = result.terminals[index];
            output += "{\"offset\":" + SizeNumber(terminal.offset) +
                ",\"kind\":" + Quote(TerminalName(terminal.kind)) +
                ",\"target_offset\":" + Number(terminal.targetOffset) + "}";
        }
        output += "]}}";
        if (output.size() > kMaximumResultBytes) {
            return {};
        }
        return output;
    }
}
