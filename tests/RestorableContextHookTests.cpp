#include "RestorableContextHook.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <span>
#include <thread>

using grass_oracle::restorable_context_hook::BuildRelativeJumpPatch;
using grass_oracle::restorable_context_hook::FailureReason;
using grass_oracle::restorable_context_hook::HashBytes;
using grass_oracle::restorable_context_hook::HookTransaction;
using grass_oracle::restorable_context_hook::MatchesExpectedReturnAddress;
using grass_oracle::restorable_context_hook::MemoryAccess;
using grass_oracle::restorable_context_hook::OperationResult;
using grass_oracle::restorable_context_hook::PreparedSite;
using grass_oracle::restorable_context_hook::RejectionReason;
using grass_oracle::restorable_context_hook::SiteSnapshot;
using grass_oracle::restorable_context_hook::TransactionState;
using grass_oracle::restorable_context_hook::ValidatePreparedSite;
using grass_oracle::restorable_context_hook::ValidateSnapshot;
using grass_oracle::restorable_context_hook::Win64ContextFrameLayout;
using grass_oracle::restorable_context_hook::kMaximumPatchBytes;
using grass_oracle::restorable_context_hook::kMaximumSites;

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

    struct FakeMemory
    {
        static constexpr std::uintptr_t kSite0 = 0x1100u;
        static constexpr std::uintptr_t kSite1 = 0x1200u;
        static constexpr std::size_t kSize = 8u;

        std::array<std::uint8_t, kSize> site0{};
        std::array<std::uint8_t, kSize> site1{};
        bool failSite1Write{};
        bool mutateSite1AtBegin{};
        bool gateHeld{};
        std::size_t beginCount{};
        std::size_t endCount{};
        std::size_t writeCount{};

        static FakeMemory* From(void* user)
        {
            return static_cast<FakeMemory*>(user);
        }

        static std::array<std::uint8_t, kSize>* Find(
            FakeMemory& memory,
            std::uintptr_t address)
        {
            if (address == kSite0) {
                return &memory.site0;
            }
            if (address == kSite1) {
                return &memory.site1;
            }
            return nullptr;
        }

        static bool Read(
            std::uintptr_t address,
            std::uint8_t* output,
            std::size_t size,
            void* user) noexcept
        {
            auto& memory = *From(user);
            auto* source = Find(memory, address);
            if (source == nullptr || output == nullptr || size > kSize) {
                return false;
            }
            std::memcpy(output, source->data(), size);
            return true;
        }

        static bool Write(
            std::uintptr_t address,
            const std::uint8_t* input,
            std::size_t size,
            void* user) noexcept
        {
            auto& memory = *From(user);
            ++memory.writeCount;
            auto* destination = Find(memory, address);
            if (!memory.gateHeld || destination == nullptr || input == nullptr ||
                size > kSize) {
                return false;
            }
            if (address == kSite1 && memory.failSite1Write) {
                return false;
            }
            std::memcpy(destination->data(), input, size);
            return true;
        }

        static bool Flush(
            std::uintptr_t,
            std::size_t,
            void*) noexcept
        {
            return true;
        }

        static bool Begin(
            const grass_oracle::restorable_context_hook::PatchRange*,
            std::size_t,
            void* user) noexcept
        {
            auto& memory = *From(user);
            ++memory.beginCount;
            memory.gateHeld = true;
            if (memory.mutateSite1AtBegin) {
                memory.site1[0] ^= 0x01u;
                memory.mutateSite1AtBegin = false;
            }
            return true;
        }

        static void End(void* user) noexcept
        {
            auto& memory = *From(user);
            ++memory.endCount;
            memory.gateHeld = false;
        }

        [[nodiscard]] MemoryAccess Access() noexcept
        {
            return MemoryAccess{
                &Read,
                &Write,
                &Flush,
                &Begin,
                &End,
                this };
        }
    };

    SiteSnapshot Snapshot(std::uintptr_t address)
    {
        SiteSnapshot snapshot{};
        snapshot.patchAddress = address;
        snapshot.moduleBase = 0x1000u;
        snapshot.moduleEnd = 0x2000u;
        snapshot.patchSize = FakeMemory::kSize;
        snapshot.readable = true;
        snapshot.executable = true;
        snapshot.originalBytes.fill(0x90u);
        snapshot.originalHash = HashBytes(std::span<const std::uint8_t>(
            snapshot.originalBytes.data(), snapshot.patchSize));
        return snapshot;
    }

    PreparedSite Prepared(
        std::uintptr_t address,
        std::uintptr_t cave)
    {
        PreparedSite prepared{};
        prepared.snapshot = Snapshot(address);
        const auto result = BuildRelativeJumpPatch(prepared, cave);
        CHECK(result.accepted);
        CHECK(ValidatePreparedSite(prepared).accepted);
        return prepared;
    }

    struct ReturnMemory
    {
        std::uintptr_t expected{};
        bool readable{ true };

        static bool Read(
            std::uintptr_t,
            std::uint8_t* output,
            std::size_t size,
            void* user) noexcept
        {
            auto& memory = *static_cast<ReturnMemory*>(user);
            if (!memory.readable || output == nullptr ||
                size != sizeof(memory.expected)) {
                return false;
            }
            std::memcpy(output, &memory.expected, sizeof(memory.expected));
            return true;
        }
    };

    void ReturnSiteDiscriminatorIsFailClosed()
    {
        ReturnMemory memory{ 0xBEEFu, true };
        CHECK(MatchesExpectedReturnAddress(
            0x2200u,
            0xBEEFu,
            &ReturnMemory::Read,
            &memory));
        CHECK(!MatchesExpectedReturnAddress(
            0x2200u,
            0xA89B70u,
            &ReturnMemory::Read,
            &memory));
        const auto mismatch =
            grass_oracle::restorable_context_hook::CheckExpectedReturnAddress(
                0x2200u,
                0xA89B70u,
                &ReturnMemory::Read,
                &memory);
        CHECK(!mismatch.accepted);
        CHECK(mismatch.failure ==
            grass_oracle::restorable_context_hook::ReturnAddressFailure::mismatch);
        memory.readable = false;
        CHECK(!MatchesExpectedReturnAddress(
            0x2200u,
            0xBEEFu,
            &ReturnMemory::Read,
            &memory));
        const auto unreadable =
            grass_oracle::restorable_context_hook::CheckExpectedReturnAddress(
                0x2200u,
                0xBEEFu,
                &ReturnMemory::Read,
                &memory);
        CHECK(!unreadable.accepted);
        CHECK(unreadable.failure ==
            grass_oracle::restorable_context_hook::ReturnAddressFailure::unreadable);
        CHECK(MatchesExpectedReturnAddress(
            0u,
            0u,
            &ReturnMemory::Read,
            &memory));
    }

    void Win64ContextFrameContract()
    {
        static_assert(Win64ContextFrameLayout::kShadowSpaceBytes == 0x20u);
        static_assert(Win64ContextFrameLayout::kStackAlignmentBytes == 0x10u);
        static_assert(
            Win64ContextFrameLayout::kContextOffsetFromFrameBottom == 0x20u);
        static_assert(Win64ContextFrameLayout::kSavedStateSlots == 5u);
        static_assert(Win64ContextFrameLayout::kAlignmentMarkerSlots == 1u);
        static_assert(Win64ContextFrameLayout::kMaximumSavedStateSlots == 6u);
        static_assert(Win64ContextFrameLayout::kSavedStateBytes == 0x28u);
        static_assert(Win64ContextFrameLayout::kMaximumSavedStateBytes == 0x30u);

        constexpr std::size_t contextSize = 0x4D0u;
        static_assert(Win64ContextFrameLayout::IsAlignedContextSize(contextSize));
        static_assert(
            Win64ContextFrameLayout::FrameBytes(contextSize) == 0x4F0u);
        CHECK(Win64ContextFrameLayout::IsAlignedContextSize(contextSize));
        CHECK(!Win64ContextFrameLayout::IsAlignedContextSize(0u));
        CHECK(!Win64ContextFrameLayout::IsAlignedContextSize(contextSize + 1u));

        constexpr std::uintptr_t frameBottom = 0x100000u;
        constexpr auto contextAddress = frameBottom +
            Win64ContextFrameLayout::kContextOffsetFromFrameBottom;
        constexpr auto savedStateAddress = contextAddress + contextSize;
        CHECK(frameBottom % Win64ContextFrameLayout::kStackAlignmentBytes == 0u);
        CHECK(contextAddress % Win64ContextFrameLayout::kStackAlignmentBytes == 0u);
        CHECK(savedStateAddress ==
            frameBottom + Win64ContextFrameLayout::FrameBytes(contextSize));
        CHECK(
            Win64ContextFrameLayout::kContextOffsetFromFrameBottom >=
            Win64ContextFrameLayout::kShadowSpaceBytes);
    }

    void DecodeRejectsRelocations()
    {
        auto relativeCall = Snapshot(FakeMemory::kSite0);
        relativeCall.patchSize = 5u;
        relativeCall.originalBytes[0] = 0xE8u;
        relativeCall.originalBytes[1] = 0u;
        relativeCall.originalBytes[2] = 0u;
        relativeCall.originalBytes[3] = 0u;
        relativeCall.originalBytes[4] = 0u;
        relativeCall.originalHash = HashBytes(std::span<const std::uint8_t>(
            relativeCall.originalBytes.data(), relativeCall.patchSize));
        CHECK(ValidateSnapshot(relativeCall).reason ==
            FailureReason::displaced_instruction_unsafe);

        auto ripRelative = Snapshot(FakeMemory::kSite0);
        ripRelative.patchSize = 7u;
        ripRelative.originalBytes[0] = 0x48u;
        ripRelative.originalBytes[1] = 0x8Bu;
        ripRelative.originalBytes[2] = 0x05u;
        ripRelative.originalHash = HashBytes(std::span<const std::uint8_t>(
            ripRelative.originalBytes.data(), ripRelative.patchSize));
        CHECK(ValidateSnapshot(ripRelative).reason ==
            FailureReason::displaced_instruction_unsafe);
    }

    void BoundsAndCapacity()
    {
        auto invalid = Snapshot(FakeMemory::kSite0);
        invalid.patchSize = 4u;
        CHECK(ValidateSnapshot(invalid).reason ==
            FailureReason::invalid_patch_size);

        invalid = Snapshot(FakeMemory::kSite0);
        invalid.moduleEnd = invalid.patchAddress + 7u;
        CHECK(ValidateSnapshot(invalid).reason ==
            FailureReason::outside_module);

        invalid = Snapshot(std::numeric_limits<std::uintptr_t>::max() - 2u);
        invalid.moduleBase = 1u;
        invalid.moduleEnd = std::numeric_limits<std::uintptr_t>::max();
        CHECK(ValidateSnapshot(invalid).reason ==
            FailureReason::outside_module);

        auto prepared = Prepared(FakeMemory::kSite0, 0x1800u);
        auto tooFar = prepared;
        CHECK(BuildRelativeJumpPatch(
            tooFar,
            prepared.snapshot.patchAddress +
                static_cast<std::uintptr_t>(
                    std::numeric_limits<std::int32_t>::max()) +
                0x1000u).reason == FailureReason::cave_out_of_range);

        std::array<PreparedSite, kMaximumSites + 1u> three{
            prepared,
            Prepared(FakeMemory::kSite1, 0x1900u),
            prepared };
        FakeMemory memory{};
        memory.site0.fill(0x90u);
        memory.site1.fill(0x90u);
        HookTransaction transaction(7u);
        CHECK(transaction.Install(three, memory.Access()).reason ==
            FailureReason::too_many_sites);
        CHECK(transaction.State() == TransactionState::idle);
    }

    void PartialInstallRollsBack()
    {
        FakeMemory memory{};
        memory.site0.fill(0x90u);
        memory.site1.fill(0x90u);
        memory.failSite1Write = true;
        const std::array<PreparedSite, 2u> sites{
            Prepared(FakeMemory::kSite0, 0x1800u),
            Prepared(FakeMemory::kSite1, 0x1900u) };
        HookTransaction transaction(7u);
        const auto result = transaction.Install(sites, memory.Access());
        CHECK(!result.accepted);
        CHECK(result.reason == FailureReason::patch_write_failed);
        CHECK(transaction.State() == TransactionState::idle);
        CHECK(memory.site0[0] == 0x90u);
        CHECK(memory.site1[0] == 0x90u);
        CHECK(memory.beginCount == 1u);
        CHECK(memory.endCount == 1u);
    }

    void ChangedBeforeInstallIsRejectedAndRolledBack()
    {
        FakeMemory memory{};
        memory.site0.fill(0x90u);
        memory.site1.fill(0x90u);
        memory.mutateSite1AtBegin = true;
        const std::array<PreparedSite, 2u> sites{
            Prepared(FakeMemory::kSite0, 0x1800u),
            Prepared(FakeMemory::kSite1, 0x1900u) };
        HookTransaction transaction(7u);
        const auto result = transaction.Install(sites, memory.Access());
        CHECK(!result.accepted);
        CHECK(result.reason == FailureReason::changed_before_install);
        CHECK(transaction.State() == TransactionState::idle);
        CHECK(memory.site0[0] == 0x90u);
    }

    void RestoreRefusesMutationAndRejectsDoubleOperations()
    {
        FakeMemory memory{};
        memory.site0.fill(0x90u);
        memory.site1.fill(0x90u);
        const std::array<PreparedSite, 2u> sites{
            Prepared(FakeMemory::kSite0, 0x1800u),
            Prepared(FakeMemory::kSite1, 0x1900u) };
        HookTransaction transaction(7u);
        CHECK(transaction.Install(sites, memory.Access()).accepted);
        CHECK(transaction.Install(sites, memory.Access()).reason ==
            FailureReason::invalid_state);
        memory.site0[0] = 0xCCu;
        const auto refusal = transaction.Disarm(memory.Access());
        CHECK(!refusal.accepted);
        CHECK(refusal.reason == FailureReason::changed_before_restore);
        CHECK(transaction.State() == TransactionState::fault);
        CHECK(memory.site0[0] == 0xCCu);
        CHECK(transaction.Disarm(memory.Access()).reason ==
            FailureReason::invalid_state);
    }

    void ActiveDepthAndQuiescenceAreBounded()
    {
        FakeMemory memory{};
        memory.site0.fill(0x90u);
        const std::array<PreparedSite, 1u> sites{
            Prepared(FakeMemory::kSite0, 0x1800u) };
        HookTransaction transaction(7u, 2u);
        CHECK(transaction.Install(sites, memory.Access()).accepted);
        const auto token = transaction.TryEnter(0u, 7u);
        CHECK(token.accepted);
        CHECK(!transaction.TryEnter(0u, 7u).accepted);
        CHECK(!transaction.TryEnter(0u, 8u).accepted);
        CHECK(!transaction.TryEnter(1u, 7u).accepted);
        CHECK(transaction.RejectionCount(RejectionReason::reentrant) == 1u);
        CHECK(transaction.RejectionCount(RejectionReason::thread) == 1u);
        CHECK(transaction.RejectionCount(RejectionReason::invalidSite) == 1u);

        OperationResult timeout{};
        std::thread disarmer([&]() {
            timeout = transaction.Disarm(memory.Access(), 0u);
        });
        disarmer.join();
        CHECK(!timeout.accepted);
        CHECK(timeout.reason == FailureReason::quiescence_timeout);
        CHECK(transaction.State() == TransactionState::disarming);
        transaction.Leave(token);

        FakeMemory overflowMemory{};
        overflowMemory.site0.fill(0x90u);
        overflowMemory.site1.fill(0x90u);
        HookTransaction overflow(7u, 1u);
        CHECK(overflow.Install(sites, overflowMemory.Access()).accepted);
        const auto overflowToken = overflow.TryEnter(0u, 7u);
        CHECK(overflowToken.accepted);
        CHECK(!overflow.TryEnter(0u, 7u).accepted);
        CHECK(overflow.RejectionCount(RejectionReason::overflow) == 1u);
        overflow.Leave(overflowToken);
        CHECK(overflow.Disarm(overflowMemory.Access()).accepted);

        CHECK(transaction.Disarm(memory.Access()).accepted);
        CHECK(transaction.State() == TransactionState::disarmed);
        CHECK(transaction.Disarm(memory.Access()).reason ==
            FailureReason::invalid_state);
        CHECK(!transaction.TryEnter(0u, 7u).accepted);
        CHECK(transaction.RejectionCount(RejectionReason::inactive) == 1u);
    }
}

int main()
{
    ReturnSiteDiscriminatorIsFailClosed();
    Win64ContextFrameContract();
    DecodeRejectsRelocations();
    BoundsAndCapacity();
    PartialInstallRollsBack();
    ChangedBeforeInstallIsRejectedAndRolledBack();
    RestoreRefusesMutationAndRejectsDoubleOperations();
    ActiveDepthAndQuiescenceAreBounded();
    if (failures != 0) {
        std::cerr << failures << " restorable-context-hook checks failed\n";
        return 1;
    }
    std::cout << "Restorable context hook tests passed\n";
    return 0;
}
