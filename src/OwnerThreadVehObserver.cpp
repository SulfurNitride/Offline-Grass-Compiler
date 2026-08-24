#include "OwnerThreadVehObserver.h"

#include <algorithm>
#include <cstring>

namespace grass_oracle::owner_thread_veh
{
    namespace
    {
        [[nodiscard]] OperationResult Success() noexcept
        {
            return OperationResult{ true, FailureReason::none };
        }

        [[nodiscard]] OperationResult Failure(FailureReason reason) noexcept
        {
            return OperationResult{ false, reason };
        }

        [[nodiscard]] bool IsValidSlot(std::uint8_t slot) noexcept
        {
            return slot < 4u;
        }

    }

    bool DebugContextEqual(
        const DebugContext& left,
        const DebugContext& right) noexcept
    {
        return left.address == right.address && left.dr6 == right.dr6 &&
            left.dr7 == right.dr7;
    }

    OperationResult PlanDebugSlots(
        const DebugContext& current,
        std::span<const Site> sites,
        SlotPlan& plan) noexcept
    {
        plan = SlotPlan{};
        if (sites.size() != kSiteCount) {
            return Failure(FailureReason::insufficient_free_slots);
        }
        if (sites[0].address == 0u || sites[1].address == 0u) {
            return Failure(FailureReason::invalid_site);
        }
        if (sites[0].address == sites[1].address) {
            return Failure(FailureReason::duplicate_site);
        }

        std::size_t selected = 0u;
        for (std::uint8_t slot = 0u; slot < 4u; ++slot) {
            const auto enabled = current.dr7 &
                (ObserverCore::LocalEnableBit(slot) |
                 ObserverCore::GlobalEnableBit(slot));
            if (enabled != 0u) {
                continue;
            }
            if (selected >= kSiteCount) {
                break;
            }
            plan.slot[selected++] = slot;
        }
        if (selected != kSiteCount) {
            return Failure(FailureReason::insufficient_free_slots);
        }
        return Success();
    }

    DebugContext BuildArmedDebugContext(
        const DebugContext& original,
        std::span<const Site> sites,
        const SlotPlan& plan) noexcept
    {
        auto armed = original;
        if (sites.size() != kSiteCount ||
            !IsValidSlot(plan.slot[0]) || !IsValidSlot(plan.slot[1]) ||
            plan.slot[0] == plan.slot[1]) {
            return armed;
        }
        for (std::size_t index = 0u; index < kSiteCount; ++index) {
            const auto slot = plan.slot[index];
            armed.address[slot] = sites[index].address;
            armed.dr7 &= ~ObserverCore::SlotControlMask(slot);
            armed.dr7 |= ObserverCore::LocalEnableBit(slot);
        }
        // DR6 is sticky status, not configuration.  Preserve every unowned
        // status bit, but clear the two selected bits before enabling the
        // breakpoints so a stale status cannot be mistaken for a fresh hit.
        armed.dr6 = original.dr6;
        armed.dr6 &= ~(1ull << plan.slot[0]);
        armed.dr6 &= ~(1ull << plan.slot[1]);
        return armed;
    }

    ObserverCore::ObserverCore(
        SampleCallback callback,
        void* callbackUser) noexcept :
        callback_(callback),
        callbackUser_(callbackUser)
    {
        for (auto& counter : rejectionCounters_) {
            counter.store(0u, std::memory_order_relaxed);
        }
    }

    void ObserverCore::RecordFailure(FailureReason reason) noexcept
    {
        lastFailure_.store(reason, std::memory_order_release);
    }

    void ObserverCore::RecordRejection(FailureReason reason) noexcept
    {
        RecordFailure(reason);
        const auto index = static_cast<std::size_t>(reason);
        if (index >= rejectionCounters_.size()) {
            return;
        }
        auto current = rejectionCounters_[index].load(std::memory_order_relaxed);
        while (current != UINT32_MAX &&
               !rejectionCounters_[index].compare_exchange_weak(
                   current,
                   current + 1u,
                   std::memory_order_relaxed,
                   std::memory_order_relaxed)) {
        }
    }

    void ObserverCore::ResetSamples() noexcept
    {
        for (auto& sample : samples_) {
            sample = SamplePair{};
        }
        sampleCount_.store(0u, std::memory_order_release);
        processedSamples_ = 0u;
        hitMask_ = 0u;
    }

