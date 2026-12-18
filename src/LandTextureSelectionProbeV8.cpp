#include "LandTextureSelectionProbe.h"
#include "LoadedCodeAttestationContract.h"

#include <bcrypt.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>

namespace grass_oracle
{
    namespace
    {
        constexpr std::string_view kMode = "loaded-code-attestation-v8";
        constexpr std::string_view kContract =
            "ogc-loaded-code-attestation-staging-v1";
        constexpr std::string_view kRole = "loaded-code-01";
        constexpr std::string_view kRun = "loaded-code-01";
        constexpr std::string_view kArtifactId =
            "ogc-loaded-code-attestation-probe-v1";
        // This stable contract digest is intentionally not the plugin file
        // digest. The runner authenticates the rebuilt DLL externally and
        // carries its exact digest in the envelope; embedding that file hash
        // here would make every rebuild recursively unsatisfiable.
        constexpr std::string_view kArtifactContractSha256 =
            "959ef846e388f9c4424778fa80856dc075540fb4ad6687dfdaaaa7cdf384bf1d";
        constexpr std::string_view kManifestSha256 =
            "b2c3185b09cf6b39c3a18d8f45eec9b5eae5d12e7216eb5025e55f1b56da6833";
        constexpr std::string_view kRuntime = "1.6.1170.0";
        constexpr std::string_view kDiskSha256 =
            "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e";
        constexpr std::string_view kImageSha256 =
            "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9";
        constexpr std::string_view kAddressLibrarySha256 =
            "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452";
        constexpr std::uint32_t kTargetRva = 0x1A0450u;
        constexpr std::uint32_t kTargetSize = 349u;

        bool ExactEnvironment(const char* name, std::string_view expected)
        {
            std::array<char, 256u> buffer{};
            const auto length = GetEnvironmentVariableA(
                name, buffer.data(), static_cast<DWORD>(buffer.size()));
            return length != 0u && length < buffer.size() &&
                   std::string_view(buffer.data(), length) == expected;
        }

        bool IsReadableProtection(DWORD protection)
        {
            switch (protection & 0xFFu) {
            case PAGE_READONLY:
            case PAGE_READWRITE:
            case PAGE_WRITECOPY:
            case PAGE_EXECUTE_READ:
            case PAGE_EXECUTE_READWRITE:
            case PAGE_EXECUTE_WRITECOPY:
                return true;
            default:
                return false;
            }
        }

