#include "PCH.h"

#include "LargeReferenceRuntimeCapture.h"

#include "ogc/LargeReferenceRuntimeCapture.h"

#include <cwctype>
#include <new>

namespace grass_oracle
{
    namespace
    {
        // The fixture's WRLD is the third full plugin after Skyrim.esm and
        // Update.esm. The runner derives this value from its manifest.
        constexpr std::array<RE::FormID, 2u> kAllowedWorldspaces{
            ogc::kSolitudeWorldspaceFormId,
            0x02000800u,
        };

        std::atomic<bool> g_scheduled{ false };

        std::optional<std::string> Environment(const char* name)
        {
            std::array<char, 1024u> buffer{};
            const auto length = GetEnvironmentVariableA(
                name,
                buffer.data(),
                static_cast<DWORD>(buffer.size()));
            if (length == 0u || length >= buffer.size()) {
                return std::nullopt;
            }
            return std::string(buffer.data(), length);
        }

        [[nodiscard]] bool IsHash(std::string_view value) noexcept
        {
            if (value.size() != 64u) {
                return false;
            }
            return std::all_of(
                value.begin(),
                value.end(),
                [](char character) {
                    return (character >= '0' && character <= '9') ||
                        (character >= 'a' && character <= 'f');
                });
        }

        [[nodiscard]] bool IsExpectedSkyrimModule(HMODULE module) noexcept
        {
            if (!module) {
                return false;
            }
            std::array<wchar_t, 32768u> path{};
            const auto length = GetModuleFileNameW(
                module,
                path.data(),
                static_cast<DWORD>(path.size()));
            if (length == 0u || length >= path.size()) {
                return false;
            }
            std::wstring_view value(path.data(), length);
            const auto separator = value.find_last_of(L"\\/");
            value = value.substr(
                separator == std::wstring_view::npos ? 0u : separator + 1u);
            constexpr std::wstring_view expected = L"skyrimse.exe";
            if (value.size() != expected.size()) {
                return false;
            }
            for (std::size_t index = 0u; index < value.size(); ++index) {
                if (std::towlower(value[index]) != expected[index]) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool IsReadableRange(
            std::uintptr_t address,
            std::size_t size) noexcept
        {
            if (size == 0u || address > UINTPTR_MAX - size) {
                return false;
            }
            auto cursor = address;
            const auto end = address + size;
            while (cursor < end) {
                MEMORY_BASIC_INFORMATION info{};
                if (::VirtualQuery(
                        reinterpret_cast<const void*>(cursor),
                        &info,
                        sizeof(info)) != sizeof(info) ||
                    info.State != MEM_COMMIT ||
                    (info.Protect & PAGE_GUARD) != 0u ||
                    (info.Protect & PAGE_NOACCESS) != 0u) {
                    return false;
                }
                const auto regionBegin = reinterpret_cast<std::uintptr_t>(
                    info.BaseAddress);
                if (info.RegionSize == 0u ||
                    regionBegin > UINTPTR_MAX - info.RegionSize ||
                    regionBegin + info.RegionSize <= cursor) {
                    return false;
                }
                cursor = (std::min)(end, regionBegin + info.RegionSize);
            }
            return true;
        }

        [[nodiscard]] bool IsAllowedWorldspace(RE::FormID formId) noexcept
        {
            return std::find(
                       kAllowedWorldspaces.begin(),
                       kAllowedWorldspaces.end(),
                       formId) != kAllowedWorldspaces.end();
        }

        [[nodiscard]] bool IsAllowedCase(std::string_view value) noexcept
        {
            return value == "stock-solitude" ||
                value == "fixture-order-a" ||
                value == "fixture-order-b";
        }

        [[nodiscard]] bool IsExactWorldspaceToken(
            std::string_view value,
            RE::FormID& result) noexcept
        {
            if (value.size() != 8u) {
                return false;
            }
            std::uint32_t parsed = 0u;
            for (const auto character : value) {
                parsed <<= 4u;
                if (character >= '0' && character <= '9') {
                    parsed |= static_cast<std::uint32_t>(character - '0');
                } else if (character >= 'A' && character <= 'F') {
                    parsed |= static_cast<std::uint32_t>(character - 'A' + 10);
                } else {
                    return false;
                }
            }
            result = parsed;
            return IsAllowedWorldspace(result);
        }

        enum class FailureReason : std::uint8_t
        {
            kIdentityMismatch,
            kTargetMismatch,
            kUnreadable,
            kMapStabilityUnproven,
            kAllocationFailure,
            kCaptureFailure,
            kListenerRegistrationFailed,
            kInstallationFailure,
        };

        [[nodiscard]] const char* FailureText(FailureReason reason) noexcept
        {
            switch (reason) {
            case FailureReason::kIdentityMismatch:
                return "identity-mismatch";
            case FailureReason::kTargetMismatch:
                return "target-mismatch";
            case FailureReason::kUnreadable:
                return "unreadable";
            case FailureReason::kMapStabilityUnproven:
                return "map-stability-unproven";
            case FailureReason::kAllocationFailure:
                return "allocation-failure";
            case FailureReason::kCaptureFailure:
                return "capture-failure";
            case FailureReason::kListenerRegistrationFailed:
                return "listener-registration-failed";
            case FailureReason::kInstallationFailure:
                return "installation-failure";
            }
            return "unknown";
        }

        // This path is also used from bad_alloc/unknown-exception handlers.
        // Keep it limited to preselected literals and the C debug API: no
        // SKSE/fmt/spdlog sink is proven allocation-free or noexcept here.
        void LogFailure(FailureReason reason) noexcept
        {
            ::OutputDebugStringA(
                "GrassOracle large-reference runtime capture refused: ");
            ::OutputDebugStringA(FailureText(reason));
            ::OutputDebugStringA("\n");
        }

        void RunCapture() noexcept
        {
            if (g_scheduled.exchange(true, std::memory_order_acq_rel)) {
                return;
            }
            try {
                const auto expectedWorldspaceText = Environment(
                    "GRASS_ORACLE_LARGE_REF_WORLDSPACE");
                const auto executableHash = Environment(
                    "GRASS_ORACLE_EXE_SHA256");
                const auto addressLibraryHash = Environment(
                    "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256");
                const auto pluginHash = Environment("GRASS_ORACLE_PLUGIN_SHA256");
                const auto caseId = Environment("GRASS_ORACLE_LARGE_REF_CASE");
                RE::FormID expectedWorldspace = 0u;
                const auto module = GetModuleHandleW(nullptr);
                const auto runtime = REL::Module::get().version();
                if (!IsExpectedSkyrimModule(module) ||
                    runtime.major() != 1u || runtime.minor() != 6u ||
                    runtime.patch() != 1170u || runtime.build() != 0u ||
                    !expectedWorldspaceText ||
                    !IsExactWorldspaceToken(*expectedWorldspaceText, expectedWorldspace) ||
                    !executableHash || !addressLibraryHash || !pluginHash ||
                    !caseId || !IsAllowedCase(*caseId) ||
                    !IsHash(*executableHash) || !IsHash(*addressLibraryHash) ||
                    !IsHash(*pluginHash)) {
                    LogFailure(FailureReason::kIdentityMismatch);
                    return;
                }
                auto* worldspace = RE::TESForm::LookupByID<RE::TESWorldSpace>(
                    expectedWorldspace);
                // Validate the complete object before calling GetFormID or
                // taking a member address. A lookup pointer is not proof that
                // the object is readable.
                if (!worldspace ||
                    !IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(worldspace),
                        sizeof(RE::TESWorldSpace))) {
                    LogFailure(FailureReason::kTargetMismatch);
                    return;
                }
                if (worldspace->GetFormID() != expectedWorldspace) {
                    LogFailure(FailureReason::kTargetMismatch);
                    return;
                }
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(&worldspace->largeRefData),
                        sizeof(RE::BGSLargeRefData))) {
                    LogFailure(FailureReason::kUnreadable);
                    return;
                }

                // CommonLib's BSTHashMap node/lock ownership and kDataLoaded
                // thread immutability are not pinned by current evidence.
                // Never iterate these live maps speculatively. This explicit
                // gate emits no map content and is the only safe runtime
                // result until a synchronized snapshot seam is established.
                LogFailure(FailureReason::kMapStabilityUnproven);
            } catch (const std::bad_alloc&) {
                LogFailure(FailureReason::kAllocationFailure);
            } catch (...) {
                LogFailure(FailureReason::kCaptureFailure);
            }
        }

