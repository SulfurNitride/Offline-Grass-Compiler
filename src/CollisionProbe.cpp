#include "CollisionProbe.h"
#include "BSModelDBDemand.h"

#include "CollisionProbeContract.h"
#include "RefrTransformControlFlow.h"
#include "RestorableContextHook.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <new>
#include <xmmintrin.h>

// CommonLibSSE-NG commit e5c8fe320ff65df5af5ddb697e77d12f17cc5a8d
// supplies the exact layout that is only forward-declared by the project's
// pinned 3.6.0 dependency. Keep this local until that dependency is upgraded.
namespace RE
{
    struct hkpShapeRayCastInput
    {
        hkVector4 from;                                  // 00
        hkVector4 to;                                    // 10
        CFilter collisionFilterInfo{};                   // 20
        std::uint8_t pad24[4]{};                         // 24
        const hkpRayShapeCollectionFilter*
            rayShapeCollectionFilter{ nullptr };         // 28
    };
    static_assert(sizeof(hkpShapeRayCastInput) == 0x30);
    static_assert(offsetof(hkpShapeRayCastInput, from) == 0x00);
    static_assert(offsetof(hkpShapeRayCastInput, to) == 0x10);
    static_assert(
        offsetof(hkpShapeRayCastInput, collisionFilterInfo) == 0x20);
    static_assert(
        offsetof(hkpShapeRayCastInput, rayShapeCollectionFilter) == 0x28);
}

namespace grass_oracle
{
    namespace
    {
        using collision_probe::ArraySummary;
        using collision_probe::CaptureRecord;
        using collision_probe::CaptureStatus;
        using collision_probe::ChunkSummary;
        using collision_probe::RttiBaseSummary;
        using collision_probe::TransformSummary;
        using collision_probe::VtableTargetSummary;

        constexpr std::size_t kMaximumDetailedElements = 8192u;

        std::atomic<bool> g_probeScheduled{ false };
        std::string g_modelPath;
        RE::NiPointer<RE::NiNode> g_retainedModel;
        bool g_privateMotionWindow{};
        bool g_privateSetRotationExperiment{};
        bool g_privateSetRotationTraceDiscriminator{};
        bool g_privateSetRotationM00Discriminator{};
        bool g_privateSetRotationBranchTriad{};
        std::string g_privateSetRotationBranch;
        std::string g_privateSetRotationBranchRole;
        bool g_privateSetRotationAbiObserver{};

        constexpr std::uint32_t kSetRotationImplementationRva = 0x0BE65D0u;
        constexpr std::uint32_t kSetRotationImplementationEndRva = 0x0BE665Bu;
        constexpr std::uint32_t kSetRotationQuaternionHelperRva = 0x0A89B70u;
        constexpr std::uint32_t kSetRotationQuaternionHelperCallRva = 0x0BE65FEu;
        constexpr std::uint32_t kSetRotationPostCallRva = 0x0BE6603u;
        constexpr std::string_view kSetRotationImplementationDigest =
            "6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54";
        constexpr std::string_view kSetRotationQuaternionHelperDigest =
            "09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885";

        std::string_view AbiObserverFailureReasonName(
            restorable_context_hook::FailureReason reason) noexcept
        {
            using restorable_context_hook::FailureReason;
            switch (reason) {
            case FailureReason::none: return "none";
            case FailureReason::invalid_state: return "invalid-state";
            case FailureReason::no_sites: return "no-sites";
            case FailureReason::too_many_sites: return "too-many-sites";
            case FailureReason::null_backend: return "null-backend";
            case FailureReason::invalid_address: return "invalid-address";
            case FailureReason::invalid_module: return "invalid-module";
            case FailureReason::unwind_metadata_unproven:
                return "unwind-metadata-unproven";
            case FailureReason::outside_module: return "outside-module";
            case FailureReason::invalid_patch_size: return "invalid-patch-size";
            case FailureReason::displaced_instruction_unsafe:
                return "displaced-instruction-unsafe";
            case FailureReason::relocation_plan_missing:
                return "relocation-plan-missing";
            case FailureReason::relocation_plan_mismatch:
                return "relocation-plan-mismatch";
            case FailureReason::relocation_target_outside_module:
                return "relocation-target-outside-module";
            case FailureReason::relocation_displacement_unrepresentable:
                return "relocation-displacement-unrepresentable";
            case FailureReason::relocation_copy_mismatch:
                return "relocation-copy-mismatch";
            case FailureReason::invalid_hash: return "invalid-hash";
            case FailureReason::invalid_patch: return "invalid-patch";
            case FailureReason::cave_not_ready: return "cave-not-ready";
            case FailureReason::cave_out_of_range: return "cave-out-of-range";
            case FailureReason::overlapping_sites: return "overlapping-sites";
            case FailureReason::changed_before_install:
                return "changed-before-install";
            case FailureReason::patch_write_failed:
                return "patch-write-failed";
            case FailureReason::patch_verify_failed:
                return "patch-verify-failed";
            case FailureReason::rollback_failed: return "rollback-failed";
            case FailureReason::callback_active: return "callback-active";
            case FailureReason::callback_thread_mismatch:
                return "callback-thread-mismatch";
            case FailureReason::callback_depth_exceeded:
                return "callback-depth-exceeded";
            case FailureReason::callback_limit: return "callback-limit";
            case FailureReason::changed_before_restore:
                return "changed-before-restore";
            case FailureReason::restore_write_failed:
                return "restore-write-failed";
            case FailureReason::restore_verify_failed:
                return "restore-verify-failed";
            case FailureReason::quiescence_failed:
                return "quiescence-failed";
            case FailureReason::quiescence_timeout:
                return "quiescence-timeout";
            case FailureReason::invalid_site: return "invalid-site";
            }
            return "unknown";
        }

        void ClearAbiObserverEvidence(CaptureRecord& capture)
        {
            capture.nativeRigidMotionSetRotationAbiObserverPresent = false;
            capture.nativeRigidMotionSetRotationAbiObserverObservationKind.clear();
            capture.nativeRigidMotionSetRotationAbiObserverSampleCount = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverEntryAcceptedCount = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverPostAcceptedCount = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverReturnMismatchCount = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverReturnUnreadableCount = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverReentrantRejectCount = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverThreadRejectCount = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverOverflowRejectCount = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverEntrySiteRva = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverPostSiteRva = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverExpectedReturnRva = 0u;
            capture.nativeRigidMotionSetRotationAbiObserverEntryRipRvas.fill(0u);
            capture.nativeRigidMotionSetRotationAbiObserverPostRipRvas.fill(0u);
            capture.nativeRigidMotionSetRotationAbiObserverEntryReturnRvas.fill(0u);
            capture.nativeRigidMotionSetRotationAbiObserverEntryMxcsr.fill(0u);
            capture.nativeRigidMotionSetRotationAbiObserverPostMxcsr.fill(0u);
            capture.nativeRigidMotionSetRotationAbiObserverEntryGprRoles.fill(0u);
            capture.nativeRigidMotionSetRotationAbiObserverPostGprRoles.fill(0u);
            capture.nativeRigidMotionSetRotationAbiObserverEntryXmmBits.fill(0u);
            capture.nativeRigidMotionSetRotationAbiObserverPostXmmBits.fill(0u);
        }

        void ClearSetRotationEvidence(CaptureRecord& capture)
        {
            capture.nativeRigidMotionSetRotationTraceDiscriminatorPresent = false;
            capture.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind.clear();
            capture.nativeRigidMotionSetRotationM00DiscriminatorPresent = false;
            capture.nativeRigidMotionSetRotationM00DiscriminatorObservationKind.clear();
            capture.nativeRigidMotionSetRotationConstantOperandsPresent = false;
            capture.nativeRigidMotionSetRotationConstantOperandsObservationKind.clear();
            capture.nativeRigidMotionSetRotationConstantOperandsSectionKind.clear();
            capture.nativeRigidMotionSetRotationConstantOperandRvas.fill(0u);
            capture.nativeRigidMotionSetRotationConstantOperandDigests = {};
            capture.nativeRigidMotionSetRotationConstantOperandBits.fill(0u);
            capture.nativeRigidMotionSetRotationMxcsrPresent = false;
            capture.nativeRigidMotionSetRotationMxcsrObservationKind.clear();
            capture.nativeRigidMotionSetRotationMxcsrBoundaryPre.fill(0u);
            capture.nativeRigidMotionSetRotationMxcsrBoundaryPost.fill(0u);
            capture.nativeRigidMotionSetRotationMxcsrIdentityResetPre.fill(0u);
            capture.nativeRigidMotionSetRotationMxcsrIdentityResetPost.fill(0u);
            capture.nativeRigidMotionSetRotationMxcsrSamplePre.fill(0u);
            capture.nativeRigidMotionSetRotationMxcsrSamplePost.fill(0u);
        }

#if defined(_WIN32)
        bool IsReadableRange(std::uintptr_t address, std::size_t size);

        constexpr std::size_t kInvalidAbiObserverSample =
            collision_probe::kSetRotationAbiObserverSampleCount;

        struct AbiObserverState
        {
            CaptureRecord* capture{};
            std::uintptr_t motionAddress{};
            std::uintptr_t inputAddress{};
            std::uintptr_t entrySiteRva{};
            std::uintptr_t postSiteRva{};
            std::uintptr_t expectedReturnRva{};
            std::size_t currentSample{kInvalidAbiObserverSample};
            bool entryCaptured{};
            bool postCaptured{};
            CONTEXT entryContext{};
            CONTEXT postContext{};
            std::array<std::uint32_t, 4u> entryMotionMemory{};
            std::array<std::uint32_t, 4u> entryQuaternionMemory{};
            std::array<std::uint32_t, 4u> postMotionMemory{};
            std::array<std::uint32_t, 4u> postQuaternionMemory{};
            // Retain the exact patch ranges independently of the local site
            // snapshots used during installation.  Re-attestation happens
            // after the install block has ended and must not refer to a
            // stack-local array (especially if a failed disarm leaves the
            // transaction alive).
            std::array<restorable_context_hook::PatchRange, 2u>
                patchRanges{};
        };

        // The generated caves retain the observer and callback-user address.
        // Keep both process-lifetime objects alive if restoration ever fails;
        // a failed disarm is non-evidence and must not unwind a live cave into
        // a dangling stack callback.  Successful disarm resets these objects
        // only after every patch has been restored.
        std::optional<AbiObserverState> g_abiObserverState;
        std::optional<restorable_context_hook::WindowsContextObserver>
            g_abiObserver;
        restorable_context_hook::WindowsQuiescenceState g_abiQuiescence{};
        restorable_context_hook::MemoryAccess g_abiMemory{};

        std::array<std::uintptr_t, 16> ContextGprs(const CONTEXT& context)
        {
            return {
                context.Rax,
                context.Rcx,
                context.Rdx,
                context.Rbx,
                context.Rsp,
                context.Rbp,
                context.Rsi,
                context.Rdi,
                context.R8,
                context.R9,
                context.R10,
                context.R11,
                context.R12,
                context.R13,
                context.R14,
                context.R15,
            };
        }

        const M128A* ContextXmm(
            const CONTEXT& context,
            std::size_t index) noexcept
        {
            switch (index) {
            case 0u: return std::addressof(context.Xmm0);
            case 1u: return std::addressof(context.Xmm1);
            case 2u: return std::addressof(context.Xmm2);
            case 3u: return std::addressof(context.Xmm3);
            case 4u: return std::addressof(context.Xmm4);
            case 5u: return std::addressof(context.Xmm5);
            case 6u: return std::addressof(context.Xmm6);
            case 7u: return std::addressof(context.Xmm7);
            case 8u: return std::addressof(context.Xmm8);
            case 9u: return std::addressof(context.Xmm9);
            case 10u: return std::addressof(context.Xmm10);
            case 11u: return std::addressof(context.Xmm11);
            case 12u: return std::addressof(context.Xmm12);
            case 13u: return std::addressof(context.Xmm13);
            case 14u: return std::addressof(context.Xmm14);
            case 15u: return std::addressof(context.Xmm15);
            default: return nullptr;
            }
        }

        std::uint8_t AbiGprRole(
            std::uintptr_t value,
            const AbiObserverState& state)
        {
            std::uint8_t role = collision_probe::kAbiObserverRoleNone;
            if (value == state.motionAddress) {
                role |= collision_probe::kAbiObserverRoleMotionPointer;
            }
            if (value == state.inputAddress) {
                role |= collision_probe::kAbiObserverRoleQuaternionPointer;
            }
            if (value != 0u && IsReadableRange(value, sizeof(RE::hkVector4))) {
                role |= collision_probe::kAbiObserverRoleReadableCandidate;
            }
            return role;
        }

        void CaptureAbiContext(
            std::size_t siteIndex,
            const CONTEXT& context,
            AbiObserverState& state)
        {
            if (state.capture == nullptr ||
                state.currentSample >=
                    collision_probe::kSetRotationAbiObserverSampleCount) {
                return;
            }
            const auto sample = state.currentSample;
            const auto gprs = ContextGprs(context);
            auto& capture = *state.capture;
            const auto capturePrivateCandidates = [&](bool post) {
                const auto copyCandidate = [](std::uintptr_t address,
                                               auto& destination) {
                    if (address == 0u ||
                        !IsReadableRange(address, sizeof(destination))) {
                        destination.fill(0u);
                        return;
                    }
                    std::memcpy(
                        destination.data(),
                        reinterpret_cast<const void*>(address),
                        sizeof(destination));
                };
                auto& motion = post ? state.postMotionMemory :
                    state.entryMotionMemory;
                auto& quaternion = post ? state.postQuaternionMemory :
                    state.entryQuaternionMemory;
                copyCandidate(state.motionAddress, motion);
                copyCandidate(state.inputAddress, quaternion);
            };
            const auto copyXmm = [&](auto& destination) {
                for (std::size_t index = 0u;
                     index < collision_probe::kSetRotationAbiObserverXmmRegisterCount;
                     ++index) {
                    std::memcpy(
                        destination.data() +
                            sample * collision_probe::kSetRotationAbiObserverXmmRegisterCount *
                                collision_probe::kSetRotationAbiObserverXmmLaneCount +
                            index * collision_probe::kSetRotationAbiObserverXmmLaneCount,
                        ContextXmm(context, index),
                        collision_probe::kSetRotationAbiObserverXmmLaneCount *
                            sizeof(std::uint32_t));
                }
            };
            const auto copyGprs = [&](auto& destination) {
                for (std::size_t index = 0u;
                     index < collision_probe::kSetRotationAbiObserverGprRegisterCount;
                     ++index) {
                    destination[sample * collision_probe::kSetRotationAbiObserverGprRegisterCount +
                        index] = AbiGprRole(gprs[index], state);
                }
            };
            if (siteIndex == 0u) {
                if (state.entryCaptured) {
                    return;
                }
                state.entryCaptured = true;
                state.entryContext = context;
                capturePrivateCandidates(false);
                ++capture.nativeRigidMotionSetRotationAbiObserverEntryAcceptedCount;
                capture.nativeRigidMotionSetRotationAbiObserverEntryRipRvas[sample] =
                    state.entrySiteRva;
                capture.nativeRigidMotionSetRotationAbiObserverEntryReturnRvas[sample] =
                    state.expectedReturnRva;
                capture.nativeRigidMotionSetRotationAbiObserverEntryMxcsr[sample] =
                    context.MxCsr;
                copyGprs(capture.nativeRigidMotionSetRotationAbiObserverEntryGprRoles);
                copyXmm(capture.nativeRigidMotionSetRotationAbiObserverEntryXmmBits);
            } else if (siteIndex == 1u) {
                if (!state.entryCaptured || state.postCaptured) {
                    return;
                }
                state.postCaptured = true;
                state.postContext = context;
                capturePrivateCandidates(true);
                ++capture.nativeRigidMotionSetRotationAbiObserverPostAcceptedCount;
                capture.nativeRigidMotionSetRotationAbiObserverPostRipRvas[sample] =
                    state.postSiteRva;
                capture.nativeRigidMotionSetRotationAbiObserverPostMxcsr[sample] =
                    context.MxCsr;
                copyGprs(capture.nativeRigidMotionSetRotationAbiObserverPostGprRoles);
                copyXmm(capture.nativeRigidMotionSetRotationAbiObserverPostXmmBits);
            }
        }

        void AbiObserverCallback(
            std::size_t siteIndex,
            CONTEXT& context,
            void* user) noexcept
        {
            if (user == nullptr) {
                return;
            }
            try {
                CaptureAbiContext(
                    siteIndex,
                    context,
                    *static_cast<AbiObserverState*>(user));
            } catch (...) {
                // The callback is noexcept and must never turn a failed
                // private observation into a process-wide exception.
            }
        }
#endif

