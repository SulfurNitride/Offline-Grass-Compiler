#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>

#if defined(_WIN32)
#    include <Windows.h>
#endif

namespace grass_oracle::restorable_context_hook
{
    // These limits are deliberately small.  The helper observer currently
    // needs exactly two call sites, and keeping the transaction state inline
    // makes it possible to audit every allocation boundary.
    inline constexpr std::size_t kMaximumSites = 2u;
    inline constexpr std::size_t kMaximumPatchBytes = 32u;
    inline constexpr std::size_t kMaximumDisplacementRelocations = 4u;
    inline constexpr std::uint32_t kMaximumActiveCallbacks = 8u;
    inline constexpr std::uint32_t kMaximumCallbackDepth = 1u;

    // Win64 requires a caller to reserve 32 bytes of home space before every
    // call.  The generated context stub places CONTEXT immediately above
    // that space, so RtlCaptureContext cannot overwrite the beginning of the
    // record with its callee home slots.  Keep this framing contract
    // platform-neutral so the Windows-target test can assert it without
    // instantiating a live trampoline.
    struct Win64ContextFrameLayout final
    {
        inline static constexpr std::size_t kShadowSpaceBytes = 0x20u;
        inline static constexpr std::size_t kStackAlignmentBytes = 0x10u;
        inline static constexpr std::size_t kContextOffsetFromFrameBottom =
            kShadowSpaceBytes;
        inline static constexpr std::size_t kSavedStateSlots = 5u;
        inline static constexpr std::size_t kAlignmentMarkerSlots = 1u;
        inline static constexpr std::size_t kMaximumSavedStateSlots =
            kSavedStateSlots + kAlignmentMarkerSlots;
        inline static constexpr std::size_t kSavedStateBytes =
            kSavedStateSlots * sizeof(std::uint64_t);
        inline static constexpr std::size_t kMaximumSavedStateBytes =
            kMaximumSavedStateSlots * sizeof(std::uint64_t);

        [[nodiscard]] static constexpr bool IsAlignedContextSize(
            std::size_t contextSize) noexcept
        {
            return contextSize != 0u &&
                contextSize % kStackAlignmentBytes == 0u;
        }

        [[nodiscard]] static constexpr std::size_t FrameBytes(
            std::size_t contextSize) noexcept
        {
            return kShadowSpaceBytes + contextSize;
        }
    };

    struct RipRelativeRelocation final
    {
        // All offsets are relative to the beginning of the copied site.
        std::uint8_t instructionOffset{};
        std::uint8_t instructionSize{};
        std::uint8_t displacementOffset{};
        std::uint8_t displacementSize{};
        std::uintptr_t targetAddress{};
    };

    struct DisplacementPlan final
    {
        bool analyzed{};
        std::uint8_t relocationCount{};
        std::array<
            RipRelativeRelocation,
            kMaximumDisplacementRelocations>
            relocations{};
    };

    enum class FailureReason : std::uint8_t
    {
        none,
        invalid_state,
        no_sites,
        too_many_sites,
        null_backend,
        invalid_address,
        invalid_module,
        unwind_metadata_unproven,
        outside_module,
        invalid_patch_size,
        displaced_instruction_unsafe,
        relocation_plan_missing,
        relocation_plan_mismatch,
        relocation_target_outside_module,
        relocation_displacement_unrepresentable,
        relocation_copy_mismatch,
        invalid_hash,
        invalid_patch,
        cave_not_ready,
        cave_out_of_range,
        overlapping_sites,
        changed_before_install,
        patch_write_failed,
        patch_verify_failed,
        rollback_failed,
        callback_active,
        callback_thread_mismatch,
        callback_depth_exceeded,
        callback_limit,
        changed_before_restore,
        restore_write_failed,
        restore_verify_failed,
        quiescence_failed,
        quiescence_timeout,
        invalid_site,
    };

    struct OperationResult
    {
        bool accepted{};
        FailureReason reason{ FailureReason::none };
        std::size_t siteIndex{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return accepted;
        }
    };

