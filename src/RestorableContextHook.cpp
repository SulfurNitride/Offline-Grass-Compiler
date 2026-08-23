#include "RestorableContextHook.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <exception>
#include <limits>
#include <thread>

#include <Zydis/Zydis.h>

#if defined(_WIN32) && \
    !defined(GRASS_ORACLE_RESTORABLE_CONTEXT_CORE_ONLY)
#    include <Windows.h>
#    include <SKSE/Impl/PCH.h>
#    include <SKSE/Trampoline.h>
#    include <TlHelp32.h>
#    include <xbyak/xbyak.h>

namespace SKSE
{
    [[nodiscard]] Trampoline& GetTrampoline();
}
#endif

namespace grass_oracle::restorable_context_hook
{
    namespace
    {
        thread_local const HookTransaction* g_activeTransaction = nullptr;
        thread_local std::uint32_t g_activeDepth = 0u;

        [[nodiscard]] bool SameBytes(
            std::span<const std::uint8_t> left,
            std::span<const std::uint8_t> right) noexcept
        {
            return left.size() == right.size() &&
                std::equal(left.begin(), left.end(), right.begin());
        }

        [[nodiscard]] bool RangesOverlap(
            std::uintptr_t leftAddress,
            std::size_t leftSize,
            std::uintptr_t rightAddress,
            std::size_t rightSize) noexcept
        {
            if (leftSize == 0u || rightSize == 0u) {
                return false;
            }
            if (leftAddress >
                    std::numeric_limits<std::uintptr_t>::max() - leftSize ||
                rightAddress >
                    std::numeric_limits<std::uintptr_t>::max() - rightSize) {
                return true;
            }
            const auto leftEnd = leftAddress + leftSize;
            const auto rightEnd = rightAddress + rightSize;
            return leftAddress < rightEnd && rightAddress < leftEnd;
        }

        [[nodiscard]] OperationResult Failure(
            FailureReason reason,
            std::size_t siteIndex = 0u) noexcept
        {
            return OperationResult{ false, reason, siteIndex };
        }

        [[nodiscard]] OperationResult Success() noexcept
        {
            return OperationResult{ true, FailureReason::none, 0u };
        }

        [[nodiscard]] bool IsTerminalInstruction(
            const ZydisDecodedInstruction& instruction) noexcept
        {
            // Branch metadata is the decoder's generic control-transfer
            // signal. Keep the category checks below as defense in depth for
            // instructions such as UIRET whose Zydis category is a control
            // family but whose branch_type is intentionally NONE.
            if (instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NONE) {
                return true;
            }
            switch (instruction.meta.category) {
            case ZYDIS_CATEGORY_CALL:
            case ZYDIS_CATEGORY_COND_BR:
            case ZYDIS_CATEGORY_INTERRUPT:
            case ZYDIS_CATEGORY_RET:
            case ZYDIS_CATEGORY_SGX:
            case ZYDIS_CATEGORY_SYSCALL:
            case ZYDIS_CATEGORY_SYSRET:
            case ZYDIS_CATEGORY_SYSTEM:
            case ZYDIS_CATEGORY_UINTR:
            case ZYDIS_CATEGORY_UNCOND_BR:
            case ZYDIS_CATEGORY_VTX:
                return true;
            default:
                break;
            }

            // Keep this list aligned with the REFR CFG's conservative
            // dangerous-category/mnemonic policy (see
            // RefrTransformControlFlow.cpp:112-139,366-376).  ENDBR is the
            // sole CET instruction that is an ordinary fall-through marker;
            // other CET instructions alter protected control-flow state and
            // must not be replayed from a context cave.
            if (instruction.meta.category == ZYDIS_CATEGORY_CET &&
                instruction.mnemonic != ZYDIS_MNEMONIC_ENDBR32 &&
                instruction.mnemonic != ZYDIS_MNEMONIC_ENDBR64) {
                return true;
            }
            switch (instruction.mnemonic) {
            case ZYDIS_MNEMONIC_UD0:
            case ZYDIS_MNEMONIC_UD1:
            case ZYDIS_MNEMONIC_UD2:
            case ZYDIS_MNEMONIC_IRET:
            case ZYDIS_MNEMONIC_IRETD:
            case ZYDIS_MNEMONIC_IRETQ:
            case ZYDIS_MNEMONIC_RSM:
            case ZYDIS_MNEMONIC_XBEGIN:
            case ZYDIS_MNEMONIC_XEND:
            case ZYDIS_MNEMONIC_XABORT:
                return true;
            default:
                return false;
            }
        }

        [[nodiscard]] bool AddSignedAddress(
            std::uintptr_t base,
            std::int64_t offset,
            std::uintptr_t& result) noexcept
        {
            constexpr auto maximum =
                std::numeric_limits<std::uintptr_t>::max();
            if (offset >= 0) {
                const auto magnitude = static_cast<std::uintptr_t>(offset);
                if (base > maximum - magnitude) {
                    return false;
                }
                result = base + magnitude;
                return true;
            }
            const auto magnitude = static_cast<std::uint64_t>(
                -(offset + 1)) + 1u;
            if (magnitude > base) {
                return false;
            }
            result = base - static_cast<std::uintptr_t>(magnitude);
            return true;
        }

        [[nodiscard]] bool SignedDisplacement(
            std::uintptr_t target,
            std::uintptr_t instructionEnd,
            std::int32_t& displacement) noexcept
        {
            if (target >= instructionEnd) {
                const auto difference = target - instructionEnd;
                if (difference > static_cast<std::uintptr_t>(
                        std::numeric_limits<std::int32_t>::max())) {
                    return false;
                }
                displacement = static_cast<std::int32_t>(difference);
                return true;
            }
            const auto difference = instructionEnd - target;
            const auto minimumMagnitude = static_cast<std::uintptr_t>(
                std::numeric_limits<std::int32_t>::max()) + 1u;
            if (difference > minimumMagnitude) {
                return false;
            }
            displacement = static_cast<std::int32_t>(
                -static_cast<std::int64_t>(difference));
            return true;
        }

        [[nodiscard]] bool SameRelocation(
            const RipRelativeRelocation& left,
            const RipRelativeRelocation& right) noexcept
        {
            return left.instructionOffset == right.instructionOffset &&
                left.instructionSize == right.instructionSize &&
                left.displacementOffset == right.displacementOffset &&
                left.displacementSize == right.displacementSize &&
                left.targetAddress == right.targetAddress;
        }

