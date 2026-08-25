#include "PCH.h"

#include "LargeReferenceRuntimeCapture.h"

#include "ogc/LargeReferenceRuntimeCapture.h"

#include <bcrypt.h>
#include <psapi.h>
#include <cstdio>
#include <cwctype>
#include <new>

namespace grass_oracle
{
    namespace
    {
        // Fixture WRLD/CELL FormIDs are derived from the fixture manifest.
        // MergeMaster is runtime index 5 after the five canonical Skyrim AE
        // full masters. Stock admission separately proves that base order.
        constexpr RE::FormID kFixtureWorldspaceFormId = 0x05000800u;
        constexpr std::array<RE::FormID, 2u> kAllowedWorldspaces{
            ogc::kSolitudeWorldspaceFormId,
            kFixtureWorldspaceFormId,
        };
        // Schema 1/2 records are historical private diagnostics. Current
        // native admission/rendezvous records use schema 3 so a consumer
        // cannot mistake a reported-path-only record for this exact,
        // selected-Proton mapped-image capability.
        constexpr std::string_view kAdmissionEvent =
            "large-ref-merge-admission";
        constexpr std::string_view kAdmissionRuntime = "1.6.1170.0";
        constexpr std::string_view kAdmissionPhase =
            "kDataLoaded-read-only-before-cell-attachment";
        constexpr std::string_view kRefusalEvent =
            "large-ref-merge-refusal";
        constexpr std::string_view kRootRendezvousEvent =
            "large-ref-root-rendezvous";
        constexpr std::string_view kRootReleaseAckEvent =
            "large-ref-root-release-ack";
        constexpr std::string_view kRootRendezvousPhase =
            "kDataLoaded-read-only-before-cell-attachment";
        constexpr DWORD kRootRendezvousTimeoutMilliseconds = 45'000u;
        // The selected-Proton relation below is a diagnostic capability only.
        // The existing path/current-file checks remain separate from the
        // mapped-image comparison and do not claim native-Windows portability,
        // full file-content equality, or Linux image provenance. The old
        // path-only relation does not bind the already loaded image's backing object;
        // selected-Proton comparison is the explicit added relation.
        constexpr std::string_view kNativeModuleAttested =
            "main-module-selected-proton-mapped-image-attested";
        constexpr std::string_view kNativeModuleUnestablished =
            "not-established";
        constexpr std::string_view kNativeMappedImageSameStatus =
            "0x00000000";
        constexpr std::string_view kSelectedProtonProfileId =
            "ogc.selected-proton-10.0-5-input-v1";
        constexpr std::string_view kSelectedProtonProfileSha256 =
            "e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7";
        constexpr std::size_t kMaxModulePathCharacters = 32'767u;
        constexpr std::uint64_t kMaxAttestedModuleBytes = 512ull * 1024ull * 1024ull;
        constexpr DWORD kHashReadChunk = 64u * 1024u;

        struct ExpectedPlugin
        {
            std::string_view name;
        };

        struct ExpectedCell
        {
            RE::FormID formId;
            std::int32_t x;
            std::int32_t y;
        };

        struct AdmissionPlan
        {
            std::array<ExpectedPlugin, 8u> plugins{};
            std::size_t pluginCount{};
            std::array<ExpectedCell, 3u> cells{};
            std::size_t cellCount{};
        };

        struct RootRendezvousInputs
        {
            std::string nonce;
            std::string releasePath;
        };

        enum class FailureReason : std::uint8_t
        {
            kEnvironmentRuntimeIdentity,
            kDataHandlerUnavailable,
            kDataHandlerUnreadable,
            kFullPluginCountMismatch,
            kLightPluginCountMismatch,
            kPluginEntryUnavailable,
            kPluginEntryUnreadable,
            kPluginNameMismatch,
            kPluginIndexMismatch,
            kWorldspaceUnavailable,
            kWorldspaceUnreadable,
            kWorldspaceFormIdMismatch,
            kFixtureCellUnavailable,
            kFixtureCellUnreadable,
            kFixtureCellFormIdMismatch,
            kFixtureCellRuntimeDataUnreadable,
            kFixtureCellIdentityMismatch,
            kLargeRefDataUnreadable,
            kMapStabilityUnproven,
            kNativeModuleAttestationFailed,
            kAllocationFailure,
            kUnexpectedCaptureFailure,
            kListenerRegistrationFailed,
            kInstallationFailure,
        };

        enum class FailureDetailKind : std::uint8_t
        {
            kNone,
            kCount,
            kIndex,
        };

        struct ValidationFailure
        {
            FailureReason reason{ FailureReason::kUnexpectedCaptureFailure };
            FailureDetailKind detailKind{ FailureDetailKind::kNone };
            std::uint32_t expected{};
            std::uint32_t observed{};
        };

        [[nodiscard]] bool IsHash(std::string_view value) noexcept;

        struct NativeModuleAttestation
        {
            std::uint64_t size{};
            std::array<char, 65u> sha256{};
        };

        using NtAreMappedFilesTheSame = LONG(NTAPI*)(PVOID, PVOID);

        [[nodiscard]] bool IsSelectedProtonProfile(
            std::string_view profileId,
            std::string_view profileSha256) noexcept
        {
            return profileId == kSelectedProtonProfileId &&
                profileSha256 == kSelectedProtonProfileSha256;
        }

        [[nodiscard]] bool IsAsciiAlpha(wchar_t value) noexcept
        {
            return (value >= L'A' && value <= L'Z') ||
                (value >= L'a' && value <= L'z');
        }

        // This normalizes only the documented extended-length DOS prefix
        // returned by GetFinalPathNameByHandleW.  It intentionally does not
        // collapse components: a duplicate separator, dot component,
        // traversal component, UNC path, or device namespace is ambiguous
        // for the runner's exact Z: overlay contract and is refused.
        [[nodiscard]] bool NormalizeDosPath(
            std::wstring_view input,
            std::wstring& output) noexcept
        {
            if (input.empty() || input.size() > kMaxModulePathCharacters ||
                input.find(L'\0') != std::wstring_view::npos) {
                return false;
            }
            std::wstring value;
            try {
                value.assign(input);
            } catch (...) {
                return false;
            }
            if (value.starts_with(L"\\\\?\\")) {
                if (value.size() <= 4u ||
                    value.compare(4u, 4u, L"UNC\\") == 0) {
                    return false;
                }
                value.erase(0u, 4u);
            }
            if (value.starts_with(L"\\\\") || value.starts_with(L"\\??\\") ||
                value.size() < 3u || !IsAsciiAlpha(value[0]) ||
                value[1] != L':' || value[2] != L'\\' ||
                value.back() == L'\\') {
                return false;
            }
            for (std::size_t index = 0u; index < value.size(); ++index) {
                const auto character = value[index];
                if (character < 0x20u || character == L'/' ||
                    character == L'<' || character == L'>' ||
                    character == L'"' || character == L'|' ||
                    character == L'?' || character == L'*' ||
                    (character == L':' && index != 1u)) {
                    return false;
                }
            }
            std::size_t componentBegin = 3u;
            while (componentBegin < value.size()) {
                const auto separator = value.find(L'\\', componentBegin);
                const auto component = value.substr(
                    componentBegin,
                    separator == std::wstring_view::npos ?
                        value.size() - componentBegin : separator - componentBegin);
                if (component.empty() || component == L"." || component == L".." ||
                    component.back() == L'.' || component.back() == L' ') {
                    return false;
                }
                if (separator == std::wstring_view::npos) {
                    break;
                }
                componentBegin = separator + 1u;
            }
            try {
                output = std::move(value);
            } catch (...) {
                return false;
            }
            return true;
        }