    enum class RejectionReason : std::uint8_t
    {
        returnMismatch,
        returnUnreadable,
        reentrant,
        thread,
        overflow,
        invalidSite,
        inactive,
        count,
    };

    inline constexpr std::size_t kRejectionReasonCount =
        static_cast<std::size_t>(RejectionReason::count);

    enum class ReturnAddressFailure : std::uint8_t
    {
        none,
        mismatch,
        unreadable,
    };

    struct ReturnAddressCheck
    {
        bool accepted{};
        ReturnAddressFailure failure{ ReturnAddressFailure::none };
    };

    // A snapshot is supplied by the runtime-specific caller.  The observer
    // never logs or embeds these bytes; it retains only the fixed-size copy
    // needed to restore the exact pre-hook instructions.
    struct SiteSnapshot
    {
        std::uintptr_t patchAddress{};
        std::uintptr_t moduleBase{};
        std::uintptr_t moduleEnd{};
        std::array<std::uint8_t, kMaximumPatchBytes> originalBytes{};
        std::uint8_t patchSize{};
        std::uint64_t originalHash{};
        // Optional runtime return-site discriminator.  Zero means the hook
        // accepts every caller; nonzero requires the exact value at [RSP].
        std::uintptr_t expectedReturnAddress{};
        DisplacementPlan displacementPlan{};
        bool readable{};
        bool executable{};
    };

    struct PreparedSite
    {
        SiteSnapshot snapshot{};
        std::uintptr_t caveAddress{};
        std::array<std::uint8_t, kMaximumPatchBytes> patchBytes{};
        std::uint8_t patchSize{};
        bool caveReady{};
        std::array<std::uint8_t, kMaximumPatchBytes> relocatedBytes{};
        std::uintptr_t relocatedAddress{};
        std::uint8_t relocatedSize{};
        bool relocationReady{};
    };

    struct PatchRange
    {
        std::uintptr_t address{};
        std::size_t size{};
    };

    using ReadMemory = bool (*)(
        std::uintptr_t,
        std::uint8_t*,
        std::size_t,
        void*) noexcept;
    using WriteMemory = bool (*)(
        std::uintptr_t,
        const std::uint8_t*,
        std::size_t,
        void*) noexcept;
    using FlushMemory = bool (*)(
        std::uintptr_t,
        std::size_t,
        void*) noexcept;
    using BeginQuiescence = bool (*)(
        const PatchRange*,
        std::size_t,
        void*) noexcept;
    using EndQuiescence = void (*)(void*) noexcept;

    // A transaction is not permitted to patch executable memory without a
    // caller-supplied quiescence gate.  The gate must stop other instruction
    // pointers from entering or executing each range until EndQuiescence.
    struct MemoryAccess
    {
        ReadMemory read{};
        WriteMemory write{};
        FlushMemory flush{};
        BeginQuiescence beginQuiescence{};
        EndQuiescence endQuiescence{};
        void* user{};
    };

    enum class TransactionState : std::uint8_t
    {
        idle,
        preparing,
        installed,
        disarming,
        disarmed,
        fault,
    };

    [[nodiscard]] std::uint64_t HashBytes(
        std::span<const std::uint8_t> bytes) noexcept;

    [[nodiscard]] OperationResult ValidateSnapshot(
        const SiteSnapshot& snapshot) noexcept;

    // The generated Windows context cave has no audited unwind metadata for
    // its RSP-changing frame and nested calls.  Keep the admission boundary
    // explicit and platform-neutral until the replacement observer is
    // implemented and independently proved.
    [[nodiscard]] OperationResult ValidateRuntimeObserverAdmission() noexcept;

    using RuntimeObserverAdmissionMutation = void (*)(void*) noexcept;

    // Platform-neutral seam used by the Windows Install entry point.  The
    // mutation callback is intentionally not reached while runtime admission
    // is rejected; tests use it to prove the ordering without constructing a
    // Windows cave or touching executable memory.
    [[nodiscard]] OperationResult RuntimeObserverInstallGate(
        RuntimeObserverAdmissionMutation mutation,
        void* user) noexcept;