    OperationResult ObserverCore::Prepare(
        std::uint32_t ownerThreadId,
        std::span<const Site> sites,
        const DebugContext& current) noexcept
    {
        const auto state = state_.load(std::memory_order_acquire);
        if (state != ObserverState::idle && state != ObserverState::disarmed) {
            RecordFailure(FailureReason::invalid_state);
            return Failure(FailureReason::invalid_state);
        }
        if (ownerThreadId == 0u) {
            RecordFailure(FailureReason::invalid_owner_thread);
            return Failure(FailureReason::invalid_owner_thread);
        }
        SlotPlan plan{};
        const auto result = PlanDebugSlots(current, sites, plan);
        if (!result) {
            RecordFailure(result.reason);
            return result;
        }

        std::copy_n(sites.begin(), kSiteCount, sites_.begin());
        original_ = current;
        ownerThreadId_ = ownerThreadId;
        generation_ = generation_ == UINT64_MAX ? 1u : generation_ + 1u;
        plan.generation = generation_;
        plan_ = plan;
        ResetSamples();
        handlerBusy_.store(false, std::memory_order_release);
        handlerRegistered_.store(false, std::memory_order_release);
        armVerified_.store(false, std::memory_order_release);
        state_.store(ObserverState::planned, std::memory_order_release);
        RecordFailure(FailureReason::none);
        return Success();
    }

    FailureReason ObserverCore::RestoreAndResume(
        const ControllerBackend& backend,
        bool suspended) noexcept
    {
        FailureReason failure = FailureReason::none;
        DebugContext observed{};
        if (!backend.writeDebugContext(original_, backend.user)) {
            failure = FailureReason::debug_write_failed;
        } else if (!backend.readDebugContext(observed, backend.user)) {
            failure = FailureReason::debug_read_failed;
        } else if (!DebugContextEqual(observed, original_)) {
            failure = FailureReason::debug_readback_mismatch;
        }
        if (suspended && !backend.resumeOwner(backend.user) &&
            failure == FailureReason::none) {
            failure = FailureReason::resume_failed;
        }
        return failure;
    }

