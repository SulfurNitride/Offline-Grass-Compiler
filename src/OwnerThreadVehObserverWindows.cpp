#include "OwnerThreadVehObserverWindows.h"

#if defined(_WIN32)

#    include <algorithm>
#    include <array>
#    include <cstring>
#    include <exception>
#    include <limits>

namespace grass_oracle::owner_thread_veh
{
    static_assert(
        sizeof(CONTEXT) <= kMaximumCapturedContextBytes,
        "Windows CONTEXT exceeds the fixed VEH capture storage");
    static_assert(
        sizeof(CONTEXT) <= std::numeric_limits<std::uint16_t>::max(),
        "Windows CONTEXT size does not fit SampleRecord::rawContextSize");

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

        [[nodiscard]] bool IsCurrentOwner(
            std::uint32_t ownerThreadId) noexcept
        {
            return ownerThreadId != 0u &&
                ::GetCurrentThreadId() == ownerThreadId;
        }

        [[nodiscard]] DebugContext ContextToDebug(
            const CONTEXT& context) noexcept
        {
            return DebugContext{
                { static_cast<std::uint64_t>(context.Dr0),
                  static_cast<std::uint64_t>(context.Dr1),
                  static_cast<std::uint64_t>(context.Dr2),
                  static_cast<std::uint64_t>(context.Dr3) },
                static_cast<std::uint64_t>(context.Dr6),
                static_cast<std::uint64_t>(context.Dr7) };
        }

        void DebugToContext(
            const DebugContext& debug,
            CONTEXT& context) noexcept
        {
            context.Dr0 = static_cast<DWORD64>(debug.address[0]);
            context.Dr1 = static_cast<DWORD64>(debug.address[1]);
            context.Dr2 = static_cast<DWORD64>(debug.address[2]);
            context.Dr3 = static_cast<DWORD64>(debug.address[3]);
            context.Dr6 = static_cast<DWORD64>(debug.dr6);
            context.Dr7 = static_cast<DWORD64>(debug.dr7);
        }

        [[nodiscard]] bool ReadContext(
            HANDLE thread,
            DebugContext& output) noexcept
        {
            if (thread == nullptr || thread == INVALID_HANDLE_VALUE) {
                return false;
            }
            CONTEXT context{};
            context.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            if (!::GetThreadContext(thread, &context)) {
                return false;
            }
            output = ContextToDebug(context);
            return true;
        }

        [[nodiscard]] bool WriteContext(
            HANDLE thread,
            const DebugContext& input) noexcept
        {
            if (thread == nullptr || thread == INVALID_HANDLE_VALUE) {
                return false;
            }
            CONTEXT context{};
            context.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            DebugToContext(input, context);
            return ::SetThreadContext(thread, &context) != FALSE;
        }