        void MessageHandler(SKSE::MessagingInterface::Message* message) noexcept
        {
            if (!message ||
                message->type != SKSE::MessagingInterface::kDataLoaded) {
                return;
            }
            RunCapture();
        }
    }

    bool InstallLargeReferenceRuntimeCapture() noexcept
    {
        try {
            const auto worldspaceText = Environment(
                "GRASS_ORACLE_LARGE_REF_WORLDSPACE");
            const auto executableHash = Environment("GRASS_ORACLE_EXE_SHA256");
            const auto addressLibraryHash = Environment(
                "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256");
            const auto pluginHash = Environment("GRASS_ORACLE_PLUGIN_SHA256");
            const auto caseId = Environment("GRASS_ORACLE_LARGE_REF_CASE");
            RE::FormID worldspace = 0u;
            const auto runtime = REL::Module::get().version();
            if (!IsExpectedSkyrimModule(GetModuleHandleW(nullptr)) ||
                runtime.major() != 1u || runtime.minor() != 6u ||
                runtime.patch() != 1170u || runtime.build() != 0u ||
                !worldspaceText || !IsExactWorldspaceToken(*worldspaceText, worldspace) ||
                !executableHash || !addressLibraryHash || !pluginHash || !caseId ||
                !IsAllowedCase(*caseId) || !IsHash(*executableHash) ||
                !IsHash(*addressLibraryHash) || !IsHash(*pluginHash)) {
                LogFailure(FailureReason::kIdentityMismatch);
                return false;
            }
            auto* messaging = SKSE::GetMessagingInterface();
            if (!messaging || !messaging->RegisterListener(MessageHandler)) {
                LogFailure(FailureReason::kListenerRegistrationFailed);
                return false;
            }
            return true;
        } catch (const std::bad_alloc&) {
            LogFailure(FailureReason::kAllocationFailure);
            return false;
        } catch (...) {
            LogFailure(FailureReason::kInstallationFailure);
            return false;
        }
    }
}