    OperationResult ObserverCore::Arm(
        const ControllerBackend& backend,
        std::uint32_t timeoutMilliseconds) noexcept
    {
        auto expected = ObserverState::planned;
        if (!state_.compare_exchange_strong(
                expected,
                ObserverState::arming,
                std::memory_order_acq_rel,
                std::memory_order_acquire)) {
            RecordFailure(FailureReason::invalid_state);
            return Failure(FailureReason::invalid_state);
        }
        if (backend.wait == nullptr || backend.registerHandler == nullptr ||
            backend.removeHandler == nullptr || backend.suspendOwner == nullptr ||
            backend.resumeOwner == nullptr || backend.readDebugContext == nullptr ||
            backend.writeDebugContext == nullptr) {
            state_.store(ObserverState::idle, std::memory_order_release);
            RecordFailure(FailureReason::null_backend);
            return Failure(FailureReason::null_backend);
        }
        if (!backend.wait(
                ControllerWaitPoint::arm_handshake,
                timeoutMilliseconds,
                backend.user)) {
            state_.store(ObserverState::idle, std::memory_order_release);
            RecordFailure(FailureReason::controller_timeout);
            return Failure(FailureReason::controller_timeout);
        }

        bool registered = false;
        bool suspended = false;
        bool contextWriteAttempted = false;
        const auto fail = [&](FailureReason reason,
                              bool restoreContext) noexcept {
            FailureReason rollbackFailure = FailureReason::none;
            if (suspended) {
                if (restoreContext) {
                    rollbackFailure = RestoreAndResume(backend, true);
                } else if (!backend.resumeOwner(backend.user)) {
                    rollbackFailure = FailureReason::resume_failed;
                }
                if (rollbackFailure == FailureReason::none) {
                    suspended = false;
                }
            }
            if (rollbackFailure != FailureReason::none) {
                RecordFailure(rollbackFailure);
                state_.store(
                    ObserverState::retained_disabled,
                    std::memory_order_release);
                return Failure(rollbackFailure);
            }
            bool removed = true;
            if (registered) {
                removed = backend.removeHandler(backend.user);
                if (removed) {
                    handlerRegistered_.store(false, std::memory_order_release);
                }
            }
            if (!removed) {
                RecordFailure(FailureReason::handler_removal_failed);
                state_.store(
                    ObserverState::retained_disabled,
                    std::memory_order_release);
                return Failure(FailureReason::handler_removal_failed);
            }
            RecordFailure(reason);
            state_.store(ObserverState::idle, std::memory_order_release);
            return Failure(reason);
        };

        if (!backend.registerHandler(backend.user)) {
            return fail(FailureReason::handler_registration_failed, false);
        }
        registered = true;
        handlerRegistered_.store(true, std::memory_order_release);

        const auto suspendResult = backend.suspendOwner(backend.user);
        if (suspendResult == SuspendResult::previous_count_nonzero) {
            return fail(FailureReason::suspend_count_nonzero, false);
        }
        if (suspendResult != SuspendResult::suspended) {
            return fail(FailureReason::suspend_failed, false);
        }
        suspended = true;

        DebugContext observed{};
        if (!backend.readDebugContext(observed, backend.user)) {
            return fail(FailureReason::debug_read_failed, false);
        }
        if (!DebugContextEqual(observed, original_)) {
            // No observer context has been written yet.  Do not overwrite a
            // context changed by another owner while proving pre-write
            // ownership; only undo our suspend increment.
            return fail(FailureReason::context_changed_before_arm, false);
        }
        const auto armed = BuildArmedDebugContext(
            original_,
            std::span<const Site>(sites_.data(), sites_.size()),
            plan_);
        contextWriteAttempted = true;
        if (!backend.writeDebugContext(armed, backend.user)) {
            return fail(FailureReason::debug_write_failed, contextWriteAttempted);
        }
        observed = DebugContext{};
        if (!backend.readDebugContext(observed, backend.user)) {
            return fail(FailureReason::debug_read_failed, contextWriteAttempted);
        }
        if (!DebugContextEqual(observed, armed)) {
            return fail(
                FailureReason::debug_readback_mismatch,
                contextWriteAttempted);
        }
        if (!backend.resumeOwner(backend.user)) {
            // The rollback path writes the complete original context and then
            // attempts the matching resume before removing the handler.
            return fail(FailureReason::resume_failed, contextWriteAttempted);
        }
        suspended = false;
        armVerified_.store(true, std::memory_order_release);
        state_.store(ObserverState::armed, std::memory_order_release);
        RecordFailure(FailureReason::none);
        return Success();
    }