        [[nodiscard]] bool WaitForEvent(
            HANDLE event,
            std::uint32_t timeoutMilliseconds) noexcept
        {
            if (event == nullptr) {
                return false;
            }
            return ::WaitForSingleObject(
                       event,
                       static_cast<DWORD>(timeoutMilliseconds)) ==
                WAIT_OBJECT_0;
        }
    }

    WindowsOwnerThreadObserver::WindowsOwnerThreadObserver(
        SampleCallback callback,
        void* callbackUser) noexcept :
        core_(callback, callbackUser),
        ownerThreadId_(::GetCurrentThreadId())
    {
        for (auto& address : requestedSites_) {
            address.store(0u, std::memory_order_relaxed);
        }
        armRequest_ = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
        armComplete_ = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        disarmRequest_ = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
        disarmComplete_ = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        stopRequest_ = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        controllerReady_ = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (armRequest_ == nullptr || armComplete_ == nullptr ||
            disarmRequest_ == nullptr || disarmComplete_ == nullptr ||
            stopRequest_ == nullptr || controllerReady_ == nullptr) {
            return;
        }
        controllerThread_ = ::CreateThread(
            nullptr,
            0u,
            &WindowsOwnerThreadObserver::ControllerEntry,
            this,
            0u,
            nullptr);
        if (controllerThread_ == nullptr) {
            return;
        }
        if (!WaitForEvent(controllerReady_, 5000u)) {
            ::SetEvent(stopRequest_);
            if (::WaitForSingleObject(controllerThread_, 5000u) !=
                WAIT_OBJECT_0) {
                std::terminate();
            }
        }
    }

    WindowsOwnerThreadObserver::~WindowsOwnerThreadObserver() noexcept
    {
        const auto state = core_.State();
        if (state == ObserverState::armed ||
            state == ObserverState::arming ||
            state == ObserverState::disarming ||
            state == ObserverState::fault ||
            state == ObserverState::retained_disabled ||
            activeObserver_.load(std::memory_order_acquire) == this ||
            vehHandle_ != nullptr || core_.HandlerRegistered()) {
            // A live VEH may still call into this object.  There is no safe
            // destructor path for that state; retain process-lifetime storage
            // rather than risk a use-after-free callback.
            std::terminate();
        }
        if (controllerThread_ != nullptr) {
            if (stopRequest_ == nullptr ||
                !::SetEvent(stopRequest_) ||
                ::WaitForSingleObject(controllerThread_, 5000u) !=
                    WAIT_OBJECT_0) {
                std::terminate();
            }
        }
        if (controllerThread_ != nullptr) {
            ::CloseHandle(controllerThread_);
        }
        if (armRequest_ != nullptr) {
            ::CloseHandle(armRequest_);
        }
        if (armComplete_ != nullptr) {
            ::CloseHandle(armComplete_);
        }
        if (disarmRequest_ != nullptr) {
            ::CloseHandle(disarmRequest_);
        }
        if (disarmComplete_ != nullptr) {
            ::CloseHandle(disarmComplete_);
        }
        if (stopRequest_ != nullptr) {
            ::CloseHandle(stopRequest_);
        }
        if (controllerReady_ != nullptr) {
            ::CloseHandle(controllerReady_);
        }
    }

    bool WindowsOwnerThreadObserver::ControllerPerformedContextMutation() noexcept
    {
        return contextMutationByController_.load(std::memory_order_acquire);
    }

    OperationResult WindowsOwnerThreadObserver::Arm(
        std::span<const Site> sites,
        std::uint32_t timeoutMilliseconds) noexcept
    {
        if (!IsCurrentOwner(ownerThreadId_)) {
            return Failure(FailureReason::invalid_owner_thread);
        }
        if (controllerThread_ == nullptr || armRequest_ == nullptr ||
            armComplete_ == nullptr || sites.size() != kSiteCount ||
            timeoutMilliseconds == 0u) {
            return Failure(FailureReason::controller_timeout);
        }
        for (std::size_t index = 0u; index < kSiteCount; ++index) {
            requestedSites_[index].store(
                sites[index].address,
                std::memory_order_release);
        }
        requestedTimeout_.store(timeoutMilliseconds, std::memory_order_release);
        armAccepted_.store(false, std::memory_order_release);
        armFailure_.store(FailureReason::controller_timeout, std::memory_order_release);
        ownerParked_.store(false, std::memory_order_release);
        if (!::ResetEvent(armComplete_)) {
            // No request has been published.  A stale completion signal
            // cannot be allowed to satisfy the next SignalObjectAndWait.
            std::terminate();
        }
        // SignalObjectAndWait makes request publication and the owner's wait
        // one kernel transition.  Consuming armRequest_ therefore proves the
        // owner is parked before ControllerArm can suspend it.
        const auto armWait = ::SignalObjectAndWait(
            armRequest_,
            armComplete_,
            static_cast<DWORD>(timeoutMilliseconds),
            FALSE);
        if (armWait != WAIT_OBJECT_0) {
            // SignalObjectAndWait has published the request before waiting.
            // Returning here could permit a retry to reuse the request state
            // while the controller is still suspending/mutating this owner.
            // This is a process-safety failure, not a recoverable timeout.
            std::terminate();
        }
        const auto reason = armFailure_.load(std::memory_order_acquire);
        return armAccepted_.load(std::memory_order_acquire) ?
            Success() : Failure(reason);
    }

    OperationResult WindowsOwnerThreadObserver::Disarm(
        std::uint32_t timeoutMilliseconds) noexcept
    {
        if (!IsCurrentOwner(ownerThreadId_)) {
            return Failure(FailureReason::invalid_owner_thread);
        }
        if (controllerThread_ == nullptr || disarmRequest_ == nullptr ||
            disarmComplete_ == nullptr || timeoutMilliseconds == 0u) {
            return Failure(FailureReason::controller_timeout);
        }
        requestedTimeout_.store(timeoutMilliseconds, std::memory_order_release);
        disarmAccepted_.store(false, std::memory_order_release);
        disarmFailure_.store(FailureReason::controller_timeout, std::memory_order_release);
        ownerParked_.store(false, std::memory_order_release);
        if (!::ResetEvent(disarmComplete_)) {
            // As with Arm, do not publish a request with an unverified
            // completion event that could carry an earlier result.
            std::terminate();
        }
        // As with Arm, the consumed request is the owner-ready proof; there
        // is no separate readiness event and no cancellation path that could
        // become stale across requests.
        const auto disarmWait = ::SignalObjectAndWait(
            disarmRequest_,
            disarmComplete_,
            static_cast<DWORD>(timeoutMilliseconds),
            FALSE);
        if (disarmWait != WAIT_OBJECT_0) {
            // A published disarm request may already have been consumed by
            // the controller.  Never cancel/retry a Boolean request while it
            // may still be acting on the owner; fail-stop instead.
            std::terminate();
        }
        const auto reason = disarmFailure_.load(std::memory_order_acquire);
        return disarmAccepted_.load(std::memory_order_acquire) ?
            Success() : Failure(reason);
    }

    DWORD WINAPI WindowsOwnerThreadObserver::ControllerEntry(void* user) noexcept
    {
        auto& observer = *static_cast<WindowsOwnerThreadObserver*>(user);
        observer.controllerThreadId_.store(
            ::GetCurrentThreadId(),
            std::memory_order_release);
        ::SetEvent(observer.controllerReady_);
        observer.ControllerLoop();
        return 0u;
    }

    void WindowsOwnerThreadObserver::ControllerLoop() noexcept
    {
        const std::array<HANDLE, 3u> events{
            armRequest_, disarmRequest_, stopRequest_ };
        for (;;) {
            const auto result = ::WaitForMultipleObjects(
                static_cast<DWORD>(events.size()),
                events.data(),
                FALSE,
                100u);
            if (result == WAIT_TIMEOUT) {
                continue;
            }
            if (result == WAIT_OBJECT_0 + 2u) {
                return;
            }
            if (result == WAIT_OBJECT_0) {
                const auto timeout = requestedTimeout_.load(
                    std::memory_order_acquire);
                ownerParked_.store(true, std::memory_order_release);
                const auto operation = ControllerArm(timeout);
                ownerParked_.store(false, std::memory_order_release);
                armFailure_.store(operation.reason, std::memory_order_release);
                armAccepted_.store(operation.accepted, std::memory_order_release);
                ::SetEvent(armComplete_);
                continue;
            }
            if (result == WAIT_OBJECT_0 + 1u) {
                const auto timeout = requestedTimeout_.load(
                    std::memory_order_acquire);
                ownerParked_.store(true, std::memory_order_release);
                const auto operation = ControllerDisarm(timeout);
                ownerParked_.store(false, std::memory_order_release);
                disarmFailure_.store(operation.reason, std::memory_order_release);
                disarmAccepted_.store(operation.accepted, std::memory_order_release);
                ::SetEvent(disarmComplete_);
                continue;
            }
            return;
        }
    }

    OperationResult WindowsOwnerThreadObserver::ControllerArm(
        std::uint32_t timeoutMilliseconds) noexcept
    {
        const auto controllerThreadId = controllerThreadId_.load(
            std::memory_order_acquire);
        if (controllerThreadId == 0u ||
            controllerThreadId == ownerThreadId_ ||
            !ownerParked_.load(std::memory_order_acquire)) {
            return Failure(FailureReason::invalid_owner_thread);
        }
        const std::array<Site, kSiteCount> sites{
            Site{ requestedSites_[0].load(std::memory_order_acquire) },
            Site{ requestedSites_[1].load(std::memory_order_acquire) } };
        ownerHandle_ = ::OpenThread(
            THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                THREAD_SET_CONTEXT | THREAD_QUERY_INFORMATION,
            FALSE,
            ownerThreadId_);
        if (ownerHandle_ == nullptr) {
            return Failure(FailureReason::suspend_failed);
        }
        const auto previousSuspend = ::SuspendThread(ownerHandle_);
        if (previousSuspend == static_cast<DWORD>(-1)) {
            ::CloseHandle(ownerHandle_);
            ownerHandle_ = nullptr;
            return Failure(FailureReason::suspend_failed);
        }
        if (previousSuspend != 0u) {
            if (::ResumeThread(ownerHandle_) != previousSuspend + 1u) {
                std::terminate();
            }
            ::CloseHandle(ownerHandle_);
            ownerHandle_ = nullptr;
            return Failure(FailureReason::suspend_count_nonzero);
        }
        DebugContext original{};
        if (!ReadContext(ownerHandle_, original)) {
            const auto resumed = ::ResumeThread(ownerHandle_);
            if (resumed != 1u) {
                std::terminate();
            }
            ::CloseHandle(ownerHandle_);
            ownerHandle_ = nullptr;
            return Failure(FailureReason::debug_read_failed);
        }
        // This snapshot is deliberately not carried into core::Arm.  The
        // core must own the full register transaction, including its own
        // suspend, so handler-registration failure and every rollback branch
        // can prove whether it owns a suspended handle.
        const auto resumed = ::ResumeThread(ownerHandle_);
        if (resumed != 1u) {
            std::terminate();
        }
        ::CloseHandle(ownerHandle_);
        ownerHandle_ = nullptr;
        const auto prepared = core_.Prepare(ownerThreadId_, sites, original);
        if (!prepared) {
            return prepared;
        }
        // Core::Arm invokes every backend callback only on this controller
        // thread, and SuspendOwner now performs the owned suspend after VEH
        // registration.  The owner is running only while no debug registers
        // are being changed and remains in its Arm event wait.
        return core_.Arm(Backend(), timeoutMilliseconds);
    }

    OperationResult WindowsOwnerThreadObserver::ControllerDisarm(
        std::uint32_t timeoutMilliseconds) noexcept
    {
        const auto controllerThreadId = controllerThreadId_.load(
            std::memory_order_acquire);
        if (controllerThreadId == 0u ||
            controllerThreadId == ownerThreadId_ ||
            !ownerParked_.load(std::memory_order_acquire)) {
            return Failure(FailureReason::invalid_owner_thread);
        }
        return core_.Disarm(Backend(), timeoutMilliseconds);
    }

    ControllerBackend WindowsOwnerThreadObserver::Backend() noexcept
    {
        return ControllerBackend{
            &WaitForHandshake,
            &RegisterHandler,
            &RemoveHandler,
            &SuspendOwner,
            &ResumeOwner,
            &ReadDebugContext,
            &WriteDebugContext,
            this };
    }

    bool WindowsOwnerThreadObserver::WaitForHandshake(
        ControllerWaitPoint point,
        std::uint32_t timeoutMilliseconds,
        void* user) noexcept
    {
        auto& observer = *static_cast<WindowsOwnerThreadObserver*>(user);
        if (observer.controllerThreadId_.load(std::memory_order_acquire) !=
            ::GetCurrentThreadId()) {
            return false;
        }
        if (point != ControllerWaitPoint::handler_drain) {
            return timeoutMilliseconds != 0u &&
                observer.ownerParked_.load(std::memory_order_acquire);
        }
        const auto start = ::GetTickCount64();
        for (;;) {
            if (observer.core_.ActiveHandlers() == 0u) {
                return true;
            }
            if (::GetTickCount64() - start >= timeoutMilliseconds) {
                return false;
            }
            ::Sleep(1u);
        }
    }

    bool WindowsOwnerThreadObserver::RegisterHandler(void* user) noexcept
    {
        auto& observer = *static_cast<WindowsOwnerThreadObserver*>(user);
        if (observer.controllerThreadId_.load(std::memory_order_acquire) !=
                ::GetCurrentThreadId() ||
            observer.vehHandle_ != nullptr) {
            return false;
        }
        WindowsOwnerThreadObserver* expected = nullptr;
        if (!activeObserver_.compare_exchange_strong(
                expected,
                &observer,
                std::memory_order_acq_rel,
                std::memory_order_acquire)) {
            return false;
        }
        const auto handler = ::AddVectoredExceptionHandler(1u, &VehEntry);
        if (handler == nullptr) {
            expected = &observer;
            activeObserver_.compare_exchange_strong(
                expected,
                nullptr,
                std::memory_order_acq_rel,
                std::memory_order_acquire);
            return false;
        }
        observer.vehHandle_ = handler;
        return true;
    }

    bool WindowsOwnerThreadObserver::RemoveHandler(void* user) noexcept
    {
        auto& observer = *static_cast<WindowsOwnerThreadObserver*>(user);
        if (observer.controllerThreadId_.load(std::memory_order_acquire) !=
                ::GetCurrentThreadId() ||
            observer.vehHandle_ == nullptr) {
            return false;
        }
        if (!::RemoveVectoredExceptionHandler(observer.vehHandle_)) {
            return false;
        }
        // Clear dispatch first.  Any VEH entry that was already past its
        // increment is counted below; an entry that has not loaded the pointer
        // yet observes null and cannot dereference this object.
        auto* expected = &observer;
        activeObserver_.compare_exchange_strong(
            expected,
            nullptr,
            std::memory_order_acq_rel,
            std::memory_order_acquire);
        const auto start = ::GetTickCount64();
        while (vehEntries_.load(std::memory_order_acquire) != 0u) {
            if (::GetTickCount64() - start >= 5000u) {
                // The OS handler and dispatch pointer are gone, but an
                // already-entered callback is still using observer storage.
                // Keep the handle sentinel and let core retain-disabled
                // rather than allowing the object to destruct.
                return false;
            }
            ::Sleep(1u);
        }
        observer.vehHandle_ = nullptr;
        return true;
    }

    SuspendResult WindowsOwnerThreadObserver::SuspendOwner(void* user) noexcept
    {
        auto& observer = *static_cast<WindowsOwnerThreadObserver*>(user);
        if (observer.controllerThreadId_.load(std::memory_order_acquire) !=
                ::GetCurrentThreadId() ||
            !observer.ownerParked_.load(std::memory_order_acquire)) {
            return SuspendResult::failed;
        }
        if (observer.preSuspended_) {
            return SuspendResult::suspended;
        }
        observer.ownerHandle_ = ::OpenThread(
            THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                THREAD_SET_CONTEXT | THREAD_QUERY_INFORMATION,
            FALSE,
            observer.ownerThreadId_);
        if (observer.ownerHandle_ == nullptr) {
            return SuspendResult::failed;
        }
        const auto previous = ::SuspendThread(observer.ownerHandle_);
        if (previous == static_cast<DWORD>(-1)) {
            ::CloseHandle(observer.ownerHandle_);
            observer.ownerHandle_ = nullptr;
            return SuspendResult::failed;
        }
        if (previous != 0u) {
            if (::ResumeThread(observer.ownerHandle_) != previous + 1u) {
                std::terminate();
            }
            ::CloseHandle(observer.ownerHandle_);
            observer.ownerHandle_ = nullptr;
            return SuspendResult::previous_count_nonzero;
        }
        observer.preSuspended_ = true;
        return SuspendResult::suspended;
    }

    bool WindowsOwnerThreadObserver::ResumeOwner(void* user) noexcept
    {
        auto& observer = *static_cast<WindowsOwnerThreadObserver*>(user);
        if (observer.controllerThreadId_.load(std::memory_order_acquire) !=
                ::GetCurrentThreadId() ||
            !observer.preSuspended_ || observer.ownerHandle_ == nullptr) {
            return false;
        }
        const auto previous = ::ResumeThread(observer.ownerHandle_);
        if (previous == static_cast<DWORD>(-1) || previous != 1u) {
            return false;
        }
        observer.preSuspended_ = false;
        ::CloseHandle(observer.ownerHandle_);
        observer.ownerHandle_ = nullptr;
        return true;
    }

    bool WindowsOwnerThreadObserver::ReadDebugContext(
        DebugContext& context,
        void* user) noexcept
    {
        const auto& observer = *static_cast<WindowsOwnerThreadObserver*>(user);
        if (observer.controllerThreadId_.load(std::memory_order_acquire) !=
            ::GetCurrentThreadId()) {
            return false;
        }
        return ReadContext(observer.ownerHandle_, context);
    }

    bool WindowsOwnerThreadObserver::WriteDebugContext(
        const DebugContext& context,
        void* user) noexcept
    {
        auto& observer = *static_cast<WindowsOwnerThreadObserver*>(user);
        if (observer.controllerThreadId_.load(std::memory_order_acquire) !=
            ::GetCurrentThreadId()) {
            return false;
        }
        const auto result = WriteContext(observer.ownerHandle_, context);
        if (result) {
            contextMutationByController_.store(true, std::memory_order_release);
        }
        return result;
    }

    LONG CALLBACK WindowsOwnerThreadObserver::VehEntry(
        PEXCEPTION_POINTERS exception) noexcept
    {
        struct EntryGuard final
        {
            EntryGuard() noexcept
            {
                WindowsOwnerThreadObserver::vehEntries_.fetch_add(
                    1u,
                    std::memory_order_acq_rel);
            }

            ~EntryGuard() noexcept
            {
                WindowsOwnerThreadObserver::vehEntries_.fetch_sub(
                    1u,
                    std::memory_order_acq_rel);
            }
        } guard;
        auto* observer = activeObserver_.load(std::memory_order_acquire);
        if (observer == nullptr || exception == nullptr ||
            exception->ExceptionRecord == nullptr ||
            exception->ContextRecord == nullptr ||
            exception->ExceptionRecord->ExceptionCode !=
                kExceptionSingleStep) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        auto* context = exception->ContextRecord;
        ExceptionFrame frame{};
        frame.exceptionCode = exception->ExceptionRecord->ExceptionCode;
        frame.threadId = ::GetCurrentThreadId();
        frame.generation = observer->core_.Generation();
        frame.instructionPointer = static_cast<std::uintptr_t>(context->Rip);
        frame.stackPointer = static_cast<std::uintptr_t>(context->Rsp);
        frame.eflags = static_cast<std::uint64_t>(context->EFlags);
        frame.debug = ContextToDebug(*context);
        frame.rawContext = reinterpret_cast<const std::uint8_t*>(context);
        frame.rawContextSize = sizeof(CONTEXT);
        if (observer->core_.HandleException(frame) !=
            ExceptionDisposition::handled) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        // The core only modifies the owned DR6 bit and RF.  Preserve the
        // remainder of the CONTEXT exactly as delivered by Windows.
        context->Dr6 = static_cast<DWORD64>(frame.debug.dr6);
        context->EFlags = static_cast<DWORD>(frame.eflags);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
}

#endif