        [[nodiscard]] bool ReadEnvironmentWide(
            const wchar_t* name,
            std::wstring& value) noexcept
        {
            std::array<wchar_t, kMaxModulePathCharacters + 1u> buffer{};
            const auto length = GetEnvironmentVariableW(
                name,
                buffer.data(),
                static_cast<DWORD>(buffer.size()));
            if (length == 0u || length >= buffer.size()) {
                return false;
            }
            try {
                value.assign(buffer.data(), length);
            } catch (...) {
                return false;
            }
            return true;
        }

        [[nodiscard]] bool ParseModuleSize(
            std::string_view text,
            std::uint64_t& result) noexcept
        {
            if (text.empty() || text.size() > 20u ||
                (text.size() > 1u && text.front() == '0')) {
                return false;
            }
            std::uint64_t parsed = 0u;
            for (const auto character : text) {
                if (character < '0' || character > '9') {
                    return false;
                }
                const auto digit = static_cast<std::uint64_t>(character - '0');
                if (parsed > (kMaxAttestedModuleBytes - digit) / 10u) {
                    return false;
                }
                parsed = parsed * 10u + digit;
            }
            if (parsed == 0u || parsed > kMaxAttestedModuleBytes) {
                return false;
            }
            result = parsed;
            return true;
        }

        struct FileIdentity
        {
            DWORD volume{};
            DWORD indexHigh{};
            DWORD indexLow{};
            std::uint64_t size{};
        };