    OperationResult ObserverCore::Disarm(
        const ControllerBackend& backend,
        std::uint32_t timeoutMilliseconds) noexcept
    {
        const auto state = state_.load(std::memory_order_acquire);
        if (state == ObserverState::disarmed) {
            return Success();
        }
        if (state == ObserverState::retained_disabled ||
            state == ObserverState::fault) {
            RecordFailure(FailureReason::invalid_state);
            return Failure(FailureReason::invalid_state);
        }
        if (state == ObserverState::armed) {
            auto expected = ObserverState::armed;
            if (!state_.compare_exchange_strong(
                    expected,
                    ObserverState::disarming,
                    std::memory_order_acq_rel,
                    std::memory_order_acquire)) {
                RecordFailure(FailureReason::invalid_state);
                return Failure(FailureReason::invalid_state);
            }
        } else if (state != ObserverState::disarming) {
            RecordFailure(FailureReason::invalid_state);
            return Failure(FailureReason::invalid_state);
        }
        if (backend.wait == nullptr || backend.removeHandler == nullptr ||
            backend.suspendOwner == nullptr || backend.resumeOwner == nullptr ||
            backend.readDebugContext == nullptr ||
            backend.writeDebugContext == nullptr) {
            state_.store(ObserverState::fault, std::memory_order_release);
            RecordFailure(FailureReason::null_backend);
            return Failure(FailureReason::null_backend);
        }
        constexpr std::uint32_t kMaximumDrainSuspendAttempts = 4u;
        bool ownerSuspended = false;
        bool stableAdmission = false;
        for (std::uint32_t attempt = 0u;
             attempt < kMaximumDrainSuspendAttempts;
             ++attempt) {
            if (!backend.wait(
                    ControllerWaitPoint::handler_drain,
                    timeoutMilliseconds,
                    backend.user)) {
                RecordFailure(FailureReason::drain_timeout);
                return Failure(FailureReason::drain_timeout);
            }

            // A handler can be admitted after the first drain check but
            // before SuspendOwner.  Freeze the owner, then perform the
            // decisive admission check under that suspension.  If a handler
            // was already executing, resume it so it can finish and repeat
            // the bounded drain/suspend cycle.
            const auto suspendResult = backend.suspendOwner(backend.user);
            if (suspendResult == SuspendResult::previous_count_nonzero) {
                state_.store(ObserverState::fault, std::memory_order_release);
                RecordFailure(FailureReason::suspend_count_nonzero);
                return Failure(FailureReason::suspend_count_nonzero);
            }
            if (suspendResult != SuspendResult::suspended) {
                state_.store(ObserverState::fault, std::memory_order_release);
                RecordFailure(FailureReason::suspend_failed);
                return Failure(FailureReason::suspend_failed);
            }
            ownerSuspended = true;
            if (activeHandlers_.load(std::memory_order_acquire) == 0u) {
                stableAdmission = true;
                break;
            }

            if (!backend.resumeOwner(backend.user)) {
                state_.store(
                    ObserverState::retained_disabled,
                    std::memory_order_release);
                RecordFailure(FailureReason::resume_failed);
                return Failure(FailureReason::resume_failed);
            }
            ownerSuspended = false;
        }
        if (!stableAdmission || !ownerSuspended) {
            RecordFailure(FailureReason::drain_timeout);
            return Failure(FailureReason::drain_timeout);
        }
        if (!backend.wait(
                ControllerWaitPoint::disarm_handshake,
                timeoutMilliseconds,
                backend.user)) {
            if (!backend.resumeOwner(backend.user)) {
                state_.store(
                    ObserverState::retained_disabled,
                    std::memory_order_release);
                RecordFailure(FailureReason::resume_failed);
                return Failure(FailureReason::resume_failed);
            }
            state_.store(ObserverState::disarming, std::memory_order_release);
            RecordFailure(FailureReason::controller_timeout);
            return Failure(FailureReason::controller_timeout);
        }

        DebugContext observed{};
        const auto armed = BuildArmedDebugContext(
            original_,
            std::span<const Site>(sites_.data(), sites_.size()),
            plan_);
        if (!backend.readDebugContext(observed, backend.user)) {
            const bool resumed = backend.resumeOwner(backend.user);
            state_.store(
                ObserverState::retained_disabled,
                std::memory_order_release);
            RecordFailure(
                resumed ? FailureReason::debug_read_failed :
                          FailureReason::resume_failed);
            return Failure(
                resumed ? FailureReason::debug_read_failed :
                          FailureReason::resume_failed);
        }
        if (!DebugContextEqual(observed, armed)) {
            const bool resumed = backend.resumeOwner(backend.user);
            state_.store(
                ObserverState::retained_disabled,
                std::memory_order_release);
            RecordFailure(
                resumed ? FailureReason::context_changed_before_disarm :
                          FailureReason::resume_failed);
            return Failure(
                resumed ? FailureReason::context_changed_before_disarm :
                          FailureReason::resume_failed);
        }
        FailureReason restoreFailure = FailureReason::none;
        if (!backend.writeDebugContext(original_, backend.user)) {
            restoreFailure = FailureReason::debug_write_failed;
        } else if (!backend.readDebugContext(observed, backend.user)) {
            restoreFailure = FailureReason::debug_read_failed;
        } else if (!DebugContextEqual(observed, original_)) {
            restoreFailure = FailureReason::debug_readback_mismatch;
        }
        const bool resumed = backend.resumeOwner(backend.user);
        if (!resumed && restoreFailure == FailureReason::none) {
            restoreFailure = FailureReason::resume_failed;
        }
        if (restoreFailure != FailureReason::none) {
            state_.store(
                ObserverState::retained_disabled,
                std::memory_order_release);
            RecordFailure(restoreFailure);
            return Failure(restoreFailure);
        }
        const bool removed = backend.removeHandler(backend.user);
        if (removed) {
            handlerRegistered_.store(false, std::memory_order_release);
        }
        if (!removed) {
            state_.store(
                ObserverState::retained_disabled,
                std::memory_order_release);
            RecordFailure(FailureReason::handler_removal_failed);
            return Failure(FailureReason::handler_removal_failed);
        }
        armVerified_.store(false, std::memory_order_release);
        state_.store(ObserverState::disarmed, std::memory_order_release);
        RecordFailure(FailureReason::none);
        return Success();
    }