        bool ReadableModuleRange(
            std::uintptr_t address,
            std::size_t size,
            std::uintptr_t moduleBase)
        {
            if (address == 0u || size == 0u || address > UINTPTR_MAX - size) {
                return false;
            }
            const auto end = address + size;
            auto cursor = address;
            while (cursor < end) {
                MEMORY_BASIC_INFORMATION info{};
                if (VirtualQuery(
                        reinterpret_cast<const void*>(cursor),
                        &info,
                        sizeof(info)) != sizeof(info) ||
                    info.State != MEM_COMMIT ||
                    (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0u ||
                    !IsReadableProtection(info.Protect) ||
                    info.Type != MEM_IMAGE ||
                    reinterpret_cast<std::uintptr_t>(info.AllocationBase) !=
                        moduleBase) {
                    return false;
                }
                const auto base = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
                if (base > UINTPTR_MAX - info.RegionSize ||
                    base + info.RegionSize <= cursor) {
                    return false;
                }
                cursor = base + info.RegionSize;
            }
            return true;
        }

        bool ExecutableModuleRange(
            std::uintptr_t address,
            std::size_t size,
            std::uintptr_t moduleBase)
        {
            if (address == 0u || size == 0u || address > UINTPTR_MAX - size) {
                return false;
            }
            const auto end = address + size;
            auto cursor = address;
            while (cursor < end) {
                MEMORY_BASIC_INFORMATION info{};
                if (VirtualQuery(
                        reinterpret_cast<const void*>(cursor),
                        &info,
                        sizeof(info)) != sizeof(info) ||
                    info.State != MEM_COMMIT ||
                    (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0u) {
                    return false;
                }
                if (info.Type != MEM_IMAGE ||
                    reinterpret_cast<std::uintptr_t>(info.AllocationBase) !=
                        moduleBase) {
                    return false;
                }
                switch (info.Protect & 0xFFu) {
                case PAGE_EXECUTE_READ:
                case PAGE_EXECUTE_READWRITE:
                case PAGE_EXECUTE_WRITECOPY:
                    break;
                default:
                    return false;
                }
                const auto base = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
                if (base > UINTPTR_MAX - info.RegionSize ||
                    base + info.RegionSize <= cursor) {
                    return false;
                }
                cursor = base + info.RegionSize;
            }
            return true;
        }

        std::string Sha256(std::span<const std::byte> bytes)
        {
            BCRYPT_ALG_HANDLE algorithm{};
            BCRYPT_HASH_HANDLE hash{};
            std::array<BYTE, 32u> digest{};
            std::string result;
            DWORD objectSize = 0u;
            DWORD resultSize = 0u;
            if (BCryptOpenAlgorithmProvider(
                    &algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0u) != 0 ||
                BCryptGetProperty(
                    algorithm,
                    BCRYPT_OBJECT_LENGTH,
                    reinterpret_cast<PUCHAR>(&objectSize),
                    sizeof(objectSize),
                    &resultSize,
                    0u) != 0 ||
                objectSize == 0u) {
                if (algorithm != nullptr) {
                    BCryptCloseAlgorithmProvider(algorithm, 0u);
                }
                return {};
            }
            std::vector<std::byte> object(objectSize);
            if (BCryptCreateHash(
                    algorithm,
                    &hash,
                    reinterpret_cast<PUCHAR>(object.data()),
                    objectSize,
                    nullptr,
                    0u,
                    0u) != 0 ||
                BCryptHashData(
                    hash,
                    reinterpret_cast<PUCHAR>(const_cast<std::byte*>(bytes.data())),
                    static_cast<ULONG>(bytes.size()),
                    0u) != 0 ||
                BCryptFinishHash(hash, digest.data(), digest.size(), 0u) != 0) {
                if (hash != nullptr) {
                    BCryptDestroyHash(hash);
                }
                BCryptCloseAlgorithmProvider(algorithm, 0u);
                return {};
            }
            result.reserve(64u);
            for (const auto value : digest) {
                fmt::format_to(std::back_inserter(result), "{:02x}", value);
            }
            BCryptDestroyHash(hash);
            BCryptCloseAlgorithmProvider(algorithm, 0u);
            return result;
        }

        void EmitRecord(
            std::string_view region,
            std::string_view result,
            std::string_view observed,
            std::string_view failure,
            std::uint32_t count,
            bool complete)
        {
            const auto observedJson = observed.empty()
                ? std::string("null")
                : fmt::format("\"{}\"", observed);
            SKSE::log::info(
                "{{\"schema\":8,\"event\":\"loaded-code-attestation-terminal-v8\","
                "\"mode\":\"{}\",\"contract\":\"{}\",\"run_id\":\"{}\","
                "\"role\":\"{}\",\"repetition\":1,\"native_execution\":true,"
                "\"runtime_target\":\"{}\",\"artifact_id\":\"{}\","
                "\"artifact_contract_sha256\":\"{}\",\"target_rva\":{} ,\"target_size\":{},"
                "\"expected_disk_sha256\":\"{}\",\"observed_loaded_sha256\":{},"
                "\"region_class\":\"{}\",\"result\":\"{}\",\"status\":\"{}\","
                "\"failure\":\"{}\",\"observation_count\":{} }}",
                kMode,
                kContract,
                kRun,
                kRole,
                kRuntime,
                kArtifactId,
                kArtifactContractSha256,
                kTargetRva,
                kTargetSize,
                kDiskSha256,
                observedJson,
                region,
                result,
                complete ? "complete" : "refused",
                failure,
                count);
        }

        void RunAttestation()
        {
            const auto module = GetModuleHandleW(nullptr);
            if (module == nullptr) {
                EmitRecord("refused", "refused", {}, "module-unavailable", 0u, false);
                return;
            }
            const auto base = reinterpret_cast<std::uintptr_t>(module);
            constexpr std::size_t kHeaderLimit = 4096u;
            if (!ReadableModuleRange(base, kHeaderLimit, base)) {
                EmitRecord("refused", "refused", {}, "pe-header-refused", 0u, false);
                return;
            }
            std::array<std::byte, kHeaderLimit> header{};
            std::memcpy(header.data(), reinterpret_cast<const void*>(base), header.size());
            IMAGE_DOS_HEADER dos{};
            std::memcpy(&dos, header.data(), sizeof(dos));
            if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 ||
                static_cast<std::size_t>(dos.e_lfanew) > kHeaderLimit - sizeof(IMAGE_NT_HEADERS64)) {
                EmitRecord("refused", "refused", {}, "pe-header-refused", 0u, false);
                return;
            }
            IMAGE_NT_HEADERS64 nt{};
            std::memcpy(&nt, header.data() + dos.e_lfanew, sizeof(nt));
            if (nt.Signature != IMAGE_NT_SIGNATURE ||
                nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
                nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
                nt.OptionalHeader.SizeOfImage < kTargetRva + kTargetSize) {
                EmitRecord("refused", "refused", {}, "pe-header-refused", 0u, false);
                return;
            }
            const LoadedCodeMemoryFacts facts{
                base,
                nt.OptionalHeader.SizeOfImage,
                true,
                true,
                true,
                false };
            if (ValidateLoadedCodeMemory(facts) != LoadedCodeMemoryGate::kAccepted) {
                EmitRecord("refused", "refused", {}, "range-overflow-refused", 0u, false);
                return;
            }
            const auto target = base + kTargetRva;
            if (!ExecutableModuleRange(target, kTargetSize, base)) {
                EmitRecord("unreadable", "unreadable", {}, "range-not-executable", 0u, false);
                return;
            }
            std::array<std::byte, kTargetSize> bytes{};
            std::memcpy(bytes.data(), reinterpret_cast<const void*>(target), bytes.size());
            const auto digest = Sha256(bytes);
            if (digest.size() != 64u) {
                EmitRecord("unreadable", "unreadable", {}, "hash-refused", 0u, false);
                return;
            }
            EmitRecord(
                "committed-readable-executable",
                digest == kDiskSha256 ? "match" : "mismatch",
                digest,
                {},
                1u,
                true);
        }

        void MessageHandler(SKSE::MessagingInterface::Message* message)
        {
            if (message == nullptr ||
                message->type != SKSE::MessagingInterface::kDataLoaded) {
                return;
            }
            static bool done = false;
            if (done) {
                return;
            }
            done = true;
            SKSE::log::info(
                "Loaded-code attestation v8 admitted: role=loaded-code-01 repetition=1");
            RunAttestation();
        }
    }