        [[nodiscard]] bool ReadFileIdentity(
            HANDLE handle,
            FileIdentity& identity) noexcept
        {
            BY_HANDLE_FILE_INFORMATION info{};
            if (!GetFileInformationByHandle(handle, &info) ||
                (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0u ||
                (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0u) {
                return false;
            }
            identity.volume = info.dwVolumeSerialNumber;
            identity.indexHigh = info.nFileIndexHigh;
            identity.indexLow = info.nFileIndexLow;
            identity.size = (static_cast<std::uint64_t>(info.nFileSizeHigh) << 32u) |
                info.nFileSizeLow;
            return identity.size > 0u && identity.size <= kMaxAttestedModuleBytes;
        }

        [[nodiscard]] bool SameFileIdentity(
            const FileIdentity& left,
            const FileIdentity& right) noexcept
        {
            return left.volume == right.volume &&
                left.indexHigh == right.indexHigh &&
                left.indexLow == right.indexLow && left.size == right.size;
        }

        [[nodiscard]] bool FinalDosPath(
            HANDLE handle,
            std::wstring& output) noexcept
        {
            std::array<wchar_t, kMaxModulePathCharacters + 1u> buffer{};
            const auto length = GetFinalPathNameByHandleW(
                handle,
                buffer.data(),
                static_cast<DWORD>(buffer.size()),
                FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
            if (length == 0u || length >= buffer.size()) {
                return false;
            }
            return NormalizeDosPath(
                std::wstring_view(buffer.data(), length), output);
        }

        [[nodiscard]] bool EqualDosPath(
            std::wstring_view left,
            std::wstring_view right) noexcept
        {
            return left.size() == right.size() &&
                CompareStringOrdinal(
                    left.data(), static_cast<int>(left.size()),
                    right.data(), static_cast<int>(right.size()), TRUE) ==
                    CSTR_EQUAL;
        }

        [[nodiscard]] bool ReadAndHashModule(
            HANDLE handle,
            const FileIdentity& initial,
            std::string_view expectedHash,
            NativeModuleAttestation& result) noexcept
        {
            BCRYPT_ALG_HANDLE algorithm = nullptr;
            BCRYPT_HASH_HANDLE hash = nullptr;
            std::array<UCHAR, 4096u> hashObject{};
            std::array<UCHAR, 32u> digest{};
            bool success = false;
            do {
                if (BCryptOpenAlgorithmProvider(
                        &algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0u) != 0) {
                    break;
                }
                DWORD hashObjectLength = 0u;
                DWORD hashLength = 0u;
                DWORD propertyBytes = 0u;
                if (BCryptGetProperty(
                        algorithm, BCRYPT_OBJECT_LENGTH,
                        reinterpret_cast<PUCHAR>(&hashObjectLength),
                        sizeof(hashObjectLength), &propertyBytes, 0u) != 0 ||
                    propertyBytes != sizeof(hashObjectLength) ||
                    BCryptGetProperty(
                        algorithm, BCRYPT_HASH_LENGTH,
                        reinterpret_cast<PUCHAR>(&hashLength),
                        sizeof(hashLength), &propertyBytes, 0u) != 0 ||
                    propertyBytes != sizeof(hashLength) ||
                    hashObjectLength == 0u ||
                    hashObjectLength > hashObject.size() || hashLength != digest.size()) {
                    break;
                }
                if (BCryptCreateHash(
                        algorithm, &hash, hashObject.data(), hashObjectLength,
                        nullptr, 0u, 0u) != 0) {
                    break;
                }
                LARGE_INTEGER zero{};
                if (!SetFilePointerEx(handle, zero, nullptr, FILE_BEGIN)) {
                    break;
                }
                std::array<UCHAR, kHashReadChunk> buffer{};
                std::uint64_t remaining = initial.size;
                bool readFailed = false;
                while (remaining != 0u) {
                    const auto request = static_cast<DWORD>(
                        (std::min)(remaining, static_cast<std::uint64_t>(buffer.size())));
                    DWORD read = 0u;
                    if (!ReadFile(handle, buffer.data(), request, &read, nullptr) ||
                        read != request || read == 0u ||
                        BCryptHashData(hash, buffer.data(), read, 0u) != 0) {
                        readFailed = true;
                        break;
                    }
                    remaining -= read;
                }
                if (readFailed || remaining != 0u ||
                    BCryptFinishHash(hash, digest.data(),
                        static_cast<ULONG>(digest.size()), 0u) != 0) {
                    break;
                }
                std::array<char, 65u> lowercase{};
                constexpr char digits[] = "0123456789abcdef";
                for (std::size_t index = 0u; index < digest.size(); ++index) {
                    lowercase[index * 2u] = digits[digest[index] >> 4u];
                    lowercase[index * 2u + 1u] = digits[digest[index] & 0x0Fu];
                }
                if (!std::equal(
                        expectedHash.begin(), expectedHash.end(), lowercase.begin(),
                        [](char expected, char actual) { return expected == actual; })) {
                    break;
                }
                FileIdentity after{};
                if (!ReadFileIdentity(handle, after) ||
                    !SameFileIdentity(initial, after)) {
                    break;
                }
                result.size = after.size;
                result.sha256 = lowercase;
                success = true;
            } while (false);
            if (hash != nullptr) {
                BCryptDestroyHash(hash);
            }
            if (algorithm != nullptr) {
                BCryptCloseAlgorithmProvider(algorithm, 0u);
            }
            return success;
        }

        [[nodiscard]] bool AttestExpectedMainModule(
            std::wstring_view expectedPath,
            std::uint64_t expectedSize,
            std::string_view expectedHash,
            NativeModuleAttestation& result) noexcept
        {
            if (expectedSize == 0u || expectedSize > kMaxAttestedModuleBytes ||
                !IsHash(expectedHash)) {
                return false;
            }
            std::wstring normalizedExpected;
            if (!NormalizeDosPath(expectedPath, normalizedExpected)) {
                return false;
            }
            const auto module = GetModuleHandleW(nullptr);
            if (module == nullptr) {
                return false;
            }
            MEMORY_BASIC_INFORMATION moduleMemory{};
            if (::VirtualQuery(
                    reinterpret_cast<const void*>(module),
                    &moduleMemory,
                    sizeof(moduleMemory)) != sizeof(moduleMemory) ||
                moduleMemory.Type != MEM_IMAGE) {
                return false;
            }
            std::array<wchar_t, kMaxModulePathCharacters + 1u> mappedPath{};
            const auto mappedLength = GetMappedFileNameW(
                GetCurrentProcess(),
                reinterpret_cast<void*>(module),
                mappedPath.data(),
                static_cast<DWORD>(mappedPath.size()));
            // This is path evidence only.  The NT comparison below is the
            // sole selected-Proton backing-identity relation.
            if (mappedLength == 0u || mappedLength >= mappedPath.size()) {
                return false;
            }
            std::array<wchar_t, kMaxModulePathCharacters + 1u> modulePath{};
            const auto moduleLength = GetModuleFileNameW(
                module, modulePath.data(), static_cast<DWORD>(modulePath.size()));
            if (moduleLength == 0u || moduleLength >= modulePath.size()) {
                return false;
            }
            std::wstring normalizedModule;
            if (!NormalizeDosPath(
                    std::wstring_view(modulePath.data(), moduleLength),
                    normalizedModule) ||
                !EqualDosPath(normalizedModule, normalizedExpected)) {
                return false;
            }
            const auto handle = CreateFileW(
                modulePath.data(), GENERIC_READ,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                nullptr, OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
                nullptr);
            if (handle == INVALID_HANDLE_VALUE) {
                return false;
            }
            bool success = false;
            do {
                FileIdentity initial{};
                if (!ReadFileIdentity(handle, initial) || initial.size != expectedSize) {
                    break;
                }
                std::wstring finalPath;
                if (!FinalDosPath(handle, finalPath) ||
                    !EqualDosPath(finalPath, normalizedExpected) ||
                    !ReadAndHashModule(handle, initial, expectedHash, result)) {
                    break;
                }
                FileIdentity finalIdentity{};
                std::wstring finalPathAfterHash;
                if (!ReadFileIdentity(handle, finalIdentity) ||
                    !SameFileIdentity(initial, finalIdentity) ||
                    !FinalDosPath(handle, finalPathAfterHash) ||
                    !EqualDosPath(finalPathAfterHash, normalizedExpected) ||
                    result.size != expectedSize) {
                    break;
                }
                const auto ntdll = GetModuleHandleW(L"ntdll.dll");
                const auto compare = ntdll == nullptr ? nullptr :
                    reinterpret_cast<NtAreMappedFilesTheSame>(
                        GetProcAddress(ntdll, "NtAreMappedFilesTheSame"));
                if (compare == nullptr) {
                    break;
                }
                HANDLE imageMapping = CreateFileMappingW(
                    handle, nullptr, PAGE_READONLY | SEC_IMAGE, 0u, 0u, nullptr);
                void* imageView = imageMapping == nullptr ? nullptr :
                    MapViewOfFile(imageMapping, FILE_MAP_READ, 0u, 0u, 0u);
                LONG comparisonStatus = 1;
                if (imageView != nullptr) {
                    comparisonStatus = compare(
                        reinterpret_cast<PVOID>(module), imageView);
                }
                bool cleanupSucceeded = true;
                if (imageView != nullptr && !UnmapViewOfFile(imageView)) {
                    cleanupSucceeded = false;
                }
                if (imageMapping != nullptr && !CloseHandle(imageMapping)) {
                    cleanupSucceeded = false;
                }
                if (!cleanupSucceeded || comparisonStatus != 0) {
                    break;
                }

                // FILE_SHARE_WRITE remains necessary for compatibility with
                // the selected Proton image reopen path.  The comparison
                // above therefore does not close the concurrent-write
                // window.  Re-read and completely re-hash the same held
                // handle after the mapped comparison; identity/size alone
                // are insufficient for this final success decision.
                FileIdentity finalHashInitial{};
                std::wstring finalHashPathBefore;
                NativeModuleAttestation finalAttestation{};
                if (!ReadFileIdentity(handle, finalHashInitial) ||
                    finalHashInitial.size != expectedSize ||
                    !FinalDosPath(handle, finalHashPathBefore) ||
                    !EqualDosPath(finalHashPathBefore, normalizedExpected) ||
                    !ReadAndHashModule(
                        handle, finalHashInitial, expectedHash, finalAttestation)) {
                    break;
                }
                FileIdentity finalHashIdentity{};
                std::wstring finalHashPathAfter;
                if (!ReadFileIdentity(handle, finalHashIdentity) ||
                    !SameFileIdentity(finalHashInitial, finalHashIdentity) ||
                    !FinalDosPath(handle, finalHashPathAfter) ||
                    !EqualDosPath(finalHashPathAfter, normalizedExpected) ||
                    finalAttestation.size != expectedSize) {
                    break;
                }
                result = finalAttestation;
                success = true;
            } while (false);
            const bool handleCleanupSucceeded = CloseHandle(handle) != FALSE;
            return success && handleCleanupSucceeded;
        }

        void SetFailure(
            ValidationFailure& failure,
            FailureReason reason,
            FailureDetailKind detailKind = FailureDetailKind::kNone,
            std::uint32_t expected = 0u,
            std::uint32_t observed = 0u) noexcept
        {
            failure.reason = reason;
            failure.detailKind = detailKind;
            failure.expected = expected;
            failure.observed = observed;
        }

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

        [[nodiscard]] bool IsNonce(std::string_view value) noexcept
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

        [[nodiscard]] bool IsReleasePath(
            std::string_view value,
            std::string_view nonce) noexcept
        {
            // The runner publishes a canonical host path through Wine's Z:
            // drive.  Reject traversal and command/control characters before
            // any Win32 API receives the value.
            if (!IsNonce(nonce) || value.size() < 4u || value.size() > 1024u ||
                !value.starts_with("Z:\\")) {
                return false;
            }
            for (std::size_t index = 3u; index < value.size(); ++index) {
                const auto character = value[index];
                if (character == '\0' || character == '\r' || character == '\n' ||
                    character == '/' || character == '<' || character == '>' ||
                    character == ':' || character == '"' || character == '|' ||
                    character == '?' || character == '*') {
                    return false;
                }
            }
            std::size_t componentBegin = 3u;
            while (componentBegin <= value.size()) {
                const auto separator = value.find('\\', componentBegin);
                const auto component = value.substr(
                    componentBegin,
                    separator == std::string_view::npos ?
                        value.size() - componentBegin : separator - componentBegin);
                if (component == "." || component == ".." || component.empty() ||
                    component.back() == '.' || component.back() == ' ') {
                    return false;
                }
                if (separator == std::string_view::npos) {
                    constexpr std::string_view prefix = "root-release-";
                    if (component.size() != prefix.size() + nonce.size() ||
                        !component.starts_with(prefix) ||
                        !std::equal(
                            nonce.begin(), nonce.end(),
                            component.begin() + static_cast<std::ptrdiff_t>(prefix.size()))) {
                        return false;
                    }
                    break;
                }
                componentBegin = separator + 1u;
            }
            return true;
        }

        [[nodiscard]] std::optional<RootRendezvousInputs>
        ReadRootRendezvousInputs()
        {
            const auto nonce = Environment("GRASS_ORACLE_LARGE_REF_NONCE");
            const auto releasePath = Environment("GRASS_ORACLE_LARGE_REF_RELEASE_PATH");
            if (!nonce && !releasePath) {
                return std::nullopt;
            }
            if (!nonce || !releasePath || !IsNonce(*nonce) ||
                !IsReleasePath(*releasePath, *nonce)) {
                return std::nullopt;
            }
            return RootRendezvousInputs{ *nonce, *releasePath };
        }

        [[nodiscard]] bool IsReadableProtection(DWORD protection) noexcept
        {
            // VirtualQuery may return PAGE_GUARD, PAGE_NOCACHE,
            // PAGE_WRITECOMBINE, or future modifiers in the high bits. This
            // diagnostic accepts only the six documented readable base
            // protections and no modifiers; execute-only/no-access and
            // unknown values therefore fail closed.
            if ((protection & ~static_cast<DWORD>(0xFFu)) != 0u) {
                return false;
            }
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
                    !IsReadableProtection(info.Protect)) {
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

        [[nodiscard]] bool IsCaseWorldspace(
            std::string_view caseId,
            RE::FormID worldspace) noexcept
        {
            if (caseId == "stock-solitude") {
                return worldspace == ogc::kSolitudeWorldspaceFormId;
            }
            return (caseId == "fixture-order-a" ||
                    caseId == "fixture-order-b") &&
                worldspace == kFixtureWorldspaceFormId;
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

        [[nodiscard]] AdmissionPlan BuildAdmissionPlan(
            std::string_view caseId,
            std::uint8_t siblingAIndex,
            std::uint8_t siblingBIndex) noexcept
        {
            AdmissionPlan plan{};
            if (caseId == "stock-solitude") {
                plan.plugins[0] = { "Skyrim.esm" };
                plan.plugins[1] = { "Update.esm" };
                plan.plugins[2] = { "Dawnguard.esm" };
                plan.plugins[3] = { "HearthFires.esm" };
                plan.plugins[4] = { "Dragonborn.esm" };
                plan.pluginCount = 5u;
                return plan;
            }
            plan.plugins[0] = { "Skyrim.esm" };
            plan.plugins[1] = { "Update.esm" };
            plan.plugins[2] = { "Dawnguard.esm" };
            plan.plugins[3] = { "HearthFires.esm" };
            plan.plugins[4] = { "Dragonborn.esm" };
            plan.plugins[5] = { "MergeMaster.esm" };
            if (caseId == "fixture-order-a") {
                plan.plugins[6] = { "MergeSiblingA.esp" };
                plan.plugins[7] = { "MergeSiblingB.esp" };
            } else {
                plan.plugins[6] = { "MergeSiblingB.esp" };
                plan.plugins[7] = { "MergeSiblingA.esp" };
            }
            plan.pluginCount = 8u;
            plan.cells[0] = {
                (static_cast<RE::FormID>(siblingAIndex) << 24u) | 0xA08u,
                5,
                0 };
            plan.cells[1] = {
                (static_cast<RE::FormID>(siblingBIndex) << 24u) | 0xA09u,
                7,
                0 };
            plan.cells[2] = {
                (static_cast<RE::FormID>(siblingBIndex) << 24u) | 0xA0Au,
                8,
                0 };
            plan.cellCount = 3u;
            return plan;
        }

        [[nodiscard]] bool FilenameEquals(
            const RE::TESFile* file,
            std::string_view expected) noexcept
        {
            if (!file) {
                return false;
            }
            constexpr auto kFilenameCapacity = sizeof(file->fileName);
            for (std::size_t length = 0u; length < kFilenameCapacity; ++length) {
                if (file->fileName[length] == '\0') {
                    return std::string_view(file->fileName, length) == expected;
                }
            }
            return false;
        }

        [[nodiscard]] bool ValidateLoadedPlugins(
            std::string_view caseId,
            AdmissionPlan& plan,
            RE::TESDataHandler*& dataHandler,
            ValidationFailure& failure)
        {
            dataHandler = RE::TESDataHandler::GetSingleton();
            if (!dataHandler) {
                SetFailure(failure, FailureReason::kDataHandlerUnavailable);
                return false;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(dataHandler),
                    sizeof(RE::TESDataHandler))) {
                SetFailure(failure, FailureReason::kDataHandlerUnreadable);
                return false;
            }
            const auto loadedCount = dataHandler->GetLoadedModCount();
            const auto expectedLoadedCount = static_cast<std::uint32_t>(
                plan.pluginCount);
            if (loadedCount != expectedLoadedCount) {
                SetFailure(
                    failure,
                    FailureReason::kFullPluginCountMismatch,
                    FailureDetailKind::kCount,
                    expectedLoadedCount,
                    loadedCount);
                return false;
            }
            const auto loadedLightCount = dataHandler->GetLoadedLightModCount();
            if (loadedLightCount != 0u) {
                SetFailure(
                    failure,
                    FailureReason::kLightPluginCountMismatch,
                    FailureDetailKind::kCount,
                    0u,
                    loadedLightCount);
                return false;
            }
            std::uint8_t siblingAIndex = 0u;
            std::uint8_t siblingBIndex = 0u;
            for (std::size_t index = 0u; index < plan.pluginCount; ++index) {
                const auto loadedIndex = static_cast<std::uint8_t>(index);
                const auto* file = dataHandler->LookupLoadedModByIndex(loadedIndex);
                if (!file) {
                    SetFailure(
                        failure,
                        FailureReason::kPluginEntryUnavailable,
                        FailureDetailKind::kIndex,
                        loadedIndex,
                        0u);
                    return false;
                }
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(file),
                        sizeof(RE::TESFile))) {
                    SetFailure(
                        failure,
                        FailureReason::kPluginEntryUnreadable,
                        FailureDetailKind::kIndex,
                        loadedIndex,
                        loadedIndex);
                    return false;
                }
                if (!FilenameEquals(file, plan.plugins[index].name)) {
                    SetFailure(
                        failure,
                        FailureReason::kPluginNameMismatch,
                        FailureDetailKind::kIndex,
                        loadedIndex,
                        loadedIndex);
                    return false;
                }
                const auto resolvedIndex = dataHandler->GetLoadedModIndex(
                    plan.plugins[index].name);
                if (!resolvedIndex) {
                    SetFailure(
                        failure,
                        FailureReason::kPluginIndexMismatch,
                        FailureDetailKind::kIndex,
                        loadedIndex,
                        0u);
                    return false;
                }
                if (*resolvedIndex != loadedIndex) {
                    SetFailure(
                        failure,
                        FailureReason::kPluginIndexMismatch,
                        FailureDetailKind::kIndex,
                        loadedIndex,
                        *resolvedIndex);
                    return false;
                }
                if (plan.plugins[index].name == "MergeSiblingA.esp") {
                    siblingAIndex = loadedIndex;
                } else if (plan.plugins[index].name == "MergeSiblingB.esp") {
                    siblingBIndex = loadedIndex;
                }
            }
            // Only fixture cases contain sibling-created forms whose runtime
            // indices must be recomputed. Stock's five canonical masters do
            // not use fixture sibling logic.
            if (caseId != "stock-solitude") {
                if (siblingAIndex == 0u || siblingBIndex == 0u) {
                    SetFailure(
                        failure,
                        FailureReason::kPluginIndexMismatch,
                        FailureDetailKind::kIndex,
                        1u,
                        (std::min)(siblingAIndex, siblingBIndex));
                    return false;
                }
                plan = BuildAdmissionPlan(caseId, siblingAIndex, siblingBIndex);
            }
            return true;
        }

        [[nodiscard]] bool ValidateFixtureCell(
            const ExpectedCell& expected,
            RE::FormID expectedWorldspace,
            ValidationFailure& failure)
        {
            auto* cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(
                expected.formId);
            if (!cell) {
                SetFailure(failure, FailureReason::kFixtureCellUnavailable);
                return false;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(cell),
                    sizeof(RE::TESObjectCELL))) {
                SetFailure(failure, FailureReason::kFixtureCellUnreadable);
                return false;
            }
            if (cell->GetFormID() != expected.formId) {
                SetFailure(failure, FailureReason::kFixtureCellFormIdMismatch);
                return false;
            }
            const auto& runtimeData = cell->GetRuntimeData();
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(&runtimeData),
                    sizeof(RE::TESObjectCELL::RUNTIME_DATA)) ||
                !runtimeData.cellData.exterior) {
                SetFailure(
                    failure,
                    FailureReason::kFixtureCellRuntimeDataUnreadable);
                return false;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(runtimeData.cellData.exterior),
                    sizeof(RE::EXTERIOR_DATA))) {
                SetFailure(
                    failure,
                    FailureReason::kFixtureCellRuntimeDataUnreadable);
                return false;
            }
            if (runtimeData.cellData.exterior->cellX != expected.x ||
                runtimeData.cellData.exterior->cellY != expected.y ||
                !runtimeData.worldSpace ||
                !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(runtimeData.worldSpace),
                    sizeof(RE::TESWorldSpace)) ||
                runtimeData.worldSpace->GetFormID() != expectedWorldspace) {
                SetFailure(
                    failure,
                    FailureReason::kFixtureCellIdentityMismatch);
                return false;
            }
            return true;
        }

        [[nodiscard]] const char* FailureText(FailureReason reason) noexcept
        {
            switch (reason) {
            case FailureReason::kEnvironmentRuntimeIdentity:
                return "environment-runtime-identity";
            case FailureReason::kDataHandlerUnavailable:
                return "data-handler-unavailable";
            case FailureReason::kDataHandlerUnreadable:
                return "data-handler-unreadable";
            case FailureReason::kFullPluginCountMismatch:
                return "full-plugin-count-mismatch";
            case FailureReason::kLightPluginCountMismatch:
                return "light-plugin-count-mismatch";
            case FailureReason::kPluginEntryUnavailable:
                return "plugin-entry-unavailable";
            case FailureReason::kPluginEntryUnreadable:
                return "plugin-entry-unreadable";
            case FailureReason::kPluginNameMismatch:
                return "plugin-name-mismatch";
            case FailureReason::kPluginIndexMismatch:
                return "plugin-index-mismatch";
            case FailureReason::kWorldspaceUnavailable:
                return "worldspace-unavailable";
            case FailureReason::kWorldspaceUnreadable:
                return "worldspace-unreadable";
            case FailureReason::kWorldspaceFormIdMismatch:
                return "worldspace-form-id-mismatch";
            case FailureReason::kFixtureCellUnavailable:
                return "fixture-cell-unavailable";
            case FailureReason::kFixtureCellUnreadable:
                return "fixture-cell-unreadable";
            case FailureReason::kFixtureCellFormIdMismatch:
                return "fixture-cell-form-id-mismatch";
            case FailureReason::kFixtureCellRuntimeDataUnreadable:
                return "fixture-cell-runtime-data-unreadable";
            case FailureReason::kFixtureCellIdentityMismatch:
                return "fixture-cell-identity-mismatch";
            case FailureReason::kLargeRefDataUnreadable:
                return "large-ref-data-unreadable";
            case FailureReason::kMapStabilityUnproven:
                return "map-stability-unproven";
            case FailureReason::kNativeModuleAttestationFailed:
                return "native-module-attestation-failed";
            case FailureReason::kAllocationFailure:
                return "allocation-failure";
            case FailureReason::kUnexpectedCaptureFailure:
                return "unexpected-capture-failure";
            case FailureReason::kListenerRegistrationFailed:
                return "listener-registration-failed";
            case FailureReason::kInstallationFailure:
                return "installation-failure";
            }
            return "unknown";
        }

        void AppendFormId(
            std::string& output,
            RE::FormID formId)
        {
            char buffer[9]{};
            std::snprintf(buffer, sizeof(buffer), "%08X", formId);
            output.push_back('"');
            output.append(buffer);
            output.push_back('"');
        }

        [[nodiscard]] std::string BuildAdmissionEvent(
            std::string_view executableHash,
            std::string_view addressLibraryHash,
            std::string_view targetInputHash,
            const NativeModuleAttestation& nativeModule,
            std::string_view caseId,
            RE::FormID worldspace,
            const AdmissionPlan& plan)
        {
            std::string output;
            output.reserve(2048u);
            output.append("{\"schema\":3,\"event\":\"");
            output.append(kAdmissionEvent);
            output.append("\",\"status\":\"blocked\",\"reason\":\"map-stability-unproven\",\"runtime\":\"");
            output.append(kAdmissionRuntime);
            output.append("\",\"phase\":\"");
            output.append(kAdmissionPhase);
            output.append("\",\"executable_sha256\":\"");
            output.append(executableHash);
            output.append("\",\"address_library_sha256\":\"");
            output.append(addressLibraryHash);
            output.append("\",\"target_input_sha256\":\"");
            output.append(targetInputHash);
            output.append("\",\"native_module_relation\":\"");
            output.append(kNativeModuleAttested);
            output.append("\",\"selected_proton_profile_id\":\"");
            output.append(kSelectedProtonProfileId);
            output.append("\",\"selected_proton_profile_sha256\":\"");
            output.append(kSelectedProtonProfileSha256);
            output.append("\",\"native_mapped_image_status\":\"");
            output.append(kNativeMappedImageSameStatus);
            output.append("\",\"main_module_size\":");
            output.append(std::to_string(nativeModule.size));
            output.append(",\"case_id\":\"");
            output.append(caseId);
            output.append("\",\"worldspace_form_id\":");
            AppendFormId(output, worldspace);
            output.append(",\"plugins\":[");
            for (std::size_t index = 0u; index < plan.pluginCount; ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                output.append("{\"index\":");
                output.append(std::to_string(index));
                output.append(",\"name\":\"");
                output.append(plan.plugins[index].name);
                output.append("\"}");
            }
            output.append("],\"cells\":[");
            for (std::size_t index = 0u; index < plan.cellCount; ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                output.append("{\"form_id\":");
                AppendFormId(output, plan.cells[index].formId);
                output.append(",\"x\":");
                output.append(std::to_string(plan.cells[index].x));
                output.append(",\"y\":");
                output.append(std::to_string(plan.cells[index].y));
                output.append(",\"worldspace_form_id\":");
                AppendFormId(output, worldspace);
                output.append("}");
            }
            output.append("]}");
            return output;
        }

        void EmitAdmissionEvent(
            std::string_view executableHash,
            std::string_view addressLibraryHash,
            std::string_view targetInputHash,
            const NativeModuleAttestation& nativeModule,
            std::string_view caseId,
            RE::FormID worldspace,
            const AdmissionPlan& plan)
        {
            const auto event = BuildAdmissionEvent(
                executableHash,
                addressLibraryHash,
                targetInputHash,
                nativeModule,
                caseId,
                worldspace,
                plan);
            SKSE::log::info("{}", event);
        }

        struct RefusalAttestation
        {
            bool hasIdentity{};
            std::string_view executableHash;
            std::string_view addressLibraryHash;
            std::string_view targetInputHash;
            std::string_view caseId;
            RE::FormID worldspace{};
        };

        [[nodiscard]] std::string BuildRefusalEvent(
            const RefusalAttestation& attestation,
            const ValidationFailure& failure)
        {
            std::string output;
            output.reserve(768u);
            output.append("{\"schema\":3,\"event\":\"");
            output.append(kRefusalEvent);
            output.append("\",\"status\":\"blocked\",\"reason\":\"");
            output.append(FailureText(failure.reason));
            output.append("\",\"runtime\":\"");
            output.append(kAdmissionRuntime);
            output.append("\",\"phase\":\"");
            output.append(kAdmissionPhase);
            output.push_back('"');
            if (attestation.hasIdentity) {
                output.append(",\"executable_sha256\":\"");
                output.append(attestation.executableHash);
                output.append("\",\"address_library_sha256\":\"");
                output.append(attestation.addressLibraryHash);
                output.append("\",\"target_input_sha256\":\"");
                output.append(attestation.targetInputHash);
                output.append("\",\"case_id\":\"");
                output.append(attestation.caseId);
                output.append("\",\"worldspace_form_id\":");
                AppendFormId(output, attestation.worldspace);
                if (failure.reason == FailureReason::kNativeModuleAttestationFailed) {
                    output.append(",\"native_module_relation\":\"");
                    output.append(kNativeModuleUnestablished);
                    output.append("\",\"selected_proton_profile_id\":\"");
                    output.append(kSelectedProtonProfileId);
                    output.append("\",\"selected_proton_profile_sha256\":\"");
                    output.append(kSelectedProtonProfileSha256);
                    output.append("\",\"native_mapped_image_status\":\"");
                    output.append(kNativeModuleUnestablished);
                    output.push_back('"');
                }
            }
            if (failure.detailKind == FailureDetailKind::kCount) {
                output.append(",\"expected_count\":");
                output.append(std::to_string(failure.expected));
                output.append(",\"observed_count\":");
                output.append(std::to_string(failure.observed));
            } else if (failure.detailKind == FailureDetailKind::kIndex) {
                output.append(",\"expected_index\":");
                output.append(std::to_string(failure.expected));
                output.append(",\"observed_index\":");
                output.append(std::to_string(failure.observed));
            }
            output.push_back('}');
            return output;
        }

        void EmitRefusalEvent(
            const RefusalAttestation& attestation,
            const ValidationFailure& failure)
        {
            const auto event = BuildRefusalEvent(attestation, failure);
            SKSE::log::info("{}", event);
        }

        void AppendHexAddress(std::string& output, std::uintptr_t value)
        {
            char buffer[19]{};
            std::snprintf(
                buffer,
                sizeof(buffer),
                "0x%016llX",
                static_cast<unsigned long long>(value));
            output.append(buffer);
        }

        [[nodiscard]] std::string BuildRootRendezvousEvent(
            const RootRendezvousInputs& inputs,
            std::string_view executableHash,
            std::string_view addressLibraryHash,
            std::string_view targetInputHash,
            const NativeModuleAttestation& nativeModule,
            std::string_view caseId,
            RE::FormID worldspace,
            std::uintptr_t rootAddress,
            const MEMORY_BASIC_INFORMATION& region)
        {
            std::string output;
            output.reserve(1024u);
            output.append("{\"schema\":3,\"event\":\"");
            output.append(kRootRendezvousEvent);
            output.append(
                "\",\"status\":\"held\",\"operation_nonce\":\"");
            output.append(inputs.nonce);
            output.append("\",\"runtime\":\"");
            output.append(kAdmissionRuntime);
            output.append("\",\"phase\":\"");
            output.append(kRootRendezvousPhase);
            output.append("\",\"case_id\":\"");
            output.append(caseId);
            output.append("\",\"worldspace_form_id\":");
            AppendFormId(output, worldspace);
            output.append(",\"executable_sha256\":\"");
            output.append(executableHash);
            output.append("\",\"address_library_sha256\":\"");
            output.append(addressLibraryHash);
            output.append("\",\"target_input_sha256\":\"");
            output.append(targetInputHash);
            output.append("\",\"native_module_relation\":\"");
            output.append(kNativeModuleAttested);
            output.append("\",\"selected_proton_profile_id\":\"");
            output.append(kSelectedProtonProfileId);
            output.append("\",\"selected_proton_profile_sha256\":\"");
            output.append(kSelectedProtonProfileSha256);
            output.append("\",\"native_mapped_image_status\":\"");
            output.append(kNativeMappedImageSameStatus);
            output.append("\",\"main_module_size\":");
            output.append(std::to_string(nativeModule.size));
            output.append(",\"windows_process_id\":");
            output.append(std::to_string(GetCurrentProcessId()));
            output.append(",\"root_address\":\"");
            AppendHexAddress(output, rootAddress);
            output.append("\",\"root_size\":144,\"region_base\":\"");
            AppendHexAddress(
                output,
                reinterpret_cast<std::uintptr_t>(region.BaseAddress));
            output.append("\",\"region_size\":\"");
            AppendHexAddress(output, region.RegionSize);
            output.append("\",\"region_protect\":");
            output.append(std::to_string(region.Protect));
            output.append(",\"linux_pid_binding\":\"not-established\"}");
            return output;
        }

        [[nodiscard]] std::string BuildRootReleaseAckEvent(
            const RootRendezvousInputs& inputs,
            std::string_view executableHash,
            std::string_view addressLibraryHash,
            std::string_view targetInputHash,
            const NativeModuleAttestation& nativeModule,
            std::string_view caseId,
            RE::FormID worldspace,
            std::uintptr_t rootAddress)
        {
            std::string output;
            output.reserve(768u);
            output.append("{\"schema\":3,\"event\":\"");
            output.append(kRootReleaseAckEvent);
            output.append(
                "\",\"status\":\"accepted\",\"operation_nonce\":\"");
            output.append(inputs.nonce);
            output.append("\",\"runtime\":\"");
            output.append(kAdmissionRuntime);
            output.append("\",\"phase\":\"");
            output.append(kRootRendezvousPhase);
            output.append("\",\"case_id\":\"");
            output.append(caseId);
            output.append("\",\"worldspace_form_id\":");
            AppendFormId(output, worldspace);
            output.append(",\"executable_sha256\":\"");
            output.append(executableHash);
            output.append("\",\"address_library_sha256\":\"");
            output.append(addressLibraryHash);
            output.append("\",\"target_input_sha256\":\"");
            output.append(targetInputHash);
            output.append("\",\"native_module_relation\":\"");
            output.append(kNativeModuleAttested);
            output.append("\",\"selected_proton_profile_id\":\"");
            output.append(kSelectedProtonProfileId);
            output.append("\",\"selected_proton_profile_sha256\":\"");
            output.append(kSelectedProtonProfileSha256);
            output.append("\",\"native_mapped_image_status\":\"");
            output.append(kNativeMappedImageSameStatus);
            output.append("\",\"main_module_size\":");
            output.append(std::to_string(nativeModule.size));
            output.append(",\"windows_process_id\":");
            output.append(std::to_string(GetCurrentProcessId()));
            output.append(",\"root_address\":\"");
            AppendHexAddress(output, rootAddress);
            output.append("\",\"root_size\":144,\"bounded_hold_release_accepted\":true}");
            return output;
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

        [[nodiscard]] bool ReleaseNonceMatches(
            const RootRendezvousInputs& inputs) noexcept
        {
            const auto handle = CreateFileA(
                inputs.releasePath.c_str(),
                GENERIC_READ,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                nullptr,
                OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL,
                nullptr);
            if (handle == INVALID_HANDLE_VALUE) {
                return false;
            }
            LARGE_INTEGER size{};
            bool matches = false;
            if (GetFileSizeEx(handle, &size) && size.QuadPart >= 0 &&
                size.QuadPart <= 128) {
                std::array<char, 128u> buffer{};
                DWORD read = 0u;
                const auto requested = static_cast<DWORD>(size.QuadPart);
                if (ReadFile(handle, buffer.data(), requested, &read, nullptr) &&
                    read == requested) {
                    matches = read == inputs.nonce.size() + 1u &&
                        buffer[read - 1u] == '\n' &&
                        std::equal(
                            inputs.nonce.begin(),
                            inputs.nonce.end(),
                            buffer.begin());
                }
            }
            CloseHandle(handle);
            return matches;
        }

        [[nodiscard]] bool WaitForRootRelease(
            const RootRendezvousInputs& inputs) noexcept
        {
            const auto started = GetTickCount64();
            while (GetTickCount64() - started <
                   kRootRendezvousTimeoutMilliseconds) {
                if (ReleaseNonceMatches(inputs)) {
                    return true;
                }
                Sleep(25u);
            }
            LogFailure(FailureReason::kUnexpectedCaptureFailure);
            return false;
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
                std::wstring expectedModulePath;
                const auto expectedModulePathPresent = ReadEnvironmentWide(
                    L"GRASS_ORACLE_EXPECTED_MODULE_PATH", expectedModulePath);
                const auto expectedModuleSizeText = Environment(
                    "GRASS_ORACLE_EXPECTED_MODULE_SIZE");
                const auto addressLibraryHash = Environment(
                    "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256");
                const auto targetInputHash = Environment(
                    "GRASS_ORACLE_TARGET_INPUT_SHA256");
                const auto selectedProtonProfileId = Environment(
                    "GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID");
                const auto selectedProtonProfileSha256 = Environment(
                    "GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256");
                const auto caseId = Environment("GRASS_ORACLE_LARGE_REF_CASE");
                RE::FormID expectedWorldspace = 0u;
                const auto module = GetModuleHandleW(nullptr);
                const auto runtime = REL::Module::get().version();
                std::uint64_t expectedModuleSize = 0u;
                NativeModuleAttestation nativeModule{};
                ValidationFailure failure{};
                if (module == nullptr ||
                    runtime.major() != 1u || runtime.minor() != 6u ||
                    runtime.patch() != 1170u || runtime.build() != 0u ||
                    !expectedWorldspaceText ||
                    !IsExactWorldspaceToken(*expectedWorldspaceText, expectedWorldspace) ||
                    !executableHash || !addressLibraryHash || !targetInputHash ||
                    !selectedProtonProfileId || !selectedProtonProfileSha256 ||
                    !IsSelectedProtonProfile(
                        *selectedProtonProfileId, *selectedProtonProfileSha256) ||
                    !caseId || !IsAllowedCase(*caseId) ||
                    !IsCaseWorldspace(*caseId, expectedWorldspace) ||
                    !IsHash(*executableHash) || !IsHash(*addressLibraryHash) ||
                    !IsHash(*targetInputHash) || !expectedModulePathPresent ||
                    !expectedModuleSizeText ||
                    !ParseModuleSize(*expectedModuleSizeText, expectedModuleSize)) {
                    SetFailure(failure, FailureReason::kEnvironmentRuntimeIdentity);
                    EmitRefusalEvent({}, failure);
                    return;
                }
                const RefusalAttestation attestation{
                    true,
                    *executableHash,
                    *addressLibraryHash,
                    *targetInputHash,
                    *caseId,
                    expectedWorldspace };
                if (!AttestExpectedMainModule(
                        expectedModulePath, expectedModuleSize, *executableHash,
                        nativeModule)) {
                    SetFailure(failure, FailureReason::kNativeModuleAttestationFailed);
                    EmitRefusalEvent(attestation, failure);
                    return;
                }
                AdmissionPlan plan = BuildAdmissionPlan(*caseId, 0u, 0u);
                RE::TESDataHandler* dataHandler = nullptr;
                if (!ValidateLoadedPlugins(*caseId, plan, dataHandler, failure)) {
                    EmitRefusalEvent(attestation, failure);
                    return;
                }
                (void)dataHandler;
                auto* worldspace = RE::TESForm::LookupByID<RE::TESWorldSpace>(
                    expectedWorldspace);
                // Validate the complete object before calling GetFormID or
                // taking a member address. A lookup pointer is not proof that
                // the object is readable. Loaded-plugin admission must pass
                // before this target lookup so an unexpected load order cannot
                // trigger target/member reads.
                if (!worldspace ||
                    !IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(worldspace),
                    sizeof(RE::TESWorldSpace))) {
                    SetFailure(
                        failure,
                        worldspace ? FailureReason::kWorldspaceUnreadable :
                                     FailureReason::kWorldspaceUnavailable);
                    EmitRefusalEvent(attestation, failure);
                    return;
                }
                if (worldspace->GetFormID() != expectedWorldspace) {
                    SetFailure(failure, FailureReason::kWorldspaceFormIdMismatch);
                    EmitRefusalEvent(attestation, failure);
                    return;
                }
                for (std::size_t index = 0u; index < plan.cellCount; ++index) {
                    if (!ValidateFixtureCell(
                            plan.cells[index], expectedWorldspace, failure)) {
                        EmitRefusalEvent(attestation, failure);
                        return;
                    }
                }
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(&worldspace->largeRefData),
                        sizeof(RE::BGSLargeRefData))) {
                    SetFailure(failure, FailureReason::kLargeRefDataUnreadable);
                    EmitRefusalEvent(attestation, failure);
                    return;
                }

                // CommonLib's BSTHashMap node/lock ownership and kDataLoaded
                // thread immutability are not pinned by current evidence.
                // Never iterate these live maps speculatively. This explicit
                // gate emits no map content and is the only safe runtime
                // result until a synchronized snapshot seam is established.
                EmitAdmissionEvent(
                    *executableHash,
                    *addressLibraryHash,
                    *targetInputHash,
                    nativeModule,
                    *caseId,
                    expectedWorldspace,
                    plan);

                // The schema-3 admission event remains diagnostic-only.  A
                // fixture-only nonce enables a separate, bounded rendezvous
                // after the complete 0x90 root readability check.  This event
                // publishes no map content and makes no Linux PID claim.
                if (*caseId == "fixture-order-a" ||
                    *caseId == "fixture-order-b") {
                    const auto rendezvous = ReadRootRendezvousInputs();
                    if (rendezvous) {
                        const auto rootAddress = reinterpret_cast<std::uintptr_t>(
                            &worldspace->largeRefData);
                        MEMORY_BASIC_INFORMATION region{};
                        if (::VirtualQuery(
                                reinterpret_cast<const void*>(rootAddress),
                                &region,
                                sizeof(region)) == sizeof(region) &&
                            region.State == MEM_COMMIT &&
                            IsReadableProtection(region.Protect) &&
                            reinterpret_cast<std::uintptr_t>(region.BaseAddress) <=
                                rootAddress &&
                            reinterpret_cast<std::uintptr_t>(region.BaseAddress) <=
                                UINTPTR_MAX - region.RegionSize &&
                            rootAddress < reinterpret_cast<std::uintptr_t>(
                                region.BaseAddress) + region.RegionSize &&
                            rootAddress <= UINTPTR_MAX -
                                sizeof(RE::BGSLargeRefData) &&
                            rootAddress + sizeof(RE::BGSLargeRefData) <=
                                reinterpret_cast<std::uintptr_t>(
                                    region.BaseAddress) + region.RegionSize) {
                            const auto event = BuildRootRendezvousEvent(
                                *rendezvous,
                                *executableHash,
                                *addressLibraryHash,
                                *targetInputHash,
                                nativeModule,
                                *caseId,
                                expectedWorldspace,
                                rootAddress,
                                region);
                            SKSE::log::info("{}", event);
                            if (WaitForRootRelease(*rendezvous)) {
                                // Keep this acknowledgement inside the
                                // bounded native hold. The Linux runner may
                                // accept the census/release only after this
                                // exact nonce/root/hash-bound event appears.
                                SKSE::log::info(
                                    "{}",
                                    BuildRootReleaseAckEvent(
                                        *rendezvous,
                                        *executableHash,
                                        *addressLibraryHash,
                                        *targetInputHash,
                                        nativeModule,
                                        *caseId,
                                        expectedWorldspace,
                                        rootAddress));
                            }
                        }
                    }
                }
            } catch (const std::bad_alloc&) {
                LogFailure(FailureReason::kAllocationFailure);
            } catch (...) {
                LogFailure(FailureReason::kUnexpectedCaptureFailure);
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
            std::wstring expectedModulePath;
            const auto expectedModulePathPresent = ReadEnvironmentWide(
                L"GRASS_ORACLE_EXPECTED_MODULE_PATH", expectedModulePath);
            const auto expectedModuleSizeText = Environment(
                "GRASS_ORACLE_EXPECTED_MODULE_SIZE");
            const auto addressLibraryHash = Environment(
                "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256");
            const auto targetInputHash = Environment(
                "GRASS_ORACLE_TARGET_INPUT_SHA256");
            const auto selectedProtonProfileId = Environment(
                "GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID");
            const auto selectedProtonProfileSha256 = Environment(
                "GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256");
            const auto caseId = Environment("GRASS_ORACLE_LARGE_REF_CASE");
            RE::FormID worldspace = 0u;
            const auto runtime = REL::Module::get().version();
            std::uint64_t expectedModuleSize = 0u;
            NativeModuleAttestation nativeModule{};
            if (GetModuleHandleW(nullptr) == nullptr ||
                runtime.major() != 1u || runtime.minor() != 6u ||
                runtime.patch() != 1170u || runtime.build() != 0u ||
                !worldspaceText || !IsExactWorldspaceToken(*worldspaceText, worldspace) ||
                !executableHash || !addressLibraryHash || !targetInputHash ||
                !selectedProtonProfileId || !selectedProtonProfileSha256 ||
                !IsSelectedProtonProfile(
                    *selectedProtonProfileId, *selectedProtonProfileSha256) ||
                !caseId ||
                !IsAllowedCase(*caseId) || !IsCaseWorldspace(*caseId, worldspace) ||
                !IsHash(*executableHash) ||
                !IsHash(*addressLibraryHash) || !IsHash(*targetInputHash) ||
                !expectedModulePathPresent || !expectedModuleSizeText ||
                !ParseModuleSize(*expectedModuleSizeText, expectedModuleSize)) {
                LogFailure(FailureReason::kEnvironmentRuntimeIdentity);
                return false;
            }
            const RefusalAttestation attestation{
                true,
                *executableHash,
                *addressLibraryHash,
                *targetInputHash,
                *caseId,
                worldspace };
            if (!AttestExpectedMainModule(
                    expectedModulePath, expectedModuleSize, *executableHash,
                    nativeModule)) {
                ValidationFailure failure{};
                SetFailure(failure, FailureReason::kNativeModuleAttestationFailed);
                EmitRefusalEvent(attestation, failure);
                LogFailure(FailureReason::kNativeModuleAttestationFailed);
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