    ExceptionDisposition ObserverCore::HandleException(
        ExceptionFrame& frame) noexcept
    {
        const auto reject = [&](FailureReason reason) noexcept {
            RecordRejection(reason);
            return ExceptionDisposition::continue_search;
        };

        // Count every VEH entry before state/identity admission.  Disarm
        // changes state first and drains this barrier before touching debug
        // registers or removing the handler, so an entry that observed the
        // old armed state cannot outlive the restore transaction.
        auto active = activeHandlers_.load(std::memory_order_relaxed);
        while (active != UINT32_MAX &&
               !activeHandlers_.compare_exchange_weak(
                   active,
                   active + 1u,
                   std::memory_order_acq_rel,
                   std::memory_order_relaxed)) {
        }
        if (active == UINT32_MAX) {
            RecordRejection(FailureReason::callback_overflow);
            return ExceptionDisposition::continue_search;
        }
        const auto releaseAdmission = [&]() noexcept {
            activeHandlers_.fetch_sub(1u, std::memory_order_acq_rel);
        };
        const auto rejectAdmitted = [&](FailureReason reason) noexcept {
            releaseAdmission();
            return reject(reason);
        };

        const auto state = state_.load(std::memory_order_acquire);
        const bool retained = state == ObserverState::retained_disabled ||
            state == ObserverState::fault;
        const bool disarming = state == ObserverState::disarming;
        if (state != ObserverState::armed && !disarming && !retained) {
            return rejectAdmitted(FailureReason::invalid_state);
        }
        if (frame.exceptionCode != kExceptionSingleStep) {
            return rejectAdmitted(FailureReason::wrong_exception);
        }
        if (frame.threadId != ownerThreadId_) {
            return rejectAdmitted(FailureReason::wrong_thread);
        }
        if (frame.generation != generation_) {
            return rejectAdmitted(FailureReason::generation_mismatch);
        }
        std::size_t siteIndex = kSiteCount;
        for (std::size_t index = 0u; index < kSiteCount; ++index) {
            if (frame.instructionPointer == sites_[index].address) {
                siteIndex = index;
                break;
            }
        }
        if (siteIndex == kSiteCount) {
            return rejectAdmitted(FailureReason::wrong_instruction);
        }
        const auto slot = plan_.slot[siteIndex];
        const auto statusBit = 1ull << slot;
        if ((frame.debug.dr6 & statusBit) == 0u) {
            return rejectAdmitted(FailureReason::wrong_debug_status);
        }
        const auto consumeOwnedTrap = [&]() noexcept {
            frame.debug.dr6 &= ~statusBit;
            frame.eflags |= kResumeFlag;
            releaseAdmission();
            return ExceptionDisposition::handled;
        };
        // If restoration or handler removal could not be proven, the VEH and
        // its storage remain live for the process lifetime.  A stale hardware
        // breakpoint must still be consumed safely; otherwise returning
        // CONTINUE_SEARCH can crash the owner thread on the next trap.  This
        // path deliberately records no sample and changes only the owned DR6
        // status bit and RF, preserving all other CONTEXT state.
        if (retained) {
            return consumeOwnedTrap();
        }
        const auto admittedState = state_.load(std::memory_order_acquire);
        const bool admittedRetained =
            admittedState == ObserverState::retained_disabled ||
            admittedState == ObserverState::fault;
        if (admittedState == ObserverState::disarming || admittedRetained) {
            // The trap is fully identified as ours, but the disarm barrier
            // forbids recording or callback publication after the transition.
            return consumeOwnedTrap();
        }
        if (admittedState != ObserverState::armed ||
            !armVerified_.load(std::memory_order_acquire)) {
            return rejectAdmitted(FailureReason::invalid_state);
        }
        if (handlerBusy_.exchange(true, std::memory_order_acq_rel)) {
            RecordRejection(FailureReason::active_handler);
            return consumeOwnedTrap();
        }
        // Recheck after claiming the single sampler gate.  A concurrent
        // disarm can change state while this entry is admitted; because the
        // admission count is nonzero, disarm cannot mutate debug state until
        // this path returns, and this recheck prevents a late sample.
        if (state_.load(std::memory_order_acquire) != ObserverState::armed ||
            !armVerified_.load(std::memory_order_acquire)) {
            handlerBusy_.store(false, std::memory_order_release);
            RecordRejection(FailureReason::invalid_state);
            return consumeOwnedTrap();
        }
        const auto rejectOwnedTrap = [&](FailureReason reason) noexcept {
            handlerBusy_.store(false, std::memory_order_release);
            RecordRejection(reason);
            return consumeOwnedTrap();
        };
        if (frame.rawContext == nullptr || frame.rawContextSize == 0u ||
            frame.rawContextSize > kMaximumCapturedContextBytes) {
            return rejectOwnedTrap(FailureReason::invalid_context);
        }
        if (sampleCount_.load(std::memory_order_acquire) >= kMaximumSamples) {
            return rejectOwnedTrap(FailureReason::sample_capacity);
        }
        const auto mask = static_cast<std::uint8_t>(1u << siteIndex);
        if ((hitMask_ & mask) != 0u) {
            return rejectOwnedTrap(FailureReason::duplicate_hit);
        }
        if (siteIndex == 1u && (hitMask_ & 0x01u) == 0u) {
            return rejectOwnedTrap(FailureReason::hit_out_of_order);
        }

        const auto sampleIndex = sampleCount_.load(std::memory_order_relaxed);
        auto& record = samples_[sampleIndex].site[siteIndex];
        std::memcpy(
            record.rawContext.data(),
            frame.rawContext,
            frame.rawContextSize);
        record.rawContextSize = static_cast<std::uint16_t>(frame.rawContextSize);
        record.generation = frame.generation;
        record.sampleIndex = sampleIndex;
        record.threadId = frame.threadId;
        record.siteIndex = static_cast<std::uint8_t>(siteIndex);
        record.instructionPointer = frame.instructionPointer;
        record.stackPointer = frame.stackPointer;
        record.eflags = frame.eflags;
        record.debug = frame.debug;
        record.rfWasSet = (frame.eflags & kResumeFlag) != 0u;
        record.rfInjected = !record.rfWasSet;

        frame.debug.dr6 &= ~statusBit;
        if (!record.rfWasSet) {
            frame.eflags |= kResumeFlag;
        }
        hitMask_ = static_cast<std::uint8_t>(hitMask_ | mask);
        if (siteIndex == 1u) {
            samples_[sampleIndex].complete = true;
            sampleCount_.fetch_add(1u, std::memory_order_release);
            hitMask_ = 0u;
        }
        activeHandlers_.fetch_sub(1u, std::memory_order_acq_rel);
        handlerBusy_.store(false, std::memory_order_release);
        return ExceptionDisposition::handled;
    }

    std::size_t ObserverCore::ProcessPending() noexcept
    {
        if (!armVerified_.load(std::memory_order_acquire) ||
            state_.load(std::memory_order_acquire) != ObserverState::armed) {
            return 0u;
        }
        std::size_t processed = 0u;
        const auto count = sampleCount_.load(std::memory_order_acquire);
        while (processedSamples_ < count && processedSamples_ < kMaximumSamples) {
            if (samples_[processedSamples_].complete && callback_ != nullptr) {
                callback_(samples_[processedSamples_], callbackUser_);
            }
            ++processedSamples_;
            ++processed;
        }
        return processed;
    }

    std::uint32_t ObserverCore::RejectionCount(
        FailureReason reason) const noexcept
    {
        const auto index = static_cast<std::size_t>(reason);
        if (index >= rejectionCounters_.size()) {
            return 0u;
        }
        return rejectionCounters_[index].load(std::memory_order_acquire);
    }

    const SamplePair& ObserverCore::Sample(std::size_t index) const noexcept
    {
        return samples_[index < kMaximumSamples ? index : 0u];
    }
}