        [[nodiscard]] bool SamePlan(
            const DisplacementPlan& left,
            const DisplacementPlan& right) noexcept
        {
            if (left.analyzed != right.analyzed ||
                left.relocationCount != right.relocationCount) {
                return false;
            }
            for (std::size_t i = 0u;
                 i < kMaximumDisplacementRelocations;
                 ++i) {
                if (!SameRelocation(
                        left.relocations[i],
                        right.relocations[i])) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] OperationResult DecodeDisplacementPlan(
            const SiteSnapshot& snapshot,
            DisplacementPlan& plan) noexcept
        {
            plan = DisplacementPlan{};
            ZydisDecoder decoder{};
            if (!ZYAN_SUCCESS(ZydisDecoderInit(
                    &decoder,
                    ZYDIS_MACHINE_MODE_LONG_64,
                    ZYDIS_STACK_WIDTH_64))) {
                return Failure(FailureReason::displaced_instruction_unsafe);
            }
            const auto original = std::span<const std::uint8_t>(
                snapshot.originalBytes.data(), snapshot.patchSize);
            std::size_t offset = 0u;
            while (offset < original.size()) {
                ZydisDecodedInstruction instruction{};
                ZydisDecodedOperand operands[ZYDIS_MAX_OPERAND_COUNT]{};
                const auto status = ZydisDecoderDecodeFull(
                    &decoder,
                    original.data() + offset,
                    original.size() - offset,
                    &instruction,
                    operands);
                if (!ZYAN_SUCCESS(status) || instruction.length == 0u ||
                    instruction.length > original.size() - offset ||
                    IsTerminalInstruction(instruction)) {
                    return Failure(FailureReason::displaced_instruction_unsafe);
                }
                if (offset > std::numeric_limits<std::uint8_t>::max() ||
                    instruction.length > std::numeric_limits<std::uint8_t>::max()) {
                    return Failure(FailureReason::displaced_instruction_unsafe);
                }
                if (snapshot.patchAddress >
                        std::numeric_limits<std::uintptr_t>::max() - offset) {
                    return Failure(FailureReason::displaced_instruction_unsafe);
                }
                const auto instructionAddress = snapshot.patchAddress + offset;
                if (instructionAddress >
                        std::numeric_limits<std::uintptr_t>::max() -
                            instruction.length) {
                    return Failure(FailureReason::displaced_instruction_unsafe);
                }
                const auto instructionEnd = instructionAddress +
                    instruction.length;
                std::size_t ripOperandCount = 0u;
                for (std::size_t i = 0u;
                     i < instruction.operand_count;
                     ++i) {
                    const auto& operand = operands[i];
                    if (operand.type == ZYDIS_OPERAND_TYPE_IMMEDIATE &&
                        operand.imm.is_relative) {
                        return Failure(FailureReason::displaced_instruction_unsafe);
                    }
                    if (operand.type == ZYDIS_OPERAND_TYPE_MEMORY &&
                        (operand.mem.base == ZYDIS_REGISTER_IP ||
                         operand.mem.base == ZYDIS_REGISTER_EIP)) {
                        // Address-size overrides can decode an IP-relative
                        // memory operand as EIP (or IP). It is still
                        // position-dependent and cannot be copied unchanged;
                        // this relocator intentionally supports RIP/disp32
                        // only.
                        return Failure(FailureReason::displaced_instruction_unsafe);
                    }
                    if (operand.type != ZYDIS_OPERAND_TYPE_MEMORY ||
                        operand.mem.base != ZYDIS_REGISTER_RIP) {
                        continue;
                    }
                    ++ripOperandCount;
                    if (ripOperandCount != 1u ||
                        instruction.address_width != 64u ||
                        operand.mem.type != ZYDIS_MEMOP_TYPE_MEM ||
                        operand.mem.index != ZYDIS_REGISTER_NONE ||
                        (operand.mem.segment != ZYDIS_REGISTER_NONE &&
                         operand.mem.segment != ZYDIS_REGISTER_DS) ||
                        !operand.mem.disp.has_displacement ||
                        instruction.length < sizeof(std::int32_t) ||
                        instruction.raw.disp.size != 32u ||
                        instruction.raw.disp.offset >= instruction.length ||
                        instruction.raw.disp.offset >
                            instruction.length - 4u ||
                        operand.mem.disp.value != instruction.raw.disp.value ||
                        instruction.raw.disp.value <
                            std::numeric_limits<std::int32_t>::min() ||
                        instruction.raw.disp.value >
                            std::numeric_limits<std::int32_t>::max()) {
                        return Failure(FailureReason::displaced_instruction_unsafe);
                    }
                    std::uintptr_t targetAddress = 0u;
                    if (!AddSignedAddress(
                            instructionEnd,
                            instruction.raw.disp.value,
                            targetAddress)) {
                        return Failure(FailureReason::relocation_target_outside_module);
                    }
                    if (operand.size == 0u || operand.size % 8u != 0u) {
                        return Failure(FailureReason::displaced_instruction_unsafe);
                    }
                    const auto memorySize = static_cast<std::size_t>(
                        operand.size / 8u);
                    if (memorySize == 0u ||
                        targetAddress < snapshot.moduleBase ||
                        targetAddress >= snapshot.moduleEnd ||
                        memorySize > snapshot.moduleEnd - targetAddress) {
                        return Failure(FailureReason::relocation_target_outside_module);
                    }
                    if (plan.relocationCount >=
                        kMaximumDisplacementRelocations) {
                        return Failure(FailureReason::displaced_instruction_unsafe);
                    }
                    plan.relocations[plan.relocationCount++] =
                        RipRelativeRelocation{
                            static_cast<std::uint8_t>(offset),
                            static_cast<std::uint8_t>(instruction.length),
                            static_cast<std::uint8_t>(
                                offset + instruction.raw.disp.offset),
                            static_cast<std::uint8_t>(
                                instruction.raw.disp.size / 8u),
                            targetAddress };
                }
                offset += instruction.length;
            }
            plan.analyzed = true;
            return Success();
        }

        [[nodiscard]] OperationResult ValidateSnapshotBase(
            const SiteSnapshot& snapshot) noexcept
        {
            if (snapshot.patchAddress == 0u) {
                return Failure(FailureReason::invalid_address);
            }
            if (snapshot.moduleBase == 0u ||
                snapshot.moduleBase >= snapshot.moduleEnd) {
                return Failure(FailureReason::invalid_module);
            }
            if (snapshot.patchAddress < snapshot.moduleBase ||
                snapshot.patchAddress >= snapshot.moduleEnd) {
                return Failure(FailureReason::outside_module);
            }
            if (snapshot.patchSize < 5u ||
                snapshot.patchSize > kMaximumPatchBytes) {
                return Failure(FailureReason::invalid_patch_size);
            }
            if (snapshot.moduleEnd - snapshot.patchAddress <
                static_cast<std::uintptr_t>(snapshot.patchSize)) {
                return Failure(FailureReason::outside_module);
            }
            if (!snapshot.readable || !snapshot.executable) {
                return Failure(FailureReason::outside_module);
            }
            const auto original = std::span<const std::uint8_t>(
                snapshot.originalBytes.data(), snapshot.patchSize);
            if (snapshot.originalHash == 0u ||
                HashBytes(original) != snapshot.originalHash) {
                return Failure(FailureReason::invalid_hash);
            }
            return Success();
        }

        [[nodiscard]] OperationResult BuildRelocatedBytes(
            const SiteSnapshot& snapshot,
            const DisplacementPlan& plan,
            std::uintptr_t relocatedAddress,
            std::span<std::uint8_t> output) noexcept
        {
            if (relocatedAddress == 0u ||
                output.size() < snapshot.patchSize ||
                relocatedAddress >
                    std::numeric_limits<std::uintptr_t>::max() -
                        snapshot.patchSize) {
                return Failure(FailureReason::relocation_displacement_unrepresentable);
            }
            std::copy_n(
                snapshot.originalBytes.begin(),
                snapshot.patchSize,
                output.begin());
            for (std::size_t i = 0u; i < plan.relocationCount; ++i) {
                const auto& relocation = plan.relocations[i];
                if (relocation.displacementSize != sizeof(std::int32_t) ||
                    relocation.instructionOffset > snapshot.patchSize ||
                    relocation.instructionSize > snapshot.patchSize -
                        relocation.instructionOffset ||
                    relocation.displacementOffset > snapshot.patchSize ||
                    relocation.displacementSize > snapshot.patchSize -
                        relocation.displacementOffset ||
                    relocation.displacementOffset < relocation.instructionOffset ||
                    relocation.displacementOffset + relocation.displacementSize >
                        relocation.instructionOffset + relocation.instructionSize) {
                    return Failure(FailureReason::relocation_plan_mismatch);
                }
                const auto relocatedInstructionAddress = relocatedAddress +
                    relocation.instructionOffset;
                if (relocatedInstructionAddress >
                        std::numeric_limits<std::uintptr_t>::max() -
                            relocation.instructionSize) {
                    return Failure(FailureReason::relocation_displacement_unrepresentable);
                }
                const auto relocatedInstructionEnd =
                    relocatedInstructionAddress + relocation.instructionSize;
                std::int32_t displacement = 0;
                if (!SignedDisplacement(
                        relocation.targetAddress,
                        relocatedInstructionEnd,
                        displacement)) {
                    return Failure(FailureReason::relocation_displacement_unrepresentable);
                }
                std::uintptr_t reconstitutedTarget = 0u;
                if (!AddSignedAddress(
                        relocatedInstructionEnd,
                        displacement,
                        reconstitutedTarget) ||
                    reconstitutedTarget != relocation.targetAddress) {
                    return Failure(FailureReason::relocation_displacement_unrepresentable);
                }
                std::memcpy(
                    output.data() + relocation.displacementOffset,
                    &displacement,
                    sizeof(displacement));
            }
            return Success();
        }
    }

