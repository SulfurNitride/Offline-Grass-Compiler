#include "ogc/PrivateOutput.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <limits>
#include <random>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool PrivateOutputPathsAlias(
            const std::filesystem::path& first,
            const std::filesystem::path& second,
            bool& aliases,
            std::string& error)
        {
            aliases = false;
            if (first.empty() || second.empty()) {
                error = "private manifest output path is empty";
                return false;
            }
            std::error_code firstError;
            std::error_code secondError;
            const auto firstAbsolute = std::filesystem::absolute(first, firstError);
            const auto secondAbsolute = std::filesystem::absolute(second, secondError);
            if (firstError || secondError) {
                error = "private manifest output path could not be made absolute";
                return false;
            }
            const auto firstLexical = firstAbsolute.lexically_normal();
            const auto secondLexical = secondAbsolute.lexically_normal();
            if (firstLexical == secondLexical) {
                aliases = true;
                return true;
            }

            std::error_code firstCanonicalError;
            std::error_code secondCanonicalError;
            const auto firstCanonical = std::filesystem::weakly_canonical(
                firstLexical, firstCanonicalError);
            const auto secondCanonical = std::filesystem::weakly_canonical(
                secondLexical, secondCanonicalError);
            if (firstCanonicalError || secondCanonicalError) {
                error = "private manifest output path could not be canonicalized";
                return false;
            }
            if (firstCanonical == secondCanonical) {
                aliases = true;
                return true;
            }

            std::error_code firstStatusError;
            std::error_code secondStatusError;
            const auto firstStatus = std::filesystem::symlink_status(
                firstLexical, firstStatusError);
            const auto secondStatus = std::filesystem::symlink_status(
                secondLexical, secondStatusError);
            const auto missing = std::make_error_code(
                std::errc::no_such_file_or_directory);
            if ((firstStatusError && firstStatusError != missing) ||
                (secondStatusError && secondStatusError != missing)) {
                error = "private manifest output status could not be inspected";
                return false;
            }
            if (std::filesystem::exists(firstStatus) &&
                std::filesystem::exists(secondStatus)) {
                std::error_code equivalentError;
                aliases = std::filesystem::equivalent(
                    firstLexical, secondLexical, equivalentError);
                if (equivalentError) {
                    error =
                        "private manifest output equivalence could not be inspected";
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] std::uint64_t EntropySeed() noexcept
        {
            static std::atomic<std::uint64_t> sequence{ 0u };
            auto seed = static_cast<std::uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count());
            seed ^= sequence.fetch_add(1u, std::memory_order_relaxed) +
                0x9E3779B97F4A7C15ull;
            try {
                std::random_device random;
                seed ^= static_cast<std::uint64_t>(random()) << 32u;
                seed ^= static_cast<std::uint64_t>(random());
            } catch (...) {
                // Exclusivity, rather than name unpredictability, provides
                // correctness. The monotonic/time seed remains a fallback.
            }
            return seed;
        }

        [[nodiscard]] std::filesystem::path GeneratedCandidate(
            const std::filesystem::path& target,
            std::uint64_t seed,
            std::uint32_t attempt)
        {
            const auto parent = target.has_parent_path() ?
                target.parent_path() : std::filesystem::path(".");
            const auto filename = target.filename().empty() ?
                std::string("manifest") : target.filename().string();
            return parent / (filename + ".ogc-tmp-" +
                std::to_string(seed) + "-" + std::to_string(attempt));
        }

        [[nodiscard]] bool IsSibling(
            const std::filesystem::path& target,
            const std::filesystem::path& candidate) noexcept
        {
            const auto targetParent = target.has_parent_path() ?
                target.parent_path() : std::filesystem::path(".");
            const auto candidateParent = candidate.has_parent_path() ?
                candidate.parent_path() : std::filesystem::path(".");
            return targetParent.lexically_normal() ==
                candidateParent.lexically_normal();
        }

#ifdef _WIN32
        enum class CreateStatus { opened, collision, failed };

        struct TemporaryHandle
        {
            HANDLE value{ INVALID_HANDLE_VALUE };
            bool created{};
        };

        [[nodiscard]] CreateStatus CreateExclusive(
            const std::filesystem::path& candidate,
            TemporaryHandle& handle,
            std::string& error)
        {
            handle = {};
            // CREATE_NEW rejects a pre-existing candidate. Windows applies the
            // process default/inherited DACL here; unlike POSIX mode 0600,
            // this is not an explicit restrictive-permission guarantee.
            const auto native = candidate.wstring();
            handle.value = CreateFileW(
                native.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle.value != INVALID_HANDLE_VALUE) {
                handle.created = true;
                return CreateStatus::opened;
            }
            const auto code = GetLastError();
            if (code == ERROR_FILE_EXISTS || code == ERROR_ALREADY_EXISTS)
                return CreateStatus::collision;
            error = "private manifest temporary file could not be created: " +
                std::system_category().message(static_cast<int>(code));
            return CreateStatus::failed;
        }

        [[nodiscard]] bool CloseTemporary(
            TemporaryHandle& handle,
            std::string& error)
        {
            if (handle.value == INVALID_HANDLE_VALUE) return true;
            const auto value = handle.value;
            handle.value = INVALID_HANDLE_VALUE;
            if (CloseHandle(value)) return true;
            error = "private manifest temporary file close failed";
            return false;
        }

        void RemoveTemporary(
            const std::filesystem::path& candidate) noexcept
        {
            const auto native = candidate.wstring();
            DeleteFileW(native.c_str());
        }

        [[nodiscard]] bool WriteTemporary(
            TemporaryHandle& handle,
            std::string_view bytes,
            std::string& error)
        {
            std::size_t offset = 0u;
            while (offset < bytes.size()) {
                const auto remaining = bytes.size() - offset;
                const auto count = static_cast<DWORD>(std::min<std::size_t>(
                    remaining, (std::numeric_limits<DWORD>::max)()));
                DWORD written = 0u;
                if (!WriteFile(
                        handle.value, bytes.data() + offset, count,
                        &written, nullptr) || written == 0u ||
                    written > count) {
                    error = "private manifest temporary file write failed";
                    return false;
                }
                offset += written;
            }
            if (!FlushFileBuffers(handle.value)) {
                error = "private manifest temporary file flush failed";
                return false;
            }
            return CloseTemporary(handle, error);
        }
#else
        enum class CreateStatus { opened, collision, failed };

        struct TemporaryHandle
        {
            int value{ -1 };
            bool created{};
        };

        [[nodiscard]] CreateStatus CreateExclusive(
            const std::filesystem::path& candidate,
            TemporaryHandle& handle,
            std::string& error)
        {
            handle = {};
            int flags = O_WRONLY | O_CREAT | O_EXCL;
#ifndef O_NOFOLLOW
            error =
                "private manifest temporary creation lacks no-follow support";
            return CreateStatus::failed;
#else
            flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
            flags |= O_CLOEXEC;
#endif
            int descriptor = -1;
            do {
                descriptor = ::open(
                    candidate.c_str(), flags, S_IRUSR | S_IWUSR);
            } while (descriptor < 0 && errno == EINTR);
            if (descriptor >= 0) {
                handle.value = descriptor;
                handle.created = true;
                return CreateStatus::opened;
            }
            if (errno == EEXIST || errno == ELOOP)
                return CreateStatus::collision;
            error = "private manifest temporary file could not be created: " +
                std::system_category().message(errno);
            return CreateStatus::failed;
        }

        [[nodiscard]] bool CloseTemporary(
            TemporaryHandle& handle,
            std::string& error)
        {
            if (handle.value < 0) return true;
            const auto descriptor = handle.value;
            handle.value = -1;
            if (::close(descriptor) == 0) return true;
            error = "private manifest temporary file close failed";
            return false;
        }

        void RemoveTemporary(
            const std::filesystem::path& candidate) noexcept
        {
            (void)::unlink(candidate.c_str());
        }

        [[nodiscard]] bool SyncTemporary(
            TemporaryHandle& handle,
            std::string& error)
        {
            int result = -1;
            do {
                result = ::fsync(handle.value);
            } while (result < 0 && errno == EINTR);
            if (result == 0) return true;
            error = "private manifest temporary file flush failed";
            return false;
        }

        [[nodiscard]] bool WriteTemporary(
            TemporaryHandle& handle,
            std::string_view bytes,
            std::string& error)
        {
            const auto maximumWrite = static_cast<std::size_t>(
                (std::numeric_limits<ssize_t>::max)());
            std::size_t offset = 0u;
            while (offset < bytes.size()) {
                const auto count = std::min(
                    bytes.size() - offset, maximumWrite);
                ssize_t written = -1;
                do {
                    written = ::write(
                        handle.value, bytes.data() + offset, count);
                } while (written < 0 && errno == EINTR);
                if (written <= 0) {
                    error = "private manifest temporary file write failed";
                    return false;
                }
                offset += static_cast<std::size_t>(written);
            }
            if (!SyncTemporary(handle, error)) return false;
            return CloseTemporary(handle, error);
        }
#endif

        void CleanupCreatedTemporary(
            const std::filesystem::path& candidate,
            TemporaryHandle& handle) noexcept
        {
            std::string ignored;
            (void)CloseTemporary(handle, ignored);
            if (handle.created) RemoveTemporary(candidate);
        }

        [[nodiscard]] bool WriteAtomicPrivateFileImpl(
            const std::filesystem::path& target,
            std::string_view bytes,
            std::span<const std::filesystem::path> candidates,
            std::string& error)
        {
            // This path-based implementation intentionally does not attempt
            // a nonportable directory-handle transaction. The caller must
            // provide a trusted target directory that untrusted concurrent
            // actors cannot write or namespace-mutate. Exclusivity protects
            // pre-existing candidate collisions/symlinks; a post-create
            // namespace replacement can invalidate path-based rename or
            // cleanup and is outside this contract.
            const auto seed = EntropySeed();
            constexpr std::uint32_t maximumAttempts = 128u;
            for (std::uint32_t attempt = 0u;
                 attempt < maximumAttempts; ++attempt) {
                const auto candidate = candidates.empty() ?
                    GeneratedCandidate(target, seed, attempt) :
                    candidates[attempt % candidates.size()];
                if (!IsSibling(target, candidate)) {
                    error =
                        "private manifest temporary file must be a target sibling";
                    return false;
                }
                TemporaryHandle handle;
                const auto createStatus = CreateExclusive(
                    candidate, handle, error);
                if (createStatus == CreateStatus::collision) continue;
                if (createStatus == CreateStatus::failed) return false;
                if (!WriteTemporary(handle, bytes, error)) {
                    CleanupCreatedTemporary(candidate, handle);
                    return false;
                }

                std::error_code renameError;
#ifdef _WIN32
                const auto temporaryNative = candidate.wstring();
                const auto targetNative = target.wstring();
                if (!MoveFileExW(
                        temporaryNative.c_str(), targetNative.c_str(),
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                    renameError = std::error_code(
                        static_cast<int>(GetLastError()), std::system_category());
                }
#else
                std::filesystem::rename(candidate, target, renameError);
#endif
                if (renameError) {
                    error = "private manifest atomic replacement failed";
                    CleanupCreatedTemporary(candidate, handle);
                    return false;
                }
                return true;
            }
            error = "private manifest temporary name collisions exhausted";
            return false;
        }
    }

    bool ValidatePrivateOutputPaths(
        const std::optional<std::filesystem::path>& legacy,
        const std::optional<std::filesystem::path>& references,
        std::string& error)
    {
        return ValidatePrivateOutputPaths(legacy, references, std::nullopt, error);
    }

    bool ValidatePrivateOutputPaths(
        const std::optional<std::filesystem::path>& legacy,
        const std::optional<std::filesystem::path>& references,
        const std::optional<std::filesystem::path>& placement,
        std::string& error)
    {
        const std::array<const std::optional<std::filesystem::path>*, 3> paths{
            &legacy, &references, &placement };
        for (std::size_t first = 0u; first < paths.size(); ++first) {
            if (!*paths[first]) continue;
            for (std::size_t second = first + 1u;
                 second < paths.size(); ++second) {
                if (!*paths[second]) continue;
                bool aliases = false;
                if (!PrivateOutputPathsAlias(
                        **paths[first], **paths[second], aliases, error)) {
                    return false;
                }
                if (aliases) {
                    error = "private manifest outputs resolve to the same target";
                    return false;
                }
            }
        }
        return true;
    }

    namespace detail
    {
        bool WriteAtomicPrivateFileWithCandidates(
            const std::filesystem::path& target,
            std::string_view bytes,
            std::span<const std::filesystem::path> candidates,
            std::string& error)
        {
            return WriteAtomicPrivateFileImpl(target, bytes, candidates, error);
        }
    }

    bool WriteAtomicPrivateFile(
        const std::filesystem::path& target,
        std::string_view bytes,
        std::string& error)
    {
        return WriteAtomicPrivateFileImpl(target, bytes, {}, error);
    }
}
