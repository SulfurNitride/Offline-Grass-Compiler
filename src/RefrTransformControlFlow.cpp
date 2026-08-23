#include "RefrTransformControlFlow.h"

#include <Zydis/Zydis.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <queue>
#include <utility>
#include <vector>

namespace grass_oracle::refr_control_flow
{
    namespace
    {
        struct AnalysisState
        {
            ScanResult result{
                true, false, false, false, FailureReason::none, {}, {} };
            std::vector<int> owners;
            std::vector<bool> queued;
            std::queue<std::size_t> worklist;
            std::size_t instructions{};
        };

        void Fail(
            AnalysisState& state,
            FailureReason reason,
            bool truncated = false,
            bool rangeCapped = false)
        {
            state.result.complete = false;
            state.result.unsafe = true;
            state.result.truncated = state.result.truncated || truncated;
            state.result.rangeCapped = state.result.rangeCapped || rangeCapped;
            if (state.result.reason == FailureReason::none) {
                state.result.reason = reason;
            }
        }

        bool Queue(AnalysisState& state, std::size_t offset)
        {
            if (offset >= state.owners.size()) {
                Fail(state, FailureReason::branch_out_of_range);
                return false;
            }
            const auto owner = state.owners[offset];
            if (owner >= 0 && static_cast<std::size_t>(owner) != offset) {
                Fail(state, FailureReason::branch_target_not_boundary);
                return false;
            }
            if (state.queued[offset]) {
                return true;
            }
            if (state.worklist.size() >= kMaximumWorklistEntries) {
                Fail(state, FailureReason::worklist_cap);
                return false;
            }
            state.queued[offset] = true;
            state.worklist.push(offset);
            return true;
        }