    std::uint64_t HashBytes(std::span<const std::uint8_t> bytes) noexcept
    {
        // FNV-1a is used only as a compact identity check.  Exact byte
        // comparisons remain mandatory before both patch and restore.
        std::uint64_t hash = 14695981039346656037ull;
        for (const auto value : bytes) {
            hash ^= static_cast<std::uint64_t>(value);
            hash *= 1099511628211ull;
        }
        return hash;
    }

    OperationResult ValidateRuntimeObserverAdmission() noexcept
    {
        // The current generated context cave changes RSP, captures CONTEXT,
        // and makes nested calls without a proven .pdata/.xdata entry.  Do
        // not let any caller reach cave sizing/allocation or transaction
        // quiescence until the replacement observer has an unwind proof.
        return Failure(FailureReason::unwind_metadata_unproven);
    }

    OperationResult RuntimeObserverInstallGate(
        RuntimeObserverAdmissionMutation mutation,
        void* user) noexcept
    {
        const auto admission = ValidateRuntimeObserverAdmission();
        if (!admission) {
            return admission;
        }
        if (mutation != nullptr) {
            mutation(user);
        }
        return Success();
    }

    OperationResult ValidateSnapshot(const SiteSnapshot& snapshot) noexcept
    {
        const auto baseResult = ValidateSnapshotBase(snapshot);
        if (!baseResult) {
            return baseResult;
        }
        DisplacementPlan expected{};
        const auto analysis = DecodeDisplacementPlan(snapshot, expected);
        if (!analysis) {
            return analysis;
        }
        if (!snapshot.displacementPlan.analyzed) {
            return Failure(FailureReason::relocation_plan_missing);
        }
        if (!SamePlan(snapshot.displacementPlan, expected)) {
            return Failure(FailureReason::relocation_plan_mismatch);
        }
        return Success();
    }

    OperationResult AnalyzeDisplacement(SiteSnapshot& snapshot) noexcept
    {
        snapshot.displacementPlan = DisplacementPlan{};
        const auto baseResult = ValidateSnapshotBase(snapshot);
        if (!baseResult) {
            return baseResult;
        }
        DisplacementPlan plan{};
        const auto result = DecodeDisplacementPlan(snapshot, plan);
        if (result) {
            snapshot.displacementPlan = plan;
        }
        return result;
    }

    OperationResult ValidateRelocatedCopy(
        const PreparedSite& site,
        std::span<const std::uint8_t> actualBytes) noexcept
    {
        const auto snapshotResult = ValidateSnapshot(site.snapshot);
        if (!snapshotResult) {
            return snapshotResult;
        }
        if (!site.relocationReady || site.relocatedAddress == 0u ||
            site.relocatedSize != site.snapshot.patchSize) {
            return Failure(FailureReason::relocation_copy_mismatch);
        }
        if (actualBytes.size() != site.snapshot.patchSize) {
            return Failure(FailureReason::relocation_copy_mismatch);
        }
        std::array<std::uint8_t, kMaximumPatchBytes> expectedRelocated{};
        const auto relocationResult = BuildRelocatedBytes(
            site.snapshot,
            site.snapshot.displacementPlan,
            site.relocatedAddress,
            std::span<std::uint8_t>(
                expectedRelocated.data(),
                site.snapshot.patchSize));
        if (!relocationResult) {
            return relocationResult;
        }
        if (!SameBytes(
                std::span<const std::uint8_t>(
                    expectedRelocated.data(), site.snapshot.patchSize),
                actualBytes)) {
            return Failure(FailureReason::relocation_copy_mismatch);
        }
        return Success();
    }

    OperationResult ValidatePreparedSite(const PreparedSite& site) noexcept
    {
        const auto snapshotResult = ValidateSnapshot(site.snapshot);
        if (!snapshotResult) {
            return snapshotResult;
        }
        if (!site.caveReady || site.caveAddress == 0u) {
            return Failure(FailureReason::cave_not_ready);
        }
        if (site.patchSize != site.snapshot.patchSize ||
            site.patchSize < 5u || site.patchSize > kMaximumPatchBytes) {
            return Failure(FailureReason::invalid_patch_size);
        }
        const auto relocationResult = ValidateRelocatedCopy(
            site,
            std::span<const std::uint8_t>(
                site.relocatedBytes.data(), site.relocatedSize));
        if (!relocationResult) {
            return relocationResult;
        }
        if (site.patchBytes[0] != 0xE9u) {
            return Failure(FailureReason::invalid_patch);
        }
        for (std::size_t i = 5u; i < site.patchSize; ++i) {
            if (site.patchBytes[i] != 0x90u) {
                return Failure(FailureReason::invalid_patch);
            }
        }
        std::int32_t displacement = 0;
        std::memcpy(
            &displacement,
            site.patchBytes.data() + 1u,
            sizeof(displacement));
        const auto patchAddress = site.snapshot.patchAddress;
        if (patchAddress >
            std::numeric_limits<std::uintptr_t>::max() - 5u) {
            return Failure(FailureReason::cave_out_of_range);
        }
        const auto afterJump = patchAddress + 5u;
        const auto destination = displacement >= 0 ?
            afterJump + static_cast<std::uintptr_t>(displacement) :
            afterJump - static_cast<std::uintptr_t>(
                -(static_cast<std::int64_t>(displacement)));
        if ((displacement >= 0 &&
             destination < afterJump) ||
            (displacement < 0 && destination > afterJump) ||
            destination != site.caveAddress) {
            return Failure(FailureReason::cave_out_of_range);
        }
        return Success();
    }

    OperationResult BuildRelocatedCopy(
        PreparedSite& site,
        std::uintptr_t relocatedAddress) noexcept
    {
        site.relocatedBytes.fill(0u);
        site.relocatedAddress = 0u;
        site.relocatedSize = 0u;
        site.relocationReady = false;
        const auto snapshotResult = ValidateSnapshot(site.snapshot);
        if (!snapshotResult) {
            return snapshotResult;
        }
        std::array<std::uint8_t, kMaximumPatchBytes> relocated{};
        const auto result = BuildRelocatedBytes(
            site.snapshot,
            site.snapshot.displacementPlan,
            relocatedAddress,
            std::span<std::uint8_t>(
                relocated.data(),
                site.snapshot.patchSize));
        if (!result) {
            return result;
        }
        site.relocatedBytes = relocated;
        site.relocatedAddress = relocatedAddress;
        site.relocatedSize = site.snapshot.patchSize;
        site.relocationReady = true;
        return Success();
    }

