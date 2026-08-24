#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>

namespace grass_oracle::owner_thread_veh
{
    inline constexpr std::size_t kSiteCount = 2u;
    inline constexpr std::size_t kMaximumSamples = 13u;
    inline constexpr std::size_t kMaximumCapturedContextBytes = 2048u;
    inline constexpr std::uint32_t kExceptionSingleStep = 0x80000004u;
    inline constexpr std::uint64_t kResumeFlag = 1ull << 16u;

    enum class ObserverState : std::uint8_t
    {
        idle,
        planned,
        arming,
        armed,
        disarming,
        disarmed,
        fault,
        retained_disabled,
    };

    enum class FailureReason : std::uint8_t
    {
        none,
        invalid_state,
        invalid_owner_thread,
        invalid_site,
        duplicate_site,
        insufficient_free_slots,
        invalid_debug_control,
        null_backend,
        controller_timeout,
        handler_registration_failed,
        handler_removal_failed,
        suspend_failed,
        suspend_count_nonzero,
        debug_read_failed,
        debug_write_failed,
        debug_readback_mismatch,
        context_changed_before_arm,
        context_changed_before_disarm,
        resume_failed,
        drain_timeout,
        active_handler,
        generation_mismatch,
        wrong_thread,
        wrong_exception,
        wrong_instruction,
        wrong_debug_status,
        duplicate_hit,
        hit_out_of_order,
        sample_capacity,
        invalid_context,
        callback_overflow,
    };