        bool RelativeDestinationOffset(
            std::size_t offset,
            std::size_t length,
            std::int64_t displacement,
            std::int64_t& destination)
        {
            if (offset > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()) ||
                length > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()) - offset) {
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

        bool RelativeDestination(
            std::size_t offset,
            std::size_t length,
            std::int64_t displacement,
            std::size_t rangeSize,
            std::size_t& destination)
        {
            std::int64_t resolved{};
            if (!RelativeDestinationOffset(offset, length, displacement, resolved)) {
                return false;
            }
            if (resolved < 0 || resolved >= static_cast<std::int64_t>(rangeSize)) {
                return false;
            }
            destination = static_cast<std::size_t>(resolved);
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

        bool IsDangerousCategory(const ZydisDecodedInstruction& instruction)
        {
            switch (instruction.meta.category) {
            case ZYDIS_CATEGORY_SGX:
            case ZYDIS_CATEGORY_UINTR:
            case ZYDIS_CATEGORY_INTERRUPT:
            case ZYDIS_CATEGORY_SYSCALL:
            case ZYDIS_CATEGORY_SYSRET:
            case ZYDIS_CATEGORY_SYSTEM:
                return true;
            case ZYDIS_CATEGORY_CET:
                return instruction.mnemonic != ZYDIS_MNEMONIC_ENDBR32 &&
                    instruction.mnemonic != ZYDIS_MNEMONIC_ENDBR64;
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

        bool IsConditionalRelativeBranch(
            const ZydisDecodedInstruction& instruction)
        {
            if (instruction.meta.category == ZYDIS_CATEGORY_COND_BR) {
                return true;
            }
            switch (instruction.mnemonic) {
            case ZYDIS_MNEMONIC_JRCXZ:
            case ZYDIS_MNEMONIC_LOOP:
            case ZYDIS_MNEMONIC_LOOPE:
            case ZYDIS_MNEMONIC_LOOPNE:
                return true;
            default:
                return false;
            }
        }

        bool QueueFallthrough(AnalysisState& state, std::size_t end)
        {
            if (end >= state.owners.size()) {
                Fail(state, FailureReason::branch_out_of_range);
                return false;
            }
            return Queue(state, end);
        }

        bool QueueRelativeTarget(
            AnalysisState& state,
            std::size_t offset,
            std::size_t length,
            std::int64_t displacement,
            std::size_t& destination)
        {
            if (!RelativeDestination(
                    offset,
                    length,
                    displacement,
                    state.owners.size(),
                    destination)) {
                std::int64_t ignored{};
                if (!RelativeDestinationOffset(
                        offset, length, displacement, ignored)) {
                    Fail(state, FailureReason::branch_overflow);
                } else {
                    Fail(state, FailureReason::branch_out_of_range);
                }
                return false;
            }
            return Queue(state, destination);
        }

        bool QueueDirectTailJump(
            AnalysisState& state,
            std::size_t offset,
            std::size_t length,
            std::int64_t displacement)
        {
            if (state.result.directTailJumps.size() >=
                kMaximumDirectTailJumps) {
                Fail(state, FailureReason::tail_jump_cap);
                return false;
            }
            std::int64_t destinationOffset{};
            if (!RelativeDestinationOffset(
                    offset, length, displacement, destinationOffset)) {
                Fail(state, FailureReason::branch_overflow);
                return false;
            }
            state.result.directTailJumps.push_back(DirectTailJump{
                offset,
                length,
                static_cast<std::int32_t>(displacement),
                destinationOffset });
            return true;
        }
    }

    std::optional<std::uintptr_t> AddSignedAddress(
        std::uintptr_t base,
        std::int64_t offset) noexcept
    {
        if (offset >= 0) {
            const auto positive = static_cast<std::uint64_t>(offset);
            if (positive > static_cast<std::uint64_t>(
                    std::numeric_limits<std::uintptr_t>::max() - base)) {
                return std::nullopt;
            }
            return base + static_cast<std::uintptr_t>(positive);
        }
        const auto magnitude = static_cast<std::uint64_t>(-(offset + 1)) + 1u;
        if (magnitude > static_cast<std::uint64_t>(base)) {
            return std::nullopt;
        }
        return base - static_cast<std::uintptr_t>(magnitude);
    }

    EntryJumpResult DecodeEntryJump(std::span<const std::byte> bytes)
    {
        if (bytes.empty()) {
            return {};
        }
        ZydisDecoder decoder{};
        if (!ZYAN_SUCCESS(ZydisDecoderInit(
                &decoder,
                ZYDIS_MACHINE_MODE_LONG_64,
                ZYDIS_STACK_WIDTH_64))) {
            return {};
        }
        ZydisDecodedInstruction instruction{};
        ZydisDecodedOperand operands[ZYDIS_MAX_OPERAND_COUNT]{};
        const auto available = std::min(bytes.size(), kMaximumInstructionBytes);
        const auto status = ZydisDecoderDecodeFull(
            &decoder,
            bytes.data(),
            available,
            &instruction,
            operands);
        if (!ZYAN_SUCCESS(status) || instruction.length == 0u ||
            instruction.length > available) {
            return {};
        }
        EntryJumpResult result{};
        result.length = instruction.length;
        if (instruction.meta.category != ZYDIS_CATEGORY_UNCOND_BR) {
            result.kind = EntryJumpKind::notJump;
            return result;
        }
        if ((instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_SHORT &&
             instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NEAR) ||
            !IsRelativeImmediate(instruction, operands) ||
            operands[0].imm.value.s < std::numeric_limits<std::int32_t>::min() ||
            operands[0].imm.value.s > std::numeric_limits<std::int32_t>::max()) {
            result.kind = EntryJumpKind::unsupported;
            return result;
        }
        result.kind = EntryJumpKind::directRelative;
        result.displacement = static_cast<std::int32_t>(
            operands[0].imm.value.s);
        return result;
    }

    ScanResult Scan(std::span<const std::byte> bytes)
    {
        if (bytes.empty()) {
            ScanResult result{};
            result.truncated = true;
            result.unsafe = true;
            result.reason = FailureReason::empty_range;
            return result;
        }
        if (bytes.size() > kMaximumFunctionBytes) {
            ScanResult result{};
            result.rangeCapped = true;
            result.unsafe = true;
            result.reason = FailureReason::range_capped;
            return result;
        }

        ZydisDecoder decoder{};
        if (!ZYAN_SUCCESS(ZydisDecoderInit(
                &decoder,
                ZYDIS_MACHINE_MODE_LONG_64,
                ZYDIS_STACK_WIDTH_64))) {
            ScanResult result{};
            result.unsafe = true;
            result.reason = FailureReason::decoder_initialization;
            return result;
        }

        AnalysisState state{};
        state.owners.assign(bytes.size(), -1);
        state.queued.assign(bytes.size(), false);
        Queue(state, 0u);
        while (!state.worklist.empty()) {
            const auto offset = state.worklist.front();
            state.worklist.pop();
            if (state.instructions >= kMaximumInstructions) {
                Fail(state, FailureReason::instruction_cap);
                break;
            }
            if (offset >= bytes.size()) {
                Fail(state, FailureReason::branch_out_of_range);
                break;
            }
            if (state.owners[offset] >= 0 &&
                static_cast<std::size_t>(state.owners[offset]) != offset) {
                Fail(state, FailureReason::branch_target_not_boundary);
                break;
            }

            ZydisDecodedInstruction instruction{};
            ZydisDecodedOperand operands[ZYDIS_MAX_OPERAND_COUNT]{};
            const auto status = ZydisDecoderDecodeFull(
                &decoder,
                bytes.data() + offset,
                bytes.size() - offset,
                &instruction,
                operands);
            if (!ZYAN_SUCCESS(status) || instruction.length == 0u ||
                instruction.length > bytes.size() - offset) {
                Fail(
                    state,
                    FailureReason::decode_failed,
                    status == ZYDIS_STATUS_NO_MORE_DATA ||
                        instruction.length > bytes.size() - offset);
                break;
            }

            const auto end = offset + static_cast<std::size_t>(instruction.length);
            for (std::size_t index = offset; index < end; ++index) {
                if (state.owners[index] >= 0 &&
                    static_cast<std::size_t>(state.owners[index]) != offset) {
                    Fail(state, FailureReason::instruction_overlap);
                    break;
                }
            }
            if (!state.result.complete) {
                break;
            }
            for (std::size_t index = offset; index < end; ++index) {
                state.owners[index] = static_cast<int>(offset);
            }
            ++state.instructions;

            const auto category = instruction.meta.category;
            switch (instruction.mnemonic) {
            case ZYDIS_MNEMONIC_XBEGIN:
            case ZYDIS_MNEMONIC_XEND:
                Fail(state, FailureReason::unsupported_control_flow);
                break;
            case ZYDIS_MNEMONIC_XABORT:
                Fail(state, FailureReason::unresolved_transfer);
                break;
            default:
                break;
            }
            if (!state.result.complete) {
                break;
            }
            if (category == ZYDIS_CATEGORY_CALL) {
                if (instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_FAR) {
                    Fail(state, FailureReason::far_call);
                    break;
                }
                if (instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NEAR ||
                    !IsRelativeImmediate(instruction, operands)) {
                    Fail(state, FailureReason::indirect_call);
                    break;
                }
                const auto immediate = operands[0].imm.value.s;
                std::int64_t destinationOffset{};
                if (!RelativeDestinationOffset(
                        offset,
                        instruction.length,
                        immediate,
                        destinationOffset)) {
                    Fail(state, FailureReason::branch_overflow);
                    break;
                }
                std::size_t destination{};
                const bool inRange = RelativeDestination(
                    offset,
                    instruction.length,
                    immediate,
                    bytes.size(),
                    destination);
                if (state.result.directCalls.size() >= kMaximumDirectCalls) {
                    Fail(state, FailureReason::call_cap);
                    break;
                }
                state.result.directCalls.push_back(DirectCall{
                    offset,
                    instruction.length,
                    static_cast<std::int32_t>(immediate),
                    destinationOffset,
                    inRange });
                if (!QueueFallthrough(state, end)) {
                    break;
                }
                if (inRange && !Queue(state, destination)) {
                    break;
                }
                continue;
            }

            if (IsConditionalRelativeBranch(instruction)) {
                if (instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_FAR) {
                    Fail(state, FailureReason::far_jump);
                    break;
                }
                if ((instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_SHORT &&
                     instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NEAR) ||
                    !IsRelativeImmediate(instruction, operands)) {
                    Fail(
                        state,
                        IsConditionalRelativeBranch(instruction) ?
                        FailureReason::unresolved_transfer :
                            FailureReason::indirect_jump);
                    break;
                }
                std::size_t destination{};
                if (!QueueRelativeTarget(
                        state,
                        offset,
                        instruction.length,
                        operands[0].imm.value.s,
                        destination)) {
                    break;
                }
                if (!QueueFallthrough(state, end)) {
                    break;
                }
                continue;
            }

            if (category == ZYDIS_CATEGORY_UNCOND_BR) {
                if (instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_FAR) {
                    Fail(state, FailureReason::far_jump);
                    break;
                }
                if ((instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_SHORT &&
                     instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NEAR) ||
                    !IsRelativeImmediate(instruction, operands)) {
                    Fail(state, FailureReason::indirect_jump);
                    break;
                }
                const auto displacement = operands[0].imm.value.s;
                std::int64_t destinationOffset{};
                if (!RelativeDestinationOffset(
                        offset,
                        instruction.length,
                        displacement,
                        destinationOffset)) {
                    Fail(state, FailureReason::branch_overflow);
                    break;
                }
                std::size_t destination{};
                if (RelativeDestination(
                        offset,
                        instruction.length,
                        displacement,
                        bytes.size(),
                        destination)) {
                    if (!Queue(state, destination)) {
                        break;
                    }
                } else if (!QueueDirectTailJump(
                               state,
                               offset,
                               instruction.length,
                               displacement)) {
                    break;
                }
                continue;
            }

            if (category == ZYDIS_CATEGORY_RET) {
                if (instruction.mnemonic == ZYDIS_MNEMONIC_RET &&
                    instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_NEAR) {
                    continue;
                }
                Fail(
                    state,
                    instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_FAR ?
                        FailureReason::far_return :
                        FailureReason::privileged_transfer);
                break;
            }

            if (instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NONE) {
                Fail(state, FailureReason::unsupported_control_flow);
                break;
            }
            if (IsDangerousCategory(instruction)) {
                Fail(state, FailureReason::privileged_transfer);
                break;
            }
            if (!QueueFallthrough(state, end)) {
                break;
            }
        }

        return std::move(state.result);
    }
}