    OperationResult BuildRelativeJumpPatch(
        PreparedSite& site,
        std::uintptr_t caveAddress) noexcept
    {
        const auto snapshotResult = ValidateSnapshot(site.snapshot);
        if (!snapshotResult) {
            return snapshotResult;
        }
        if (caveAddress == 0u) {
            return Failure(FailureReason::cave_not_ready);
        }
        const auto patchAddress = site.snapshot.patchAddress;
        if (patchAddress >
            std::numeric_limits<std::uintptr_t>::max() - 5u) {
            return Failure(FailureReason::cave_out_of_range);
        }
        const auto afterJump = patchAddress + 5u;
        std::int64_t displacement = 0;
        if (caveAddress >= afterJump) {
            const auto difference = caveAddress - afterJump;
            if (difference >
                static_cast<std::uintptr_t>(
                    std::numeric_limits<std::int32_t>::max())) {
                return Failure(FailureReason::cave_out_of_range);
            }
            displacement = static_cast<std::int64_t>(difference);
        } else {
            const auto difference = afterJump - caveAddress;
            const auto minimumMagnitude = static_cast<std::uintptr_t>(
                std::numeric_limits<std::int32_t>::max()) + 1u;
            if (difference > minimumMagnitude) {
                return Failure(FailureReason::cave_out_of_range);
            }
            displacement = -static_cast<std::int64_t>(difference);
        }

        site.patchBytes.fill(0x90u);
        site.patchBytes[0] = 0xE9u;
        const auto relative = static_cast<std::int32_t>(displacement);
        std::memcpy(
            site.patchBytes.data() + 1u,
            &relative,
            sizeof(relative));
        site.caveAddress = caveAddress;
        site.patchSize = site.snapshot.patchSize;
        site.caveReady = true;
        return Success();
    }

    ReturnAddressCheck CheckExpectedReturnAddress(
        std::uintptr_t stackAddress,
        std::uintptr_t expectedReturnAddress,
        ReadMemory read,
        void* user) noexcept
    {
        if (expectedReturnAddress == 0u) {
            return ReturnAddressCheck{ true, ReturnAddressFailure::none };
        }
        if (stackAddress == 0u || read == nullptr) {
            return ReturnAddressCheck{
                false,
                ReturnAddressFailure::unreadable };
        }
        std::uintptr_t observedReturnAddress = 0u;
        if (!read(
                stackAddress,
                reinterpret_cast<std::uint8_t*>(&observedReturnAddress),
                sizeof(observedReturnAddress),
                user)) {
            return ReturnAddressCheck{
                false,
                ReturnAddressFailure::unreadable };
        }
        if (observedReturnAddress != expectedReturnAddress) {
            return ReturnAddressCheck{
                false,
                ReturnAddressFailure::mismatch };
        }
        return ReturnAddressCheck{ true, ReturnAddressFailure::none };
    }

    bool MatchesExpectedReturnAddress(
        std::uintptr_t stackAddress,
        std::uintptr_t expectedReturnAddress,
        ReadMemory read,
        void* user) noexcept
    {
        return CheckExpectedReturnAddress(
                   stackAddress,
                   expectedReturnAddress,
                   read,
                   user)
            .accepted;
    }

    HookTransaction::HookTransaction(
        std::uintptr_t ownerThreadToken,
        std::uint32_t activeLimit) noexcept :
        activeLimit_(std::clamp(
            activeLimit,
            std::uint32_t{ 1u },
            kMaximumActiveCallbacks)),
        ownerThreadToken_(ownerThreadToken)
    {}

    OperationResult HookTransaction::ValidatePlan(
        std::span<const PreparedSite> sites) const noexcept
    {
        if (sites.empty()) {
            return Failure(FailureReason::no_sites);
        }
        if (sites.size() > kMaximumSites) {
            return Failure(FailureReason::too_many_sites);
        }
        for (std::size_t i = 0u; i < sites.size(); ++i) {
            const auto siteResult = ValidatePreparedSite(sites[i]);
            if (!siteResult) {
                return Failure(siteResult.reason, i);
            }
            for (std::size_t j = 0u; j < i; ++j) {
                if (RangesOverlap(
                        sites[i].snapshot.patchAddress,
                        sites[i].snapshot.patchSize,
                        sites[j].snapshot.patchAddress,
                        sites[j].snapshot.patchSize)) {
                    return Failure(FailureReason::overlapping_sites, i);
                }
            }
        }
        if (ownerThreadToken_ == 0u) {
            return Failure(FailureReason::callback_thread_mismatch);
        }
        return Success();
    }

    bool HookTransaction::ReadEquals(
        const MemoryAccess& memory,
        std::uintptr_t address,
        std::span<const std::uint8_t> expected) const noexcept
    {
        std::array<std::uint8_t, kMaximumPatchBytes> observed{};
        if (expected.empty() || expected.size() > observed.size() ||
            memory.read == nullptr ||
            !memory.read(address, observed.data(), expected.size(), memory.user)) {
            return false;
        }
        return SameBytes(
            expected,
            std::span<const std::uint8_t>(observed.data(), expected.size()));
    }

    void HookTransaction::ResetAfterRollback() noexcept
    {
        for (auto& site : sites_) {
            site = SiteState{};
        }
        siteCount_ = 0u;
        activeCallbacks_.store(0u, std::memory_order_release);
        activeThreadToken_.store(0u, std::memory_order_release);
        state_.store(TransactionState::idle, std::memory_order_release);
    }

    bool HookTransaction::RestoreOne(
        const MemoryAccess& memory,
        std::size_t siteIndex) noexcept
    {
        if (siteIndex >= siteCount_ ||
            !sites_[siteIndex].patchMayBeWritten) {
            return false;
        }
        const auto& prepared = sites_[siteIndex].prepared;
        const auto installed = std::span<const std::uint8_t>(
            prepared.patchBytes.data(), prepared.patchSize);
        const auto original = std::span<const std::uint8_t>(
            prepared.snapshot.originalBytes.data(), prepared.patchSize);
        if (ReadEquals(
                memory,
                prepared.snapshot.patchAddress,
                original)) {
            sites_[siteIndex].patchMayBeWritten = false;
            sites_[siteIndex].installed = false;
            return true;
        }
        if (!ReadEquals(
                memory,
                prepared.snapshot.patchAddress,
                installed) ||
            memory.write == nullptr ||
            !memory.write(
                prepared.snapshot.patchAddress,
                original.data(),
                original.size(),
                memory.user) ||
            memory.flush == nullptr ||
            !memory.flush(
                prepared.snapshot.patchAddress,
                original.size(),
                memory.user) ||
            !ReadEquals(
                memory,
                prepared.snapshot.patchAddress,
                original)) {
            return false;
        }
        sites_[siteIndex].patchMayBeWritten = false;
        sites_[siteIndex].installed = false;
        return true;
    }

