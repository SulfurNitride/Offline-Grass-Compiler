#include "OwnerThreadVehObserver.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <span>

using namespace grass_oracle::owner_thread_veh;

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

    struct FakeBackend final
    {
        using WaitHook = void (*)(FakeBackend&) noexcept;
        using SuspendHook = void (*)(FakeBackend&) noexcept;

        DebugContext context{
            { 0x1111u, 0x2222u, 0x3333u, 0x4444u },
            0xA5A5u,
            1ull << 8u };
        bool waitFailure{};
        bool drainFailure{};
        bool registerFailure{};
        bool removeFailure{};
        bool suspendFailure{};
        bool nestedSuspend{};
        bool readFailure{};
        bool writeFailure{};
        bool corruptReadback{};
        std::uint32_t failReadCall{};
        std::uint32_t failWriteCall{};
        std::uint32_t corruptReadCall{};
        bool resumeFailure{};
        bool corruptNextWrite{};
        bool registered{};
        std::uint32_t suspendCount{};
        std::uint32_t waitCalls{};
        std::uint32_t registerCalls{};
        std::uint32_t removeCalls{};
        std::uint32_t readCalls{};
        std::uint32_t writeCalls{};
        std::uint32_t resumeCalls{};
        WaitHook waitHook{};
        ObserverCore* hookCore{};
        ExceptionDisposition hookDisposition{
            ExceptionDisposition::continue_search };
        std::uint32_t hookSamples{};
        std::uint64_t hookDr6{};
        std::uint64_t hookEflags{};
        SuspendHook suspendHook{};
        std::uint32_t suspendCalls{};
        std::uint32_t hookWriteCalls{};

        static FakeBackend& From(void* user) noexcept
        {
            return *static_cast<FakeBackend*>(user);
        }

        static bool Wait(
            ControllerWaitPoint point,
            std::uint32_t,
            void* user) noexcept
        {
            auto& fake = From(user);
            ++fake.waitCalls;
            if (point == ControllerWaitPoint::handler_drain &&
                fake.waitHook != nullptr) {
                const auto hook = fake.waitHook;
                fake.waitHook = nullptr;
                hook(fake);
            }
            return !(fake.waitFailure ||
                (point == ControllerWaitPoint::handler_drain &&
                 fake.drainFailure));
        }

        static bool Register(void* user) noexcept
        {
            auto& fake = From(user);
            ++fake.registerCalls;
            if (fake.registerFailure) {
                return false;
            }
            fake.registered = true;
            return true;
        }

        static bool Remove(void* user) noexcept
        {
            auto& fake = From(user);
            ++fake.removeCalls;
            if (fake.removeFailure) {
                return false;
            }
            fake.registered = false;
            return true;
        }

        static SuspendResult Suspend(void* user) noexcept
        {
            auto& fake = From(user);
            ++fake.suspendCalls;
            if (fake.suspendHook != nullptr) {
                const auto hook = fake.suspendHook;
                fake.suspendHook = nullptr;
                hook(fake);
            }
            if (fake.nestedSuspend) {
                return SuspendResult::previous_count_nonzero;
            }
            if (fake.suspendFailure) {
                return SuspendResult::failed;
            }
            ++fake.suspendCount;
            return SuspendResult::suspended;
        }

        static bool Resume(void* user) noexcept
        {
            auto& fake = From(user);
            ++fake.resumeCalls;
            if (fake.resumeFailure) {
                fake.resumeFailure = false;
                return false;
            }
            if (fake.suspendCount == 0u) {
                return false;
            }
            --fake.suspendCount;
            return true;
        }

        static bool Read(DebugContext& output, void* user) noexcept
        {
            auto& fake = From(user);
            ++fake.readCalls;
            if (fake.readFailure ||
                (fake.failReadCall != 0u &&
                 fake.failReadCall == fake.readCalls)) {
                return false;
            }
            output = fake.context;
            if (fake.corruptReadback ||
                (fake.corruptReadCall != 0u &&
                 fake.corruptReadCall == fake.readCalls)) {
                output.dr6 ^= 1u;
                fake.corruptReadback = false;
                fake.corruptReadCall = 0u;
            }
            return true;
        }

        static bool Write(const DebugContext& input, void* user) noexcept
        {
            auto& fake = From(user);
            ++fake.writeCalls;
            if (fake.writeFailure ||
                (fake.failWriteCall != 0u &&
                 fake.failWriteCall == fake.writeCalls)) {
                return false;
            }
            fake.context = input;
            if (fake.corruptNextWrite) {
                fake.context.dr7 ^= 1ull << 8u;
                fake.corruptNextWrite = false;
            }
            return true;
        }

        [[nodiscard]] ControllerBackend Backend() noexcept
        {
            return ControllerBackend{
                &Wait,
                &Register,
                &Remove,
                &Suspend,
                &Resume,
                &Read,
                &Write,
                this };
        }
    };

    std::array<Site, kSiteCount> Sites()
    {
        return { Site{ 0x1000u }, Site{ 0x2000u } };
    }

    ExceptionFrame Frame(
        const ObserverCore& core,
        std::size_t siteIndex,
        std::uint32_t threadId = 42u)
    {
        static std::array<std::uint8_t, 256u> raw{};
        ExceptionFrame frame{};
        frame.exceptionCode = kExceptionSingleStep;
        frame.threadId = threadId;
        frame.generation = core.Generation();
        frame.instructionPointer = Sites()[siteIndex].address;
        frame.stackPointer = 0x7000u + siteIndex * 0x28u;
        frame.eflags = 0x202u;
        frame.debug = core.OriginalDebugContext();
        const auto slot = core.Plan().slot[siteIndex];
        frame.debug.dr6 |= 1ull << slot;
        frame.rawContext = raw.data();
        frame.rawContextSize = raw.size();
        return frame;
    }

    void TriggerDisarmingTrap(FakeBackend& fake) noexcept
    {
        if (fake.hookCore == nullptr) {
            return;
        }
        auto frame = Frame(*fake.hookCore, 0u);
        fake.hookDisposition = fake.hookCore->HandleException(frame);
        fake.hookSamples = fake.hookCore->SampleCount();
        fake.hookDr6 = frame.debug.dr6;
        fake.hookEflags = frame.eflags;
    }

    void TriggerTrapBeforeSuspend(FakeBackend& fake) noexcept
    {
        if (fake.hookCore == nullptr) {
            return;
        }
        fake.hookWriteCalls = fake.writeCalls;
        auto frame = Frame(*fake.hookCore, 0u);
        fake.hookDisposition = fake.hookCore->HandleException(frame);
        fake.hookSamples = fake.hookCore->SampleCount();
        fake.hookDr6 = frame.debug.dr6;
        fake.hookEflags = frame.eflags;
    }

    struct CallbackState final
    {
        std::uint32_t count{};
        std::array<SamplePair, kMaximumSamples> samples{};
    };

    void OnSample(const SamplePair& sample, void* user) noexcept
    {
        auto& state = *static_cast<CallbackState*>(user);
        if (state.count < kMaximumSamples) {
            state.samples[state.count] = sample;
        }
        ++state.count;
    }

    void PrepareCore(
        ObserverCore& core,
        FakeBackend& fake)
    {
        const auto sites = Sites();
        CHECK(core.Prepare(42u, sites, fake.context).accepted);
    }

    void SlotPlanning()
    {
        const auto sites = Sites();
        DebugContext context{};
        SlotPlan plan{};
        CHECK(PlanDebugSlots(context, sites, plan).accepted);
        CHECK(plan.slot[0] == 0u && plan.slot[1] == 1u);

        context.dr7 = ObserverCore::LocalEnableBit(0u) |
            ObserverCore::GlobalEnableBit(2u);
        CHECK(PlanDebugSlots(context, sites, plan).accepted);
        CHECK(plan.slot[0] == 1u && plan.slot[1] == 3u);

        context.dr7 = ObserverCore::LocalEnableBit(0u) |
            ObserverCore::LocalEnableBit(1u) |
            ObserverCore::LocalEnableBit(2u);
        CHECK(PlanDebugSlots(context, sites, plan).reason ==
            FailureReason::insufficient_free_slots);
        CHECK(PlanDebugSlots(context, std::span<const Site>(sites.data(), 1u), plan)
            .reason == FailureReason::insufficient_free_slots);
        auto duplicate = sites;
        duplicate[1] = duplicate[0];
        CHECK(PlanDebugSlots(context, duplicate, plan).reason ==
            FailureReason::duplicate_site);
    }

    void ArmPreservesUnrelatedStateAndDisarmsExactly()
    {
        FakeBackend fake{};
        const auto original = fake.context;
        CallbackState callbacks{};
        ObserverCore core(&OnSample, &callbacks);
        PrepareCore(core, fake);
        CHECK(core.Arm(fake.Backend()).accepted);
        CHECK(core.State() == ObserverState::armed);
        CHECK(core.HandlerRegistered());
        CHECK(fake.context.address[0] == 0x1000u);
        CHECK(fake.context.address[1] == 0x2000u);
        CHECK((fake.context.dr7 & (1ull << 8u)) != 0u);
        CHECK((fake.context.dr7 & ObserverCore::LocalEnableBit(0u)) != 0u);
        CHECK((fake.context.dr7 & ObserverCore::LocalEnableBit(1u)) != 0u);
        CHECK((fake.context.dr7 & ObserverCore::SlotControlMask(0u)) == 0u);
        CHECK((fake.context.dr7 & ObserverCore::SlotControlMask(1u)) == 0u);
        CHECK((fake.context.dr6 & 1ull) == 0u);
        CHECK((fake.context.dr6 & 2ull) == 0u);
        CHECK((fake.context.dr6 & 4ull) == (original.dr6 & 4ull));
        CHECK(core.ProcessPending() == 0u);

        auto entry = Frame(core, 0u);
        CHECK(core.HandleException(entry) == ExceptionDisposition::handled);
        CHECK((entry.debug.dr6 & 1ull) == 0u);
        CHECK((entry.eflags & kResumeFlag) != 0u);
        CHECK(core.ProcessPending() == 0u);
        auto post = Frame(core, 1u);
        CHECK(core.HandleException(post) == ExceptionDisposition::handled);
        CHECK(core.ProcessPending() == 1u);
        CHECK(callbacks.count == 1u);
        CHECK(callbacks.samples[0].complete);
        CHECK(callbacks.samples[0].site[0].siteIndex == 0u);
        CHECK(callbacks.samples[0].site[1].siteIndex == 1u);
        CHECK(core.Disarm(fake.Backend()).accepted);
        CHECK(core.State() == ObserverState::disarmed);
        CHECK(!core.HandlerRegistered());
        CHECK(DebugContextEqual(fake.context, original));
        CHECK(core.Disarm(fake.Backend()).accepted);
    }

    void RejectionAndCapacityPaths()
    {
        FakeBackend fake{};
        ObserverCore core;
        PrepareCore(core, fake);
        CHECK(core.Arm(fake.Backend()).accepted);

        auto wrongCode = Frame(core, 0u);
        wrongCode.exceptionCode = 0xC0000005u;
        CHECK(core.HandleException(wrongCode) == ExceptionDisposition::continue_search);
        auto wrongThread = Frame(core, 0u, 99u);
        CHECK(core.HandleException(wrongThread) == ExceptionDisposition::continue_search);
        auto wrongGeneration = Frame(core, 0u);
        ++wrongGeneration.generation;
        CHECK(core.HandleException(wrongGeneration) == ExceptionDisposition::continue_search);
        auto wrongRip = Frame(core, 0u);
        wrongRip.instructionPointer = 0x9999u;
        CHECK(core.HandleException(wrongRip) == ExceptionDisposition::continue_search);
        auto wrongDr6 = Frame(core, 0u);
        wrongDr6.debug.dr6 = 0u;
        CHECK(core.HandleException(wrongDr6) == ExceptionDisposition::continue_search);
        CHECK(core.RejectionCount(FailureReason::wrong_thread) == 1u);
        CHECK(core.RejectionCount(FailureReason::wrong_debug_status) == 1u);

        auto postFirst = Frame(core, 1u);
        CHECK(core.HandleException(postFirst) == ExceptionDisposition::handled);
        CHECK((postFirst.debug.dr6 & 2ull) == 0u);
        CHECK((postFirst.eflags & kResumeFlag) != 0u);
        CHECK(core.RejectionCount(FailureReason::hit_out_of_order) == 1u);

        auto entry = Frame(core, 0u);
        CHECK(core.HandleException(entry) == ExceptionDisposition::handled);
        auto duplicate = Frame(core, 0u);
        CHECK(core.HandleException(duplicate) == ExceptionDisposition::handled);
        CHECK((duplicate.debug.dr6 & 1ull) == 0u);
        CHECK((duplicate.eflags & kResumeFlag) != 0u);
        CHECK(core.RejectionCount(FailureReason::duplicate_hit) == 1u);
        auto post = Frame(core, 1u);
        CHECK(core.HandleException(post) == ExceptionDisposition::handled);

        for (std::size_t sample = 1u; sample < kMaximumSamples; ++sample) {
            auto nextEntry = Frame(core, 0u);
            auto nextPost = Frame(core, 1u);
            CHECK(core.HandleException(nextEntry) == ExceptionDisposition::handled);
            CHECK(core.HandleException(nextPost) == ExceptionDisposition::handled);
        }
        CHECK(core.SampleCount() == kMaximumSamples);
        auto overflow = Frame(core, 0u);
        CHECK(core.HandleException(overflow) == ExceptionDisposition::handled);
        CHECK((overflow.debug.dr6 & 1ull) == 0u);
        CHECK((overflow.eflags & kResumeFlag) != 0u);
        CHECK(core.RejectionCount(FailureReason::sample_capacity) == 1u);
        CHECK(core.Disarm(fake.Backend()).accepted);
    }

    void ArmFailuresAreBoundedAndRollback()
    {
        const auto exercise = [](auto configure, FailureReason reason,
                                 ObserverState expectedState,
                                 bool expectedRegistered) {
            FakeBackend fake{};
            const auto original = fake.context;
            ObserverCore core;
            PrepareCore(core, fake);
            configure(fake);
            const auto result = core.Arm(fake.Backend(), 7u);
            CHECK(!result.accepted);
            CHECK(result.reason == reason);
            CHECK(core.LastFailure() == reason);
            CHECK(core.State() == expectedState);
            CHECK(core.HandlerRegistered() == expectedRegistered);
            if (!expectedRegistered) {
                CHECK(fake.suspendCount == 0u);
                CHECK(DebugContextEqual(fake.context, original));
            }
        };

        exercise(
            [](FakeBackend& fake) { fake.waitFailure = true; },
            FailureReason::controller_timeout,
            ObserverState::idle,
            false);
        exercise(
            [](FakeBackend& fake) { fake.registerFailure = true; },
            FailureReason::handler_registration_failed,
            ObserverState::idle,
            false);
        exercise(
            [](FakeBackend& fake) { fake.nestedSuspend = true; },
            FailureReason::suspend_count_nonzero,
            ObserverState::idle,
            false);
        exercise(
            [](FakeBackend& fake) { fake.failReadCall = 1u; },
            FailureReason::debug_read_failed,
            ObserverState::idle,
            false);
        exercise(
            [](FakeBackend& fake) { fake.failWriteCall = 1u; },
            FailureReason::debug_write_failed,
            ObserverState::idle,
            false);
        exercise(
            [](FakeBackend& fake) { fake.corruptReadCall = 2u; },
            FailureReason::debug_readback_mismatch,
            ObserverState::idle,
            false);
        exercise(
            [](FakeBackend& fake) { fake.resumeFailure = true; },
            FailureReason::resume_failed,
            ObserverState::idle,
            false);
        exercise(
            [](FakeBackend& fake) {
                fake.corruptNextWrite = true;
                fake.removeFailure = true;
            },
            FailureReason::handler_removal_failed,
            ObserverState::retained_disabled,
            true);

        // A context change observed before the first observer write is not
        // ours to restore.  The rollback may only undo our suspend increment.
        FakeBackend changedFake{};
        ObserverCore changedCore;
        PrepareCore(changedCore, changedFake);
        changedFake.context.dr6 ^= 1ull << 12u;
        const auto externalContext = changedFake.context;
        const auto writesBeforeMismatch = changedFake.writeCalls;
        CHECK(changedCore.Arm(changedFake.Backend()).reason ==
            FailureReason::context_changed_before_arm);
        CHECK(changedCore.State() == ObserverState::idle);
        CHECK(changedFake.writeCalls == writesBeforeMismatch);
        CHECK(changedFake.suspendCount == 0u);
        CHECK(DebugContextEqual(changedFake.context, externalContext));

        // If even that ownership-neutral resume cannot be proven, retain the
        // registered handler and preserve the changed context/suspend state.
        FakeBackend changedResumeFake{};
        ObserverCore changedResumeCore;
        PrepareCore(changedResumeCore, changedResumeFake);
        changedResumeFake.context.dr6 ^= 1ull << 13u;
        const auto changedResumeContext = changedResumeFake.context;
        changedResumeFake.resumeFailure = true;
        CHECK(changedResumeCore.Arm(changedResumeFake.Backend()).reason ==
            FailureReason::resume_failed);
        CHECK(changedResumeCore.State() == ObserverState::retained_disabled);
        CHECK(changedResumeCore.HandlerRegistered());
        CHECK(changedResumeFake.writeCalls == 0u);
        CHECK(changedResumeFake.suspendCount == 1u);
        CHECK(DebugContextEqual(
            changedResumeFake.context,
            changedResumeContext));

        // Rollback diagnostics name the failing operation rather than
        // collapsing every failed restore into readback mismatch.
        FakeBackend rollbackWriteFake{};
        ObserverCore rollbackWriteCore;
        PrepareCore(rollbackWriteCore, rollbackWriteFake);
        rollbackWriteFake.corruptReadCall = 2u;
        rollbackWriteFake.failWriteCall = 2u;
        CHECK(rollbackWriteCore.Arm(rollbackWriteFake.Backend()).reason ==
            FailureReason::debug_write_failed);
        CHECK(rollbackWriteCore.State() == ObserverState::retained_disabled);
        CHECK(rollbackWriteCore.HandlerRegistered());

        FakeBackend rollbackReadFake{};
        ObserverCore rollbackReadCore;
        PrepareCore(rollbackReadCore, rollbackReadFake);
        rollbackReadFake.corruptReadCall = 2u;
        rollbackReadFake.failReadCall = 3u;
        CHECK(rollbackReadCore.Arm(rollbackReadFake.Backend()).reason ==
            FailureReason::debug_read_failed);
        CHECK(rollbackReadCore.State() == ObserverState::retained_disabled);
        CHECK(rollbackReadCore.HandlerRegistered());

        FakeBackend rollbackResumeFake{};
        ObserverCore rollbackResumeCore;
        PrepareCore(rollbackResumeCore, rollbackResumeFake);
        rollbackResumeFake.corruptReadCall = 2u;
        rollbackResumeFake.resumeFailure = true;
        CHECK(rollbackResumeCore.Arm(rollbackResumeFake.Backend()).reason ==
            FailureReason::resume_failed);
        CHECK(rollbackResumeCore.State() == ObserverState::retained_disabled);
        CHECK(rollbackResumeCore.HandlerRegistered());
        CHECK(rollbackResumeFake.suspendCount == 1u);
    }

    void DisarmFailuresRetainHandlerUntilSafe()
    {
        FakeBackend fake{};
        ObserverCore core;
        PrepareCore(core, fake);
        CHECK(core.Arm(fake.Backend()).accepted);
        fake.drainFailure = true;
        CHECK(core.Disarm(fake.Backend()).reason == FailureReason::drain_timeout);
        CHECK(core.State() == ObserverState::disarming);

        // An exact owned trap during the disarming interval is consumed
        // without sample publication; mismatched ownership still passes on.
        auto disarmingHit = Frame(core, 0u);
        const auto disarmingSamples = core.SampleCount();
        CHECK(core.HandleException(disarmingHit) ==
            ExceptionDisposition::handled);
        CHECK((disarmingHit.debug.dr6 & 1ull) == 0u);
        CHECK((disarmingHit.eflags & kResumeFlag) != 0u);
        CHECK(core.SampleCount() == disarmingSamples);
        CHECK(core.ActiveHandlers() == 0u);
        auto disarmingWrongThread = Frame(core, 0u, 99u);
        CHECK(core.HandleException(disarmingWrongThread) ==
            ExceptionDisposition::continue_search);
        auto disarmingUnowned = Frame(core, 0u);
        const auto disarmingSlot = core.Plan().slot[0u];
        disarmingUnowned.debug.dr6 &= ~(1ull << disarmingSlot);
        CHECK(core.HandleException(disarmingUnowned) ==
            ExceptionDisposition::continue_search);

        fake.drainFailure = false;
        fake.corruptNextWrite = true;
        const auto samplesBeforeInterleavedDisarm = core.SampleCount();
        const auto writesBeforeInterleavedDisarm = fake.writeCalls;
        const auto suspendsBeforeInterleavedDisarm = fake.suspendCalls;
        fake.waitHook = &TriggerDisarmingTrap;
        fake.suspendHook = &TriggerTrapBeforeSuspend;
        fake.hookCore = &core;
        CHECK(core.Disarm(fake.Backend()).reason ==
            FailureReason::debug_readback_mismatch);
        CHECK(fake.hookDisposition == ExceptionDisposition::handled);
        CHECK(fake.hookSamples == samplesBeforeInterleavedDisarm);
        CHECK((fake.hookDr6 & 1ull) == 0u);
        CHECK((fake.hookEflags & kResumeFlag) != 0u);
        CHECK(fake.suspendCalls == suspendsBeforeInterleavedDisarm + 1u);
        CHECK(fake.hookWriteCalls == writesBeforeInterleavedDisarm);
        CHECK(core.State() == ObserverState::retained_disabled);
        CHECK(core.HandlerRegistered());
        CHECK(fake.removeCalls == 0u);

        FakeBackend writeFailureFake{};
        ObserverCore writeFailureCore;
        PrepareCore(writeFailureCore, writeFailureFake);
        CHECK(writeFailureCore.Arm(writeFailureFake.Backend()).accepted);
        writeFailureFake.writeFailure = true;
        CHECK(writeFailureCore.Disarm(writeFailureFake.Backend()).reason ==
            FailureReason::debug_write_failed);
        CHECK(writeFailureCore.State() == ObserverState::retained_disabled);
        CHECK(writeFailureCore.HandlerRegistered());

        FakeBackend readFailureFake{};
        ObserverCore readFailureCore;
        PrepareCore(readFailureCore, readFailureFake);
        CHECK(readFailureCore.Arm(readFailureFake.Backend()).accepted);
        readFailureFake.failReadCall = readFailureFake.readCalls + 2u;
        CHECK(readFailureCore.Disarm(readFailureFake.Backend()).reason ==
            FailureReason::debug_read_failed);
        CHECK(readFailureCore.State() == ObserverState::retained_disabled);
        CHECK(readFailureCore.HandlerRegistered());

        FakeBackend resumeFailureFake{};
        ObserverCore resumeFailureCore;
        PrepareCore(resumeFailureCore, resumeFailureFake);
        CHECK(resumeFailureCore.Arm(resumeFailureFake.Backend()).accepted);
        resumeFailureFake.resumeFailure = true;
        CHECK(resumeFailureCore.Disarm(resumeFailureFake.Backend()).reason ==
            FailureReason::resume_failed);
        CHECK(resumeFailureCore.State() == ObserverState::retained_disabled);
        CHECK(resumeFailureCore.HandlerRegistered());
        CHECK(resumeFailureFake.suspendCount == 1u);

        FakeBackend removeFake{};
        const auto removeOriginal = removeFake.context;
        ObserverCore removeCore;
        PrepareCore(removeCore, removeFake);
        CHECK(removeCore.Arm(removeFake.Backend()).accepted);
        removeFake.removeFailure = true;
        CHECK(removeCore.Disarm(removeFake.Backend()).reason ==
            FailureReason::handler_removal_failed);
        CHECK(removeCore.State() == ObserverState::retained_disabled);
        CHECK(removeCore.HandlerRegistered());
        CHECK(DebugContextEqual(removeFake.context, removeOriginal));

        auto retainedHit = Frame(removeCore, 0u);
        const auto retainedSamples = removeCore.SampleCount();
        CHECK(removeCore.HandleException(retainedHit) ==
            ExceptionDisposition::handled);
        CHECK((retainedHit.debug.dr6 & 1ull) == 0u);
        CHECK((retainedHit.eflags & kResumeFlag) != 0u);
        CHECK(removeCore.SampleCount() == retainedSamples);

        auto unrelatedRetained = Frame(removeCore, 0u);
        unrelatedRetained.threadId = 99u;
        CHECK(removeCore.HandleException(unrelatedRetained) ==
            ExceptionDisposition::continue_search);

        FakeBackend changedFake{};
        ObserverCore changedCore;
        PrepareCore(changedCore, changedFake);
        CHECK(changedCore.Arm(changedFake.Backend()).accepted);
        const auto writesBeforeChangedDisarm = changedFake.writeCalls;
        changedFake.corruptReadCall = changedFake.readCalls + 1u;
        CHECK(changedCore.Disarm(changedFake.Backend()).reason ==
            FailureReason::context_changed_before_disarm);
        CHECK(changedCore.State() == ObserverState::retained_disabled);
        CHECK(changedCore.HandlerRegistered());
        CHECK(changedFake.writeCalls == writesBeforeChangedDisarm);
        CHECK(changedFake.suspendCount == 0u);
    }
}

int main()
{
    SlotPlanning();
    ArmPreservesUnrelatedStateAndDisarmsExactly();
    RejectionAndCapacityPaths();
    ArmFailuresAreBoundedAndRollback();
    DisarmFailuresRetainHandlerUntilSafe();
    if (failures != 0) {
        std::cerr << failures << " test failures\n";
        return 1;
    }
    std::cout << "owner-thread VEH core tests passed\n";
    return 0;
}