    bool InstallLoadedCodeAttestationProbe()
    {
        const auto mode = std::getenv("GRASS_ORACLE_MODE");
        if (mode == nullptr || mode != std::string(kMode) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_CONTRACT", kContract) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_ARTIFACT_ID", kArtifactId) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_ARTIFACT_CONTRACT_SHA256", kArtifactContractSha256) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_MANIFEST_SHA256", kManifestSha256) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_ROLE", kRole) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_RUN_ID", kRun) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_REPETITION", "1") ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_ID", "13348") ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SHA256", kAddressLibrarySha256) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SIZE", "795129") ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_ADJACENT_ID", "13349") ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_TARGET_RVA", "1705040") ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_ADJACENT_RVA", "1705408") ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_TARGET_SIZE", "349") ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_EXPECTED_DISK_SHA256", kDiskSha256) ||
            !ExactEnvironment("GRASS_ORACLE_LOADED_CODE_IMAGE_SHA256", kImageSha256)) {
            SKSE::log::critical(
                "Loaded-code attestation v8 refused: exact contract is required");
            return false;
        }
        SKSE::log::info(
            "Loaded-code attestation v8 active: runtime=1.6.1170.0 contract=ogc-loaded-code-attestation-staging-v1 artifact=ogc-loaded-code-attestation-probe-v1 size=349 role=loaded-code-01");
        auto* messaging = SKSE::GetMessagingInterface();
        if (messaging == nullptr || !messaging->RegisterListener(MessageHandler)) {
            SKSE::log::critical("Loaded-code attestation v8 refused: messaging unavailable");
            return false;
        }
        return true;
    }
}
