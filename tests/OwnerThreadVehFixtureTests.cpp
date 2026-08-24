#include "OwnerThreadVehObserverWindows.h"

#if defined(_WIN32)

#    include <Windows.h>

#    include <array>
#    include <atomic>
#    include <cstdint>
#    include <cstdio>
#    include <cstring>
#    include <iostream>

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

    void Mark(const char* label)
    {
        std::fprintf(stderr, "fixture:%s\n", label);
        std::fflush(stderr);
        char path[1024]{};
        const auto pathLength = ::GetEnvironmentVariableA(
            "OGC_FIXTURE_DIAGNOSTIC",
            path,
            static_cast<DWORD>(sizeof(path)));
        if (pathLength == 0u || pathLength >= sizeof(path)) {
            return;
        }
        const auto handle = ::CreateFileA(
            path,
            FILE_APPEND_DATA,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);
        if (handle == INVALID_HANDLE_VALUE) {
            return;
        }
        DWORD written = 0u;
        const auto length = static_cast<DWORD>(std::strlen(label));
        ::WriteFile(handle, label, length, &written, nullptr);
        const char newline = '\n';
        ::WriteFile(handle, &newline, 1u, &written, nullptr);
        ::CloseHandle(handle);
    }

    void MarkResult(
        const char* label,
        const OperationResult& result,
        const WindowsOwnerThreadObserver& observer)
    {
        char diagnostic[256]{};
        const auto diagnosticLength = std::snprintf(
            diagnostic,
            sizeof(diagnostic),
            "%s accepted=%d reason=%u state=%u last=%u registered=%d",
            label,
            result.accepted ? 1 : 0,
            static_cast<unsigned>(result.reason),
            static_cast<unsigned>(observer.State()),
            static_cast<unsigned>(observer.LastFailure()),
            observer.Core().HandlerRegistered() ? 1 : 0);
        std::fprintf(
            stderr,
            "fixture:%.*s\n",
            static_cast<int>(diagnosticLength),
            diagnostic);
        std::fflush(stderr);
        Mark(diagnostic);
    }

    extern "C" void fixture_helper();
    extern "C" void fixture_post();
    extern "C" void fixture_wrapper();
    extern "C" void fixture_after_helper();

    struct FallbackCapture final
    {
        std::atomic<std::uint32_t> count{ 0u };
        std::uintptr_t exceptionAddress{};
        std::uintptr_t instructionPointer{};
        std::uintptr_t stackPointer{};
        DWORD64 dr0{};
        DWORD64 dr1{};
        DWORD64 dr2{};
        DWORD64 dr3{};
        DWORD64 dr6{};
        DWORD64 dr7{};
    } fallbackCapture;

    std::atomic<bool> fallbackExpected{ false };

    LONG CALLBACK FallbackExceptionHandler(
        PEXCEPTION_POINTERS exception) noexcept
    {
        if (!fallbackExpected.load(std::memory_order_acquire) ||
            exception == nullptr || exception->ExceptionRecord == nullptr ||
            exception->ContextRecord == nullptr ||
            exception->ExceptionRecord->ExceptionCode !=
                kExceptionSingleStep) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        const auto instructionPointer = static_cast<std::uintptr_t>(
            exception->ContextRecord->Rip);
        if (instructionPointer !=
                reinterpret_cast<std::uintptr_t>(&fixture_helper) &&
            instructionPointer !=
                reinterpret_cast<std::uintptr_t>(&fixture_post)) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        fallbackCapture.exceptionAddress = reinterpret_cast<std::uintptr_t>(
            exception->ExceptionRecord->ExceptionAddress);
        fallbackCapture.instructionPointer = instructionPointer;
        fallbackCapture.stackPointer = static_cast<std::uintptr_t>(
            exception->ContextRecord->Rsp);
        fallbackCapture.dr0 = exception->ContextRecord->Dr0;
        fallbackCapture.dr1 = exception->ContextRecord->Dr1;
        fallbackCapture.dr2 = exception->ContextRecord->Dr2;
        fallbackCapture.dr3 = exception->ContextRecord->Dr3;
        fallbackCapture.dr6 = exception->ContextRecord->Dr6;
        fallbackCapture.dr7 = exception->ContextRecord->Dr7;
        fallbackCapture.count.fetch_add(1u, std::memory_order_release);
        // This diagnostic fallback is deliberately fixture-only.  The real
        // observer remains strict and returns SEARCH for any unadmitted trap.
        exception->ContextRecord->EFlags |= static_cast<DWORD>(kResumeFlag);
        return EXCEPTION_CONTINUE_EXECUTION;
    }

    struct CallbackState final
    {
        std::uint32_t count{};
        std::array<SamplePair, kMaximumSamples> samples{};
    };

    std::atomic<bool> unrelatedExceptionExpected{ false };
    std::atomic<std::uint32_t> unrelatedExceptionCount{ 0u };

    LONG CALLBACK UnrelatedExceptionHandler(
        PEXCEPTION_POINTERS exception) noexcept
    {
        if (!unrelatedExceptionExpected.load(std::memory_order_acquire) ||
            exception == nullptr || exception->ExceptionRecord == nullptr ||
            exception->ExceptionRecord->ExceptionCode !=
                kExceptionSingleStep) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        unrelatedExceptionCount.fetch_add(1u, std::memory_order_release);
        return EXCEPTION_CONTINUE_EXECUTION;
    }

    void OnSample(const SamplePair& sample, void* user) noexcept
    {
        auto& state = *static_cast<CallbackState*>(user);
        if (state.count < kMaximumSamples) {
            state.samples[state.count] = sample;
        }
        ++state.count;
    }

    DWORD WINAPI UnarmedWorker(void*) noexcept
    {
        fixture_wrapper();
        return 0u;
    }

    bool UnrelatedExceptionPasses() noexcept
    {
        unrelatedExceptionCount.store(0u, std::memory_order_release);
        unrelatedExceptionExpected.store(true, std::memory_order_release);
        const auto handler = ::AddVectoredExceptionHandler(
            0u,
            &UnrelatedExceptionHandler);
        if (handler == nullptr) {
            unrelatedExceptionExpected.store(false, std::memory_order_release);
            return false;
        }
        ::RaiseException(kExceptionSingleStep, 0u, 0u, nullptr);
        unrelatedExceptionExpected.store(false, std::memory_order_release);
        const auto removed = ::RemoveVectoredExceptionHandler(handler);
        return removed != FALSE &&
            unrelatedExceptionCount.load(std::memory_order_acquire) == 1u;
    }

    void CheckPair(const SamplePair& pair)
    {
        CHECK(pair.complete);
        CHECK(pair.site[0].instructionPointer ==
            reinterpret_cast<std::uintptr_t>(&fixture_helper));
        CHECK(pair.site[1].instructionPointer ==
            reinterpret_cast<std::uintptr_t>(&fixture_post));
        CHECK(pair.site[0].siteIndex == 0u);
        CHECK(pair.site[1].siteIndex == 1u);
        CHECK(pair.site[1].stackPointer + 0x28u ==
            pair.site[0].stackPointer);
        CHECK(pair.site[0].rawContextSize != 0u);
        CHECK(pair.site[1].rawContextSize != 0u);
        CHECK(pair.site[0].rfInjected || pair.site[0].rfWasSet);
        CHECK(pair.site[1].rfInjected || pair.site[1].rfWasSet);
    }
}