    // Re-decodes the snapshot and records the only supported displacement
    // transformation.  Callers must use this concrete plan; a boolean claim
    // that relocation is safe is intentionally not part of the contract.
    [[nodiscard]] OperationResult AnalyzeDisplacement(
        SiteSnapshot& snapshot) noexcept;

    [[nodiscard]] OperationResult ValidatePreparedSite(
        const PreparedSite& site) noexcept;

    // Verifies bytes already present at the concrete cave copy address
    // against a freshly recomputed relocation result.  The Windows cave uses
    // this after writing executable memory; the span form keeps the check
    // unit-testable without dereferencing arbitrary addresses.
    [[nodiscard]] OperationResult ValidateRelocatedCopy(
        const PreparedSite& site,
        std::span<const std::uint8_t> actualBytes) noexcept;

    // Builds a five-byte E9 jump followed by NOPs.  The displaced copy must
    // already have passed the concrete relocation-plan validator.
    [[nodiscard]] OperationResult BuildRelativeJumpPatch(
        PreparedSite& site,
        std::uintptr_t caveAddress) noexcept;

    // Builds a fixed-size copy at its actual cave address.  Only the encoded
    // disp32 field of a validated RIP-relative memory operand may change.
    [[nodiscard]] OperationResult BuildRelocatedCopy(
        PreparedSite& site,
        std::uintptr_t relocatedAddress) noexcept;

    // Fail-closed return-site discriminator used by an entry observer.  The
    // reader is supplied by the platform layer so this check is unit-testable
    // without dereferencing arbitrary process memory.
    [[nodiscard]] bool MatchesExpectedReturnAddress(
        std::uintptr_t stackAddress,
        std::uintptr_t expectedReturnAddress,
        ReadMemory read,
        void* user) noexcept;

    [[nodiscard]] ReturnAddressCheck CheckExpectedReturnAddress(
        std::uintptr_t stackAddress,
        std::uintptr_t expectedReturnAddress,
        ReadMemory read,
        void* user) noexcept;

    struct EntryToken
    {
        void* owner{};
        std::size_t siteIndex{};
        std::uintptr_t threadToken{};
        RejectionReason rejection{ RejectionReason::inactive };
        bool accepted{};
    };

    class HookTransaction final
    {
    public:
        explicit HookTransaction(
            std::uintptr_t ownerThreadToken,
            std::uint32_t activeLimit = kMaximumActiveCallbacks) noexcept;

        HookTransaction(const HookTransaction&) = delete;
        HookTransaction& operator=(const HookTransaction&) = delete;

        [[nodiscard]] OperationResult Install(
            std::span<const PreparedSite> sites,
            const MemoryAccess& memory) noexcept;

        // Disarm first blocks new entries, then waits a bounded number of
        // polls for existing callbacks.  A timeout leaves the transaction in
        // disarming state; a later call may complete restoration.
        [[nodiscard]] OperationResult Disarm(
            const MemoryAccess& memory,
            std::uint32_t quiescencePollLimit = 100000u) noexcept;

        [[nodiscard]] EntryToken TryEnter(
            std::size_t siteIndex,
            std::uintptr_t threadToken) noexcept;

        void Leave(const EntryToken& token) noexcept;

        void RecordRejection(RejectionReason reason) noexcept;

        [[nodiscard]] std::uint32_t RejectionCount(
            RejectionReason reason) const noexcept;

        [[nodiscard]] TransactionState State() const noexcept
        {
            return state_.load(std::memory_order_acquire);
        }

        [[nodiscard]] std::size_t SiteCount() const noexcept
        {
            return siteCount_;
        }

        [[nodiscard]] std::uint32_t ActiveCallbacks() const noexcept
        {
            return activeCallbacks_.load(std::memory_order_acquire);
        }

        [[nodiscard]] std::uintptr_t ResumeAddress(
            std::size_t siteIndex) const noexcept;

