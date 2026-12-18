#include "ogc/CgidFile.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <new>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace ogc
{
    namespace
    {
        constexpr std::size_t kTemporaryAttempts = 128;
        std::atomic<std::uint64_t> temporarySequence{};

        CgidResult<std::size_t> Failure(std::string message)
        {
            return { 0, std::move(message), 0 };
        }

        class TemporaryFile
        {
        public:
            explicit TemporaryFile(std::filesystem::path path) :
                path_(std::move(path))
            {}

            TemporaryFile(const TemporaryFile&) = delete;
            TemporaryFile& operator=(const TemporaryFile&) = delete;

            ~TemporaryFile()
            {
                if (!path_.empty()) {
                    std::error_code ignored;
                    std::filesystem::remove(path_, ignored);
                }
            }

            [[nodiscard]] const std::filesystem::path& Path() const noexcept
            {
                return path_;
            }

        private:
            std::filesystem::path path_;
        };

        FILE* OpenExclusive(
            const std::filesystem::path& path,
            int& openError)
        {
#if defined(_WIN32)
            FILE* stream{};
            openError = _wfopen_s(&stream, path.c_str(), L"wbx");
            if (openError != 0) {
                return nullptr;
            }
            return stream;
#else
            auto* stream = std::fopen(path.c_str(), "wbx");
            openError = stream == nullptr ? errno : 0;
            return stream;
#endif
        }

        std::filesystem::path MakeTemporaryPath(
            const std::filesystem::path& destination,
            std::uint64_t attempt)
        {
            const auto now = static_cast<std::uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count());
            const auto sequence = temporarySequence.fetch_add(
                1, std::memory_order_relaxed);
            auto name = destination.filename().native();
            const auto suffix = std::filesystem::path(
                ".ogc-tmp-" + std::to_string(now) + '-' +
                std::to_string(sequence) + '-' +
                std::to_string(attempt)).native();
            name += suffix;
            return destination.parent_path() / std::filesystem::path(name);
        }

        bool WriteAll(
            FILE* stream,
            std::span<const std::byte> bytes,
            std::string& error)
        {
            std::size_t offset = 0;
            while (offset != bytes.size()) {
                const auto written = std::fwrite(
                    bytes.data() + offset,
                    1,
                    bytes.size() - offset,
                    stream);
                if (written == 0) {
                    error = "failed while writing the temporary CGID";
                    return false;
                }
                offset += written;
            }
            if (std::fflush(stream) != 0 || std::ferror(stream) != 0) {
                error = "failed to flush the temporary CGID";
                return false;
            }
            return true;
        }

        CgidResult<std::vector<std::byte>> ReadRegularFile(
            const std::filesystem::path& path)
        {
            CgidResult<std::vector<std::byte>> result;
            std::error_code statusError;
            const auto status = std::filesystem::symlink_status(path, statusError);
            if (statusError || !std::filesystem::is_regular_file(status)) {
                result.error = "temporary CGID is not a regular file";
                return result;
            }
            std::error_code sizeError;
            const auto size = std::filesystem::file_size(path, sizeError);
            if (sizeError ||
                size > static_cast<std::uintmax_t>(
                    (std::numeric_limits<std::size_t>::max)()) ||
                size > static_cast<std::uintmax_t>(
                    (std::numeric_limits<std::streamsize>::max)())) {
                result.error = "could not determine a supported temporary CGID size";
                return result;
            }
            result.value.resize(static_cast<std::size_t>(size));
            std::ifstream stream(path, std::ios::binary);
            if (!stream) {
                result.error = "could not reopen the temporary CGID";
                return result;
            }
            stream.read(
                reinterpret_cast<char*>(result.value.data()),
                static_cast<std::streamsize>(result.value.size()));
            if ((!stream && !result.value.empty()) || stream.bad()) {
                result.error = "could not reread the complete temporary CGID";
                return result;
            }
            return result;
        }

        CgidFileIdentityResult IdentityResult(
            CgidFileIdentityStatus status,
            std::size_t expectedBytes,
            std::size_t observedBytes,
            std::string error = {})
        {
            return {
                status,
                expectedBytes,
                observedBytes,
                std::move(error),
            };
        }

        std::string ValidateDestination(
            const std::filesystem::path& destination,
            CgidWriteMode mode)
        {
            if (destination.empty() || destination.filename().empty() ||
                destination.filename() == "." ||
                destination.filename() == "..") {
                return "CGID destination has no safe filename";
            }
            const auto parent = destination.has_parent_path() ?
                destination.parent_path() : std::filesystem::path(".");
            std::error_code parentError;
            const auto parentStatus =
                std::filesystem::status(parent, parentError);
            if (parentError || !std::filesystem::is_directory(parentStatus)) {
                return "CGID destination parent is not an existing directory";
            }

            std::error_code statusError;
            const auto status =
                std::filesystem::symlink_status(destination, statusError);
            if (statusError &&
                statusError != std::errc::no_such_file_or_directory) {
                return "could not inspect CGID destination: " +
                    statusError.message();
            }
            if (!statusError && std::filesystem::exists(status)) {
                if (!std::filesystem::is_regular_file(status)) {
                    return "existing CGID destination is not a regular file";
                }
                if (mode == CgidWriteMode::createNew) {
                    return "CGID destination already exists";
                }
            } else if (!statusError &&
                status.type() != std::filesystem::file_type::not_found) {
                return "CGID destination has an unsafe filesystem type";
            }
            return {};
        }

        std::error_code PublishNoReplace(
            const std::filesystem::path& temporary,
            const std::filesystem::path& destination)
        {
#if defined(_WIN32)
            if (MoveFileExW(
                    temporary.c_str(),
                    destination.c_str(),
                    MOVEFILE_WRITE_THROUGH) != 0) {
                return {};
            }
            return std::error_code(
                static_cast<int>(GetLastError()), std::system_category());
#elif defined(__linux__) && defined(SYS_renameat2)
            if (syscall(
                    SYS_renameat2,
                    AT_FDCWD,
                    temporary.c_str(),
                    AT_FDCWD,
                    destination.c_str(),
                    RENAME_NOREPLACE) == 0) {
                return {};
            }
            const auto renameError = errno;
            if (renameError != ENOSYS && renameError != EINVAL) {
                return std::error_code(renameError, std::generic_category());
            }
#endif
            std::error_code linkError;
            std::filesystem::create_hard_link(
                temporary, destination, linkError);
            if (linkError) {
                return linkError;
            }
            std::error_code removeError;
            std::filesystem::remove(temporary, removeError);
            return removeError;
        }

        std::error_code PublishReplace(
            const std::filesystem::path& temporary,
            const std::filesystem::path& destination)
        {
#if defined(_WIN32)
            if (MoveFileExW(
                    temporary.c_str(),
                    destination.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0) {
                return {};
            }
            return std::error_code(
                static_cast<int>(GetLastError()), std::system_category());
#else
            std::error_code error;
            std::filesystem::rename(temporary, destination, error);
            return error;
#endif
        }
    }

    CgidFileIdentityResult CompareExistingCgidFile(
        const std::filesystem::path& path,
        std::span<const std::byte> expectedBytes)
    {
        try {
            const auto expectedSize = expectedBytes.size();
            std::error_code statusError;
            const auto status = std::filesystem::symlink_status(
                path, statusError);
            if (statusError == std::errc::no_such_file_or_directory ||
                status.type() == std::filesystem::file_type::not_found) {
                return IdentityResult(
                    CgidFileIdentityStatus::missing,
                    expectedSize,
                    0);
            }
            if (statusError) {
                return IdentityResult(
                    CgidFileIdentityStatus::readError,
                    expectedSize,
                    0,
                    "could not inspect existing CGID: " +
                        statusError.message());
            }
            if (std::filesystem::is_symlink(status) ||
                !std::filesystem::is_regular_file(status)) {
                return IdentityResult(
                    CgidFileIdentityStatus::unsafe,
                    expectedSize,
                    0,
                    "existing CGID is not a regular non-symlink file");
            }

            std::error_code sizeError;
            const auto size = std::filesystem::file_size(path, sizeError);
            if (sizeError ||
                size > static_cast<std::uintmax_t>(
                    (std::numeric_limits<std::size_t>::max)())) {
                return IdentityResult(
                    CgidFileIdentityStatus::readError,
                    expectedSize,
                    0,
                    "could not determine existing CGID size");
            }
            const auto observedSize = static_cast<std::size_t>(size);
            if (observedSize != expectedSize) {
                return IdentityResult(
                    CgidFileIdentityStatus::mismatch,
                    expectedSize,
                    observedSize);
            }
            if (expectedSize > static_cast<std::size_t>(
                    (std::numeric_limits<std::streamsize>::max)())) {
                return IdentityResult(
                    CgidFileIdentityStatus::readError,
                    expectedSize,
                    observedSize,
                    "expected CGID exceeds supported comparison size");
            }

            std::ifstream stream(path, std::ios::binary);
            if (!stream) {
                return IdentityResult(
                    CgidFileIdentityStatus::readError,
                    expectedSize,
                    observedSize,
                    "could not open existing CGID for comparison");
            }
            constexpr std::size_t kComparisonChunkBytes = 64u * 1024u;
            std::array<std::byte, kComparisonChunkBytes> buffer{};
            std::size_t offset = 0;
            while (offset < expectedSize) {
                const auto chunk = (std::min)(
                    kComparisonChunkBytes,
                    expectedSize - offset);
                stream.read(
                    reinterpret_cast<char*>(buffer.data()),
                    static_cast<std::streamsize>(chunk));
                if (stream.gcount() != static_cast<std::streamsize>(chunk)) {
                    return IdentityResult(
                        CgidFileIdentityStatus::readError,
                        expectedSize,
                        offset + static_cast<std::size_t>(
                            (std::max)(stream.gcount(), std::streamsize{ 0 })),
                        "could not read existing CGID completely");
                }
                if (!std::equal(
                        buffer.begin(), buffer.begin() +
                            static_cast<std::ptrdiff_t>(chunk),
                        expectedBytes.begin() +
                            static_cast<std::ptrdiff_t>(offset))) {
                    return IdentityResult(
                        CgidFileIdentityStatus::mismatch,
                        expectedSize,
                        observedSize);
                }
                offset += chunk;
            }
            if (stream.bad()) {
                return IdentityResult(
                    CgidFileIdentityStatus::readError,
                    expectedSize,
                    offset,
                    "existing CGID comparison failed while reading");
            }

            std::error_code finalSizeError;
            const auto finalSize = std::filesystem::file_size(
                path, finalSizeError);
            if (finalSizeError || finalSize != size ||
                finalSize > static_cast<std::uintmax_t>(
                    (std::numeric_limits<std::size_t>::max)())) {
                return IdentityResult(
                    CgidFileIdentityStatus::mismatch,
                    expectedSize,
                    finalSizeError || finalSize > static_cast<std::uintmax_t>(
                        (std::numeric_limits<std::size_t>::max)()) ?
                        observedSize : static_cast<std::size_t>(finalSize));
            }
            return IdentityResult(
                CgidFileIdentityStatus::identical,
                expectedSize,
                observedSize);
        } catch (const std::bad_alloc&) {
            return IdentityResult(
                CgidFileIdentityStatus::readError,
                expectedBytes.size(),
                0,
                "allocation failure while comparing existing CGID");
        }
    }

    CgidResult<std::size_t> WriteCgidFileAtomically(
        const std::filesystem::path& destination,
        const CgidFile& file,
        CgidWriteMode mode,
        std::size_t documentCount)
    {
        const auto encoded = EncodeCgid(file);
        if (!encoded) {
            return Failure("could not encode CGID: " + encoded.error);
        }
        return WriteEncodedCgidFileAtomically(
            destination, file, encoded.value, mode, documentCount);
    }

    CgidResult<std::size_t> WriteEncodedCgidFileAtomically(
        const std::filesystem::path& destination,
        const CgidFile& expectedFile,
        std::span<const std::byte> encodedBytes,
        CgidWriteMode mode,
        std::size_t documentCount)
    {
        if (documentCount == 0) {
            return Failure("a CGID leaf needs at least one document");
        }
        if (const auto error = ValidateDestination(destination, mode);
            !error.empty()) {
            return Failure(error);
        }

        FILE* stream{};
        int openError{};
        std::filesystem::path temporaryPath;
        for (std::size_t attempt = 0;
             attempt < kTemporaryAttempts;
            ++attempt) {
            temporaryPath = MakeTemporaryPath(destination, attempt);
            stream = OpenExclusive(temporaryPath, openError);
            if (stream != nullptr) {
                break;
            }
            if (openError != EEXIST) {
                return Failure(
                    "could not create same-directory temporary CGID: " +
                    std::string(std::strerror(openError)));
            }
        }
        if (stream == nullptr) {
            return Failure("could not allocate a unique temporary CGID name");
        }
        TemporaryFile temporary(temporaryPath);

        std::string writeError;
        bool wrote = true;
        for (std::size_t document = 0;
             wrote && document < documentCount;
             ++document) {
            wrote = WriteAll(stream, encodedBytes, writeError);
        }
        if (std::fclose(stream) != 0 && writeError.empty()) {
            writeError = "failed to close the temporary CGID";
        }
        if (!wrote || !writeError.empty()) {
            return Failure(std::move(writeError));
        }

        const auto reread = ReadRegularFile(temporary.Path());
        if (!reread) {
            return Failure("temporary CGID validation failed: " + reread.error);
        }
        if (reread.value.size() != encodedBytes.size() * documentCount) {
            return Failure("temporary CGID reread differs from staged bytes");
        }
        for (std::size_t document = 0; document < documentCount; ++document) {
            const auto begin = reread.value.begin() +
                static_cast<std::ptrdiff_t>(document * encodedBytes.size());
            if (!std::equal(
                    begin,
                    begin + static_cast<std::ptrdiff_t>(encodedBytes.size()),
                    encodedBytes.begin(),
                    encodedBytes.end())) {
                return Failure("temporary CGID reread differs from staged bytes");
            }
        }
        const std::vector<std::byte> firstDocument(
            reread.value.begin(),
            reread.value.begin() +
                static_cast<std::ptrdiff_t>(encodedBytes.size()));
        const auto decoded = DecodeCgid(firstDocument);
        if (!decoded) {
            CgidResult<std::size_t> result = Failure(
                "temporary CGID decode failed: " + decoded.error);
            result.errorOffset = decoded.errorOffset;
            return result;
        }
        const auto measured = MeasureCgid(decoded.value);
        if (!measured || measured.value != firstDocument.size()) {
            return Failure("temporary CGID measured size does not match file size");
        }
        const auto roundTrip = EncodeCgid(decoded.value);
        if (!roundTrip || roundTrip.value != firstDocument) {
            return Failure("temporary CGID semantic round trip is not byte exact");
        }
        const auto expected = EncodeCgid(expectedFile);
        if (!expected || expected.value != firstDocument) {
            return Failure("temporary CGID does not encode the expected semantic file");
        }

        const auto publishError = mode == CgidWriteMode::replaceExisting ?
            PublishReplace(temporary.Path(), destination) :
            PublishNoReplace(temporary.Path(), destination);
        if (publishError) {
            return Failure(
                "could not atomically publish CGID: " +
                publishError.message());
        }
        return { reread.value.size(), {}, 0 };
    }
}