    struct OperationResult final
    {
        bool accepted{};
        FailureReason reason{ FailureReason::none };

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return accepted;
        }
    };

    // Windows exposes four address registers, DR6, and DR7 in CONTEXT.
    // DR4/DR5 are intentionally absent: they are not architecturally exposed
    // by the Windows CONTEXT contract and must not be claimed as preserved.
    struct DebugContext final
    {
        std::array<std::uint64_t, 4u> address{};
        std::uint64_t dr6{};
        std::uint64_t dr7{};
    };

    struct Site final
    {
        std::uintptr_t address{};
    };

    struct SlotPlan final
    {
        std::array<std::uint8_t, kSiteCount> slot{};
        std::uint64_t generation{};
    };

    struct ExceptionFrame final
    {
        std::uint32_t exceptionCode{};
        std::uint32_t threadId{};
        std::uint64_t generation{};
        std::uintptr_t instructionPointer{};
        std::uintptr_t stackPointer{};
        std::uint64_t eflags{};
        DebugContext debug{};
        const std::uint8_t* rawContext{};
        std::size_t rawContextSize{};
    };

    struct SampleRecord final
    {
        std::uint64_t generation{};
        std::uint32_t sampleIndex{};
        std::uint32_t threadId{};
        std::uint8_t siteIndex{};
        bool rfWasSet{};
        bool rfInjected{};
        std::uintptr_t instructionPointer{};
        std::uintptr_t stackPointer{};
        std::uint64_t eflags{};
        DebugContext debug{};
        std::uint16_t rawContextSize{};
        std::array<std::uint8_t, kMaximumCapturedContextBytes> rawContext{};
    };

    struct SamplePair final
    {
        std::array<SampleRecord, kSiteCount> site{};
        bool complete{};
    };

    enum class ControllerWaitPoint : std::uint8_t
    {
        arm_handshake,
        disarm_handshake,
        handler_drain,
    };

    enum class SuspendResult : std::uint8_t
    {
        failed,
        previous_count_nonzero,
        suspended,
    };

    struct ControllerBackend final
    {
        using Wait = bool (*)(ControllerWaitPoint, std::uint32_t, void*) noexcept;
        using RegisterHandler = bool (*)(void*) noexcept;
        using RemoveHandler = bool (*)(void*) noexcept;
        using SuspendOwner = SuspendResult (*)(void*) noexcept;
        using ResumeOwner = bool (*)(void*) noexcept;
        using ReadDebugContext = bool (*)(DebugContext&, void*) noexcept;
        using WriteDebugContext = bool (*)(const DebugContext&, void*) noexcept;

        Wait wait{};
        RegisterHandler registerHandler{};
        RemoveHandler removeHandler{};
        SuspendOwner suspendOwner{};
        ResumeOwner resumeOwner{};
        ReadDebugContext readDebugContext{};
        WriteDebugContext writeDebugContext{};
        void* user{};
    };

    enum class ExceptionDisposition : std::uint8_t
    {
        continue_search,
        handled,
    };

    using SampleCallback = void (*)(const SamplePair&, void*) noexcept;

    [[nodiscard]] OperationResult PlanDebugSlots(
        const DebugContext& current,
        std::span<const Site> sites,
        SlotPlan& plan) noexcept;

    [[nodiscard]] DebugContext BuildArmedDebugContext(
        const DebugContext& original,
        std::span<const Site> sites,
        const SlotPlan& plan) noexcept;

    [[nodiscard]] bool DebugContextEqual(
        const DebugContext& left,
        const DebugContext& right) noexcept;

    class ObserverCore final
    {
    public:
        explicit ObserverCore(
            SampleCallback callback = nullptr,
            void* callbackUser = nullptr) noexcept;

        ObserverCore(const ObserverCore&) = delete;
        ObserverCore& operator=(const ObserverCore&) = delete;

        [[nodiscard]] OperationResult Prepare(
            std::uint32_t ownerThreadId,
            std::span<const Site> sites,
            const DebugContext& current) noexcept;

        [[nodiscard]] OperationResult Arm(
            const ControllerBackend& backend,
            std::uint32_t timeoutMilliseconds = 1000u) noexcept;

        [[nodiscard]] OperationResult Disarm(
            const ControllerBackend& backend,
            std::uint32_t timeoutMilliseconds = 1000u) noexcept;

        [[nodiscard]] ExceptionDisposition HandleException(
            ExceptionFrame& frame) noexcept;

        // Must be called by the owner outside the VEH.  It invokes the
        // callback only after a complete, verified arm and never from the
        // exception handler.
        std::size_t ProcessPending() noexcept;

        [[nodiscard]] ObserverState State() const noexcept
        {
            return state_.load(std::memory_order_acquire);
        }

        [[nodiscard]] FailureReason LastFailure() const noexcept
        {
            return lastFailure_.load(std::memory_order_acquire);
        }

        [[nodiscard]] std::uint64_t Generation() const noexcept
        {
            return generation_;
        }

        [[nodiscard]] std::uint32_t OwnerThreadId() const noexcept
        {
            return ownerThreadId_;
        }

        [[nodiscard]] std::uint32_t SampleCount() const noexcept
        {
            return sampleCount_.load(std::memory_order_acquire);
        }

        [[nodiscard]] std::uint32_t ActiveHandlers() const noexcept
        {
            return activeHandlers_.load(std::memory_order_acquire);
        }

        [[nodiscard]] std::uint32_t RejectionCount(
            FailureReason reason) const noexcept;

        [[nodiscard]] bool HandlerRegistered() const noexcept
        {
            return handlerRegistered_.load(std::memory_order_acquire);
        }

        [[nodiscard]] const SamplePair& Sample(
            std::size_t index) const noexcept;

        [[nodiscard]] const DebugContext& OriginalDebugContext() const noexcept
        {
            return original_;
        }

        [[nodiscard]] const SlotPlan& Plan() const noexcept
        {
            return plan_;
        }

        static constexpr std::uint64_t LocalEnableBit(
            std::uint8_t slot) noexcept
        {
            return 1ull << (static_cast<std::uint64_t>(slot) * 2ull);
        }

        static constexpr std::uint64_t GlobalEnableBit(
            std::uint8_t slot) noexcept
        {
            return 1ull << (static_cast<std::uint64_t>(slot) * 2ull + 1ull);
        }

        static constexpr std::uint64_t SlotControlMask(
            std::uint8_t slot) noexcept
        {
            return 0xFull << (16ull + static_cast<std::uint64_t>(slot) * 4ull);
        }

    private:
        [[nodiscard]] FailureReason RestoreAndResume(
            const ControllerBackend& backend,
            bool suspended) noexcept;

        void RecordFailure(FailureReason reason) noexcept;
        void RecordRejection(FailureReason reason) noexcept;
        void ResetSamples() noexcept;

        std::array<Site, kSiteCount> sites_{};
        SlotPlan plan_{};
        DebugContext original_{};
        SampleCallback callback_{};
        void* callbackUser_{};
        std::uint32_t ownerThreadId_{};
        std::uint64_t generation_{};
        std::array<SamplePair, kMaximumSamples> samples_{};
        std::array<std::atomic<std::uint32_t>, 32u> rejectionCounters_{};
        std::atomic<ObserverState> state_{ ObserverState::idle };
        std::atomic<FailureReason> lastFailure_{ FailureReason::none };
        std::atomic<std::uint32_t> activeHandlers_{ 0u };
        std::atomic<std::uint32_t> sampleCount_{ 0u };
        std::uint32_t processedSamples_{};
        std::uint8_t hitMask_{};
        std::atomic<bool> handlerBusy_{ false };
        std::atomic<bool> handlerRegistered_{ false };
        std::atomic<bool> armVerified_{ false };
    };
}
