#pragma once

#include "OwnerThreadVehObserver.h"

#if defined(_WIN32)
#    include <Windows.h>

#    include <atomic>
#    include <array>

namespace grass_oracle::owner_thread_veh
{
    class WindowsOwnerThreadObserver final
    {
    public:
        explicit WindowsOwnerThreadObserver(
            SampleCallback callback = nullptr,
            void* callbackUser = nullptr) noexcept;
        ~WindowsOwnerThreadObserver() noexcept;

        WindowsOwnerThreadObserver(const WindowsOwnerThreadObserver&) = delete;
        WindowsOwnerThreadObserver& operator=(
            const WindowsOwnerThreadObserver&) = delete;

        [[nodiscard]] OperationResult Arm(
            std::span<const Site> sites,
            std::uint32_t timeoutMilliseconds = 1000u) noexcept;

        [[nodiscard]] OperationResult Disarm(
            std::uint32_t timeoutMilliseconds = 1000u) noexcept;

        std::size_t ProcessPending() noexcept
        {
            return core_.ProcessPending();
        }

        [[nodiscard]] ObserverState State() const noexcept
        {
            return core_.State();
        }

        [[nodiscard]] FailureReason LastFailure() const noexcept
        {
            return core_.LastFailure();
        }

        [[nodiscard]] const ObserverCore& Core() const noexcept
        {
            return core_;
        }

        [[nodiscard]] std::uint32_t OwnerThreadId() const noexcept
        {
            return ownerThreadId_;
        }

        [[nodiscard]] std::uint32_t ControllerThreadId() const noexcept
        {
            return controllerThreadId_.load(std::memory_order_acquire);
        }

        [[nodiscard]] static bool ControllerPerformedContextMutation() noexcept;

    private:
        static DWORD WINAPI ControllerEntry(void* user) noexcept;
        static LONG CALLBACK VehEntry(PEXCEPTION_POINTERS exception) noexcept;

        void ControllerLoop() noexcept;
        [[nodiscard]] OperationResult ControllerArm(
            std::uint32_t timeoutMilliseconds) noexcept;
        [[nodiscard]] OperationResult ControllerDisarm(
            std::uint32_t timeoutMilliseconds) noexcept;
        [[nodiscard]] ControllerBackend Backend() noexcept;

        static bool WaitForHandshake(
            ControllerWaitPoint point,
            std::uint32_t timeoutMilliseconds,
            void* user) noexcept;
        static bool RegisterHandler(void* user) noexcept;
        static bool RemoveHandler(void* user) noexcept;
        static SuspendResult SuspendOwner(void* user) noexcept;
        static bool ResumeOwner(void* user) noexcept;
        static bool ReadDebugContext(
            DebugContext& context,
            void* user) noexcept;
        static bool WriteDebugContext(
            const DebugContext& context,
            void* user) noexcept;

        ObserverCore core_;
        std::array<std::atomic<std::uintptr_t>, kSiteCount> requestedSites_{};
        std::atomic<std::uint32_t> requestedTimeout_{ 1000u };
        std::uint32_t ownerThreadId_{};
        std::atomic<std::uint32_t> controllerThreadId_{};
        HANDLE controllerThread_{};
        HANDLE armRequest_{};
        HANDLE armComplete_{};
        HANDLE disarmRequest_{};
        HANDLE disarmComplete_{};
        HANDLE stopRequest_{};
        HANDLE controllerReady_{};
        HANDLE ownerHandle_{};
        PVOID vehHandle_{};
        std::atomic<bool> armAccepted_{ false };
        std::atomic<FailureReason> armFailure_{ FailureReason::none };
        std::atomic<bool> disarmAccepted_{ false };
        std::atomic<FailureReason> disarmFailure_{ FailureReason::none };
        std::atomic<bool> ownerParked_{ false };
        bool preSuspended_{};

        inline static std::atomic<WindowsOwnerThreadObserver*> activeObserver_{};
        inline static std::atomic<bool> contextMutationByController_{ false };
        inline static std::atomic<std::uint32_t> vehEntries_{ 0u };
    };
}
#endif
