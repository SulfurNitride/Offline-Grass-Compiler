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
            std::uint64_t attempt,
            const std::filesystem::path& directory)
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
            return (directory.empty() ? destination.parent_path() : directory) /
                std::filesystem::path(name);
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

        // The name checks of ValidateDestination without looking the
        // destination up.
        std::string ValidateDestinationName(const std::filesystem::path& destination)
        {
            if (destination.empty() || destination.filename().empty() ||
                destination.filename() == "." ||
                destination.filename() == "..") {
                return "CGID destination has no safe filename";
            }
            return {};
        }

        bool IsAlreadyExists(const std::error_code& error)
        {
#if defined(_WIN32)
            if (error.category() == std::system_category() &&
                (error.value() == ERROR_ALREADY_EXISTS || error.value() == ERROR_FILE_EXISTS)) {
                return true;
            }
#endif
            return error == std::errc::file_exists;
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

    StagedCgidFile::StagedCgidFile(std::filesystem::path temporary,
        std::filesystem::path destination, std::size_t bytes) noexcept :
        temporary_(std::move(temporary)),
        destination_(std::move(destination)),
        bytes_(bytes)
    {}

    StagedCgidFile::StagedCgidFile(StagedCgidFile&& other) noexcept :
        temporary_(std::move(other.temporary_)),
        destination_(std::move(other.destination_)),
        bytes_(other.bytes_)
    {
        other.temporary_.clear();
    }

    StagedCgidFile& StagedCgidFile::operator=(StagedCgidFile&& other) noexcept
    {
        if (this != &other) {
            Remove();
            temporary_ = std::move(other.temporary_);
            destination_ = std::move(other.destination_);
            bytes_ = other.bytes_;
            other.temporary_.clear();
        }
        return *this;
    }

    StagedCgidFile::~StagedCgidFile()
    {
        Remove();
    }

    void StagedCgidFile::Remove() noexcept
    {
        if (!temporary_.empty()) {
            std::error_code ignored;
            std::filesystem::remove(temporary_, ignored);
            temporary_.clear();
        }
    }

    CgidResult<StagedCgidFile> StageEncodedCgidFile(
        const std::filesystem::path& destination,
        const CgidFile& expectedFile,
        std::span<const std::byte> encodedBytes,
        CgidWriteMode mode,
        std::size_t documentCount,
        const std::filesystem::path& stagingDirectory)
    {
        const auto fail = [](std::string message, std::size_t offset = 0) {
            CgidResult<StagedCgidFile> result;
            result.error = std::move(message);
            result.errorOffset = offset;
            return result;
        };
        if (documentCount == 0) {
            return fail("a CGID leaf needs at least one document");
        }
        const bool lookUp = stagingDirectory.empty() || mode != CgidWriteMode::createNew;
        if (const auto error = lookUp ? ValidateDestination(destination, mode) :
                ValidateDestinationName(destination);
            !error.empty()) {
            return fail(error);
        }

        FILE* stream{};
        int openError{};
        std::filesystem::path temporaryPath;
        for (std::size_t attempt = 0;
             attempt < kTemporaryAttempts;
            ++attempt) {
            temporaryPath = MakeTemporaryPath(destination, attempt, stagingDirectory);
            stream = OpenExclusive(temporaryPath, openError);
            if (stream != nullptr) {
                break;
            }
            if (openError != EEXIST) {
                return fail(
                    "could not create same-directory temporary CGID: " +
                    std::string(std::strerror(openError)));
            }
        }
        if (stream == nullptr) {
            return fail("could not allocate a unique temporary CGID name");
        }
        StagedCgidFile staged(temporaryPath, destination, 0);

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
            return fail(std::move(writeError));
        }

        const auto reread = ReadRegularFile(staged.Temporary());
        if (!reread) {
            return fail("temporary CGID validation failed: " + reread.error);
        }
        if (reread.value.size() != encodedBytes.size() * documentCount) {
            return fail("temporary CGID reread differs from staged bytes");
        }
        for (std::size_t document = 0; document < documentCount; ++document) {
            const auto begin = reread.value.begin() +
                static_cast<std::ptrdiff_t>(document * encodedBytes.size());
            if (!std::equal(
                    begin,
                    begin + static_cast<std::ptrdiff_t>(encodedBytes.size()),
                    encodedBytes.begin(),
                    encodedBytes.end())) {
                return fail("temporary CGID reread differs from staged bytes");
            }
        }
        const std::vector<std::byte> firstDocument(
            reread.value.begin(),
            reread.value.begin() +
                static_cast<std::ptrdiff_t>(encodedBytes.size()));
        const auto decoded = DecodeCgid(firstDocument);
        if (!decoded) {
            return fail("temporary CGID decode failed: " + decoded.error,
                decoded.errorOffset);
        }
        const auto measured = MeasureCgid(decoded.value);
        if (!measured || measured.value != firstDocument.size()) {
            return fail("temporary CGID measured size does not match file size");
        }
        const auto roundTrip = EncodeCgid(decoded.value);
        if (!roundTrip || roundTrip.value != firstDocument) {
            return fail("temporary CGID semantic round trip is not byte exact");
        }
        const auto expected = EncodeCgid(expectedFile);
        if (!expected || expected.value != firstDocument) {
            return fail("temporary CGID does not encode the expected semantic file");
        }
        CgidResult<StagedCgidFile> result;
        result.value = StagedCgidFile(staged.Temporary(), destination, reread.value.size());
        staged.Release();
        return result;
    }

    CgidResult<std::size_t> CommitStagedCgidFile(
        StagedCgidFile& staged,
        CgidWriteMode mode,
        bool checkDestination)
    {
        if (staged.Temporary().empty()) {
            return Failure("no staged CGID to publish");
        }
        if (checkDestination || mode != CgidWriteMode::createNew) {
            if (const auto error = ValidateDestination(staged.Destination(), mode);
                !error.empty()) {
                return Failure(error);
            }
        }
        const auto publishError = mode == CgidWriteMode::replaceExisting ?
            PublishReplace(staged.Temporary(), staged.Destination()) :
            PublishNoReplace(staged.Temporary(), staged.Destination());
        if (publishError && IsAlreadyExists(publishError)) {
            return Failure("CGID destination already exists");
        }
        if (publishError) {
            return Failure(
                "could not atomically publish CGID: " +
                publishError.message());
        }
        staged.Release();
        return { staged.Bytes(), {}, 0 };
    }

    CgidResult<std::size_t> WriteEncodedCgidFileAtomically(
        const std::filesystem::path& destination,
        const CgidFile& expectedFile,
        std::span<const std::byte> encodedBytes,
        CgidWriteMode mode,
        std::size_t documentCount)
    {
        auto staged = StageEncodedCgidFile(
            destination, expectedFile, encodedBytes, mode, documentCount);
        if (!staged) {
            CgidResult<std::size_t> result = Failure(std::move(staged.error));
            result.errorOffset = staged.errorOffset;
            return result;
        }
        return CommitStagedCgidFile(staged.value, mode);
    }
}