    OperationResult HookTransaction::Install(
        std::span<const PreparedSite> sites,
        const MemoryAccess& memory) noexcept
    {
        auto expectedState = TransactionState::idle;
        if (!state_.compare_exchange_strong(
                expectedState,
                TransactionState::preparing,
                std::memory_order_acq_rel,
                std::memory_order_acquire)) {
            return Failure(FailureReason::invalid_state);
        }
        if (memory.read == nullptr || memory.write == nullptr ||
            memory.flush == nullptr || memory.beginQuiescence == nullptr ||
            memory.endQuiescence == nullptr) {
            state_.store(TransactionState::idle, std::memory_order_release);
            return Failure(FailureReason::null_backend);
        }
        const auto planResult = ValidatePlan(sites);
        if (!planResult) {
            state_.store(TransactionState::idle, std::memory_order_release);
            return planResult;
        }

        // This is the first snapshot check.  A second one is made while the
        // quiescence gate is held immediately before each write.
        for (std::size_t i = 0u; i < sites.size(); ++i) {
            const auto original = std::span<const std::uint8_t>(
                sites[i].snapshot.originalBytes.data(),
                sites[i].patchSize);
            if (!ReadEquals(
                    memory,
                    sites[i].snapshot.patchAddress,
                    original)) {
                state_.store(TransactionState::idle, std::memory_order_release);
                return Failure(FailureReason::changed_before_install, i);
            }
        }

        std::array<PatchRange, kMaximumSites> ranges{};
        for (std::size_t i = 0u; i < sites.size(); ++i) {
            ranges[i] = PatchRange{
                sites[i].snapshot.patchAddress,
                sites[i].patchSize };
        }
        if (!memory.beginQuiescence(
                ranges.data(), sites.size(), memory.user)) {
            state_.store(TransactionState::idle, std::memory_order_release);
            return Failure(FailureReason::quiescence_failed);
        }

        siteCount_ = sites.size();
        for (std::size_t i = 0u; i < siteCount_; ++i) {
            sites_[i].prepared = sites[i];
            sites_[i].patchMayBeWritten = false;
            sites_[i].installed = false;
        }

        OperationResult result = Success();
        for (std::size_t i = 0u; i < siteCount_; ++i) {
            const auto original = std::span<const std::uint8_t>(
                sites_[i].prepared.snapshot.originalBytes.data(),
                sites_[i].prepared.patchSize);
            const auto patch = std::span<const std::uint8_t>(
                sites_[i].prepared.patchBytes.data(),
                sites_[i].prepared.patchSize);
            if (!ReadEquals(
                    memory,
                    sites_[i].prepared.snapshot.patchAddress,
                    original)) {
                result = Failure(FailureReason::changed_before_install, i);
                break;
            }
            // Mark before writing.  A backend is permitted to fail after
            // partially changing a page; rollback then refuses to overwrite
            // anything that is no longer exactly the installed patch.
            sites_[i].patchMayBeWritten = true;
            if (!memory.write(
                    sites_[i].prepared.snapshot.patchAddress,
                    patch.data(),
                    patch.size(),
                    memory.user) ||
                !memory.flush(
                    sites_[i].prepared.snapshot.patchAddress,
                    patch.size(),
                    memory.user) ||
                !ReadEquals(
                    memory,
                    sites_[i].prepared.snapshot.patchAddress,
                    patch)) {
                result = Failure(FailureReason::patch_write_failed, i);
                break;
            }
            sites_[i].installed = true;
        }

        if (!result) {
            bool rollbackSucceeded = true;
            for (std::size_t i = siteCount_; i > 0u; --i) {
                if (sites_[i - 1u].patchMayBeWritten &&
                    !RestoreOne(memory, i - 1u)) {
                    rollbackSucceeded = false;
                }
            }
            memory.endQuiescence(memory.user);
            if (rollbackSucceeded) {
                ResetAfterRollback();
            } else {
                state_.store(TransactionState::fault, std::memory_order_release);
                result = Failure(FailureReason::rollback_failed, result.siteIndex);
            }
            return result;
        }

        memory.endQuiescence(memory.user);
        state_.store(TransactionState::installed, std::memory_order_release);
        return Success();
    }

    OperationResult HookTransaction::Disarm(
        const MemoryAccess& memory,
        std::uint32_t quiescencePollLimit) noexcept
    {
        auto state = state_.load(std::memory_order_acquire);
        if (state == TransactionState::installed) {
            if (!state_.compare_exchange_strong(
                    state,
                    TransactionState::disarming,
                    std::memory_order_acq_rel,
                    std::memory_order_acquire)) {
                state = state_.load(std::memory_order_acquire);
            } else {
                state = TransactionState::disarming;
            }
        }
        if (state != TransactionState::disarming) {
            return Failure(FailureReason::invalid_state);
        }
        if (memory.read == nullptr || memory.write == nullptr ||
            memory.flush == nullptr || memory.beginQuiescence == nullptr ||
            memory.endQuiescence == nullptr) {
            return Failure(FailureReason::null_backend);
        }
        if (g_activeTransaction == this) {
            return Failure(FailureReason::callback_active);
        }

        std::uint32_t polls = 0u;
        while (activeCallbacks_.load(std::memory_order_acquire) != 0u) {
            if (polls++ >= quiescencePollLimit) {
                return Failure(FailureReason::quiescence_timeout);
            }
            std::this_thread::yield();
        }

        std::array<PatchRange, kMaximumSites> ranges{};
        for (std::size_t i = 0u; i < siteCount_; ++i) {
            ranges[i] = PatchRange{
                sites_[i].prepared.snapshot.patchAddress,
                sites_[i].prepared.patchSize };
        }
        if (!memory.beginQuiescence(
                ranges.data(), siteCount_, memory.user)) {
            return Failure(FailureReason::quiescence_failed);
        }

        // Verify every patch before restoring any site, preventing an
        // unrelated mutation from creating a partial restore.
        for (std::size_t i = 0u; i < siteCount_; ++i) {
            if (!sites_[i].installed ||
                !ReadEquals(
                    memory,
                    sites_[i].prepared.snapshot.patchAddress,
                    std::span<const std::uint8_t>(
                        sites_[i].prepared.patchBytes.data(),
                        sites_[i].prepared.patchSize))) {
                memory.endQuiescence(memory.user);
                state_.store(TransactionState::fault, std::memory_order_release);
                return Failure(FailureReason::changed_before_restore, i);
            }
        }

        for (std::size_t i = siteCount_; i > 0u; --i) {
            if (!RestoreOne(memory, i - 1u)) {
                memory.endQuiescence(memory.user);
                state_.store(TransactionState::fault, std::memory_order_release);
                return Failure(FailureReason::restore_write_failed, i - 1u);
            }
        }
        memory.endQuiescence(memory.user);
        state_.store(TransactionState::disarmed, std::memory_order_release);
        return Success();
    }

    EntryToken HookTransaction::TryEnter(
        std::size_t siteIndex,
        std::uintptr_t threadToken) noexcept
    {
        const auto reject = [this, siteIndex, threadToken](
                                RejectionReason reason) noexcept {
            RecordRejection(reason);
            return EntryToken{ this, siteIndex, threadToken, reason, false };
        };
        if (siteIndex >= siteCount_) {
            return reject(RejectionReason::invalidSite);
        }
        if (state_.load(std::memory_order_acquire) !=
            TransactionState::installed) {
            return reject(RejectionReason::inactive);
        }
        if (threadToken == 0u || threadToken != ownerThreadToken_) {
            return reject(RejectionReason::thread);
        }
        if (activeCallbacks_.load(std::memory_order_relaxed) >= activeLimit_) {
            return reject(RejectionReason::overflow);
        }
        if (g_activeTransaction != nullptr || g_activeDepth >=
                kMaximumCallbackDepth) {
            return reject(RejectionReason::reentrant);
        }

        auto active = activeCallbacks_.load(std::memory_order_relaxed);
        for (;;) {
            if (active >= activeLimit_) {
                return reject(RejectionReason::overflow);
            }
            if (activeCallbacks_.compare_exchange_weak(
                    active,
                    active + 1u,
                    std::memory_order_acq_rel,
                    std::memory_order_relaxed)) {
                break;
            }
        }

        auto activeThread = activeThreadToken_.load(std::memory_order_acquire);
        if (activeThread == 0u &&
            !activeThreadToken_.compare_exchange_strong(
                activeThread,
                threadToken,
                std::memory_order_acq_rel,
                std::memory_order_acquire)) {
            activeThread = activeThreadToken_.load(std::memory_order_acquire);
        }
        if (activeThread != 0u && activeThread != threadToken) {
            activeCallbacks_.fetch_sub(1u, std::memory_order_acq_rel);
            return reject(RejectionReason::thread);
        }
        if (state_.load(std::memory_order_acquire) !=
            TransactionState::installed) {
            if (activeCallbacks_.fetch_sub(1u, std::memory_order_acq_rel) == 1u) {
                activeThreadToken_.store(0u, std::memory_order_release);
            }
            return reject(RejectionReason::inactive);
        }
        g_activeTransaction = this;
        g_activeDepth = 1u;
        return EntryToken{
            this,
            siteIndex,
            threadToken,
            RejectionReason::inactive,
            true };
    }