        bool IsReadableRange(std::uintptr_t address, std::size_t size)
        {
            if (address == 0u || size == 0u ||
                address > UINTPTR_MAX - size) {
                return false;
            }
            const auto end = address + size;
            auto cursor = address;
            while (cursor < end) {
                MEMORY_BASIC_INFORMATION region{};
                if (VirtualQuery(
                        reinterpret_cast<const void*>(cursor),
                        &region,
                        sizeof(region)) != sizeof(region)) {
                    return false;
                }
                const auto protection = region.Protect & 0xFFu;
                const bool readable =
                    protection == PAGE_READONLY ||
                    protection == PAGE_READWRITE ||
                    protection == PAGE_WRITECOPY ||
                    protection == PAGE_EXECUTE_READ ||
                    protection == PAGE_EXECUTE_READWRITE ||
                    protection == PAGE_EXECUTE_WRITECOPY;
                if (region.State != MEM_COMMIT ||
                    (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 ||
                    !readable) {
                    return false;
                }
                const auto regionBase = reinterpret_cast<std::uintptr_t>(
                    region.BaseAddress);
                if (regionBase > UINTPTR_MAX - region.RegionSize) {
                    return false;
                }
                const auto regionEnd = regionBase + region.RegionSize;
                if (regionEnd <= cursor) {
                    return false;
                }
                cursor = regionEnd;
            }
            return true;
        }

        bool IsReadOnlyImageRange(
            std::uintptr_t address,
            std::size_t size)
        {
            if (address == 0u || size == 0u || address > UINTPTR_MAX - size) {
                return false;
            }
            const auto end = address + size;
            auto cursor = address;
            while (cursor < end) {
                MEMORY_BASIC_INFORMATION region{};
                if (VirtualQuery(
                        reinterpret_cast<const void*>(cursor),
                        &region,
                        sizeof(region)) != sizeof(region)) {
                    return false;
                }
                const auto protection = region.Protect & 0xFFu;
                const bool readable =
                    protection == PAGE_READONLY ||
                    protection == PAGE_EXECUTE_READ;
                if (region.State != MEM_COMMIT || region.Type != MEM_IMAGE ||
                    (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 ||
                    !readable) {
                    return false;
                }
                const auto regionBase = reinterpret_cast<std::uintptr_t>(
                    region.BaseAddress);
                if (regionBase > UINTPTR_MAX - region.RegionSize) {
                    return false;
                }
                const auto regionEnd = regionBase + region.RegionSize;
                if (regionEnd <= cursor) {
                    return false;
                }
                cursor = regionEnd;
            }
            return true;
        }

        bool IsInRange(
            std::uintptr_t address,
            std::uintptr_t begin,
            std::uintptr_t end);

        template <class VariantArray>
        bool VtableMatchesAt(
            const void* object,
            const VariantArray& vtable)
        {
            if (!object || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(object),
                    sizeof(std::uintptr_t))) {
                return false;
            }
            const auto observed = *reinterpret_cast<const std::uintptr_t*>(
                object);
            if (observed == 0u) {
                return false;
            }
            return std::ranges::any_of(vtable, [&](const auto& variant) {
                return variant.address() == observed;
            });
        }

        struct ModuleBounds
        {
            std::uintptr_t base{};
            std::uintptr_t end{};
            std::uintptr_t textBegin{};
            std::uintptr_t textEnd{};
            std::uintptr_t writableTextBegin{};
            std::uintptr_t writableTextEnd{};
            std::uintptr_t rdataBegin{};
            std::uintptr_t rdataEnd{};
        };

        bool CaptureSetRotationConstantOperands(
            const ModuleBounds& module,
            CaptureRecord& capture,
            std::string& error)
        {
            if (module.base == 0u || module.rdataBegin == 0u ||
                module.rdataEnd <= module.rdataBegin) {
                error = "SetRotation constant section is unavailable";
                return false;
            }
            for (std::size_t index = 0u;
                 index < collision_probe::kSetRotationConstantOperandCount;
                 ++index) {
                const auto rva = collision_probe::kSetRotationConstantOperandRvas[index];
                if (module.base > UINTPTR_MAX - rva) {
                    error = "SetRotation constant RVA overflows module address";
                    return false;
                }
                const auto address = module.base + rva;
                if (address > UINTPTR_MAX - 16u ||
                    !IsInRange(address, module.rdataBegin, module.rdataEnd) ||
                    !IsInRange(
                        address + 15u,
                        module.rdataBegin,
                        module.rdataEnd) ||
                    !IsReadOnlyImageRange(address, 16u)) {
                    error = "SetRotation constant is not a read-only image range";
                    return false;
                }
                std::array<std::byte, 16u> before{};
                std::array<std::byte, 16u> after{};
                std::memcpy(before.data(), reinterpret_cast<const void*>(address),
                            before.size());
                if (!IsInRange(address, module.rdataBegin, module.rdataEnd) ||
                    !IsInRange(
                        address + 15u,
                        module.rdataBegin,
                        module.rdataEnd) ||
                    !IsReadOnlyImageRange(address, 16u)) {
                    error = "SetRotation constant range changed between reads";
                    return false;
                }
                std::memcpy(after.data(), reinterpret_cast<const void*>(address),
                            after.size());
                if (before != after) {
                    error = "SetRotation constant changed during two-phase read";
                    return false;
                }
                std::memcpy(
                    capture.nativeRigidMotionSetRotationConstantOperandBits
                        .data() + index * collision_probe::kSetRotationConstantOperandWordCount,
                    before.data(),
                    before.size());
                capture.nativeRigidMotionSetRotationConstantOperandRvas[index] = rva;
                capture.nativeRigidMotionSetRotationConstantOperandDigests[index] =
                    collision_probe::Sha256Hex(std::span<const std::byte>(
                        before.data(), before.size()));
            }
            capture.nativeRigidMotionSetRotationConstantOperandsPresent = true;
            capture.nativeRigidMotionSetRotationConstantOperandsObservationKind =
                "verified-set-rotation-constant-operands";
            capture.nativeRigidMotionSetRotationConstantOperandsSectionKind =
                "rdata-readonly-image";
            return true;
        }

#if defined(_WIN32)
        struct AbiObserverMemoryState
        {
            restorable_context_hook::MemoryAccess backend{};
            ModuleBounds module{};
            CaptureRecord* capture{};
            bool verifyPristineSource{};
            std::array<std::byte, collision_probe::kMaximumCodeRangeBytes>
                finalSourceBytes{};
            std::array<std::byte, collision_probe::kMaximumCodeRangeBytes>
                helperSourceBytes{};
            std::size_t finalSourceSize{};
            std::size_t helperSourceSize{};
        };

        AbiObserverMemoryState g_abiMemoryState{};
#endif

        bool IsInRange(
            std::uintptr_t address,
            std::uintptr_t begin,
            std::uintptr_t end)
        {
            return begin != 0u && end > begin && address >= begin &&
                address < end;
        }

#if defined(_WIN32)
        bool BuildAbiObserverSiteSnapshot(
            const ModuleBounds& module,
            std::uint32_t siteRva,
            std::uint32_t expectedReturnRva,
            std::string_view role,
            restorable_context_hook::SiteSnapshot& snapshot,
            std::string& error)
        {
            const auto setSiteError = [&](std::string_view reason) {
                error = "ABI observer site role=";
                error += role;
                error += " rva=";
                error += std::to_string(siteRva);
                error += " reason=";
                error += reason;
            };
            if (module.base > UINTPTR_MAX - siteRva ||
                siteRva == 0u ||
                !IsInRange(
                    module.base + siteRva,
                    module.textBegin,
                    module.textEnd)) {
                setSiteError("outside-audited-executable-text");
                return false;
            }
            if (expectedReturnRva != 0u &&
                module.base > UINTPTR_MAX - expectedReturnRva) {
                setSiteError("return-rva-overflow");
                return false;
            }
            const auto address = module.base + siteRva;
            auto lastFailure =
                restorable_context_hook::FailureReason::invalid_site;
            for (std::size_t patchSize = 5u;
                 patchSize <= restorable_context_hook::kMaximumPatchBytes;
                 ++patchSize) {
                if (address > UINTPTR_MAX - patchSize ||
                    !IsInRange(
                        address + patchSize - 1u,
                        module.textBegin,
                        module.textEnd) ||
                    !IsReadableRange(address, patchSize)) {
                    lastFailure =
                        restorable_context_hook::FailureReason::outside_module;
                    break;
                }
                restorable_context_hook::SiteSnapshot candidate{};
                candidate.patchAddress = address;
                candidate.moduleBase = module.base;
                candidate.moduleEnd = module.end;
                candidate.patchSize = static_cast<std::uint8_t>(patchSize);
                candidate.expectedReturnAddress = expectedReturnRva == 0u ?
                    0u : module.base + expectedReturnRva;
                candidate.readable = true;
                candidate.executable = true;
                std::memcpy(
                    candidate.originalBytes.data(),
                    reinterpret_cast<const void*>(address),
                    patchSize);
                candidate.originalHash = restorable_context_hook::HashBytes(
                    std::span<const std::uint8_t>(
                        candidate.originalBytes.data(), patchSize));
                const auto analysis =
                    restorable_context_hook::AnalyzeDisplacement(candidate);
                if (!analysis) {
                    lastFailure = analysis.reason;
                    continue;
                }
                const auto validation =
                    restorable_context_hook::ValidateSnapshot(candidate);
                if (validation) {
                    snapshot = candidate;
                    return true;
                }
                lastFailure = validation.reason;
            }
            setSiteError(AbiObserverFailureReasonName(lastFailure));
            return false;
        }

        bool VerifyAbiObserverSourceSnapshot(
            const ModuleBounds& module,
            const CaptureRecord& capture,
            std::uint64_t targetRva,
            std::string_view role,
            std::vector<std::byte>& bytes,
            std::string& error)
        {
            const auto range = std::ranges::find_if(
                capture.nativeRootShapeCodeRanges,
                [targetRva, role](const auto& candidate) {
                    return candidate.targetRva == targetRva &&
                        candidate.role == role;
                });
            if (range == capture.nativeRootShapeCodeRanges.end() ||
                range->endRva <= range->beginRva ||
                range->size != range->endRva - range->beginRva ||
                module.base > UINTPTR_MAX - range->beginRva) {
                error = "ABI observer source range metadata is not exact";
                return false;
            }
            const auto begin = module.base + range->beginRva;
            if (!IsReadableRange(begin, range->size)) {
                error = "ABI observer source range is unreadable";
                return false;
            }
            bytes.resize(range->size);
            std::memcpy(bytes.data(), reinterpret_cast<const void*>(begin), bytes.size());
            if (collision_probe::Sha256Hex(std::span<const std::byte>(
                    bytes.data(), bytes.size())) != range->digest) {
                error = "ABI observer source range changed after capture";
                return false;
            }
            const auto scan = refr_control_flow::Scan(
                std::span<const std::byte>(bytes.data(), bytes.size()));
            if (!scan.complete || scan.unsafe) {
                error = "ABI observer source range control flow changed";
                return false;
            }
            return true;
        }

        bool DigestMatches(
            const std::array<std::uint8_t, 32u>& digest,
            std::string_view expected) noexcept
        {
            constexpr char kHex[] = "0123456789abcdef";
            if (expected.size() != 64u) {
                return false;
            }
            for (std::size_t index = 0u; index < digest.size(); ++index) {
                if (expected[index * 2u] != kHex[digest[index] >> 4u] ||
                    expected[index * 2u + 1u] !=
                        kHex[digest[index] & 0x0Fu]) {
                    return false;
                }
            }
            return true;
        }

        bool VerifyAbiObserverSourceDigestNoAlloc(
            const ModuleBounds& module,
            const CaptureRecord& capture,
            std::uint64_t targetRva,
            std::string_view role,
            std::array<std::byte, collision_probe::kMaximumCodeRangeBytes>& bytes,
            std::size_t& byteCount) noexcept
        {
            const auto range = std::ranges::find_if(
                capture.nativeRootShapeCodeRanges,
                [targetRva, role](const auto& candidate) {
                    return candidate.targetRva == targetRva &&
                        candidate.role == role;
                });
            if (range == capture.nativeRootShapeCodeRanges.end() ||
                range->endRva <= range->beginRva ||
                range->size != range->endRva - range->beginRva ||
                range->size > bytes.size() ||
                module.base > UINTPTR_MAX - range->beginRva) {
                return false;
            }
            const auto begin = module.base + range->beginRva;
            if (!IsReadableRange(begin, range->size)) {
                return false;
            }
            std::memcpy(bytes.data(), reinterpret_cast<const void*>(begin), range->size);
            byteCount = range->size;
            return DigestMatches(
                collision_probe::Sha256Bytes(
                    std::span<const std::byte>(bytes.data(), byteCount)),
                range->digest);
        }

        bool AbiObserverRead(
            std::uintptr_t address,
            std::uint8_t* output,
            std::size_t size,
            void* user) noexcept
        {
            auto* state = static_cast<AbiObserverMemoryState*>(user);
            return state != nullptr && state->backend.read != nullptr &&
                state->backend.read(address, output, size, state->backend.user);
        }

        bool AbiObserverWrite(
            std::uintptr_t address,
            const std::uint8_t* input,
            std::size_t size,
            void* user) noexcept
        {
            auto* state = static_cast<AbiObserverMemoryState*>(user);
            return state != nullptr && state->backend.write != nullptr &&
                state->backend.write(address, input, size, state->backend.user);
        }

        bool AbiObserverFlush(
            std::uintptr_t address,
            std::size_t size,
            void* user) noexcept
        {
            auto* state = static_cast<AbiObserverMemoryState*>(user);
            return state != nullptr && state->backend.flush != nullptr &&
                state->backend.flush(address, size, state->backend.user);
        }

        bool AbiObserverBeginQuiescence(
            const restorable_context_hook::PatchRange* ranges,
            std::size_t count,
            void* user) noexcept
        {
            auto* state = static_cast<AbiObserverMemoryState*>(user);
            if (state == nullptr || state->capture == nullptr ||
                state->backend.beginQuiescence == nullptr ||
                state->backend.endQuiescence == nullptr ||
                !state->backend.beginQuiescence(
                    ranges, count, state->backend.user)) {
                return false;
            }
            if (!state->verifyPristineSource) {
                return true;
            }
            try {
                const bool unchanged =
                    VerifyAbiObserverSourceDigestNoAlloc(
                        state->module,
                        *state->capture,
                        kSetRotationImplementationRva,
                        "motion-set-rotation",
                        state->finalSourceBytes,
                        state->finalSourceSize) &&
                    VerifyAbiObserverSourceDigestNoAlloc(
                        state->module,
                        *state->capture,
                        kSetRotationQuaternionHelperRva,
                        "motion-set-rotation-quaternion-helper",
                        state->helperSourceBytes,
                        state->helperSourceSize);
                if (!unchanged) {
                    state->backend.endQuiescence(state->backend.user);
                    return false;
                }
            } catch (...) {
                state->backend.endQuiescence(state->backend.user);
                return false;
            }
            return true;
        }

        void AbiObserverEndQuiescence(void* user) noexcept
        {
            auto* state = static_cast<AbiObserverMemoryState*>(user);
            if (state != nullptr && state->backend.endQuiescence != nullptr) {
                state->backend.endQuiescence(state->backend.user);
            }
        }
#endif

        std::optional<ModuleBounds> AuditedModuleBounds()
        {
            const auto base = REL::Module::get().base();
            if (base == 0u) {
                return std::nullopt;
            }
            ModuleBounds bounds{};
            bounds.base = base;
            bounds.end = base;
            const auto addSegment = [&](REL::Segment::Name name,
                                         std::uintptr_t& segmentBegin,
                                         std::uintptr_t& segmentEnd) {
                const auto segment = REL::Module::get().segment(name);
                if (segment.address() == 0u || segment.size() == 0u ||
                    segment.address() < base ||
                    segment.address() > UINTPTR_MAX - segment.size()) {
                    return;
                }
                segmentBegin = segment.address();
                segmentEnd = segment.address() + segment.size();
                if (segmentEnd > bounds.end) {
                    bounds.end = segmentEnd;
                }
            };
            addSegment(
                REL::Segment::textx,
                bounds.textBegin,
                bounds.textEnd);
            addSegment(
                REL::Segment::textw,
                bounds.writableTextBegin,
                bounds.writableTextEnd);
            addSegment(
                REL::Segment::rdata,
                bounds.rdataBegin,
                bounds.rdataEnd);
            for (const auto name : {
                     REL::Segment::idata,
                     REL::Segment::data,
                     REL::Segment::pdata,
                     REL::Segment::tls,
                     REL::Segment::gfids }) {
                std::uintptr_t ignoredBegin{};
                std::uintptr_t ignoredEnd{};
                addSegment(name, ignoredBegin, ignoredEnd);
            }
            if (bounds.end <= bounds.base) {
                return std::nullopt;
            }
            return bounds;
        }

        bool ReadPointer(
            std::uintptr_t address,
            std::uintptr_t& value)
        {
            if (!IsReadableRange(address, sizeof(value))) {
                return false;
            }
            std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
            return true;
        }

        bool ReadU32(
            std::uintptr_t address,
            std::uint32_t& value)
        {
            if (!IsReadableRange(address, sizeof(value))) {
                return false;
            }
            std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
            return true;
        }

        bool RvaAddress(
            const ModuleBounds& module,
            std::uint32_t rva,
            std::size_t size,
            std::uintptr_t& address)
        {
            if (module.base > UINTPTR_MAX - rva) {
                return false;
            }
            address = module.base + rva;
            if (!IsInRange(address, module.base, module.end) ||
                size > module.end - address ||
                !IsReadableRange(address, size)) {
                return false;
            }
            return true;
        }

        bool ReadTypeName(
            const ModuleBounds& module,
            std::uintptr_t typeDescriptor,
            std::string& name,
            std::string& error)
        {
            constexpr std::size_t kTypeDescriptorPrefixBytes =
                sizeof(std::uintptr_t) * 2u;
            constexpr std::size_t kMaximumTypeNameBytes = 128u;
            if (typeDescriptor > UINTPTR_MAX - kTypeDescriptorPrefixBytes) {
                error = "RTTI type descriptor name offset overflow";
                return false;
            }
            const auto nameAddress = typeDescriptor + kTypeDescriptorPrefixBytes;
            if (!IsInRange(nameAddress, module.base, module.end)) {
                error = "RTTI type descriptor name is outside the module";
                return false;
            }
            name.clear();
            for (std::size_t index = 0u; index < kMaximumTypeNameBytes;
                 ++index) {
                if (nameAddress > UINTPTR_MAX - index) {
                    error = "RTTI type descriptor name address overflow";
                    return false;
                }
                const auto characterAddress = nameAddress + index;
                if (!IsInRange(characterAddress, module.base, module.end) ||
                    !IsReadableRange(characterAddress, sizeof(char))) {
                    error = "RTTI type descriptor name is unreadable";
                    return false;
                }
                char character{};
                std::memcpy(
                    &character,
                    reinterpret_cast<const void*>(characterAddress),
                    sizeof(character));
                if (character == '\0') {
                    return true;
                }
                name.push_back(character);
            }
            error = "RTTI type descriptor name exceeds limit";
            return false;
        }

        bool ParseMsvcRtti(
            const ModuleBounds& module,
            std::uintptr_t vtable,
            CaptureRecord& capture,
            std::string& error)
        {
            if (vtable < sizeof(std::uintptr_t)) {
                error = "vtable RTTI locator address underflow";
                return false;
            }
            std::uintptr_t locatorAddress{};
            if (!ReadPointer(vtable - sizeof(std::uintptr_t), locatorAddress)) {
                error = "vtable RTTI locator is unreadable";
                return false;
            }
            if (!IsInRange(locatorAddress, module.base, module.end)) {
                error = "vtable RTTI locator is not an absolute module pointer";
                return false;
            }
            if (!IsReadableRange(locatorAddress, sizeof(std::uint32_t) * 6u)) {
                error = "vtable RTTI locator is truncated";
                return false;
            }
            std::array<std::uint32_t, 6> locator{};
            std::memcpy(
                locator.data(),
                reinterpret_cast<const void*>(locatorAddress),
                sizeof(locator));
            const auto locatorRva = collision_probe::NormalizeModuleRva(
                module.base,
                module.end,
                locatorAddress);
            if (!locatorRva.valid) {
                error = locatorRva.error;
                return false;
            }
            std::uintptr_t typeDescriptor{};
            std::uintptr_t hierarchyDescriptor{};
            if (!RvaAddress(
                    module,
                    locator[3],
                    sizeof(std::uint32_t),
                    typeDescriptor) ||
                !RvaAddress(
                    module,
                    locator[4],
                    sizeof(std::uint32_t) * 4u,
                    hierarchyDescriptor) ||
                !IsReadableRange(hierarchyDescriptor, sizeof(std::uint32_t) * 4u) ||
                !ReadTypeName(
                    module,
                    typeDescriptor,
                    capture.nativeRootShapeRttiType,
                    error)) {
                if (error.empty()) {
                    error = "RTTI type descriptor is malformed";
                }
                return false;
            }

            std::array<std::uint32_t, 4> hierarchy{};
            std::memcpy(
                hierarchy.data(),
                reinterpret_cast<const void*>(hierarchyDescriptor),
                sizeof(hierarchy));
            const auto headerValidation =
                collision_probe::ValidateMsvcRttiHeaders(
                    locator[0],
                    locator[5],
                    locatorRva.rva,
                    hierarchy[0]);
            if (!headerValidation.valid) {
                error = headerValidation.error;
                return false;
            }
            const auto baseCount = hierarchy[2];
            if (baseCount == 0u ||
                baseCount > collision_probe::kMaximumShapeRttiBases) {
                error = "RTTI base-class count exceeds limit";
                return false;
            }
            std::uintptr_t baseArray{};
            if (!RvaAddress(
                    module,
                    hierarchy[3],
                    static_cast<std::size_t>(baseCount) * sizeof(std::uint32_t),
                    baseArray)) {
                error = "RTTI base-class array is malformed";
                return false;
            }
            capture.nativeRootShapeRttiBases.clear();
            capture.nativeRootShapeRttiBases.reserve(baseCount);
            for (std::uint32_t index = 0u; index < baseCount; ++index) {
                std::uint32_t descriptorRva{};
                if (!ReadU32(
                        baseArray + static_cast<std::size_t>(index) *
                            sizeof(descriptorRva),
                        descriptorRva)) {
                    error = "RTTI base-class descriptor is unreadable";
                    return false;
                }
                std::uintptr_t descriptor{};
                if (!RvaAddress(
                        module,
                        descriptorRva,
                        sizeof(std::uint32_t) * 7u,
                        descriptor)) {
                    error = "RTTI base-class descriptor is outside the module";
                    return false;
                }
                std::array<std::uint32_t, 7> base{};
                std::memcpy(
                    base.data(),
                    reinterpret_cast<const void*>(descriptor),
                    sizeof(base));
                std::string baseName;
                if (!RvaAddress(
                        module,
                        base[0],
                        sizeof(std::uint32_t),
                        typeDescriptor) ||
                    !ReadTypeName(module, typeDescriptor, baseName, error)) {
                    if (error.empty()) {
                        error = "RTTI base-class type descriptor is malformed";
                    }
                    return false;
                }
                std::uintptr_t baseHierarchy{};
                if (!RvaAddress(
                        module,
                        base[6],
                        sizeof(std::uint32_t) * 4u,
                        baseHierarchy)) {
                    error = "RTTI base-class hierarchy pointer is malformed";
                    return false;
                }
                std::array<std::uint32_t, 4> baseHierarchyHeader{};
                std::memcpy(
                    baseHierarchyHeader.data(),
                    reinterpret_cast<const void*>(baseHierarchy),
                    sizeof(baseHierarchyHeader));
                if (baseHierarchyHeader[0] != 0u) {
                    error =
                        "RTTI base-class hierarchy signature is unsupported";
                    return false;
                }
                if (baseHierarchyHeader[2] == 0u ||
                    baseHierarchyHeader[2] >
                        collision_probe::kMaximumShapeRttiBases ||
                    !RvaAddress(
                        module,
                        baseHierarchyHeader[3],
                        static_cast<std::size_t>(baseHierarchyHeader[2]) *
                            sizeof(std::uint32_t),
                        baseHierarchy)) {
                    error = "RTTI base-class hierarchy array is malformed";
                    return false;
                }
                capture.nativeRootShapeRttiBases.push_back(
                    RttiBaseSummary{
                        std::move(baseName),
                        std::bit_cast<std::int32_t>(base[2]),
                        std::bit_cast<std::int32_t>(base[3]),
                        std::bit_cast<std::int32_t>(base[4]),
                        base[5],
                    });
            }
            return true;
        }

        void AppendIdentityU32(std::string& output, std::uint32_t value)
        {
            output.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }

        void AppendIdentityU64(std::string& output, std::uint64_t value)
        {
            output.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }

        void AppendIdentityString(
            std::string& output,
            std::string_view value)
        {
            AppendIdentityU64(output, value.size());
            output.append(value);
        }

        std::string VtableTargetDigest(
            const std::vector<VtableTargetSummary>& targets,
            bool complete)
        {
            std::string canonical;
            canonical.reserve(targets.size() * 32u + 1u);
            AppendIdentityU32(canonical, complete ? 1u : 0u);
            for (const auto& target : targets) {
                AppendIdentityU64(canonical, target.rva);
                AppendIdentityString(canonical, target.classification);
            }
            return collision_probe::Sha256Hex(
                std::as_bytes(std::span<const char>(
                    canonical.data(), canonical.size())));
        }

        bool ReadVtableSlot(
            const void* object,
            std::size_t index,
            std::uintptr_t& target)
        {
            const auto address = reinterpret_cast<std::uintptr_t>(object);
            std::uintptr_t vtable{};
            if (!object || !ReadPointer(address, vtable) ||
                index > UINTPTR_MAX / sizeof(std::uintptr_t) ||
                vtable > UINTPTR_MAX - index * sizeof(std::uintptr_t)) {
                return false;
            }
            return ReadPointer(
                vtable + index * sizeof(std::uintptr_t),
                target);
        }

        template <class VariantArray>
        std::uint64_t CandidateVtableRva(
            const VariantArray& vtable,
            const ModuleBounds& module)
        {
            for (const auto& variant : vtable) {
                const auto normalized = collision_probe::NormalizeModuleRva(
                    module.base,
                    module.end,
                    variant.address());
                if (normalized.valid) {
                    return normalized.rva;
                }
            }
            return 0u;
        }

        bool LookupLoadedFunctionRange(
            std::uintptr_t target,
            const ModuleBounds& module,
            std::uintptr_t& begin,
            std::uintptr_t& end,
            std::string& error)
        {
            if (!IsInRange(target, module.textBegin, module.textEnd) &&
                !IsInRange(
                    target,
                    module.writableTextBegin,
                    module.writableTextEnd)) {
                error = "loaded code target is outside audited executable regions";
                return false;
            }
            DWORD64 imageBase = static_cast<DWORD64>(module.base);
            const auto* function = RtlLookupFunctionEntry(
                static_cast<DWORD64>(target),
                &imageBase,
                nullptr);
            if (!function || imageBase != static_cast<DWORD64>(module.base) ||
                function->BeginAddress >= function->EndAddress) {
                error = "loaded code target has no unique runtime function range";
                return false;
            }
            if (module.base > UINTPTR_MAX - function->BeginAddress ||
                module.base > UINTPTR_MAX - function->EndAddress) {
                error = "loaded code function range overflows module address";
                return false;
            }
            begin = module.base + function->BeginAddress;
            end = module.base + function->EndAddress;
            if ((!collision_probe::IsWholeRangeInSegment(
                     begin,
                     end,
                     module.textBegin,
                     module.textEnd) &&
                 !collision_probe::IsWholeRangeInSegment(
                     begin,
                     end,
                     module.writableTextBegin,
                     module.writableTextEnd)) ||
                target < begin || target >= end) {
                error = "loaded code function range escapes executable module bounds";
                return false;
            }
            const auto size = end - begin;
            if (size == 0u || size > collision_probe::kMaximumCodeRangeBytes) {
                error = "loaded code function range exceeds capture limit";
                return false;
            }
            if (!IsReadableRange(begin, size)) {
                error = "loaded code function range is unreadable";
                return false;
            }
            return true;
        }

        bool CaptureVerifiedCodeRange(
            std::uintptr_t target,
            std::uintptr_t begin,
            std::uintptr_t end,
            const ModuleBounds& module,
            CaptureRecord& capture,
            std::string_view role,
            std::string& error)
        {
            const auto targetRva = collision_probe::NormalizeModuleRva(
                module.base,
                module.end,
                target);
            if (!targetRva.valid) {
                error = targetRva.error;
                return false;
            }
            for (const auto& existing : capture.nativeRootShapeCodeRanges) {
                if (existing.targetRva == targetRva.rva) {
                    return true;
                }
            }
            if (capture.nativeRootShapeCodeRanges.size() >=
                collision_probe::kMaximumCodeRanges) {
                error = "loaded code range count exceeds capture limit";
                return false;
            }
            if ((!collision_probe::IsWholeRangeInSegment(
                     begin,
                     end,
                     module.textBegin,
                     module.textEnd) &&
                 !collision_probe::IsWholeRangeInSegment(
                     begin,
                     end,
                     module.writableTextBegin,
                     module.writableTextEnd)) ||
                target < begin || target >= end ||
                !IsReadableRange(begin, end - begin)) {
                error = "verified code range is outside readable executable bounds";
                return false;
            }
            const auto beginRva = collision_probe::NormalizeModuleRva(
                module.base,
                module.end,
                begin);
            if (!beginRva.valid || end - begin > UINT32_MAX) {
                error = beginRva.valid ?
                    "loaded code range exceeds fixed size width" :
                    beginRva.error;
                return false;
            }
            const auto endRva = collision_probe::NormalizeModuleRva(
                module.base,
                module.end,
                end - 1u);
            if (!endRva.valid || endRva.rva == UINT64_MAX) {
                error = endRva.valid ?
                    "loaded code range end overflows" : endRva.error;
                return false;
            }
            const auto size = end - begin;
            std::size_t aggregateBytes = 0u;
            for (const auto& existing : capture.nativeRootShapeCodeRanges) {
                if (!collision_probe::IsAggregateWithinLimit(
                        aggregateBytes,
                        existing.size,
                        collision_probe::kMaximumCodeAggregateBytes)) {
                    error = "loaded code aggregate exceeds capture limit";
                    return false;
                }
                aggregateBytes += existing.size;
            }
            if (!collision_probe::IsAggregateWithinLimit(
                    aggregateBytes,
                    size,
                    collision_probe::kMaximumCodeAggregateBytes)) {
                error = "loaded code aggregate exceeds capture limit";
                return false;
            }
            std::vector<std::byte> bytes(size);
            std::memcpy(
                bytes.data(),
                reinterpret_cast<const void*>(begin),
                size);
            capture.nativeRootShapeCodeRanges.push_back(
                collision_probe::CodeRangeSummary{
                    std::string(role),
                    targetRva.rva,
                    beginRva.rva,
                    endRva.rva + 1u,
                    static_cast<std::uint32_t>(size),
                    collision_probe::Sha256Hex(
                        std::span<const std::byte>(
                            bytes.data(),
                            bytes.size())),
                    false,
                });
            return true;
        }

        bool VerifyCapturedCodeRangeSnapshot(
            std::uintptr_t target,
            const ModuleBounds& module,
            const CaptureRecord& capture,
            std::string_view role,
            std::span<const std::byte> bytes,
            std::string& error)
        {
            const auto targetRva = collision_probe::NormalizeModuleRva(
                module.base,
                module.end,
                target);
            if (!targetRva.valid) {
                error = targetRva.error;
                return false;
            }
            const auto range = std::ranges::find_if(
                capture.nativeRootShapeCodeRanges,
                [targetRva, role](const collision_probe::CodeRangeSummary& item) {
                    return item.targetRva == targetRva.rva &&
                        item.role == role;
                });
            if (range == capture.nativeRootShapeCodeRanges.end() ||
                range->digest != collision_probe::Sha256Hex(bytes)) {
                error = "loaded code snapshot changed after digest capture";
                return false;
            }
            return true;
        }

        bool CaptureLoadedCodeRange(
            std::uintptr_t target,
            const ModuleBounds& module,
            CaptureRecord& capture,
            std::string_view role,
            std::string& error)
        {
            std::uintptr_t begin{};
            std::uintptr_t end{};
            return LookupLoadedFunctionRange(
                       target,
                       module,
                       begin,
                       end,
                       error) &&
                CaptureVerifiedCodeRange(
                    target,
                    begin,
                    end,
                    module,
                    capture,
                    role,
                    error);
        }

        bool ResolvePinnedMotionAdapter(
            std::uintptr_t target,
            const ModuleBounds& module,
            CaptureRecord& capture,
            bool& matched,
            std::uintptr_t& destination,
            std::string& error)
        {
            struct AdapterSpec
            {
                std::uint64_t beginRva;
                std::uint64_t endRva;
            };
            constexpr std::array kSpecs{
                AdapterSpec{ 0x0B32870u, 0x0B3287Fu },
                AdapterSpec{ 0x0BE65B0u, 0x0BE65C2u },
            };
            matched = false;
            const auto targetRva = collision_probe::NormalizeModuleRva(
                module.base, module.end, target);
            if (!targetRva.valid) {
                error = targetRva.error;
                return false;
            }
            const auto spec = std::ranges::find_if(
                kSpecs,
                [&targetRva](const AdapterSpec& candidate) {
                    return candidate.beginRva == targetRva.rva;
                });
            if (spec == kSpecs.end()) {
                return true;
            }
            matched = true;
            const auto size = spec->endRva - spec->beginRva;
            if (size == 0u || size > UINT32_MAX ||
                module.base > UINTPTR_MAX - spec->beginRva) {
                error = "pinned motion adapter range is invalid";
                return false;
            }
            const auto begin = module.base + spec->beginRva;
            if (begin > UINTPTR_MAX - size - 1u) {
                error = "pinned motion adapter range overflows";
                return false;
            }
            const auto end = begin + size;
            if (!IsReadableRange(begin, size + 1u) ||
                *reinterpret_cast<const std::uint8_t*>(end) != 0xCCu) {
                error = "pinned motion adapter lacks its INT3 boundary";
                return false;
            }
            const auto scan = refr_control_flow::Scan(
                std::span<const std::byte>(
                    reinterpret_cast<const std::byte*>(begin),
                    static_cast<std::size_t>(size)));
            if (!scan.complete || scan.unsafe || !scan.directCalls.empty() ||
                scan.directTailJumps.size() != 1u ||
                scan.directTailJumps[0].offset +
                        scan.directTailJumps[0].length != size) {
                error = "pinned motion adapter control flow changed";
                return false;
            }
            const auto resolved = refr_control_flow::AddSignedAddress(
                begin,
                scan.directTailJumps[0].destinationOffset);
            if (!resolved ||
                !CaptureVerifiedCodeRange(
                    target,
                    begin,
                    end,
                    module,
                    capture,
                    "motion-set-rotation-adapter",
                    error)) {
                if (!resolved) {
                    error = "pinned motion adapter destination overflows";
                }
                return false;
            }
            destination = *resolved;
            return true;
        }

        bool CaptureDirectJumpResolvedCodeRange(
            std::uintptr_t slotTarget,
            const ModuleBounds& module,
            CaptureRecord& capture,
            std::string& error)
        {
            const auto slotRva = collision_probe::NormalizeModuleRva(
                module.base, module.end, slotTarget);
            if (!slotRva.valid) {
                error = slotRva.error;
                return false;
            }
            capture.nativeRigidMotionSetRotationSlotRva = slotRva.rva;
            std::array<std::uintptr_t,
                       collision_probe::kMaximumDirectJumpHops + 1u>
                visited{};
            std::size_t visitedCount = 0u;
            auto target = slotTarget;
            while (true) {
                if (!IsInRange(target, module.textBegin, module.textEnd) &&
                    !IsInRange(
                        target,
                        module.writableTextBegin,
                        module.writableTextEnd)) {
                    error = "native motion SetRotation jump escaped executable regions";
                    return false;
                }
                if (std::find(
                        visited.begin(),
                        visited.begin() +
                            static_cast<std::ptrdiff_t>(visitedCount),
                        target) !=
                    visited.begin() +
                        static_cast<std::ptrdiff_t>(visitedCount)) {
                    error = "native motion SetRotation jump cycle detected";
                    return false;
                }
                visited[visitedCount++] = target;

                std::uintptr_t ignoredBegin{};
                std::uintptr_t ignoredEnd{};
                std::string rangeError;
                if (LookupLoadedFunctionRange(
                        target,
                        module,
                        ignoredBegin,
                        ignoredEnd,
                        rangeError)) {
                    const auto resolvedRva =
                        collision_probe::NormalizeModuleRva(
                            module.base, module.end, target);
                    if (!resolvedRva.valid ||
                        !CaptureLoadedCodeRange(
                            target,
                            module,
                            capture,
                            "motion-set-rotation",
                            error)) {
                        if (!resolvedRva.valid) {
                            error = resolvedRva.error;
                        }
                        return false;
                    }
                    capture.nativeRigidMotionSetRotationResolvedRva =
                        resolvedRva.rva;
                    capture.nativeRigidMotionSetRotationTargetPresent = true;
                    return true;
                }
                if (capture.nativeRigidMotionSetRotationDirectJumpCount >=
                    collision_probe::kMaximumDirectJumpHops) {
                    error = "native motion SetRotation jump chain exceeds hop limit";
                    return false;
                }
                bool pinnedAdapterMatched{};
                std::uintptr_t pinnedDestination{};
                if (!ResolvePinnedMotionAdapter(
                        target,
                        module,
                        capture,
                        pinnedAdapterMatched,
                        pinnedDestination,
                        error)) {
                    return false;
                }
                if (pinnedAdapterMatched) {
                    const auto hop =
                        capture.nativeRigidMotionSetRotationDirectJumpCount++;
                    capture.nativeRigidMotionSetRotationDirectJumpRvas[hop] =
                        collision_probe::NormalizeModuleRva(
                            module.base, module.end, target).rva;
                    target = pinnedDestination;
                    continue;
                }
                const auto executableEnd = IsInRange(
                    target, module.textBegin, module.textEnd) ?
                    module.textEnd : module.writableTextEnd;
                const auto available = std::min<std::size_t>(
                    refr_control_flow::kMaximumInstructionBytes,
                    executableEnd - target);
                if (available == 0u || !IsReadableRange(target, available)) {
                    error = "native motion SetRotation jump entry is unreadable";
                    return false;
                }
                const auto jump = refr_control_flow::DecodeEntryJump(
                    std::span<const std::byte>(
                        reinterpret_cast<const std::byte*>(target),
                        available));
                if (jump.kind !=
                    refr_control_flow::EntryJumpKind::directRelative) {
                    error = jump.kind ==
                            refr_control_flow::EntryJumpKind::unsupported ?
                        "native motion SetRotation uses an unsupported jump thunk" :
                        "native motion SetRotation entry has no auditable function range or direct jump";
                    return false;
                }
                const auto sourceRva =
                    collision_probe::NormalizeModuleRva(
                        module.base, module.end, target);
                const auto nextInstruction =
                    refr_control_flow::AddSignedAddress(
                        target, jump.length);
                const auto destination = nextInstruction ?
                    refr_control_flow::AddSignedAddress(
                        *nextInstruction, jump.displacement) :
                    std::nullopt;
                if (!sourceRva.valid || !destination) {
                    error = sourceRva.valid ?
                        "native motion SetRotation jump address overflows" :
                        sourceRva.error;
                    return false;
                }
                if (!CaptureVerifiedCodeRange(
                        target,
                        target,
                        *nextInstruction,
                        module,
                        capture,
                        "motion-set-rotation-adapter",
                        error)) {
                    return false;
                }
                const auto hop =
                    capture.nativeRigidMotionSetRotationDirectJumpCount++;
                capture.nativeRigidMotionSetRotationDirectJumpRvas[hop] =
                    sourceRva.rva;
                target = *destination;
            }
        }

        bool CaptureSetRotationQuaternionHelper(
            const ModuleBounds& module,
            CaptureRecord& capture,
            std::string& error)
        {
            constexpr std::uint64_t kSetRotationRva = 0x0BE65D0u;
            constexpr std::uint64_t kQuaternionHelperRva = 0x0A89B70u;
            constexpr std::size_t kMaximumClosure =
                collision_probe::kMaximumDirectJumpHops;

            if (module.base > UINTPTR_MAX - kSetRotationRva) {
                error = "native motion SetRotation implementation address overflows";
                return false;
            }
            const auto finalTarget = collision_probe::NormalizeModuleRva(
                module.base,
                module.end,
                module.base + kSetRotationRva);
            if (!finalTarget.valid || finalTarget.rva != kSetRotationRva) {
                error = "native motion SetRotation implementation identity changed";
                return false;
            }
            std::uintptr_t finalBegin{};
            std::uintptr_t finalEnd{};
            if (!LookupLoadedFunctionRange(
                    module.base + kSetRotationRva,
                    module,
                    finalBegin,
                    finalEnd,
                    error) ||
                !IsReadableRange(finalBegin, finalEnd - finalBegin)) {
                error = "native motion SetRotation implementation range is unreadable";
                return false;
            }
            std::vector<std::byte> finalBytes(finalEnd - finalBegin);
            std::memcpy(
                finalBytes.data(),
                reinterpret_cast<const void*>(finalBegin),
                finalBytes.size());
            const auto finalScan = refr_control_flow::Scan(
                std::span<const std::byte>(
                    finalBytes.data(),
                    finalBytes.size()));
            if (!VerifyCapturedCodeRangeSnapshot(
                    module.base + kSetRotationRva,
                    module,
                    capture,
                    "motion-set-rotation",
                    std::span<const std::byte>(
                        finalBytes.data(),
                        finalBytes.size()),
                    error)) {
                return false;
            }
            if (!finalScan.complete || finalScan.unsafe) {
                error = "native motion SetRotation implementation control flow is incomplete";
                return false;
            }
            if (module.base > UINTPTR_MAX - kQuaternionHelperRva) {
                error = "native motion quaternion helper address overflows";
                return false;
            }
            const auto expectedHelper = module.base + kQuaternionHelperRva;
            std::uintptr_t helperCall{};
            std::size_t helperCallMatches = 0u;
            for (const auto& call : finalScan.directCalls) {
                const auto destination = refr_control_flow::AddSignedAddress(
                    finalBegin,
                    call.destinationOffset);
                if (!destination) {
                    error = "native motion SetRotation direct call overflows";
                    return false;
                }
                if (*destination != expectedHelper) {
                    continue;
                }
                const auto callAddress = refr_control_flow::AddSignedAddress(
                    finalBegin,
                    static_cast<std::int64_t>(call.offset));
                if (!callAddress) {
                    error = "native motion SetRotation call-site address overflows";
                    return false;
                }
                const auto callRva = collision_probe::NormalizeModuleRva(
                    module.base,
                    module.end,
                    *callAddress);
                if (!callRva.valid) {
                    error = callRva.error;
                    return false;
                }
                helperCall = *callAddress;
                ++helperCallMatches;
            }
            if (helperCallMatches != 1u) {
                error = "native motion SetRotation quaternion helper call identity changed";
                return false;
            }

            std::array<std::uintptr_t, kMaximumClosure> pending{};
            std::array<std::uintptr_t, kMaximumClosure> visited{};
            std::size_t pendingCount = 1u;
            std::size_t visitedCount = 0u;
            pending[0] = expectedHelper;
            std::array<std::uint64_t, kMaximumClosure> closureRvas{};
            while (visitedCount < pendingCount) {
                const auto target = pending[visitedCount];
                if (std::find(
                        visited.begin(),
                        visited.begin() + static_cast<std::ptrdiff_t>(visitedCount),
                        target) !=
                    visited.begin() + static_cast<std::ptrdiff_t>(visitedCount)) {
                    error = "native motion quaternion helper closure cycle detected";
                    return false;
                }
                visited[visitedCount] = target;
                if (!IsInRange(target, module.textBegin, module.textEnd) &&
                    !IsInRange(
                        target,
                        module.writableTextBegin,
                        module.writableTextEnd)) {
                    error = "native motion quaternion helper closure escaped executable regions";
                    return false;
                }
                std::uintptr_t begin{};
                std::uintptr_t end{};
                if (!LookupLoadedFunctionRange(
                        target,
                        module,
                        begin,
                        end,
                        error)) {
                    error = "native motion quaternion helper has no auditable runtime range";
                    return false;
                }
                if (!CaptureVerifiedCodeRange(
                        target,
                        begin,
                        end,
                        module,
                        capture,
                        visitedCount == 0u ?
                            "motion-set-rotation-quaternion-helper" :
                            "motion-set-rotation-quaternion-helper-closure",
                        error)) {
                    return false;
                }
                const auto targetRva = collision_probe::NormalizeModuleRva(
                    module.base,
                    module.end,
                    target);
                if (!targetRva.valid) {
                    error = targetRva.error;
                    return false;
                }
                closureRvas[visitedCount] = targetRva.rva;
                std::vector<std::byte> bytes(end - begin);
                std::memcpy(
                    bytes.data(),
                    reinterpret_cast<const void*>(begin),
                    bytes.size());
                if (!VerifyCapturedCodeRangeSnapshot(
                        target,
                        module,
                        capture,
                        visitedCount == 0u ?
                            "motion-set-rotation-quaternion-helper" :
                            "motion-set-rotation-quaternion-helper-closure",
                        std::span<const std::byte>(
                            bytes.data(),
                            bytes.size()),
                        error)) {
                    return false;
                }
                const auto scan = refr_control_flow::Scan(
                    std::span<const std::byte>(bytes.data(), bytes.size()));
                if (!scan.complete || scan.unsafe) {
                    error = "native motion quaternion helper control flow is incomplete";
                    return false;
                }
                const auto queueDestination =
                    [&](std::int64_t destinationOffset) {
                        const auto destination =
                            refr_control_flow::AddSignedAddress(
                                begin,
                                destinationOffset);
                        if (!destination) {
                            error = "native motion quaternion helper closure address overflows";
                            return false;
                        }
                        if (*destination >= begin && *destination < end) {
                            return true;
                        }
                        if (std::find(
                                visited.begin(),
                                visited.begin() + static_cast<std::ptrdiff_t>(visitedCount),
                                *destination) !=
                            visited.begin() + static_cast<std::ptrdiff_t>(visitedCount)) {
                            error = "native motion quaternion helper closure cycle detected";
                            return false;
                        }
                        if (pendingCount >= kMaximumClosure) {
                            error = "native motion quaternion helper closure exceeds hop limit";
                            return false;
                        }
                        if (std::find(
                                pending.begin(),
                                pending.begin() + static_cast<std::ptrdiff_t>(pendingCount),
                                *destination) ==
                            pending.begin() + static_cast<std::ptrdiff_t>(pendingCount)) {
                            pending[pendingCount++] = *destination;
                        }
                        return true;
                    };
                for (const auto& call : scan.directCalls) {
                    if (!call.inRange &&
                        !queueDestination(call.destinationOffset)) {
                        return false;
                    }
                }
                for (const auto& tail : scan.directTailJumps) {
                    if (tail.destinationOffset < 0 ||
                        tail.destinationOffset >=
                            static_cast<std::int64_t>(bytes.size())) {
                        if (!queueDestination(tail.destinationOffset)) {
                            return false;
                        }
                    }
                }
                ++visitedCount;
            }
            if (visitedCount == 0u || visitedCount > kMaximumClosure) {
                error = "native motion quaternion helper closure is empty";
                return false;
            }
            capture.nativeRigidMotionSetRotationQuaternionHelperRva =
                kQuaternionHelperRva;
            const auto helperCallRva = collision_probe::NormalizeModuleRva(
                module.base,
                module.end,
                helperCall);
            if (!helperCallRva.valid) {
                error = helperCallRva.error;
                return false;
            }
            capture.nativeRigidMotionSetRotationQuaternionHelperCallRva =
                helperCallRva.rva;
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount =
                static_cast<std::uint32_t>(visitedCount);
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureRvas =
                closureRvas;
            capture.nativeRigidMotionSetRotationQuaternionHelperPresent = true;
            return true;
        }

        bool CaptureContainerVtable(
            std::uintptr_t vtable,
            const ModuleBounds& module,
            CaptureRecord& capture,
            std::string& error)
        {
            capture.nativeRootShapeContainerVtableTargets.clear();
            capture.nativeRootShapeContainerVtableTargets.reserve(
                collision_probe::kMaximumShapeVtableTargets);
            bool terminationObserved = false;
            std::string firstCodeRangeError;
            for (std::size_t index = 0u;
                 index < collision_probe::kMaximumShapeVtableTargets;
                 ++index) {
                if (index > (std::numeric_limits<std::size_t>::max() -
                             vtable) / sizeof(std::uintptr_t)) {
                    error = "container vtable target address arithmetic overflow";
                    return false;
                }
                std::uintptr_t target{};
                if (!ReadPointer(
                        vtable + index * sizeof(std::uintptr_t),
                        target)) {
                    error = "container vtable target is unreadable";
                    return false;
                }
                if (target == 0u) {
                    capture.nativeRootShapeContainerVtableTargets.push_back(
                        VtableTargetSummary{ 0u, "null" });
                    terminationObserved = true;
                    break;
                }
                const auto targetRva = collision_probe::NormalizeModuleRva(
                    module.base,
                    module.end,
                    target);
                if (!targetRva.valid) {
                    error = targetRva.error;
                    return false;
                }
                const auto executable =
                    IsInRange(target, module.textBegin, module.textEnd) ||
                    IsInRange(
                        target,
                        module.writableTextBegin,
                        module.writableTextEnd);
                capture.nativeRootShapeContainerVtableTargets.push_back(
                    VtableTargetSummary{
                        targetRva.rva,
                        executable ? "module-executable" :
                                     "module-non-executable" });
                if (!executable) {
                    terminationObserved = true;
                    break;
                }
                if (!CaptureLoadedCodeRange(
                        target,
                        module,
                        capture,
                        "container-vtable-target",
                        error)) {
                    if (firstCodeRangeError.empty()) {
                        firstCodeRangeError = error;
                    }
                }
            }
            capture.nativeRootShapeContainerVtableTargetsComplete =
                collision_probe::IsTerminatedVtablePrefix(
                    capture.nativeRootShapeContainerVtableTargets.size(),
                    terminationObserved,
                    collision_probe::kMaximumShapeVtableTargets);
            if (capture.nativeRootShapeContainerVtableTargets.empty()) {
                error = "container vtable has no bounded targets";
                return false;
            }
            capture.nativeRootShapeContainerVtableDigest = VtableTargetDigest(
                capture.nativeRootShapeContainerVtableTargets,
                capture.nativeRootShapeContainerVtableTargetsComplete);
            if (!firstCodeRangeError.empty() &&
                capture.nativeRootShapeIdentityError.empty()) {
                capture.nativeRootShapeIdentityError =
                    "bounded loaded-code range unavailable: " +
                    firstCodeRangeError;
            }
            return true;
        }

        bool CaptureScaledShapeBoundary(
            const RE::hkpShape* shape,
            const ModuleBounds& module,
            CaptureRecord& capture,
            std::string& error)
        {
            if (capture.nativeRootShapeVtableMatch !=
                "hkScaledMoppBvTreeShape") {
                error = "native root shape has no proven GetContainer ABI";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }

            std::uintptr_t getContainerTarget{};
            if (!ReadVtableSlot(shape, 4u, getContainerTarget)) {
                error = "native root GetContainer vtable slot is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            if (!(IsInRange(
                      getContainerTarget,
                      module.textBegin,
                      module.textEnd) ||
                  IsInRange(
                      getContainerTarget,
                      module.writableTextBegin,
                      module.writableTextEnd))) {
                const auto targetRva = collision_probe::NormalizeModuleRva(
                    module.base,
                    module.end,
                    getContainerTarget);
                error = targetRva.valid ?
                    "native root GetContainer target is outside code at module RVA " +
                    std::to_string(targetRva.rva) : targetRva.error;
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            std::string codeRangeError;
            if (!CaptureLoadedCodeRange(
                    getContainerTarget,
                    module,
                    capture,
                    "scaled-shape-get-container",
                    codeRangeError)) {
                // The exact accessor remains callable evidence even when a
                // leaf target has no unwind range. Do not invent a byte span.
                if (capture.nativeRootShapeIdentityError.empty()) {
                    capture.nativeRootShapeIdentityError =
                        "bounded loaded-code range unavailable: " +
                        codeRangeError;
                }
            }
            using GetContainerFn = const RE::hkpShapeContainer* (
                *)(const RE::hkpShape*);
            const auto container = reinterpret_cast<GetContainerFn>(
                getContainerTarget)(shape);
            if (!container || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(container),
                    sizeof(RE::hkpShapeContainer))) {
                error = "native root GetContainer returned no readable container";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }

            std::uintptr_t containerVtable{};
            if (!ReadVtableSlot(container, 0u, containerVtable)) {
                error = "native shape container vtable is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            const auto containerVtableRva = collision_probe::NormalizeModuleRva(
                module.base,
                module.end,
                containerVtable);
            if (!containerVtableRva.valid) {
                error = containerVtableRva.error;
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!CaptureContainerVtable(
                    containerVtable,
                    module,
                    capture,
                    error)) {
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRootShapeContainerVtableRva = containerVtableRva.rva;
            capture.nativeRootShapeContainerPresent = true;
            capture.nativeRootShapeContainerType = "unmatched";
            capture.nativeRootShapeContainerVtableMatch = "unmatched";
            const std::array<collision_probe::MoppVtableCandidate, 2>
                containerCandidates{
                    collision_probe::MoppVtableCandidate{
                        CandidateVtableRva(
                            RE::VTABLE_hkpSingleShapeContainer,
                            module),
                        "hkpSingleShapeContainer",
                        227229u,
                    },
                    collision_probe::MoppVtableCandidate{
                        CandidateVtableRva(
                            RE::VTABLE_hkpShapeContainer,
                            module),
                        "hkpShapeContainer",
                        227227u,
                    },
                };
            const auto containerMatch = collision_probe::MatchMoppVtableRva(
                containerVtableRva.rva,
                containerCandidates);
            if (containerMatch.kind ==
                collision_probe::MoppVtableMatchKind::ambiguous) {
                error = "native root container matches multiple pinned types";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (containerMatch.kind !=
                collision_probe::MoppVtableMatchKind::unique) {
                error = "native root container is not an exact pinned type";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRootShapeContainerType =
                std::string(containerMatch.name);
            capture.nativeRootShapeContainerVtableMatch =
                std::string(containerMatch.name);
            // The pinned single-container declaration would authorize a future
            // child read, but this boundary intentionally stops at identity.
            // In particular, do not infer a child offset from a class name or
            // read beyond the checked hkpShapeContainer prefix here.
            return true;
        }

        bool CaptureShapeIdentity(
            const void* shape,
            CaptureRecord& capture,
            std::string& error)
        {
            const auto module = AuditedModuleBounds();
            if (!module) {
                error = "audited Skyrim module bounds are unavailable";
                capture.nativeRootShapeIdentityError = error;
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            std::uintptr_t vtable{};
            if (!shape || !ReadPointer(
                    reinterpret_cast<std::uintptr_t>(shape),
                    vtable)) {
                error = "native root vtable pointer is unreadable";
                capture.nativeRootShapeIdentityError = error;
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            const auto vtableRva = collision_probe::NormalizeModuleRva(
                module->base,
                module->end,
                vtable);
            if (!vtableRva.valid) {
                error = vtableRva.error;
                capture.nativeRootShapeIdentityError = error;
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRootShapeVtableModule = "SkyrimSE.exe";
            capture.nativeRootShapeVtableRva = vtableRva.rva;
            const auto candidateRva = [&](const auto& vtable) {
                for (const auto& variant : vtable) {
                    const auto normalized =
                        collision_probe::NormalizeModuleRva(
                            module->base,
                            module->end,
                            variant.address());
                    if (normalized.valid) {
                        return normalized.rva;
                    }
                }
                return std::uint64_t{ 0u };
            };
            const std::array<collision_probe::MoppVtableCandidate, 5>
                candidates{
                    collision_probe::MoppVtableCandidate{
                        candidateRva(RE::VTABLE_hkpCapsuleShape),
                        "hkpCapsuleShape",
                        227306u,
                    },
                    collision_probe::MoppVtableCandidate{
                        candidateRva(RE::VTABLE_hkMoppBvTreeShapeBase),
                        "hkMoppBvTreeShapeBase",
                        227765u,
                    },
                    collision_probe::MoppVtableCandidate{
                        candidateRva(RE::VTABLE_hkpMoppBvTreeShape),
                        "hkpMoppBvTreeShape",
                        227767u,
                    },
                    collision_probe::MoppVtableCandidate{
                        candidateRva(RE::VTABLE_hkScaledMoppBvTreeShape),
                        "hkScaledMoppBvTreeShape",
                        240701u,
                    },
                    collision_probe::MoppVtableCandidate{
                        candidateRva(RE::VTABLE_bhkMoppBvTreeShape),
                        "bhkMoppBvTreeShape",
                        240703u,
                    },
                };
            const auto candidate = collision_probe::MatchMoppVtableRva(
                vtableRva.rva,
                candidates);
            capture.nativeRootShapeVtableMatch =
                candidate.kind == collision_probe::MoppVtableMatchKind::unique ?
                std::string(candidate.name) :
                candidate.kind == collision_probe::MoppVtableMatchKind::ambiguous ?
                "ambiguous" : "unmatched";
            capture.nativeRootShapeVtableAddressLibraryId =
                candidate.addressLibraryId;
            if (candidate.kind == collision_probe::MoppVtableMatchKind::ambiguous) {
                error = "native root vtable matches multiple pinned candidates";
                capture.nativeRootShapeIdentityError = error;
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }

            capture.nativeRootShapeVtableTargets.clear();
            capture.nativeRootShapeVtableTargets.reserve(
                collision_probe::kMaximumShapeVtableTargets);
            bool terminationObserved = false;
            // CommonLibSSE-NG's pinned hkpCapsuleShape declaration has exact
            // virtual slots 0x00..0x11. Stop at that proven boundary instead
            // of interpreting adjacent read-only data as another function.
            const std::size_t maximumTargets =
                capture.nativeRootShapeVtableMatch == "hkpCapsuleShape" ?
                    18u : collision_probe::kMaximumShapeVtableTargets;
            for (std::size_t index = 0u;
                 index < maximumTargets;
                 ++index) {
                if (index > (std::numeric_limits<std::size_t>::max() -
                             vtable) / sizeof(std::uintptr_t)) {
                    error = "vtable target address arithmetic overflow";
                    capture.nativeRootShapeIdentityError = error;
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                std::uintptr_t target{};
                if (!ReadPointer(
                        vtable + index * sizeof(std::uintptr_t),
                        target)) {
                    error = "vtable target is unreadable";
                    capture.nativeRootShapeIdentityError = error;
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                if (target == 0u) {
                    terminationObserved = true;
                    capture.nativeRootShapeVtableTargets.push_back(
                        VtableTargetSummary{ 0u, "null" });
                    break;
                }
                const auto targetRva = collision_probe::NormalizeModuleRva(
                    module->base,
                    module->end,
                    target);
                if (!targetRva.valid) {
                    error = targetRva.error;
                    capture.nativeRootShapeIdentityError = error;
                    capture.status = CaptureStatus::unsupportedType;
                    return false;
                }
                const auto executable =
                    IsInRange(target, module->textBegin, module->textEnd) ||
                    IsInRange(
                        target,
                        module->writableTextBegin,
                        module->writableTextEnd);
                capture.nativeRootShapeVtableTargets.push_back(
                    VtableTargetSummary{
                        targetRva.rva,
                        executable ? "module-executable" :
                                     "module-non-executable",
                    });
                if (!executable) {
                    terminationObserved = true;
                    break;
                }
            }
            capture.nativeRootShapeVtableTargetsComplete =
                collision_probe::IsTerminatedVtablePrefix(
                    capture.nativeRootShapeVtableTargets.size(),
                    terminationObserved,
                    maximumTargets);
            if (capture.nativeRootShapeVtableTargets.empty()) {
                error = "native root vtable has no bounded targets";
                capture.nativeRootShapeIdentityError = error;
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRootShapeVtableDigest = VtableTargetDigest(
                capture.nativeRootShapeVtableTargets,
                capture.nativeRootShapeVtableTargetsComplete);
            if (!ParseMsvcRtti(
                    *module,
                    vtable,
                    capture,
                    error)) {
                capture.nativeRootShapeIdentityError = error;
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            return true;
        }

        std::string ObjectTypeName(const RE::NiObject* object)
        {
            if (!object || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(object),
                    sizeof(std::uintptr_t))) {
                return "<unreadable>";
            }
            const auto* rtti = object->GetRTTI();
            if (!rtti || !rtti->GetName()) {
                return "<unknown>";
            }
            const auto* name = rtti->GetName();
            constexpr std::size_t kMaximumTypeNameBytes = 128u;
            for (std::size_t length = 0u; length < kMaximumTypeNameBytes;
                 ++length) {
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(name + length),
                        sizeof(char))) {
                    return "<unreadable-type-name>";
                }
                if (name[length] == '\0') {
                    return std::string(name, length);
                }
            }
            return "<type-name-too-long>";
        }

        template <class T>
        bool CheckedArrayBytes(
            const RE::hkArray<T>& array,
            std::size_t& bytes,
            std::string& error)
        {
            const auto count = array.size();
            const auto capacity = array.capacity();
            if (count < 0 || capacity < 0 || count > capacity ||
                static_cast<std::size_t>(count) >
                    collision_probe::kMaximumArrayElements) {
                error = "native array count/capacity is invalid or exceeds limit";
                return false;
            }
            const auto elementCount = static_cast<std::size_t>(count);
            if (elementCount >
                std::numeric_limits<std::size_t>::max() / sizeof(T)) {
                error = "native array byte multiplication overflow";
                return false;
            }
            bytes = elementCount * sizeof(T);
            if (bytes > collision_probe::kMaximumArrayBytes) {
                error = "native array bytes exceed capture limit";
                return false;
            }
            if (bytes != 0u &&
                !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(array.data()), bytes)) {
                error = "native array storage is unreadable";
                return false;
            }
            return true;
        }

        template <class T>
        bool SummarizeArray(
            const RE::hkArray<T>& array,
            ArraySummary& output,
            std::size_t& aggregateBytes,
            std::string& error)
        {
            std::size_t bytes = 0u;
            if (!CheckedArrayBytes(array, bytes, error)) {
                return false;
            }
            if (aggregateBytes > collision_probe::kMaximumArrayBytes - bytes) {
                error = "aggregate native array bytes exceed capture limit";
                return false;
            }
            aggregateBytes += bytes;
            const auto count = array.size();
            const auto capacity = array.capacity();
            const auto* data = array.data();
            output.count = static_cast<std::uint32_t>(count);
            output.capacity = static_cast<std::uint32_t>(capacity);
            if (count == 0) {
                output.digest = collision_probe::Sha256Hex({});
            } else {
                output.digest = collision_probe::Sha256Hex(
                    std::as_bytes(std::span<const T>(
                        data, static_cast<std::size_t>(count))));
            }
            if (array.size() != count || array.capacity() != capacity ||
                array.data() != data) {
                error = "native array changed during capture";
                return false;
            }
            return true;
        }

        bool CaptureTransforms(
            const RE::hkpCompressedMeshShape& shape,
            CaptureRecord& capture,
            std::string& error)
        {
            const auto& array = shape.transforms;
            const auto count = array.size();
            std::size_t bytes = 0u;
            if (!CheckedArrayBytes(array, bytes, error)) {
                return false;
            }
            const auto* data = array.data();
            const auto capacity = array.capacity();
            if (bytes > collision_probe::kMaximumArrayBytes) {
                error = "native transform array bytes exceed capture limit";
                return false;
            }
            if (count < 0 || static_cast<std::size_t>(count) >
                    kMaximumDetailedElements) {
                error = "native transform array exceeds detailed capture limit";
                return false;
            }
            capture.transformValues.reserve(static_cast<std::size_t>(count));
            for (std::int32_t index = 0; index < count; ++index) {
                const auto& transform = data[index];
                TransformSummary value{};
                std::memcpy(
                    value.translation.data(),
                    std::addressof(transform.translation),
                    sizeof(value.translation));
                std::memcpy(
                    value.rotation.data(),
                    std::addressof(transform.rotation),
                    sizeof(value.rotation));
                std::memcpy(
                    value.scale.data(),
                    std::addressof(transform.scale),
                    sizeof(value.scale));
                capture.transformValues.push_back(value);
            }
            if (array.size() != count || array.capacity() != capacity ||
                array.data() != data) {
                error = "native transform array changed during capture";
                capture.status = CaptureStatus::mutation;
                return false;
            }
            return true;
        }

        bool CaptureChunks(
            const RE::hkpCompressedMeshShape& shape,
            CaptureRecord& capture,
            std::string& error)
        {
            const auto& array = shape.chunks;
            const auto count = array.size();
            std::size_t bytes = 0u;
            if (!CheckedArrayBytes(array, bytes, error)) {
                return false;
            }
            const auto* data = array.data();
            const auto capacity = array.capacity();
            if (bytes > collision_probe::kMaximumArrayBytes) {
                error = "native chunk array bytes exceed capture limit";
                return false;
            }
            if (count < 0 || static_cast<std::size_t>(count) >
                    kMaximumDetailedElements) {
                error = "native chunk array exceeds detailed capture limit";
                return false;
            }
            capture.chunkValues.reserve(static_cast<std::size_t>(count));
            for (std::int32_t index = 0; index < count; ++index) {
                const auto& chunk = data[index];
                capture.chunkValues.push_back(ChunkSummary{
                    chunk.transformIndex,
                    chunk.materialInfo,
                });
            }
            if (array.size() != count || array.capacity() != capacity ||
                array.data() != data) {
                error = "native chunk array changed during capture";
                capture.status = CaptureStatus::mutation;
                return false;
            }
            return true;
        }

        bool CaptureNativeShape(
            const RE::hkpCompressedMeshShape* shape,
            CaptureRecord& capture,
            std::string& error)
        {
            if (!shape) {
                error = "native MOPP child is not an exact compressed mesh shape";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!VtableMatchesAt(shape, RE::VTABLE_hkpCompressedMeshShape)) {
                error = "native MOPP child has an unsupported shape type";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(shape), sizeof(*shape))) {
                error = "native compressed mesh shape object is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            capture.compressedShapeType = "hkpCompressedMeshShape";
            std::size_t aggregateBytes = 0u;
            if (!SummarizeArray(
                    shape->materials,
                    capture.materials32,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->materials16,
                    capture.materials16,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->materials8,
                    capture.materials8,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->transforms,
                    capture.transforms,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->bigVertices,
                    capture.bigVertices,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->bigTriangles,
                    capture.bigTriangles,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->chunks,
                    capture.chunks,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->convexPieces,
                    capture.convexPieces,
                    aggregateBytes,
                    error) ||
                !CaptureTransforms(*shape, capture, error) ||
                !CaptureChunks(*shape, capture, error)) {
                if (capture.status == CaptureStatus::ready) {
                    capture.status = CaptureStatus::truncated;
                }
                return false;
            }
            return true;
        }

        bool CaptureMoppBytes(
            const RE::hkMoppBvTreeShapeBase* mopp,
            CaptureRecord& capture,
            std::string& error)
        {
            if (!mopp) {
                error = "native MOPP root is null";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(mopp), sizeof(*mopp))) {
                error = "native MOPP object is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            const auto* moppData = mopp->moppData;
            const auto moppSize = mopp->moppDataSize;
            if (moppSize == 0u ||
                moppSize > collision_probe::kMaximumMoppBytes ||
                !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(moppData), moppSize)) {
                error = "native MOPP data is unreadable or exceeds limit";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            std::vector<std::byte> copiedMopp(moppSize);
            std::memcpy(copiedMopp.data(), moppData, moppSize);
            if (mopp->moppData != moppData ||
                mopp->moppDataSize != moppSize) {
                error = "native MOPP data changed during capture";
                capture.status = CaptureStatus::mutation;
                return false;
            }
            capture.moppDataBytes = moppSize;
            capture.moppDigest = collision_probe::Sha256Hex(copiedMopp);
            std::memcpy(
                capture.moppCodeInfo.data(),
                std::addressof(mopp->codeInfoCopy),
                sizeof(capture.moppCodeInfo));
            return true;
        }

        bool CaptureCollisionChain(
            RE::NiAVObject* owner,
            RE::bhkCollisionObject* collision,
            CaptureRecord& capture,
            std::string& error)
        {
            if (!collision || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(collision),
                    sizeof(*collision))) {
                error = "collision wrapper is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            capture.collisionOwnerCount = 1u;
            capture.collisionObjectType = ObjectTypeName(collision);
            // CommonLibSSE-NG pins only these nine bhkNiCollisionObject flag
            // bits. The loader leaves other storage bits non-semantic across
            // fresh Demand processes, so retain only the declared enum mask.
            constexpr std::uint32_t kKnownCollisionFlagMask = 0xCFDu;
            capture.collisionFlags =
                collision->flags.underlying() & kKnownCollisionFlagMask;
            capture.collisionSceneObjectMatches =
                collision->sceneObject == owner;
            if (!capture.collisionSceneObjectMatches) {
                error = "collision wrapper scene owner disagrees with traversal owner";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            const auto captureNiTransform = [](
                const RE::NiTransform& transform,
                std::array<std::uint32_t, 9>& rotation,
                std::array<std::uint32_t, 3>& translation,
                std::uint32_t& scale) {
                static_assert(sizeof(transform.rotate) == sizeof(rotation));
                static_assert(sizeof(transform.translate) == sizeof(translation));
                std::memcpy(
                    rotation.data(),
                    std::addressof(transform.rotate),
                    sizeof(rotation));
                std::memcpy(
                    translation.data(),
                    std::addressof(transform.translate),
                    sizeof(translation));
                scale = std::bit_cast<std::uint32_t>(transform.scale);
            };
            captureNiTransform(
                owner->local,
                capture.collisionOwnerLocalRotationBits,
                capture.collisionOwnerLocalTranslationBits,
                capture.collisionOwnerLocalScaleBits);
            captureNiTransform(
                owner->world,
                capture.collisionOwnerWorldRotationBits,
                capture.collisionOwnerWorldTranslationBits,
                capture.collisionOwnerWorldScaleBits);
            capture.collisionOwnerTransformsPresent = true;

            auto* body = collision->GetRigidBody();
            if (!body) {
                error = "collision wrapper has no rigid-body wrapper";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.bodyWorldNull = true;
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(body), sizeof(*body))) {
                error = "rigid-body wrapper is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            capture.bodyType = ObjectTypeName(body);
            if (!body->referencedObject) {
                error = "rigid-body wrapper has no referenced native object";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            auto* referenced = body->referencedObject.get();
            if (!VtableMatchesAt(referenced, RE::VTABLE_hkpRigidBody) ||
                !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(referenced),
                    sizeof(RE::hkpRigidBody))) {
                error = "referenced native object is not exact hkpRigidBody";
                capture.status = VtableMatchesAt(
                                     referenced, RE::VTABLE_hkpRigidBody) ?
                                     CaptureStatus::unreadable :
                                     CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRigidVtableMatched = true;
            capture.nativeRigidType = "hkpRigidBody";
            const auto* nativeRigid = static_cast<const RE::hkpRigidBody*>(
                referenced);
            const auto& motionTransform =
                nativeRigid->motion.motionState.transform;
            static_assert(sizeof(RE::hkVector4) == 4u * sizeof(float));
            const std::array<const RE::hkVector4*, 3> columns{
                std::addressof(motionTransform.rotation.col0),
                std::addressof(motionTransform.rotation.col1),
                std::addressof(motionTransform.rotation.col2),
            };
            for (std::size_t column = 0u; column < columns.size(); ++column) {
                std::memcpy(
                    capture.nativeRigidMotionRotationBits.data() + column * 3u,
                    columns[column],
                    3u * sizeof(std::uint32_t));
            }
            std::memcpy(
                capture.nativeRigidMotionTranslationBits.data(),
                std::addressof(motionTransform.translation),
                sizeof(capture.nativeRigidMotionTranslationBits));
            capture.nativeRigidMotionTransformPresent = true;
            const auto& sweptTransform =
                nativeRigid->motion.motionState.sweptTransform;
            static_assert(sizeof(RE::hkQuaternion) == 4u * sizeof(float));
            std::memcpy(
                capture.nativeRigidMotionQuaternion0Bits.data(),
                std::addressof(sweptTransform.rotation0),
                sizeof(capture.nativeRigidMotionQuaternion0Bits));
            std::memcpy(
                capture.nativeRigidMotionQuaternion1Bits.data(),
                std::addressof(sweptTransform.rotation1),
                sizeof(capture.nativeRigidMotionQuaternion1Bits));
            capture.nativeRigidMotionQuaternionsPresent = true;
            capture.bodyWorldNull = nativeRigid->world == nullptr;
            capture.bodyUserDataNull = nativeRigid->userData == 0u;
            if (!capture.bodyWorldNull) {
                error = "native rigid body is already world-attached";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            const auto* rootShape = nativeRigid->collidable.shape;
            capture.nativeRootShapePresent = rootShape != nullptr;
            if (!rootShape || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(rootShape),
                    sizeof(RE::hkpShape))) {
                error = "native rigid body has no readable root shape";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRootShapeRuntimeType = static_cast<std::uint32_t>(
                rootShape->type);
            if (!CaptureShapeIdentity(rootShape, capture, error)) {
                return false;
            }
            if (capture.nativeRootShapeVtableMatch == "hkpCapsuleShape") {
                if (!VtableMatchesAt(rootShape, RE::VTABLE_hkpCapsuleShape) ||
                    !IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(rootShape),
                        sizeof(RE::hkpCapsuleShape))) {
                    error = "native capsule shape is unreadable or changed identity";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                const auto* capsule = static_cast<const RE::hkpCapsuleShape*>(
                    rootShape);
                const auto worldScale = RE::bhkWorld::GetWorldScale();
                const auto worldScaleInverse =
                    RE::bhkWorld::GetWorldScaleInverse();
                if (!std::isfinite(capsule->radius) ||
                    !std::isfinite(worldScale) ||
                    !std::isfinite(worldScaleInverse) ||
                    worldScale <= 0.0F || worldScaleInverse <= 0.0F) {
                    error = "native capsule or world scale contains an invalid scalar";
                    capture.status = CaptureStatus::unsupportedType;
                    return false;
                }
                const auto captureVectorBits = [](const RE::hkVector4& value) {
                    std::array<std::uint32_t, 4> bits{};
                    static_assert(sizeof(bits) == sizeof(value));
                    std::memcpy(bits.data(), std::addressof(value), sizeof(bits));
                    return bits;
                };
                capture.nativeRootShapeType = "hkpCapsuleShape";
                capture.nativeCapsuleFieldsPresent = true;
                capture.nativeCapsuleRadiusBits =
                    std::bit_cast<std::uint32_t>(capsule->radius);
                capture.nativeCapsuleVertexABits =
                    captureVectorBits(capsule->vertexA);
                capture.nativeCapsuleVertexBBits =
                    captureVectorBits(capsule->vertexB);
                RE::hkTransform identityTransform{};
                identityTransform.rotation.col0.quad =
                    _mm_setr_ps(1.0F, 0.0F, 0.0F, 0.0F);
                identityTransform.rotation.col1.quad =
                    _mm_setr_ps(0.0F, 1.0F, 0.0F, 0.0F);
                identityTransform.rotation.col2.quad =
                    _mm_setr_ps(0.0F, 0.0F, 1.0F, 0.0F);
                identityTransform.translation.quad = _mm_setzero_ps();
                const auto quietNaN =
                    std::numeric_limits<float>::quiet_NaN();
                RE::hkAabb identityAabb{
                    RE::hkVector4(quietNaN), RE::hkVector4(quietNaN) };
                RE::hkAabb motionAabb{
                    RE::hkVector4(quietNaN), RE::hkVector4(quietNaN) };
                constexpr float kAabbTolerance = 0.0F;
                capsule->GetAabbImpl(
                    identityTransform, kAabbTolerance, identityAabb);
                capsule->GetAabbImpl(
                    motionTransform, kAabbTolerance, motionAabb);
                const auto captureAabbVectorBits = [](
                    const RE::hkVector4& value) {
                    std::array<std::uint32_t, 3> bits{};
                    std::memcpy(
                        bits.data(), std::addressof(value), sizeof(bits));
                    return bits;
                };
                capture.nativeCapsuleAabbToleranceBits =
                    std::bit_cast<std::uint32_t>(kAabbTolerance);
                capture.nativeCapsuleIdentityAabbMinBits =
                    captureAabbVectorBits(identityAabb.min);
                capture.nativeCapsuleIdentityAabbMaxBits =
                    captureAabbVectorBits(identityAabb.max);
                capture.nativeCapsuleMotionAabbMinBits =
                    captureAabbVectorBits(motionAabb.min);
                capture.nativeCapsuleMotionAabbMaxBits =
                    captureAabbVectorBits(motionAabb.max);
                capture.nativeCapsuleAabbsPresent = true;
                RE::hkTransform distinguishingTransform{};
                const auto& distinguishingRotation =
                    collision_probe::kCapsuleDistinguishingRotationBits;
                const auto& distinguishingTranslation =
                    collision_probe::kCapsuleDistinguishingTranslationBits;
                const auto makeVector = [](
                    std::uint32_t x,
                    std::uint32_t y,
                    std::uint32_t z) {
                    return _mm_setr_ps(
                        std::bit_cast<float>(x),
                        std::bit_cast<float>(y),
                        std::bit_cast<float>(z),
                        0.0F);
                };
                distinguishingTransform.rotation.col0.quad = makeVector(
                    distinguishingRotation[0],
                    distinguishingRotation[1],
                    distinguishingRotation[2]);
                distinguishingTransform.rotation.col1.quad = makeVector(
                    distinguishingRotation[3],
                    distinguishingRotation[4],
                    distinguishingRotation[5]);
                distinguishingTransform.rotation.col2.quad = makeVector(
                    distinguishingRotation[6],
                    distinguishingRotation[7],
                    distinguishingRotation[8]);
                distinguishingTransform.translation.quad = makeVector(
                    distinguishingTranslation[0],
                    distinguishingTranslation[1],
                    distinguishingTranslation[2]);
                RE::hkAabb distinguishingAabb{
                    RE::hkVector4(quietNaN), RE::hkVector4(quietNaN) };
                capsule->GetAabbImpl(
                    distinguishingTransform,
                    kAabbTolerance,
                    distinguishingAabb);
                capture.nativeCapsuleDistinguishingRotationBits =
                    distinguishingRotation;
                capture.nativeCapsuleDistinguishingTranslationBits =
                    distinguishingTranslation;
                capture.nativeCapsuleDistinguishingAabbMinBits =
                    captureAabbVectorBits(distinguishingAabb.min);
                capture.nativeCapsuleDistinguishingAabbMaxBits =
                    captureAabbVectorBits(distinguishingAabb.max);
                capture.nativeCapsuleDistinguishingAabbPresent = true;
                capture.nativeCapsuleRayFromBits =
                    collision_probe::kCapsuleRayFromBits;
                capture.nativeCapsuleRayToBits =
                    collision_probe::kCapsuleRayToBits;
                capture.nativeCapsuleRayInitialFractionBits =
                    collision_probe::kCapsuleRayInitialFractionBits;
                const auto module = AuditedModuleBounds();
                std::uintptr_t rayTarget{};
                if (!module || !ReadVtableSlot(rootShape, 8u, rayTarget) ||
                    !(IsInRange(
                          rayTarget, module->textBegin, module->textEnd) ||
                      IsInRange(
                          rayTarget,
                          module->writableTextBegin,
                          module->writableTextEnd))) {
                    error = "native capsule CastRay slot is unavailable";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                std::string rayCodeError;
                if (!CaptureLoadedCodeRange(
                        rayTarget,
                        *module,
                        capture,
                        "capsule-cast-ray",
                        rayCodeError)) {
                    error = "native capsule CastRay code range is unavailable: " +
                        rayCodeError;
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                // The audited native function's complete private unwind range
                // establishes its actual Skyrim ABI: hkBool is returned via a
                // one-byte hidden buffer in RDX, followed by input in R8 and
                // output in R9. CommonLibSSE-NG 3.6.0 declares C++ bool and
                // therefore cannot be called directly without shifting args.
                using NativeCapsuleCastRay = void(
                    *)(
                        const RE::hkpCapsuleShape*,
                        std::uint8_t*,
                        const RE::hkpShapeRayCastInput&,
                        RE::hkpShapeRayCastOutput&);
                const auto castRay = reinterpret_cast<NativeCapsuleCastRay>(
                    rayTarget);
                for (std::size_t rayIndex = 0u;
                     rayIndex < capture.nativeCapsuleRayHitBits.size();
                     ++rayIndex) {
                    const auto inputOffset = rayIndex * 3u;
                    RE::hkpShapeRayCastInput rayInput{};
                    rayInput.from.quad = makeVector(
                        capture.nativeCapsuleRayFromBits[inputOffset],
                        capture.nativeCapsuleRayFromBits[inputOffset + 1u],
                        capture.nativeCapsuleRayFromBits[inputOffset + 2u]);
                    rayInput.to.quad = makeVector(
                        capture.nativeCapsuleRayToBits[inputOffset],
                        capture.nativeCapsuleRayToBits[inputOffset + 1u],
                        capture.nativeCapsuleRayToBits[inputOffset + 2u]);
                    RE::hkpShapeRayCastOutput rayOutput{};
                    rayOutput.normal = RE::hkVector4(quietNaN);
                    rayOutput.hitFraction = std::bit_cast<float>(
                        capture.nativeCapsuleRayInitialFractionBits[rayIndex]);
                    rayOutput.extraInfo = -1;
                    rayOutput.shapeKey = RE::HK_INVALID_SHAPE_KEY;
                    std::ranges::fill(
                        rayOutput.shapeKeys, RE::HK_INVALID_SHAPE_KEY);
                    rayOutput.shapeKeyIndex = 0;
                    rayOutput.pad1C = 0;
                    rayOutput.pad44 = 0;
                    rayOutput.pad48 = 0;
                    std::uint8_t nativeHit{ 0xA5u };
                    castRay(capsule, &nativeHit, rayInput, rayOutput);
                    if (nativeHit > 1u) {
                        error = "native capsule CastRay returned malformed hkBool";
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    capture.nativeCapsuleRayHitBits[rayIndex] =
                        nativeHit != 0u ? 1u : 0u;
                    std::memcpy(
                        capture.nativeCapsuleRayNormalBits.data() + inputOffset,
                        std::addressof(rayOutput.normal),
                        3u * sizeof(std::uint32_t));
                    capture.nativeCapsuleRayFractionBits[rayIndex] =
                        std::bit_cast<std::uint32_t>(rayOutput.hitFraction);
                    capture.nativeCapsuleRayExtraInfoBits[rayIndex] =
                        std::bit_cast<std::uint32_t>(rayOutput.extraInfo);
                    capture.nativeCapsuleRayShapeKeyBits[rayIndex] =
                        rayOutput.shapeKey;
                    std::memcpy(
                        capture.nativeCapsuleRayHierarchyKeyBits.data() +
                            rayIndex * RE::hkpShapeRayCastOutput::kMaxHierarchyDepth,
                        rayOutput.shapeKeys,
                        RE::hkpShapeRayCastOutput::kMaxHierarchyDepth *
                            sizeof(std::uint32_t));
                    capture.nativeCapsuleRayHierarchyIndexBits[rayIndex] =
                        std::bit_cast<std::uint32_t>(
                            rayOutput.shapeKeyIndex);
                }
                if (nativeRigid->world != nullptr ||
                    nativeRigid->collidable.shape != rootShape ||
                    !VtableMatchesAt(rootShape, RE::VTABLE_hkpCapsuleShape) ||
                    capture.nativeCapsuleRadiusBits !=
                        std::bit_cast<std::uint32_t>(capsule->radius) ||
                    capture.nativeCapsuleVertexABits !=
                        captureVectorBits(capsule->vertexA) ||
                    capture.nativeCapsuleVertexBBits !=
                        captureVectorBits(capsule->vertexB)) {
                    error = "native capsule/body changed during local ray capture";
                    capture.status = CaptureStatus::mutation;
                    return false;
                }
                if (capture.modelPath ==
                        collision_probe::kCapsulePine04FixturePath ||
                    g_privateSetRotationTraceDiscriminator ||
                    g_privateSetRotationM00Discriminator ||
                    (g_privateSetRotationBranchTriad &&
                     g_privateSetRotationBranch != "control")) {
                    auto* mutableRigid = const_cast<RE::hkpRigidBody*>(
                        nativeRigid);
                    auto* mutableMotion = static_cast<RE::hkpMotion*>(
                        std::addressof(mutableRigid->motion));
                    const auto originalUserData = nativeRigid->userData;
                    const auto module = AuditedModuleBounds();
                    std::uintptr_t setRotationTarget{};
                    if (!module ||
                        !ReadVtableSlot(
                            mutableMotion, 0x0Du, setRotationTarget) ||
                        !(IsInRange(
                              setRotationTarget,
                              module->textBegin,
                              module->textEnd) ||
                          IsInRange(
                              setRotationTarget,
                              module->writableTextBegin,
                              module->writableTextEnd))) {
                        error = "native motion SetRotation slot is unavailable";
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    if (!CaptureDirectJumpResolvedCodeRange(
                            setRotationTarget,
                            *module,
                            capture,
                            error)) {
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    if (!CaptureSetRotationQuaternionHelper(
                            *module,
                            capture,
                            error)) {
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    if (g_privateSetRotationExperiment &&
                        !CaptureSetRotationConstantOperands(
                            *module,
                            capture,
                            error)) {
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    using NativeSetRotation = void (*)(
                        RE::hkpMotion*, const RE::hkQuaternion&);
                    const auto setRotation =
                        reinterpret_cast<NativeSetRotation>(
                            setRotationTarget);
                    const auto captureResetState = [
                        &motionTransform,
                        &sweptTransform](
                        std::array<std::uint32_t, 9>& rotationBits,
                        std::array<std::uint32_t, 4>& quaternion0Bits,
                        std::array<std::uint32_t, 4>& quaternion1Bits) {
                        const std::array<const RE::hkVector4*, 3>
                            resetColumns{
                                std::addressof(
                                    motionTransform.rotation.col0),
                                std::addressof(
                                    motionTransform.rotation.col1),
                                std::addressof(
                                    motionTransform.rotation.col2),
                            };
                        for (std::size_t column = 0u;
                             column < resetColumns.size(); ++column) {
                            std::memcpy(
                                rotationBits.data() + column * 3u,
                                resetColumns[column],
                                3u * sizeof(std::uint32_t));
                        }
                        std::memcpy(
                            quaternion0Bits.data(),
                            std::addressof(sweptTransform.rotation0),
                            sizeof(quaternion0Bits));
                        std::memcpy(
                            quaternion1Bits.data(),
                            std::addressof(sweptTransform.rotation1),
                            sizeof(quaternion1Bits));
                    };
                    const auto captureOutputMatrix =
                        [&motionTransform](
                            std::array<std::uint32_t, 12>& matrixBits) {
                            const std::array<const RE::hkVector4*, 3>
                                outputColumns{
                                    std::addressof(
                                        motionTransform.rotation.col0),
                                    std::addressof(
                                        motionTransform.rotation.col1),
                                    std::addressof(
                                        motionTransform.rotation.col2),
                                };
                            for (std::size_t column = 0u;
                                 column < outputColumns.size(); ++column) {
                                std::memcpy(
                                    matrixBits.data() + column * 4u,
                                    outputColumns[column],
                                    4u * sizeof(std::uint32_t));
                            }
                        };
                    const auto motionInvariantsHold = [&]() {
                        std::array<std::uint32_t, 3> translationBits{};
                        std::memcpy(
                            translationBits.data(),
                            std::addressof(motionTransform.translation),
                            sizeof(translationBits));
                        return translationBits ==
                                capture.nativeRigidMotionTranslationBits &&
                            nativeRigid->world == nullptr &&
                            nativeRigid->userData == originalUserData &&
                            nativeRigid->collidable.shape == rootShape &&
                                VtableMatchesAt(
                                rootShape, RE::VTABLE_hkpCapsuleShape);
                    };
                    const auto invokeSetRotation = [&](const RE::hkQuaternion& rotation,
                                                       std::uint32_t* pre,
                                                       std::uint32_t* post) {
                        if (pre != nullptr && post != nullptr) {
                            *pre = _mm_getcsr();
                            setRotation(mutableMotion, rotation);
                            *post = _mm_getcsr();
                        } else {
                            setRotation(mutableMotion, rotation);
                        }
                    };
                    RE::hkQuaternion identityRotation{};
                    identityRotation.vec.quad =
                        _mm_setr_ps(0.0F, 0.0F, 0.0F, 1.0F);
                    RE::hkQuaternion originalRotation{};
                    std::memcpy(
                        std::addressof(originalRotation),
                        capture.nativeRigidMotionQuaternion0Bits.data(),
                        sizeof(originalRotation));
                    if (g_privateSetRotationExperiment) {
                        capture.nativeRigidMotionSetRotationMxcsrPresent = true;
                        capture.nativeRigidMotionSetRotationMxcsrObservationKind =
                            "verified-set-rotation-mxcsr-owner-thread";
                        captureOutputMatrix(
                            capture.nativeRigidMotionSetRotationExperimentOriginalMatrixBits);
                    }
                    invokeSetRotation(
                        identityRotation,
                        g_privateSetRotationExperiment ?
                            &capture.nativeRigidMotionSetRotationMxcsrBoundaryPre[0] :
                            nullptr,
                        g_privateSetRotationExperiment ?
                            &capture.nativeRigidMotionSetRotationMxcsrBoundaryPost[0] :
                            nullptr);
                    captureResetState(
                        capture.nativeRigidMotionIdentityResetRotationBits,
                        capture.nativeRigidMotionIdentityResetQuaternion0Bits,
                        capture.nativeRigidMotionIdentityResetQuaternion1Bits);
                    invokeSetRotation(
                        originalRotation,
                        g_privateSetRotationExperiment ?
                            &capture.nativeRigidMotionSetRotationMxcsrBoundaryPre[1] :
                            nullptr,
                        g_privateSetRotationExperiment ?
                            &capture.nativeRigidMotionSetRotationMxcsrBoundaryPost[1] :
                            nullptr);
                    captureResetState(
                        capture.nativeRigidMotionRestoredRotationBits,
                        capture.nativeRigidMotionRestoredQuaternion0Bits,
                        capture.nativeRigidMotionRestoredQuaternion1Bits);
                    if (g_privateSetRotationExperiment) {
                        captureOutputMatrix(
                            capture.nativeRigidMotionSetRotationExperimentRestoredMatrixBits);
                    }
                    if (!motionInvariantsHold()) {
                        error = "native rigid body changed outside rotation reset";
                        capture.status = CaptureStatus::mutation;
                        return false;
                    }
                    if (g_privateSetRotationExperiment) {
                        const auto originalCorpusBegin =
                            collision_probe::kSetRotationExperimentInputQuaternionBits.begin() +
                            4u *
                                collision_probe::kSetRotationExperimentQuaternionLaneCount;
                        if (!g_privateSetRotationTraceDiscriminator &&
                            !g_privateSetRotationM00Discriminator &&
                            !g_privateSetRotationBranchTriad &&
                            !std::equal(
                                originalCorpusBegin,
                                originalCorpusBegin +
                                    collision_probe::kSetRotationExperimentQuaternionLaneCount,
                                capture.nativeRigidMotionQuaternion0Bits.begin())) {
                            error =
                                "pine04 original quaternion is outside the pinned experiment corpus";
                            capture.status = CaptureStatus::unsupportedType;
                            return false;
                        }
                        capture.nativeRigidMotionSetRotationExperimentPresent =
                            true;
                        capture.nativeRigidMotionSetRotationTraceDiscriminatorPresent =
                            g_privateSetRotationTraceDiscriminator;
                        capture.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind =
                            g_privateSetRotationTraceDiscriminator ?
                                "verified-trace-positive-owner-rotation" :
                                "";
                        capture.nativeRigidMotionSetRotationM00DiscriminatorPresent =
                            g_privateSetRotationM00Discriminator;
                        capture.nativeRigidMotionSetRotationM00DiscriminatorObservationKind =
                            g_privateSetRotationM00Discriminator ?
                                std::string(
                                    collision_probe::kControlledM00ObservationKind) :
                                "";
                        capture.nativeRigidMotionSetRotationBranchTriadPresent =
                            g_privateSetRotationBranchTriad;
                        capture.nativeRigidMotionSetRotationBranchTriadRole =
                            g_privateSetRotationBranchRole;
                        // The CLI uses the explicit ``control`` selector, but
                        // the native envelope reserves an absent branch
                        // marker for that final stock control.  Keep the
                        // transport selector closed while emitting the
                        // contract's canonical absence representation.
                        const auto emittedBranch =
                            g_privateSetRotationBranch == "control" ?
                                std::string{} : g_privateSetRotationBranch;
                        capture.nativeRigidMotionSetRotationBranchTriadBranch =
                            emittedBranch;
                        if (!emittedBranch.empty()) {
                            capture.nativeRigidMotionSetRotationBranchTriadObservationKind =
                                "verified-schema25-largest-diagonal-" +
                                emittedBranch + "-owner-rotation";
                            capture.nativeRigidMotionSetRotationBranchTriadMatrixBits =
                                capture.collisionOwnerWorldRotationBits;
                        }
                        capture.nativeRigidMotionSetRotationExperimentObservationKind =
                            "verified-set-rotation-output";
                        capture.nativeRigidMotionSetRotationExperimentSampleCount =
                            static_cast<std::uint32_t>(
                                collision_probe::kSetRotationExperimentSampleCount);
                        capture.nativeRigidMotionSetRotationExperimentInputQuaternionBits =
                            collision_probe::kSetRotationExperimentInputQuaternionBits;
                        capture.nativeRigidMotionSetRotationRangeNonaliasPresent = true;
                        capture.nativeRigidMotionSetRotationRangeNonaliasObservationKind =
                            std::string(
                                collision_probe::kSetRotationRangeNonaliasObservationKind);
                        capture.nativeRigidMotionSetRotationRangeNonaliasSampleCount =
                            static_cast<std::uint32_t>(
                                collision_probe::kSetRotationExperimentSampleCount);
                        capture.nativeRigidMotionSetRotationRangeNonaliasSourceRangeBytes =
                            static_cast<std::uint32_t>(
                                collision_probe::kSetRotationSourceRangeBytes);
                        capture.nativeRigidMotionSetRotationRangeNonaliasDestinationRangeBytes =
                            static_cast<std::uint32_t>(
                                collision_probe::kSetRotationDestinationRangeBytes);
#if defined(_WIN32)
                        bool abiObserverInstalled = false;
                        if (g_privateSetRotationAbiObserver) {
                            const auto admission =
                                restorable_context_hook::RuntimeObserverInstallGate(
                                    nullptr,
                                    nullptr);
                            if (!admission) {
                                error = "ABI observer admission rejected: ";
                                error += AbiObserverFailureReasonName(
                                    admission.reason);
                                capture.status = CaptureStatus::unreadable;
                                return false;
                            }
                            if ((g_abiObserver &&
                                 g_abiObserver->State() !=
                                     restorable_context_hook::TransactionState::disarmed) ||
                                (g_abiObserverState &&
                                 g_abiObserverState->capture != nullptr)) {
                                error =
                                    "previous ABI observer is not safely retired";
                                capture.status = CaptureStatus::unreadable;
                                return false;
                            }
                            g_abiObserver.reset();
                            g_abiObserverState.reset();
                            g_abiQuiescence = {};
                            g_abiMemory = {};
                            g_abiMemoryState = {};
                            const auto exactRange = [&](std::string_view role,
                                                         std::uint64_t target,
                                                         std::uint64_t begin,
                                                         std::uint64_t end,
                                                         std::uint32_t size,
                                                         std::string_view digest) {
                                return std::ranges::count_if(
                                           capture.nativeRootShapeCodeRanges,
                                           [&](const auto& range) {
                                               return range.role == role &&
                                                   range.targetRva == target &&
                                                   range.beginRva == begin &&
                                                   range.endRva == end &&
                                                   range.size == size &&
                                                   range.digest == digest;
                                           }) == 1;
                            };
                            if (!exactRange(
                                    "motion-set-rotation",
                                    kSetRotationImplementationRva,
                                    kSetRotationImplementationRva,
                                    kSetRotationImplementationEndRva,
                                    139u,
                                    kSetRotationImplementationDigest) ||
                                !exactRange(
                                    "motion-set-rotation-quaternion-helper",
                                    kSetRotationQuaternionHelperRva,
                                    kSetRotationQuaternionHelperRva,
                                    0x0A89C07u,
                                    151u,
                                    kSetRotationQuaternionHelperDigest) ||
                                capture.nativeRigidMotionSetRotationResolvedRva !=
                                    kSetRotationImplementationRva ||
                                capture.nativeRigidMotionSetRotationQuaternionHelperRva !=
                                    kSetRotationQuaternionHelperRva ||
                                capture.nativeRigidMotionSetRotationQuaternionHelperCallRva !=
                                    kSetRotationQuaternionHelperCallRva ||
                                kSetRotationPostCallRva <=
                                    kSetRotationImplementationRva ||
                                kSetRotationPostCallRva >=
                                    kSetRotationImplementationEndRva) {
                                error =
                                    "ABI observer static SetRotation identity is not exact";
                                capture.status = CaptureStatus::unreadable;
                                return false;
                            }
                            std::vector<std::byte> finalSourceBytes;
                            std::vector<std::byte> helperSourceBytes;
                            if (!VerifyAbiObserverSourceSnapshot(
                                    *module,
                                    capture,
                                    kSetRotationImplementationRva,
                                    "motion-set-rotation",
                                    finalSourceBytes,
                                    error) ||
                                !VerifyAbiObserverSourceSnapshot(
                                    *module,
                                    capture,
                                    kSetRotationQuaternionHelperRva,
                                    "motion-set-rotation-quaternion-helper",
                                    helperSourceBytes,
                                    error)) {
                                capture.status = CaptureStatus::unreadable;
                                return false;
                            }
                            const auto finalScan = refr_control_flow::Scan(
                                std::span<const std::byte>(
                                    finalSourceBytes.data(),
                                    finalSourceBytes.size()));
                            if (module->base > UINTPTR_MAX -
                                kSetRotationImplementationRva ||
                                module->base > UINTPTR_MAX -
                                    kSetRotationQuaternionHelperRva ||
                                module->base > UINTPTR_MAX -
                                    kSetRotationQuaternionHelperCallRva) {
                                error = "ABI observer source RVA overflows module address";
                                capture.status = CaptureStatus::unreadable;
                                return false;
                            }
                            std::size_t exactHelperCallCount = 0u;
                            const auto finalBegin = module->base +
                                kSetRotationImplementationRva;
                            for (const auto& call : finalScan.directCalls) {
                                const auto destination =
                                    refr_control_flow::AddSignedAddress(
                                        finalBegin,
                                        call.destinationOffset);
                                const auto callAddress =
                                    refr_control_flow::AddSignedAddress(
                                        finalBegin,
                                        static_cast<std::int64_t>(call.offset));
                                if (destination && callAddress &&
                                    *destination == module->base +
                                        kSetRotationQuaternionHelperRva &&
                                    *callAddress == module->base +
                                        kSetRotationQuaternionHelperCallRva) {
                                    ++exactHelperCallCount;
                                }
                            }
                            if (!finalScan.complete || finalScan.unsafe ||
                                exactHelperCallCount != 1u) {
                                error =
                                    "ABI observer direct helper call snapshot changed";
                                capture.status = CaptureStatus::unreadable;
                                return false;
                            }
                            std::array<restorable_context_hook::SiteSnapshot, 2u>
                                abiSites{};
                            if (!BuildAbiObserverSiteSnapshot(
                                    *module,
                                    kSetRotationQuaternionHelperRva,
                                    kSetRotationPostCallRva,
                                    "helper-entry",
                                    abiSites[0],
                                    error) ||
                                !BuildAbiObserverSiteSnapshot(
                                    *module,
                                    kSetRotationPostCallRva,
                                    0u,
                                    "post-call",
                                    abiSites[1],
                                    error)) {
                                capture.status = CaptureStatus::unreadable;
                                return false;
                            }
                            g_abiObserverState.emplace();
                            g_abiObserverState->capture = &capture;
                            g_abiObserverState->motionAddress = reinterpret_cast<std::uintptr_t>(
                                mutableMotion);
                            g_abiObserverState->entrySiteRva = kSetRotationQuaternionHelperRva;
                            g_abiObserverState->postSiteRva = kSetRotationPostCallRva;
                            g_abiObserverState->expectedReturnRva = kSetRotationPostCallRva;
                            g_abiObserverState->patchRanges = {
                                restorable_context_hook::PatchRange{
                                    abiSites[0].patchAddress,
                                    abiSites[0].patchSize },
                                restorable_context_hook::PatchRange{
                                    abiSites[1].patchAddress,
                                    abiSites[1].patchSize } };
                            g_abiObserver.emplace(
                                static_cast<std::uintptr_t>(GetCurrentThreadId()),
                                &AbiObserverCallback,
                                std::addressof(*g_abiObserverState));
                            g_abiMemoryState.module = *module;
                            g_abiMemoryState.capture = &capture;
                            g_abiMemoryState.verifyPristineSource = true;
                            g_abiMemoryState.backend =
                                restorable_context_hook::WindowsContextObserver::
                                    DefaultMemoryAccess(g_abiQuiescence);
                            g_abiMemory = restorable_context_hook::MemoryAccess{
                                &AbiObserverRead,
                                &AbiObserverWrite,
                                &AbiObserverFlush,
                                &AbiObserverBeginQuiescence,
                                &AbiObserverEndQuiescence,
                                &g_abiMemoryState };
                            const auto installResult = g_abiObserver->Install(
                                abiSites,
                                g_abiMemory);
                            if (!installResult) {
                                error =
                                    "ABI observer installation was rejected: " +
                                    std::to_string(
                                        static_cast<unsigned>(installResult.reason));
                                g_abiObserverState->capture = nullptr;
                                g_abiMemoryState.capture = nullptr;
                                const auto installState = g_abiObserver->State();
                                if (installState ==
                                        restorable_context_hook::TransactionState::idle ||
                                    installState ==
                                        restorable_context_hook::TransactionState::disarmed) {
                                    g_abiObserver.reset();
                                    g_abiObserverState.reset();
                                    g_abiQuiescence = {};
                                    g_abiMemory = {};
                                    g_abiMemoryState = {};
                                }
                                capture.status = CaptureStatus::unreadable;
                                return false;
                            }
                            abiObserverInstalled = true;
                            g_abiMemoryState.verifyPristineSource = false;
                            capture.nativeRigidMotionSetRotationAbiObserverPresent =
                                true;
                            capture.nativeRigidMotionSetRotationAbiObserverObservationKind =
                                "verified-set-rotation-helper-entry-exit";
                            capture.nativeRigidMotionSetRotationAbiObserverSampleCount =
                                static_cast<std::uint32_t>(
                                    collision_probe::kSetRotationAbiObserverSampleCount);
                            capture.nativeRigidMotionSetRotationAbiObserverEntrySiteRva =
                                kSetRotationQuaternionHelperRva;
                            capture.nativeRigidMotionSetRotationAbiObserverPostSiteRva =
                                kSetRotationPostCallRva;
                            capture.nativeRigidMotionSetRotationAbiObserverExpectedReturnRva =
                                kSetRotationPostCallRva;
                        }
#endif
                        const auto observeRangeNonalias =
                            [&capture](const void* sourceAddress,
                                       const std::size_t sourceBytes,
                                       const void* destinationAddress,
                                       const std::size_t destinationBytes,
                                       const bool preCall) {
                                const auto sourceBegin = reinterpret_cast<std::uintptr_t>(
                                    sourceAddress);
                                const auto destinationBegin = reinterpret_cast<std::uintptr_t>(
                                    destinationAddress);
                                const auto endOf = [](const std::uintptr_t begin,
                                                      const std::size_t bytes,
                                                      std::uintptr_t& end) {
                                    if (bytes >
                                        std::numeric_limits<std::uintptr_t>::max() - begin) {
                                        return false;
                                    }
                                    end = begin + bytes;
                                    return true;
                                };
                                std::uintptr_t sourceEnd = 0u;
                                std::uintptr_t destinationEnd = 0u;
                                if (!endOf(sourceBegin, sourceBytes, sourceEnd) ||
                                    !endOf(destinationBegin, destinationBytes,
                                           destinationEnd)) {
                                    ++capture.nativeRigidMotionSetRotationRangeNonaliasOverflowRejectCount;
                                    ++capture.nativeRigidMotionSetRotationRangeNonaliasRefusalCount;
                                    return false;
                                }
                                if (sourceBegin < destinationEnd &&
                                    destinationBegin < sourceEnd) {
                                    ++capture.nativeRigidMotionSetRotationRangeNonaliasOverlapRejectCount;
                                    ++capture.nativeRigidMotionSetRotationRangeNonaliasRefusalCount;
                                    return false;
                                }
                                if (preCall) {
                                    ++capture.nativeRigidMotionSetRotationRangeNonaliasPreAcceptedCount;
                                } else {
                                    ++capture.nativeRigidMotionSetRotationRangeNonaliasPostAcceptedCount;
                                }
                                return true;
                            };
                        bool experimentValid = true;
                        if (sizeof(RE::hkQuaternion) !=
                                collision_probe::kSetRotationSourceRangeBytes ||
                            sizeof(motionTransform.rotation) !=
                                collision_probe::kSetRotationDestinationRangeBytes) {
                            ++capture.nativeRigidMotionSetRotationRangeNonaliasRefusalCount;
                            experimentValid = false;
                        }
                        for (std::size_t sample = 0u;
                             sample <
                                 collision_probe::kSetRotationExperimentSampleCount;
                             ++sample) {
                            // Re-establish a common known state before each
                            // corpus input so no sample inherits arithmetic
                            // state from its predecessor.
                            invokeSetRotation(
                                identityRotation,
                                &capture.nativeRigidMotionSetRotationMxcsrIdentityResetPre[sample],
                                &capture.nativeRigidMotionSetRotationMxcsrIdentityResetPost[sample]);
                            experimentValid = experimentValid &&
                                motionInvariantsHold();
                            if (!experimentValid) {
                                break;
                            }
                            RE::hkQuaternion experimentInput{};
                            std::memcpy(
                                std::addressof(experimentInput),
                                capture.nativeRigidMotionSetRotationExperimentInputQuaternionBits.data() +
                                    sample * collision_probe::kSetRotationExperimentQuaternionLaneCount,
                                sizeof(experimentInput));
#if defined(_WIN32)
                            if (g_privateSetRotationAbiObserver) {
                                g_abiObserverState->currentSample = sample;
                                g_abiObserverState->entryCaptured = false;
                                g_abiObserverState->postCaptured = false;
                                g_abiObserverState->inputAddress = reinterpret_cast<std::uintptr_t>(
                                    std::addressof(experimentInput));
                            }
#endif
                            experimentValid = observeRangeNonalias(
                                std::addressof(experimentInput),
                                sizeof(experimentInput),
                                std::addressof(motionTransform.rotation),
                                sizeof(motionTransform.rotation),
                                true);
                            if (experimentValid) {
                                invokeSetRotation(
                                    experimentInput,
                                    &capture.nativeRigidMotionSetRotationMxcsrSamplePre[sample],
                                    &capture.nativeRigidMotionSetRotationMxcsrSamplePost[sample]);
                                experimentValid = observeRangeNonalias(
                                    std::addressof(experimentInput),
                                    sizeof(experimentInput),
                                    std::addressof(motionTransform.rotation),
                                    sizeof(motionTransform.rotation),
                                    false);
                            }
#if defined(_WIN32)
                            if (g_privateSetRotationAbiObserver) {
                                g_abiObserverState->currentSample = kInvalidAbiObserverSample;
                                experimentValid = experimentValid &&
                                    g_abiObserverState->entryCaptured &&
                                    g_abiObserverState->postCaptured;
                            }
#endif
                            auto* output =
                                capture.nativeRigidMotionSetRotationExperimentOutputMatrixBits.data() +
                                sample * collision_probe::kSetRotationExperimentMatrixLaneCount;
                            auto* outputTranslation =
                                capture.nativeRigidMotionSetRotationExperimentOutputTranslationBits.data() +
                                sample * 3u;
                            std::array<std::uint32_t, 12> outputMatrix{};
                            captureOutputMatrix(outputMatrix);
                            std::copy(outputMatrix.begin(), outputMatrix.end(), output);
                            std::memcpy(
                                outputTranslation,
                                std::addressof(motionTransform.translation),
                                3u * sizeof(std::uint32_t));
                            experimentValid = experimentValid &&
                                std::ranges::all_of(
                                    outputMatrix,
                                    [](std::uint32_t bits) {
                                        return std::isfinite(
                                            std::bit_cast<float>(bits));
                                    }) &&
                                motionInvariantsHold();
                            if (!experimentValid) {
                                break;
                            }
                        }
                        // Restoration is unconditional after the last
                        // observation, including a malformed output path.
                        invokeSetRotation(
                            originalRotation,
                            &capture.nativeRigidMotionSetRotationMxcsrBoundaryPre[2],
                            &capture.nativeRigidMotionSetRotationMxcsrBoundaryPost[2]);
                        captureResetState(
                            capture.nativeRigidMotionRestoredRotationBits,
                            capture.nativeRigidMotionRestoredQuaternion0Bits,
                            capture.nativeRigidMotionRestoredQuaternion1Bits);
                        captureOutputMatrix(
                            capture.nativeRigidMotionSetRotationExperimentRestoredMatrixBits);
                        experimentValid = experimentValid &&
                            capture.nativeRigidMotionRestoredRotationBits ==
                                capture.nativeRigidMotionRotationBits &&
                            capture.nativeRigidMotionRestoredQuaternion0Bits ==
                                capture.nativeRigidMotionQuaternion0Bits &&
                            capture.nativeRigidMotionRestoredQuaternion1Bits ==
                                capture.nativeRigidMotionQuaternion1Bits &&
                            motionInvariantsHold();
#if defined(_WIN32)
                        if (g_privateSetRotationAbiObserver &&
                            abiObserverInstalled) {
                            g_abiObserverState->currentSample = kInvalidAbiObserverSample;
                            const auto disarmResult = g_abiObserver->Disarm(
                                g_abiMemory);
                            capture.nativeRigidMotionSetRotationAbiObserverReturnMismatchCount =
                                g_abiObserver->RejectionCount(
                                    restorable_context_hook::RejectionReason::returnMismatch);
                            capture.nativeRigidMotionSetRotationAbiObserverReturnUnreadableCount =
                                g_abiObserver->RejectionCount(
                                    restorable_context_hook::RejectionReason::returnUnreadable);
                            capture.nativeRigidMotionSetRotationAbiObserverReentrantRejectCount =
                                g_abiObserver->RejectionCount(
                                    restorable_context_hook::RejectionReason::reentrant);
                            capture.nativeRigidMotionSetRotationAbiObserverThreadRejectCount =
                                g_abiObserver->RejectionCount(
                                    restorable_context_hook::RejectionReason::thread);
                            capture.nativeRigidMotionSetRotationAbiObserverOverflowRejectCount =
                                g_abiObserver->RejectionCount(
                                    restorable_context_hook::RejectionReason::overflow);
                            experimentValid = experimentValid &&
                                static_cast<bool>(disarmResult) &&
                                g_abiObserver->State() ==
                                    restorable_context_hook::TransactionState::disarmed;
                            if (!disarmResult) {
                                error =
                                    "ABI observer disarm/restore failed";
                                // Keep the observer and state alive because
                                // the transaction may still own executable
                                // caves.  Drop the stack capture pointer so a
                                // stray callback cannot dereference it.
                                g_abiObserverState->capture = nullptr;
                                g_abiMemoryState.capture = nullptr;
                            }
                            else {
                                g_abiMemoryState.verifyPristineSource = true;
                                const bool sourceRestored =
                                    g_abiMemory.beginQuiescence(
                                        g_abiObserverState->patchRanges.data(),
                                        g_abiObserverState->patchRanges.size(),
                                        g_abiMemory.user);
                                if (sourceRestored) {
                                    g_abiMemory.endQuiescence(g_abiMemory.user);
                                }
                                experimentValid = experimentValid && sourceRestored;
                                if (!sourceRestored && error.empty()) {
                                    error =
                                        "ABI observer pristine source re-attestation failed";
                                }
                                g_abiObserverState->capture = nullptr;
                                g_abiObserver.reset();
                                g_abiObserverState.reset();
                                g_abiQuiescence = {};
                                g_abiMemory = {};
                                g_abiMemoryState = {};
                            }
                        }
#endif
                        if (!experimentValid) {
                            if (g_privateSetRotationAbiObserver) {
                                ClearAbiObserverEvidence(capture);
                            }
                            ClearSetRotationEvidence(capture);
                            if (error.empty()) {
                                error =
                                    "native SetRotation experiment failed to preserve motion state";
                            }
                            capture.status = CaptureStatus::mutation;
                            return false;
                        }
                    }
                    capture.nativeRigidMotionRotationResetPresent = true;
                }
                capture.nativeCapsuleRaysPresent = true;
                capture.nativeWorldScaleBits =
                    std::bit_cast<std::uint32_t>(worldScale);
                capture.nativeWorldScaleInverseBits =
                    std::bit_cast<std::uint32_t>(worldScaleInverse);
                return true;
            }
            if (capture.nativeRootShapeVtableMatch ==
                "hkScaledMoppBvTreeShape") {
                const auto module = AuditedModuleBounds();
                if (!module) {
                    error = "audited Skyrim module bounds are unavailable";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                if (!CaptureScaledShapeBoundary(
                        rootShape,
                        *module,
                        capture,
                        error)) {
                    if (capture.status == CaptureStatus::ready) {
                        capture.status = CaptureStatus::unsupportedType;
                    }
                    return false;
                }
            }
            if (!VtableMatchesAt(
                    rootShape,
                    RE::VTABLE_hkpMoppBvTreeShape)) {
                if (VtableMatchesAt(
                        rootShape,
                        RE::VTABLE_hkMoppBvTreeShapeBase)) {
                    capture.nativeRootShapeType =
                        "hkMoppBvTreeShapeBase";
                    capture.moppType = "hkMoppBvTreeShapeBase";
                    if (!IsReadableRange(
                            reinterpret_cast<std::uintptr_t>(rootShape),
                            sizeof(RE::hkMoppBvTreeShapeBase))) {
                        error = "native MOPP base object is unreadable";
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    const auto* mopp = static_cast<
                        const RE::hkMoppBvTreeShapeBase*>(rootShape);
                    if (!CaptureMoppBytes(mopp, capture, error)) {
                        return false;
                    }
                    capture.status = CaptureStatus::unsupportedType;
                    error =
                        "native MOPP root exposes no concrete child-shape link";
                    return false;
                }
                if (VtableMatchesAt(
                        rootShape,
                        RE::VTABLE_hkpCompressedMeshShape)) {
                    capture.nativeRootShapeType =
                        "hkpCompressedMeshShape";
                    capture.compressedShapeType =
                        "hkpCompressedMeshShape";
                    if (!IsReadableRange(
                            reinterpret_cast<std::uintptr_t>(rootShape),
                            sizeof(RE::hkpCompressedMeshShape))) {
                        error = "native compressed shape object is unreadable";
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    const auto* compressed = static_cast<
                        const RE::hkpCompressedMeshShape*>(rootShape);
                    if (!CaptureNativeShape(compressed, capture, error)) {
                        return false;
                    }
                    capture.status = CaptureStatus::unsupportedType;
                    error = "native root shape omits the serialized MOPP wrapper";
                    return false;
                }
                capture.nativeRootShapeType =
                    capture.nativeRootShapeVtableMatch == "unmatched" ?
                    "unidentified-mopp-shape" :
                    capture.nativeRootShapeVtableMatch;
                error = capture.nativeRootShapeVtableMatch == "unmatched" ?
                    "native MOPP root has no pinned concrete vtable identity" :
                    "native MOPP root has a pinned identity without a proven layout";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRootShapeType = "hkpMoppBvTreeShape";
            capture.moppType = "hkpMoppBvTreeShape";
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(rootShape),
                    sizeof(RE::hkpMoppBvTreeShape))) {
                error = "native MOPP object is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            const auto* mopp = static_cast<const RE::hkpMoppBvTreeShape*>(
                rootShape);
            capture.moppChildPresent = mopp->child.childShape != nullptr;
            if (!capture.moppChildPresent) {
                error = "native MOPP shape has no child shape";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!CaptureMoppBytes(mopp, capture, error)) {
                return false;
            }
            const auto* compressed = static_cast<
                const RE::hkpCompressedMeshShape*>(mopp->child.childShape);
            if (!VtableMatchesAt(
                    compressed,
                    RE::VTABLE_hkpCompressedMeshShape) ||
                !CaptureNativeShape(compressed, capture, error)) {
                return false;
            }
            auto* wrapperShape = netimmerse_cast<RE::bhkCompressedMeshShape*>(
                compressed->userData);
            if (wrapperShape && !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(wrapperShape),
                    sizeof(*wrapperShape))) {
                error = "native compressed wrapper is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            capture.compressedWrapperPresent = wrapperShape != nullptr;
            capture.compressedDataPresent =
                wrapperShape && static_cast<bool>(wrapperShape->data);
            if (!capture.compressedWrapperPresent ||
                !capture.compressedDataPresent) {
                error = "native compressed shape has no exact wrapper/data link";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            return true;
        }

        bool VisitChildren(
            RE::NiNode* node,
            std::uint32_t depth,
            std::array<std::pair<RE::NiAVObject*, std::uint32_t>,
                       collision_probe::kMaximumSceneObjects>& stack,
            std::size_t& stackSize,
            std::array<RE::NiAVObject*,
                       collision_probe::kMaximumSceneObjects>& seen,
            std::size_t& seenSize,
            CaptureRecord& capture,
            std::string& error)
        {
            if (!node || depth > collision_probe::kMaximumSceneDepth) {
                error = "scene traversal depth exceeds limit";
                capture.status = CaptureStatus::truncated;
                return false;
            }
            if (stackSize >= stack.size()) {
                error = "scene traversal stack exceeds limit";
                capture.status = CaptureStatus::truncated;
                return false;
            }
            stack[stackSize++] = { node, depth };
            while (stackSize != 0u) {
                const auto [object, objectDepth] = stack[--stackSize];
                if (!object || seenSize >= seen.size()) {
                    error = "scene traversal encountered null or too many objects";
                    capture.status = CaptureStatus::truncated;
                    return false;
                }
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(object),
                        sizeof(RE::NiAVObject))) {
                    error = "scene object is unreadable";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                if (std::ranges::find(seen.begin(), seen.begin() + seenSize, object) !=
                    seen.begin() + seenSize) {
                    error = "scene traversal encountered a cycle or duplicate object";
                    capture.status = CaptureStatus::mutation;
                    return false;
                }
                seen[seenSize++] = object;
                ++capture.sceneObjectCount;
                capture.maximumDepth =
                    (std::max)(capture.maximumDepth, objectDepth);
                if (capture.sceneObjectCount > collision_probe::kMaximumSceneObjects) {
                    error = "scene object count exceeds limit";
                    capture.status = CaptureStatus::truncated;
                    return false;
                }

                auto* collision = netimmerse_cast<RE::bhkCollisionObject*>(
                    object->collisionObject.get());
                if (collision) {
                    if (capture.collisionOwnerCount != 0u) {
                        error = "multiple collision owners are not a bounded single-owner capture";
                        capture.status = CaptureStatus::unsupportedType;
                        return false;
                    }
                    if (!CaptureCollisionChain(object, collision, capture, error)) {
                        return false;
                    }
                }

                auto* childNode = object->AsNode();
                if (!childNode) {
                    continue;
                }
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(childNode),
                        sizeof(RE::NiNode))) {
                    error = "scene node is unreadable";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                const auto& children = childNode->GetChildren();
                const auto count = children.size();
                const auto capacity = children.capacity();
                const auto* childData = children.begin();
                if (count > capacity || count >
                        collision_probe::kMaximumSceneObjects ||
                    static_cast<std::size_t>(count) >
                        std::numeric_limits<std::size_t>::max() /
                            sizeof(RE::NiPointer<RE::NiAVObject>) ||
                    (count != 0u && !IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(childData),
                        static_cast<std::size_t>(count) * sizeof(RE::NiPointer<RE::NiAVObject>)))) {
                    error = "scene child array is invalid or unreadable";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                for (std::size_t index = count; index != 0u; --index) {
                    auto* child = children[index - 1u].get();
                    // NiNode child arrays preserve null reference slots.  They
                    // are not scene objects or graph edges, so omit them from
                    // the bounded traversal just as the serialized scene-graph
                    // decoder omits kNifNoReference entries.
                    if (!child) {
                        continue;
                    }
                    if (stackSize >= stack.size()) {
                        error = "scene traversal stack exceeds limit";
                        capture.status = CaptureStatus::truncated;
                        return false;
                    }
                    stack[stackSize++] = { child, objectDepth + 1u };
                }
                if (children.size() != count ||
                    children.capacity() != capacity ||
                    children.begin() != childData) {
                    error = "scene child array changed during capture";
                    capture.status = CaptureStatus::mutation;
                    return false;
                }
            }
            return true;
        }

        CaptureRecord CaptureModel(
            const std::string& modelPath,
            RE::NiPointer<RE::NiNode>& model)
        {
            CaptureRecord capture{};
            capture.modelPath = modelPath;
            capture.status = CaptureStatus::ready;
            capture.nativeRigidMotionSetRotationBranchTriadPresent =
                g_privateSetRotationBranchTriad;
            capture.nativeRigidMotionSetRotationBranchTriadRole =
                g_privateSetRotationBranchRole;
            capture.nativeRigidMotionSetRotationBranchTriadBranch =
                g_privateSetRotationBranch == "control" ?
                    std::string{} : g_privateSetRotationBranch;
            capture.rootPresent = static_cast<bool>(model);
            if (!model) {
                capture.status = CaptureStatus::unsupportedType;
                capture.error = "Demand returned no model root";
                return capture;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(model.get()),
                    sizeof(RE::NiNode))) {
                capture.status = CaptureStatus::unreadable;
                capture.error = "Demand returned an unreadable model root";
                return capture;
            }
            capture.rootParentNull = model->parent == nullptr;
            capture.rootUserDataNull = model->GetUserData() == nullptr;
            if (!capture.rootParentNull || !capture.rootUserDataNull) {
                capture.status = CaptureStatus::unsupportedType;
                capture.error = "Demand returned an attached model root";
                return capture;
            }
            std::array<std::pair<RE::NiAVObject*, std::uint32_t>,
                       collision_probe::kMaximumSceneObjects> stack{};
            std::array<RE::NiAVObject*,
                       collision_probe::kMaximumSceneObjects> seen{};
            std::size_t stackSize = 0u;
            std::size_t seenSize = 0u;
            std::string error;
            if (!VisitChildren(
                    model.get(),
                    0u,
                    stack,
                    stackSize,
                    seen,
                    seenSize,
                    capture,
                    error)) {
                capture.error = std::move(error);
                return capture;
            }
            if (capture.collisionOwnerCount == 0u) {
                capture.status = CaptureStatus::unsupportedType;
                capture.error = "Demand graph contains no collision owner";
            }
            return capture;
        }

        void EmitCapture(const CaptureRecord& capture)
        {
            SKSE::log::info("{}", collision_probe::ToJson(capture));
            SKSE::log::info(
                "Collision loader capture complete: status={} digest={}",
                collision_probe::CaptureStatusName(capture.status),
                collision_probe::DiagnosticDigest(capture));
        }

        void EmitPrivateMotionWindow()
        {
            constexpr std::uint32_t kSetRotationRva = 0x0B32870u;
            constexpr std::uint32_t kSetRotationTargetRva = 0x0BE65B0u;
            constexpr std::uint32_t kSetRotationQuaternionHelperRva =
                0x0A89B70u;
            constexpr std::size_t kWindowBytes = 256u;
            constexpr std::size_t kBytesPerLine = 16u;
            const auto module = AuditedModuleBounds();
            if (!module) {
                SKSE::log::critical(
                    "Private motion window rejected its module bounds");
                return;
            }
            constexpr char digits[] = "0123456789ABCDEF";
            const auto emitWindow = [&](std::string_view label,
                                        std::uint32_t rva) {
                if (module->base > UINTPTR_MAX - rva) {
                    return false;
                }
                const auto address = module->base + rva;
                if (!collision_probe::IsWholeRangeInSegment(
                        address,
                        address + kWindowBytes,
                        module->textBegin,
                        module->textEnd) ||
                    !IsReadableRange(address, kWindowBytes)) {
                    return false;
                }
                for (std::size_t offset = 0u; offset < kWindowBytes;
                     offset += kBytesPerLine) {
                    std::string encoded;
                    encoded.reserve(kBytesPerLine * 2u);
                    const auto* bytes = reinterpret_cast<const std::uint8_t*>(
                        address + offset);
                    for (std::size_t index = 0u;
                         index < kBytesPerLine; ++index) {
                        const auto value = bytes[index];
                        encoded.push_back(digits[value >> 4u]);
                        encoded.push_back(digits[value & 0x0Fu]);
                    }
                    SKSE::log::info(
                        "Private motion {} +0x{:03X}: {}",
                        label,
                        offset,
                        encoded);
                }
                return true;
            };
            if (!emitWindow("SetRotation", kSetRotationRva) ||
                !emitWindow("SetRotation target", kSetRotationTargetRva) ||
                !emitWindow(
                    "SetRotation quaternion helper",
                    kSetRotationQuaternionHelperRva)) {
                SKSE::log::critical(
                    "Private motion window is not readable executable code");
            }
        }

        void EmitPrivateSetRotationConstants(const CaptureRecord& capture)
        {
            if (!capture.nativeRigidMotionSetRotationConstantOperandsPresent) {
                SKSE::log::critical(
                    "Private SetRotation constant emission lacks attested operands");
                return;
            }
            constexpr char digits[] = "0123456789ABCDEF";
            for (std::size_t operand = 0u;
                 operand < collision_probe::kSetRotationConstantOperandCount;
                 ++operand) {
                std::array<std::byte, 16u> bytes{};
                std::memcpy(
                    bytes.data(),
                    capture.nativeRigidMotionSetRotationConstantOperandBits.data() +
                        operand * collision_probe::kSetRotationConstantOperandWordCount,
                    bytes.size());
                std::string encoded;
                encoded.reserve(bytes.size() * 2u);
                for (const auto value : bytes) {
                    const auto byte = std::to_integer<std::uint8_t>(value);
                    encoded.push_back(digits[byte >> 4u]);
                    encoded.push_back(digits[byte & 0x0Fu]);
                }
                SKSE::log::info(
                    "Private motion SetRotation constant 0x{:08X}: {}",
                    capture.nativeRigidMotionSetRotationConstantOperandRvas[operand],
                    encoded);
            }
        }

        void RunCapture()
        {
            try {
                const auto capture = CaptureModel(g_modelPath, g_retainedModel);
                if (g_privateMotionWindow) {
                    EmitPrivateMotionWindow();
                }
                if (g_privateSetRotationExperiment) {
                    EmitPrivateSetRotationConstants(capture);
                }
                EmitCapture(capture);
            } catch (const std::bad_alloc&) {
                SKSE::log::critical(
                    "Collision loader capture aborted: allocation failure");
            } catch (...) {
                SKSE::log::critical(
                    "Collision loader capture aborted: unknown exception");
            }
        }

        void RunDemand()
        {
            try {
                RE::BSModelDB::DBTraits::ArgsType args{};
                RE::NiPointer<RE::NiNode> model;
                auto demandPath = g_modelPath;
                std::ranges::replace(demandPath, '/', '\\');
                const auto error = RE::BSModelDB::Demand(
                    demandPath.c_str(),
                    model,
                    args);
                g_retainedModel = std::move(model);
                auto capture = CaptureRecord{};
                capture.modelPath = g_modelPath;
                if (error != RE::BSResource::ErrorCode::kNone) {
                    capture.status = CaptureStatus::demandError;
                    capture.demandError = static_cast<std::uint32_t>(error);
                    capture.error = "BSModelDB::Demand returned an error";
                    EmitCapture(capture);
                } else {
                    auto* tasks = SKSE::GetTaskInterface();
                    if (!tasks) {
                        capture.status = CaptureStatus::unsupportedType;
                        capture.error =
                            "task interface unavailable for post-Demand capture";
                        EmitCapture(capture);
                        return;
                    }
                    SKSE::log::info(
                        "Collision loader Demand returned a model; deferring "
                        "link capture by one game task");
                    tasks->AddTask(RunCapture);
                }
            } catch (const std::bad_alloc&) {
                SKSE::log::critical(
                    "Collision loader Demand aborted: allocation failure");
            } catch (...) {
                SKSE::log::critical(
                    "Collision loader Demand aborted: unknown exception");
            }
        }

        void CollisionMessageHandler(SKSE::MessagingInterface::Message* message)
        {
            if (!message || message->type != SKSE::MessagingInterface::kDataLoaded ||
                g_probeScheduled.exchange(true, std::memory_order_acq_rel)) {
                return;
            }
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                SKSE::log::critical(
                    "Collision loader probe: task interface unavailable");
                return;
            }
            SKSE::log::info(
                "Collision loader probe scheduling direct BSModelDB::Demand "
                "after kDataLoaded: model={}",
                g_modelPath);
            tasks->AddTask(RunDemand);
        }
    }

    bool InstallCollisionProbe(std::string modelPath)
    {
        const auto normalized = collision_probe::NormalizeModelPath(modelPath);
        if (!normalized.valid) {
            SKSE::log::critical(
                "Collision loader probe rejected model path: {}",
                normalized.error);
            return false;
        }
        g_modelPath = normalized.normalized;
        std::array<char, 2> windowValue{};
        const auto windowLength = GetEnvironmentVariableA(
            "GRASS_ORACLE_PRIVATE_MOTION_WINDOW",
            windowValue.data(),
            static_cast<DWORD>(windowValue.size()));
        g_privateMotionWindow =
            windowLength == 1u && windowValue[0] == '1';
        std::array<char, 2> experimentValue{};
        const auto experimentLength = GetEnvironmentVariableA(
            "GRASS_ORACLE_PRIVATE_SET_ROTATION_EXPERIMENT",
            experimentValue.data(),
            static_cast<DWORD>(experimentValue.size()));
        g_privateSetRotationExperiment =
            experimentLength == 1u && experimentValue[0] == '1';
        std::array<char, 2> traceValue{};
        const auto traceLength = GetEnvironmentVariableA(
            "GRASS_ORACLE_PRIVATE_SET_ROTATION_TRACE_DISCRIMINATOR",
            traceValue.data(),
            static_cast<DWORD>(traceValue.size()));
        g_privateSetRotationTraceDiscriminator =
            traceLength == 1u && traceValue[0] == '1';
        if (g_privateSetRotationTraceDiscriminator) {
            g_privateSetRotationExperiment = true;
        }
        std::array<char, 2> m00Value{};
        const auto m00Length = GetEnvironmentVariableA(
            "GRASS_ORACLE_PRIVATE_SET_ROTATION_M00_DISCRIMINATOR",
            m00Value.data(),
            static_cast<DWORD>(m00Value.size()));
        g_privateSetRotationM00Discriminator =
            m00Length == 1u && m00Value[0] == '1';
        if (g_privateSetRotationM00Discriminator) {
            g_privateSetRotationExperiment = true;
        }
        std::array<char, 64> branchModeValue{};
        const auto branchModeLength = GetEnvironmentVariableA(
            "GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH_TRIAD",
            branchModeValue.data(),
            static_cast<DWORD>(branchModeValue.size()));
        if (branchModeLength >= branchModeValue.size() ||
            (branchModeLength == 1u && branchModeValue[0] != '0' &&
             branchModeValue[0] != '1')) {
            SKSE::log::critical(
                "Collision loader probe rejected a malformed schema25 mode");
            return false;
        }
        g_privateSetRotationBranchTriad =
            branchModeLength == 1u && branchModeValue[0] == '1';
        std::array<char, 64> branchValue{};
        const auto branchLength = GetEnvironmentVariableA(
            "GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH",
            branchValue.data(),
            static_cast<DWORD>(branchValue.size()));
        if (branchLength >= branchValue.size()) {
            SKSE::log::critical(
                "Collision loader probe rejected a truncated schema25 branch");
            return false;
        }
        if (branchLength != 0u) {
            g_privateSetRotationBranch.assign(
                branchValue.data(), branchLength);
        }
        if (g_privateSetRotationBranchTriad &&
            g_privateSetRotationBranch.empty()) {
            SKSE::log::critical(
                "Collision loader probe rejected a missing schema25 branch");
            return false;
        }
        if (g_privateSetRotationBranchTriad &&
            g_privateSetRotationBranch != "m00" &&
            g_privateSetRotationBranch != "m11" &&
            g_privateSetRotationBranch != "m22" &&
            g_privateSetRotationBranch != "control") {
            SKSE::log::critical(
                "Collision loader probe rejected an unknown schema25 branch");
            return false;
        }
        if (!g_privateSetRotationBranchTriad &&
            !g_privateSetRotationBranch.empty()) {
            SKSE::log::critical(
                "Collision loader probe rejected an unbound schema25 branch");
            return false;
        }
        if (g_privateSetRotationBranchTriad &&
            (g_privateSetRotationTraceDiscriminator ||
             g_privateSetRotationM00Discriminator)) {
            SKSE::log::critical(
                "Collision loader probe rejected overlapping schema25 rotation modes");
            return false;
        }
        std::array<char, 160> roleValue{};
        const auto roleLength = GetEnvironmentVariableA(
            "GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH_ROLE",
            roleValue.data(),
            static_cast<DWORD>(roleValue.size()));
        if (roleLength >= roleValue.size()) {
            SKSE::log::critical(
                "Collision loader probe rejected a truncated schema25 role");
            return false;
        }
        if (roleLength != 0u) {
            g_privateSetRotationBranchRole.assign(roleValue.data(), roleLength);
        }
        if (g_privateSetRotationBranchTriad &&
            g_privateSetRotationBranch != "control") {
            g_privateSetRotationExperiment = true;
        }
        if (g_privateSetRotationBranchTriad &&
            g_privateSetRotationBranchRole.empty()) {
            SKSE::log::critical(
                "Collision loader probe rejected a missing schema25 role");
            return false;
        }
        if (g_privateSetRotationBranchTriad) {
            const auto roleMatches =
                g_privateSetRotationBranch == "control" ?
                    g_privateSetRotationBranchRole ==
                        "20260826-schema25-pine05-control-01" :
                g_privateSetRotationBranchRole ==
                        ("20260826-schema25-" + g_privateSetRotationBranch +
                         "-run-01") ||
                g_privateSetRotationBranchRole ==
                        ("20260826-schema25-" + g_privateSetRotationBranch +
                         "-run-02") ||
                g_privateSetRotationBranchRole ==
                        ("20260826-schema25-" + g_privateSetRotationBranch +
                         "-run-03");
            if (!roleMatches) {
                SKSE::log::critical(
                    "Collision loader probe rejected a schema25 role outside the closed order");
                return false;
            }
        }
        if (!g_privateSetRotationBranchTriad && !g_privateSetRotationBranchRole.empty()) {
            SKSE::log::critical(
                "Collision loader probe rejected an unbound schema25 role");
            return false;
        }
        std::array<char, 2> abiObserverValue{};
        const auto abiObserverLength = GetEnvironmentVariableA(
            "GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER",
            abiObserverValue.data(),
            static_cast<DWORD>(abiObserverValue.size()));
        g_privateSetRotationAbiObserver =
            abiObserverLength == 1u && abiObserverValue[0] == '1';
        if (g_privateSetRotationAbiObserver) {
            g_privateSetRotationExperiment = true;
        }
        auto* messaging = SKSE::GetMessagingInterface();
        if (!messaging || !messaging->RegisterListener(CollisionMessageHandler)) {
            SKSE::log::critical(
                "Collision loader probe could not register messaging listener");
            return false;
        }
        SKSE::log::info(
            "Collision loader probe active: direct RE::BSModelDB::Demand "
            "relocation=RELOCATION_ID(74040,75782), model={}",
            g_modelPath);
        return true;
    }
}