int main()
{
    Mark("start");
    CallbackState callbacks{};
    WindowsOwnerThreadObserver observer(&OnSample, &callbacks);
    const std::array<Site, kSiteCount> sites{
        Site{ reinterpret_cast<std::uintptr_t>(&fixture_helper) },
        Site{ reinterpret_cast<std::uintptr_t>(&fixture_post) } };

    CHECK(observer.OwnerThreadId() == ::GetCurrentThreadId());
    CHECK(observer.ControllerThreadId() != 0u);
    CHECK(observer.ControllerThreadId() != observer.OwnerThreadId());
    Mark("constructed");
    // Zero-timeout requests are rejected before SignalObjectAndWait publishes
    // an auto-reset request.  Once a nonzero request is published, the
    // implementation fail-stops on timeout rather than canceling/reusing a
    // Boolean request generation.
    WindowsOwnerThreadObserver noTimeoutObserver;
    const auto zeroArm = noTimeoutObserver.Arm(sites, 0u);
    CHECK(!zeroArm.accepted);
    CHECK(zeroArm.reason == FailureReason::controller_timeout);
    CHECK(noTimeoutObserver.State() == ObserverState::idle);
    const auto zeroDisarm = noTimeoutObserver.Disarm(0u);
    CHECK(!zeroDisarm.accepted);
    CHECK(zeroDisarm.reason == FailureReason::controller_timeout);
    CHECK(noTimeoutObserver.State() == ObserverState::idle);
    const auto armResult = observer.Arm(sites, 5000u);
    MarkResult("arm", armResult, observer);
    CHECK(armResult.accepted);
    CHECK(observer.State() == ObserverState::armed);
    CHECK(WindowsOwnerThreadObserver::ControllerPerformedContextMutation());

    WindowsOwnerThreadObserver secondObserver;
    const auto secondArm = secondObserver.Arm(sites, 5000u);
    MarkResult("second-arm", secondArm, secondObserver);
    CHECK(!secondArm.accepted);
    CHECK(secondArm.reason == FailureReason::handler_registration_failed);
    CHECK(secondObserver.State() == ObserverState::idle);
    CHECK(observer.State() == ObserverState::armed);

    fallbackCapture.count.store(0u, std::memory_order_release);
    fallbackExpected.store(false, std::memory_order_release);
    const auto fallbackHandler = ::AddVectoredExceptionHandler(
        0u,
        &FallbackExceptionHandler);
    CHECK(fallbackHandler != nullptr);
    fallbackExpected.store(fallbackHandler != nullptr, std::memory_order_release);
    for (std::size_t index = 0u; index < kMaximumSamples; ++index) {
        Mark("call-begin");
        fixture_wrapper();
        Mark("call-return");
        CHECK(observer.ProcessPending() == 1u);
        Mark("call-processed");
    }
    fallbackExpected.store(false, std::memory_order_release);
    if (fallbackHandler != nullptr) {
        CHECK(::RemoveVectoredExceptionHandler(fallbackHandler) != FALSE);
    }
    char fallbackDiagnostic[256]{};
    (void)std::snprintf(
        fallbackDiagnostic,
        sizeof(fallbackDiagnostic),
        "fallback count=%u exception=%p rip=%p rsp=%p dr0=%llx dr1=%llx dr2=%llx dr3=%llx dr6=%llx dr7=%llx",
        fallbackCapture.count.load(std::memory_order_acquire),
        reinterpret_cast<void*>(fallbackCapture.exceptionAddress),
        reinterpret_cast<void*>(fallbackCapture.instructionPointer),
        reinterpret_cast<void*>(fallbackCapture.stackPointer),
        static_cast<unsigned long long>(fallbackCapture.dr0),
        static_cast<unsigned long long>(fallbackCapture.dr1),
        static_cast<unsigned long long>(fallbackCapture.dr2),
        static_cast<unsigned long long>(fallbackCapture.dr3),
        static_cast<unsigned long long>(fallbackCapture.dr6),
        static_cast<unsigned long long>(fallbackCapture.dr7));
    Mark(fallbackDiagnostic);
    CHECK(fallbackCapture.count.load(std::memory_order_acquire) == 0u);
    Mark("samples");
    CHECK(callbacks.count == kMaximumSamples);
    for (std::size_t index = 0u; index < kMaximumSamples; ++index) {
        CheckPair(callbacks.samples[index]);
    }

    HANDLE worker = ::CreateThread(
        nullptr, 0u, &UnarmedWorker, nullptr, 0u, nullptr);
    CHECK(worker != nullptr);
    if (worker != nullptr) {
        CHECK(::WaitForSingleObject(worker, 5000u) == WAIT_OBJECT_0);
        ::CloseHandle(worker);
    }
    CHECK(callbacks.count == kMaximumSamples);

    CHECK(UnrelatedExceptionPasses());
    Mark("unrelated");
    CHECK(callbacks.count == kMaximumSamples);

    const auto disarmResult = observer.Disarm(5000u);
    MarkResult("disarm", disarmResult, observer);
    CHECK(disarmResult.accepted);
    CHECK(observer.State() == ObserverState::disarmed);
    fixture_wrapper();
    CHECK(observer.ProcessPending() == 0u);
    CHECK(callbacks.count == kMaximumSamples);
    CHECK(observer.Disarm(5000u).accepted);
    Mark("second-disarm");

    if (failures != 0) {
        std::cerr << failures << " fixture test failures\n";
        return 1;
    }
    Mark("complete");
    std::cout << "owner-thread VEH Windows fixture passed\n";
    return 0;
}

#else

int main()
{
    return 0;
}

#endif