    void HookTransaction::Leave(const EntryToken& token) noexcept
    {
        if (!token.accepted || token.owner != this ||
            token.threadToken != ownerThreadToken_ ||
            g_activeTransaction != this || g_activeDepth == 0u) {
            return;
        }
        g_activeDepth = 0u;
        g_activeTransaction = nullptr;
        if (activeCallbacks_.fetch_sub(1u, std::memory_order_acq_rel) == 1u) {
            activeThreadToken_.store(0u, std::memory_order_release);
        }
    }

    void HookTransaction::RecordRejection(RejectionReason reason) noexcept
    {
        const auto index = static_cast<std::size_t>(reason);
        if (index >= rejectionCounters_.size()) {
            return;
        }
        auto current = rejectionCounters_[index].load(std::memory_order_relaxed);
        while (current != std::numeric_limits<std::uint32_t>::max() &&
               !rejectionCounters_[index].compare_exchange_weak(
                   current,
                   current + 1u,
                   std::memory_order_relaxed,
                   std::memory_order_relaxed)) {
        }
    }

    std::uint32_t HookTransaction::RejectionCount(
        RejectionReason reason) const noexcept
    {
        const auto index = static_cast<std::size_t>(reason);
        if (index >= rejectionCounters_.size()) {
            return 0u;
        }
        return rejectionCounters_[index].load(std::memory_order_relaxed);
    }

    std::uintptr_t HookTransaction::ResumeAddress(
        std::size_t siteIndex) const noexcept
    {
        if (siteIndex >= siteCount_ || !sites_[siteIndex].installed ||
            sites_[siteIndex].prepared.snapshot.patchAddress >
                std::numeric_limits<std::uintptr_t>::max() -
                    sites_[siteIndex].prepared.patchSize) {
            return 0u;
        }
        return sites_[siteIndex].prepared.snapshot.patchAddress +
            sites_[siteIndex].prepared.patchSize;
    }

    std::uintptr_t HookTransaction::ExpectedReturnAddress(
        std::size_t siteIndex) const noexcept
    {
        if (siteIndex >= siteCount_) {
            return 0u;
        }
        return sites_[siteIndex].prepared.snapshot.expectedReturnAddress;
    }

#if defined(_WIN32) && \
    !defined(GRASS_ORACLE_RESTORABLE_CONTEXT_CORE_ONLY)
    namespace
    {
        [[nodiscard]] bool ReadableWindowsRange(
            std::uintptr_t address,
            std::size_t size) noexcept
        {
            if (address == 0u || size == 0u ||
                address > std::numeric_limits<std::uintptr_t>::max() - size) {
                return false;
            }
            auto cursor = address;
            const auto end = address + size;
            while (cursor < end) {
                MEMORY_BASIC_INFORMATION information{};
                if (VirtualQuery(
                        reinterpret_cast<const void*>(cursor),
                        &information,
                        sizeof(information)) == 0u ||
                    information.State != MEM_COMMIT ||
                    (information.Protect & PAGE_GUARD) != 0u ||
                    (information.Protect & PAGE_NOACCESS) != 0u) {
                    return false;
                }
                const auto regionStart = reinterpret_cast<std::uintptr_t>(
                    information.BaseAddress);
                if (information.RegionSize == 0u ||
                    regionStart >
                        std::numeric_limits<std::uintptr_t>::max() -
                            information.RegionSize) {
                    return false;
                }
                const auto regionEnd = regionStart + information.RegionSize;
                if (regionEnd <= cursor) {
                    return false;
                }
                cursor = std::min(regionEnd, end);
            }
            return true;
        }

        [[nodiscard]] bool ReadWindowsMemory(
            std::uintptr_t address,
            std::uint8_t* output,
            std::size_t size,
            void*) noexcept
        {
            if (output == nullptr || !ReadableWindowsRange(address, size)) {
                return false;
            }
            std::memcpy(output, reinterpret_cast<const void*>(address), size);
            return true;
        }

        [[nodiscard]] bool WriteWindowsMemory(
            std::uintptr_t address,
            const std::uint8_t* input,
            std::size_t size,
            void*) noexcept
        {
            if (input == nullptr || !ReadableWindowsRange(address, size)) {
                return false;
            }
            DWORD oldProtection = 0u;
            if (!VirtualProtect(
                    reinterpret_cast<void*>(address),
                    size,
                    PAGE_EXECUTE_READWRITE,
                    &oldProtection)) {
                return false;
            }
            std::memcpy(reinterpret_cast<void*>(address), input, size);
            DWORD unusedProtection = 0u;
            const bool restored = VirtualProtect(
                reinterpret_cast<void*>(address),
                size,
                oldProtection,
                &unusedProtection) != FALSE;
            return restored;
        }

        [[nodiscard]] bool FlushWindowsMemory(
            std::uintptr_t address,
            std::size_t size,
            void*) noexcept
        {
            return FlushInstructionCache(
                       GetCurrentProcess(),
                       reinterpret_cast<const void*>(address),
                       size) != FALSE;
        }

        void ResumeWindowsThreads(WindowsQuiescenceState& state) noexcept
        {
            while (state.suspendedCount != 0u) {
                HANDLE thread = state.suspendedHandles[
                    --state.suspendedCount];
                if (thread != nullptr) {
                    ResumeThread(thread);
                    CloseHandle(thread);
                }
                state.suspendedHandles[state.suspendedCount] = nullptr;
                state.suspendedThreadIds[state.suspendedCount] = 0u;
            }
        }

        [[nodiscard]] bool IsInPatchRange(
            ULONG_PTR instructionPointer,
            const PatchRange* ranges,
            std::size_t count) noexcept
        {
            for (std::size_t i = 0u; i < count; ++i) {
                if (ranges[i].address <= instructionPointer &&
                    instructionPointer - ranges[i].address < ranges[i].size) {
                    return true;
                }
            }
            return false;
        }

        struct ThreadSet
        {
            std::array<DWORD, kMaximumQuiescedThreads> ids{};
            std::size_t count{};
        };

        [[nodiscard]] bool EnumerateOtherThreads(
            ThreadSet& result,
            DWORD processId,
            DWORD currentThreadId) noexcept
        {
            result.count = 0u;
            HANDLE snapshot = CreateToolhelp32Snapshot(
                TH32CS_SNAPTHREAD,
                0u);
            if (snapshot == INVALID_HANDLE_VALUE) {
                return false;
            }
            THREADENTRY32 entry{};
            entry.dwSize = sizeof(entry);
            if (Thread32First(snapshot, &entry) == FALSE) {
                CloseHandle(snapshot);
                return false;
            }
            bool accepted = true;
            while (accepted) {
                if (entry.th32OwnerProcessID == processId &&
                    entry.th32ThreadID != currentThreadId) {
                    if (result.count >= kMaximumQuiescedThreads) {
                        accepted = false;
                        break;
                    }
                    result.ids[result.count++] = entry.th32ThreadID;
                }
                if (Thread32Next(snapshot, &entry) == FALSE) {
                    break;
                }
            }
            CloseHandle(snapshot);
            return accepted;
        }