        [[nodiscard]] std::uintptr_t ExpectedReturnAddress(
            std::size_t siteIndex) const noexcept;

    private:
        struct SiteState
        {
            PreparedSite prepared{};
            bool patchMayBeWritten{};
            bool installed{};
        };

        [[nodiscard]] OperationResult ValidatePlan(
            std::span<const PreparedSite> sites) const noexcept;

        [[nodiscard]] bool ReadEquals(
            const MemoryAccess& memory,
            std::uintptr_t address,
            std::span<const std::uint8_t> expected) const noexcept;

        [[nodiscard]] bool RestoreOne(
            const MemoryAccess& memory,
            std::size_t siteIndex) noexcept;

        void ResetAfterRollback() noexcept;

        std::array<SiteState, kMaximumSites> sites_{};
        std::size_t siteCount_{};
        std::uint32_t activeLimit_{};
        std::uintptr_t ownerThreadToken_{};
        std::atomic<TransactionState> state_{ TransactionState::idle };
        std::atomic<std::uint32_t> activeCallbacks_{ 0u };
        std::atomic<std::uintptr_t> activeThreadToken_{ 0u };
        std::array<std::atomic<std::uint32_t>, kRejectionReasonCount>
            rejectionCounters_{};
    };

#if defined(_WIN32)
    using ContextCallback = void (*)(
        std::size_t,
        CONTEXT&,
        void*) noexcept;

    inline constexpr std::size_t kMaximumQuiescedThreads = 128u;

    // Caller-owned, fixed-capacity state used by the default Windows memory
    // backend.  It is intentionally explicit so a second observer cannot
    // silently share mutable quiescence state with the first one.
    struct WindowsQuiescenceState
    {
        std::array<HANDLE, kMaximumQuiescedThreads> suspendedHandles{};
        std::array<DWORD, kMaximumQuiescedThreads> suspendedThreadIds{};
        std::size_t suspendedCount{};
    };

    // Windows-specific cave construction and context dispatch.  The core
    // transaction remains testable without Windows or CommonLib.  Caves are
    // allocated from SKSE's process-lifetime trampoline and are intentionally
    // never freed while the process is alive.
    class WindowsContextObserver final
    {
    public:
        WindowsContextObserver(
            std::uintptr_t ownerThreadToken,
            ContextCallback callback,
            void* user = nullptr) noexcept;

        // Generated caves retain this object's address for process lifetime;
        // destruction while installed/faulted would make a later trampoline
        // callback use-after-free.  The destructor therefore terminates
        // rather than silently destroying a live observer; callers must keep
        // a failed-disarm object engaged and only destroy it after disarm.
        ~WindowsContextObserver() noexcept;

        WindowsContextObserver(const WindowsContextObserver&) = delete;
        WindowsContextObserver& operator=(const WindowsContextObserver&) = delete;

        [[nodiscard]] OperationResult Install(
            std::span<const SiteSnapshot> snapshots,
            const MemoryAccess& memory) noexcept;

        [[nodiscard]] OperationResult Disarm(
            const MemoryAccess& memory,
            std::uint32_t quiescencePollLimit = 100000u) noexcept;

        [[nodiscard]] TransactionState State() const noexcept;

        [[nodiscard]] std::uintptr_t ResumeAddress(
            std::size_t siteIndex) const noexcept;

        [[nodiscard]] std::uintptr_t ExpectedReturnAddress(
            std::size_t siteIndex) const noexcept;

        [[nodiscard]] std::uint32_t RejectionCount(
            RejectionReason reason) const noexcept;

        [[nodiscard]] static MemoryAccess DefaultMemoryAccess(
            WindowsQuiescenceState& quiescence) noexcept;

        // Called only by generated trampolines.  It performs fixed-capacity
        // entry accounting before invoking the caller's callback.
        void Dispatch(
            std::size_t siteIndex,
            CONTEXT& context) noexcept;

    private:
        HookTransaction transaction_;
        ContextCallback callback_{};
        void* user_{};
    };
#endif
}