        [[nodiscard]] bool SameThreadSet(
            const ThreadSet& left,
            const ThreadSet& right) noexcept
        {
            if (left.count != right.count) {
                return false;
            }
            for (std::size_t i = 0u; i < left.count; ++i) {
                const auto found = std::find(
                    right.ids.begin(),
                    right.ids.begin() + right.count,
                    left.ids[i]);
                if (found == right.ids.begin() + right.count) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool SuspendThreadSet(
            WindowsQuiescenceState& state,
            const ThreadSet& threads,
            const PatchRange* ranges,
            std::size_t rangeCount) noexcept
        {
            for (std::size_t i = 0u; i < threads.count; ++i) {
                HANDLE thread = OpenThread(
                    THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                        THREAD_QUERY_INFORMATION,
                    FALSE,
                    threads.ids[i]);
                if (thread == nullptr || SuspendThread(thread) ==
                        static_cast<DWORD>(-1)) {
                    if (thread != nullptr) {
                        CloseHandle(thread);
                    }
                    return false;
                }
                state.suspendedHandles[state.suspendedCount] = thread;
                state.suspendedThreadIds[state.suspendedCount++] =
                    threads.ids[i];
                CONTEXT context{};
                context.ContextFlags = CONTEXT_CONTROL;
                if (GetThreadContext(thread, &context) == FALSE ||
                    IsInPatchRange(context.Rip, ranges, rangeCount)) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool BeginWindowsQuiescence(
            const PatchRange* ranges,
            std::size_t count,
            void* user) noexcept
        {
            if (ranges == nullptr || count == 0u ||
                count > kMaximumSites || user == nullptr) {
                return false;
            }
            auto* state = static_cast<WindowsQuiescenceState*>(user);
            if (state->suspendedCount != 0u) {
                return false;
            }
            const auto processId = GetCurrentProcessId();
            const auto currentThreadId = GetCurrentThreadId();
            constexpr std::size_t kMaximumStabilityRounds = 4u;
            ThreadSet expected{};
            if (!EnumerateOtherThreads(
                    expected,
                    processId,
                    currentThreadId)) {
                return false;
            }
            for (std::size_t round = 0u;
                 round < kMaximumStabilityRounds;
                 ++round) {
                if (!SuspendThreadSet(*state, expected, ranges, count)) {
                    ResumeWindowsThreads(*state);
                    return false;
                }
                ThreadSet observed{};
                if (!EnumerateOtherThreads(
                        observed,
                        processId,
                        currentThreadId)) {
                    ResumeWindowsThreads(*state);
                    return false;
                }
                if (!SameThreadSet(expected, observed)) {
                    ResumeWindowsThreads(*state);
                    expected = observed;
                    continue;
                }
                // A second enumeration while the first set remains
                // suspended closes the Toolhelp snapshot's new-thread
                // window.  Any churn causes a bounded retry with a fresh
                // set; failure is fail-closed before any patch write.
                ThreadSet confirmation{};
                if (!EnumerateOtherThreads(
                        confirmation,
                        processId,
                        currentThreadId)) {
                    ResumeWindowsThreads(*state);
                    return false;
                }
                if (SameThreadSet(observed, confirmation)) {
                    return true;
                }
                ResumeWindowsThreads(*state);
                expected = confirmation;
            }
            ResumeWindowsThreads(*state);
            return false;
        }

        void EndWindowsQuiescence(void* user) noexcept
        {
            if (user == nullptr) {
                return;
            }
            auto* state = static_cast<WindowsQuiescenceState*>(user);
            if (state != nullptr) {
                ResumeWindowsThreads(*state);
            }
        }

        using CaptureContext = VOID(WINAPI*)(PCONTEXT);

        [[nodiscard]] CaptureContext ResolveCaptureContext() noexcept
        {
            const auto module = GetModuleHandleW(L"ntdll.dll");
            if (module == nullptr) {
                return nullptr;
            }
            return reinterpret_cast<CaptureContext>(
                GetProcAddress(module, "RtlCaptureContext"));
        }

        void ExecuteContext(
            CONTEXT* context,
            WindowsContextObserver* observer,
            std::size_t siteIndex,
            void* internalResume) noexcept
        {
            // The context record is followed immediately by the five baseline
            // saved values pushed by the entry stub, plus an optional
            // alignment marker.  The stub's 32-byte home area is below the
            // record, not between the record and these values.
            auto* saved = reinterpret_cast<DWORD64*>(
                reinterpret_cast<std::uint8_t*>(context) + sizeof(CONTEXT));
            if (saved[0] == 0u) {
                saved += 1;
            } else {
                saved += 2;
            }
            context->EFlags = static_cast<DWORD>(saved[0]);
            context->Rcx = saved[1];
            context->Rax = saved[2];
            context->Rsp = saved[3];
            const auto publicResume = observer->ResumeAddress(siteIndex);
            context->Rip = publicResume;
            observer->Dispatch(siteIndex, *context);
            if (context->Rip == publicResume) {
                context->Rip = reinterpret_cast<DWORD64>(internalResume);
            }
            RtlRestoreContext(context, nullptr);
        }

        [[nodiscard]] bool BuildContextCave(
            WindowsContextObserver* observer,
            std::size_t siteIndex,
            const SiteSnapshot& snapshot,
            PreparedSite& prepared) noexcept
        {
            const auto captureContext = ResolveCaptureContext();
            if (captureContext == nullptr) {
                return false;
            }
            static_assert(
                Win64ContextFrameLayout::kShadowSpaceBytes == 0x20u);
            static_assert(
                Win64ContextFrameLayout::kStackAlignmentBytes == 0x10u);
            static_assert(
                Win64ContextFrameLayout::kContextOffsetFromFrameBottom ==
                Win64ContextFrameLayout::kShadowSpaceBytes);
            static_assert(Win64ContextFrameLayout::kSavedStateSlots == 5u);
            static_assert(
                Win64ContextFrameLayout::kMaximumSavedStateSlots == 6u);
            static_assert(
                sizeof(CONTEXT) %
                    Win64ContextFrameLayout::kStackAlignmentBytes == 0u,
                "Windows CONTEXT must preserve the 16-byte frame alignment");
            const auto buildStub = [&](
                                       Xbyak::CodeGenerator& generator,
                                       void* internalResume) {
                using namespace Xbyak::util;
                Xbyak::Label aligned;
                generator.push(rsp);
                generator.push(rax);
                generator.push(rcx);
                generator.pushfq();
                generator.xor_(rax, rax);
                generator.push(rax);
                generator.mov(rax, rsp);
                generator.and_(rax, -16);
                generator.cmp(rax, rsp);
                generator.je(aligned, Xbyak::CodeGenerator::T_SHORT);
                generator.mov(rax, 1);
                generator.push(rax);
                generator.L(aligned);
                // Keep the context above the mandatory RtlCaptureContext
                // home area.  The context pointer remains exactly
                // sizeof(CONTEXT) bytes below the saved-state frame used by
                // ExecuteContext, while neither call can overwrite it.
                generator.sub(
                    rsp,
                    Win64ContextFrameLayout::FrameBytes(sizeof(CONTEXT)));
                generator.mov(rcx, rsp);
                generator.add(
                    rcx,
                    Win64ContextFrameLayout::kContextOffsetFromFrameBottom);
                generator.mov(rax, reinterpret_cast<std::uint64_t>(captureContext));
                generator.call(rax);
                generator.mov(rcx, rsp);
                generator.add(
                    rcx,
                    Win64ContextFrameLayout::kContextOffsetFromFrameBottom);
                // Reserve the separate home area required by ExecuteContext;
                // the call site remains 16-byte aligned.
                generator.sub(
                    rsp,
                    Win64ContextFrameLayout::kShadowSpaceBytes);
                generator.mov(
                    rdx,
                    reinterpret_cast<std::uint64_t>(observer));
                generator.mov(r8, static_cast<std::uint64_t>(siteIndex));
                generator.mov(
                    r9,
                    reinterpret_cast<std::uint64_t>(internalResume));
                generator.mov(
                    rax,
                    reinterpret_cast<std::uint64_t>(&ExecuteContext));
                generator.call(rax);
                generator.ready();
            };

            std::size_t stubSize = 0u;
            try {
                Xbyak::CodeGenerator sizer;
                const auto sentinel = reinterpret_cast<void*>(
                    static_cast<std::uintptr_t>(0xDEADBEEFDEADBEEFull));
                buildStub(sizer, sentinel);
                stubSize = sizer.getSize();
            } catch (...) {
                return false;
            }
            constexpr std::size_t absoluteJumpSize = 14u;
            if (stubSize > std::numeric_limits<std::size_t>::max() -
                    snapshot.patchSize - absoluteJumpSize) {
                return false;
            }
            const auto totalSize = stubSize + snapshot.patchSize +
                absoluteJumpSize;
            auto& trampoline = SKSE::GetTrampoline();
            auto* cave = static_cast<std::uint8_t*>(
                trampoline.allocate(totalSize));
            if (cave == nullptr) {
                return false;
            }
            auto* copiedInstructions = cave + stubSize;
            const auto resumeAddress = snapshot.patchAddress +
                snapshot.patchSize;
            try {
                Xbyak::CodeGenerator generator(stubSize + 16u, cave);
                buildStub(generator, copiedInstructions);
                if (generator.getSize() > stubSize) {
                    return false;
                }
            } catch (...) {
                return false;
            }
            prepared.snapshot = snapshot;
            if (!BuildRelocatedCopy(
                    prepared,
                    reinterpret_cast<std::uintptr_t>(copiedInstructions))) {
                return false;
            }
            std::memcpy(
                copiedInstructions,
                prepared.relocatedBytes.data(),
                snapshot.patchSize);
            auto* absoluteJump = copiedInstructions + snapshot.patchSize;
            constexpr std::array<std::uint8_t, 6u> jumpPrefix{
                0xFFu, 0x25u, 0x00u, 0x00u, 0x00u, 0x00u };
            std::memcpy(
                absoluteJump,
                jumpPrefix.data(),
                jumpPrefix.size());
            std::memcpy(
                absoluteJump + jumpPrefix.size(),
                &resumeAddress,
                sizeof(resumeAddress));
            const auto patchResult = BuildRelativeJumpPatch(
                prepared,
                reinterpret_cast<std::uintptr_t>(cave));
            if (!patchResult || !ValidatePreparedSite(prepared) ||
                !ValidateRelocatedCopy(
                    prepared,
                    std::span<const std::uint8_t>(
                        copiedInstructions,
                        snapshot.patchSize))) {
                return false;
            }
            return FlushInstructionCache(
                       GetCurrentProcess(),
                       cave,
                       totalSize) != FALSE;
        }
    }

    WindowsContextObserver::WindowsContextObserver(
        std::uintptr_t ownerThreadToken,
        ContextCallback callback,
        void* user) noexcept :
        transaction_(
            ownerThreadToken == 0u ?
                static_cast<std::uintptr_t>(GetCurrentThreadId()) :
                ownerThreadToken),
        callback_(callback),
        user_(user)
    {}

    WindowsContextObserver::~WindowsContextObserver() noexcept
    {
        const auto state = transaction_.State();
        if (state != TransactionState::idle &&
            state != TransactionState::disarmed) {
            std::terminate();
        }
    }

    OperationResult WindowsContextObserver::Install(
        std::span<const SiteSnapshot> snapshots,
        const MemoryAccess& memory) noexcept
    {
        const auto admission = RuntimeObserverInstallGate(nullptr, nullptr);
        if (!admission) {
            return admission;
        }
        if (callback_ == nullptr) {
            return Failure(FailureReason::null_backend);
        }
        if (snapshots.empty()) {
            return Failure(FailureReason::no_sites);
        }
        if (snapshots.size() > kMaximumSites) {
            return Failure(FailureReason::too_many_sites);
        }
        std::array<PreparedSite, kMaximumSites> prepared{};
        for (std::size_t i = 0u; i < snapshots.size(); ++i) {
            const auto validation = ValidateSnapshot(snapshots[i]);
            if (!validation) {
                return Failure(validation.reason, i);
            }
            if (!BuildContextCave(this, i, snapshots[i], prepared[i])) {
                return Failure(FailureReason::cave_not_ready, i);
            }
        }
        return transaction_.Install(
            std::span<const PreparedSite>(prepared.data(), snapshots.size()),
            memory);
    }

    OperationResult WindowsContextObserver::Disarm(
        const MemoryAccess& memory,
        std::uint32_t quiescencePollLimit) noexcept
    {
        return transaction_.Disarm(memory, quiescencePollLimit);
    }

    TransactionState WindowsContextObserver::State() const noexcept
    {
        return transaction_.State();
    }

    std::uintptr_t WindowsContextObserver::ResumeAddress(
        std::size_t siteIndex) const noexcept
    {
        return transaction_.ResumeAddress(siteIndex);
    }

    std::uintptr_t WindowsContextObserver::ExpectedReturnAddress(
        std::size_t siteIndex) const noexcept
    {
        return transaction_.ExpectedReturnAddress(siteIndex);
    }

    std::uint32_t WindowsContextObserver::RejectionCount(
        RejectionReason reason) const noexcept
    {
        return transaction_.RejectionCount(reason);
    }

    MemoryAccess WindowsContextObserver::DefaultMemoryAccess(
        WindowsQuiescenceState& quiescence) noexcept
    {
        return MemoryAccess{
            &ReadWindowsMemory,
            &WriteWindowsMemory,
            &FlushWindowsMemory,
            &BeginWindowsQuiescence,
            &EndWindowsQuiescence,
            &quiescence };
    }

    void WindowsContextObserver::Dispatch(
        std::size_t siteIndex,
        CONTEXT& context) noexcept
    {
        const auto expectedReturn =
            transaction_.ExpectedReturnAddress(siteIndex);
        const auto returnCheck = CheckExpectedReturnAddress(
                context.Rsp,
                expectedReturn,
                &ReadWindowsMemory,
                nullptr);
        if (!returnCheck.accepted) {
            transaction_.RecordRejection(
                returnCheck.failure == ReturnAddressFailure::mismatch ?
                    RejectionReason::returnMismatch :
                    RejectionReason::returnUnreadable);
            return;
        }
        const auto token = transaction_.TryEnter(
            siteIndex,
            static_cast<std::uintptr_t>(GetCurrentThreadId()));
        if (!token.accepted) {
            return;
        }
        if (callback_ != nullptr) {
            callback_(siteIndex, context, user_);
        }
        transaction_.Leave(token);
    }
#endif
}
