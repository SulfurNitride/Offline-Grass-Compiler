#include "ogc/F284bBootstrap.h"

#if defined(__linux__)

#include "ogc/F284bBootstrapIdentities.h"

#include <openssl/evp.h>

#include <cerrno>
#include <algorithm>
#include <array>
#include <climits>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <poll.h>
#include <signal.h>
#include <sstream>
#include <string>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <chrono>
#include <unistd.h>

extern char** environ;

#ifndef MFD_ALLOW_SEALING
#define MFD_ALLOW_SEALING 0x0002U
#endif
#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 0x0001U
#endif
#ifndef F_ADD_SEALS
#define F_ADD_SEALS 1033
#endif
#ifndef F_GET_SEALS
#define F_GET_SEALS 1034
#endif
#ifndef F_SEAL_SEAL
#define F_SEAL_SEAL 0x0001
#endif
#ifndef F_SEAL_SHRINK
#define F_SEAL_SHRINK 0x0002
#endif
#ifndef F_SEAL_GROW
#define F_SEAL_GROW 0x0004
#endif
#ifndef F_SEAL_WRITE
#define F_SEAL_WRITE 0x0008
#endif

namespace ogc::f284b {
namespace {

constexpr int kRequiredSeals = F_SEAL_WRITE | F_SEAL_GROW |
                               F_SEAL_SHRINK | F_SEAL_SEAL;

bool IsHexDigest(std::string_view value)
{
    if (value.size() != 64) {
        return false;
    }
    for (const char character : value) {
        const bool digit = character >= '0' && character <= '9';
        const bool lower = character >= 'a' && character <= 'f';
        if (!digit && !lower) {
            return false;
        }
    }
    return true;
}

bool SameStat(const struct stat& left, const struct stat& right)
{
    return left.st_dev == right.st_dev && left.st_ino == right.st_ino &&
           left.st_uid == right.st_uid && left.st_mode == right.st_mode &&
           left.st_size == right.st_size;
}

bool IsDescriptorNumber(const int fd)
{
    return fd >= 3 && fd <= 1048575;
}

bool MakeInheritable(const int fd)
{
    if (!IsDescriptorNumber(fd)) {
        return false;
    }
    const int flags = ::fcntl(fd, F_GETFD);
    return flags >= 0 && ::fcntl(fd, F_SETFD, flags & ~FD_CLOEXEC) == 0;
}

bool HashFd(int fd, std::uint64_t expected_size, std::string& digest,
            int output_fd = -1)
{
    if (expected_size > kMaxSnapshotBytes || expected_size >
                                                  std::numeric_limits<off_t>::max()) {
        return false;
    }
    EVP_MD_CTX* context = EVP_MD_CTX_new();
    if (context == nullptr || EVP_DigestInit_ex(context, EVP_sha256(), nullptr) != 1) {
        EVP_MD_CTX_free(context);
        return false;
    }
    std::uint64_t total = 0;
    std::array<unsigned char, 65536> buffer{};
    while (total < expected_size) {
        const std::size_t requested = static_cast<std::size_t>(
            std::min<std::uint64_t>(buffer.size(), expected_size - total));
        const ssize_t count = ::pread(fd, buffer.data(), requested,
                                      static_cast<off_t>(total));
        if (count <= 0 || static_cast<std::size_t>(count) != requested ||
            EVP_DigestUpdate(context, buffer.data(), static_cast<std::size_t>(count)) != 1) {
            EVP_MD_CTX_free(context);
            return false;
        }
        if (output_fd >= 0) {
            std::size_t written = 0;
            while (written < static_cast<std::size_t>(count)) {
                const ssize_t write_count = ::write(output_fd, buffer.data() + written,
                                                    static_cast<std::size_t>(count) - written);
                if (write_count <= 0) {
                    EVP_MD_CTX_free(context);
                    return false;
                }
                written += static_cast<std::size_t>(write_count);
            }
        }
        total += static_cast<std::uint64_t>(count);
    }
    unsigned char raw[EVP_MAX_MD_SIZE]{};
    unsigned int raw_size = 0;
    const bool finalized = EVP_DigestFinal_ex(context, raw, &raw_size) == 1 &&
                           raw_size == 32;
    EVP_MD_CTX_free(context);
    if (!finalized) {
        return false;
    }
    std::ostringstream stream;
    stream << std::hex << std::setfill('0');
    for (unsigned int index = 0; index < raw_size; ++index) {
        stream << std::setw(2) << static_cast<unsigned int>(raw[index]);
    }
    digest = stream.str();
    return total == expected_size;
}

SnapshotResult Refuse(SnapshotStatus status)
{
    SnapshotResult result;
    result.status = status;
    return result;
}

bool CanonicalRegularPath(std::string_view path, std::string& canonical)
{
    if (path.empty() || path.size() > 4096 || path.find('\0') != std::string_view::npos ||
        path.front() != '/') {
        return false;
    }
    canonical.assign(path);
    char resolved[PATH_MAX]{};
    if (::realpath(canonical.c_str(), resolved) == nullptr ||
        canonical != resolved) {
        return false;
    }
    return true;
}

bool AuthenticateBwrapDescriptor(const int fd)
{
    if (!IsDescriptorNumber(fd)) {
        return false;
    }
    struct stat held{};
    struct stat public_path{};
    if (::fstat(fd, &held) != 0 ||
        ::lstat(std::string(kBwrapPath).c_str(), &public_path) != 0 ||
        !S_ISREG(held.st_mode) || !SameStat(held, public_path) ||
        held.st_uid != 0 || (held.st_mode & 07777U) != 0755 ||
        static_cast<std::uint64_t>(held.st_size) != kBwrapSize) {
        return false;
    }
    std::string digest;
    if (!HashFd(fd, kBwrapSize, digest) || digest != kBwrapSha256) {
        return false;
    }
    struct stat after{};
    struct stat public_after{};
    return ::fstat(fd, &after) == 0 &&
           ::lstat(std::string(kBwrapPath).c_str(), &public_after) == 0 &&
           SameStat(held, after) && SameStat(held, public_after);
}

bool IsSealedSnapshotInternal(int fd, std::uint64_t expected_size,
                              std::string_view expected_sha256)
{
    if (fd < 0 || !IsHexDigest(expected_sha256) || expected_size > kMaxSnapshotBytes) {
        return false;
    }
    struct stat info{};
    const int seals = ::fcntl(fd, F_GET_SEALS);
    if (seals < 0 || ::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode) ||
        static_cast<std::uint64_t>(info.st_size) != expected_size ||
        (seals & kRequiredSeals) != kRequiredSeals) {
        return false;
    }
    std::string digest;
    return HashFd(fd, expected_size, digest) && digest == expected_sha256;
}

bool SafeNamespaceDestination(std::string_view destination)
{
    if (destination.empty() || destination.size() > 4096 ||
        destination.front() != '/' || destination.back() == '/' ||
        destination.find('\0') != std::string_view::npos) {
        return false;
    }
    std::size_t begin = 1;
    while (begin < destination.size()) {
        const std::size_t end = destination.find('/', begin);
        const std::size_t length = end == std::string_view::npos ?
                                       destination.size() - begin : end - begin;
        if (length == 0 || (length == 1 && destination[begin] == '.') ||
            (length == 2 && destination.substr(begin, 2) == "..")) {
            return false;
        }
        begin = end == std::string_view::npos ? destination.size() : end + 1;
    }
    return true;
}

bool ReservedNamespaceDestination(std::string_view destination)
{
    constexpr std::array<std::string_view, 10> reserved = {
        "/",      "/usr",   "/bin",  "/lib",  "/lib64",
        "/etc",   "/proc",  "/dev",  "/home", "/prefix",
    };
    return std::find(reserved.begin(), reserved.end(), destination) != reserved.end() ||
           destination == "/runtime" || destination == "/sealed";
}

bool SafeAuthenticatedSealedDestination(std::string_view destination)
{
    constexpr std::string_view prefix = "/sealed/";
    if (destination.size() <= prefix.size() ||
        destination.size() > prefix.size() + 128U ||
        destination.substr(0, prefix.size()) != prefix) {
        return false;
    }
    const std::string_view name = destination.substr(prefix.size());
    if (name.empty() || name.front() == '.') {
        return false;
    }
    for (const unsigned char character : name) {
        if (!((character >= 'A' && character <= 'Z') ||
              (character >= 'a' && character <= 'z') ||
              (character >= '0' && character <= '9') || character == '.' ||
              character == '_' || character == '-')) {
            return false;
        }
    }
    return name != "." && name != "..";
}

std::vector<std::string> BuildNamespaceCommand(
    const std::string& executable, const std::vector<NamespaceMount>& mounts,
    const bool require_sealed)
{
    std::vector<std::string> command;
    if (mounts.empty() || mounts.size() > 32) {
        return command;
    }
    // Start from an empty mount root.  Only the explicitly reviewed host
    // runtime surface needed for the inert verifier is restored read-only;
    // the project root and its siblings are never mounted into this tree.
    command = {executable, "--clearenv", "--die-with-parent", "--unshare-all",
               "--unshare-user", "--disable-userns", "--new-session", "--tmpfs", "/",
               "--ro-bind", "/usr", "/usr", "--ro-bind", "/bin", "/bin",
               "--ro-bind", "/lib", "/lib", "--ro-bind", "/lib64", "/lib64",
               "--ro-bind", "/etc", "/etc", "--proc", "/proc", "--dev", "/dev",
               "--tmpfs", "/home", "--tmpfs", "/prefix", "--tmpfs", "/runtime",
               "--dir", "/sealed"};
    command.reserve(command.size() + mounts.size() * 3U + 2U);
    std::vector<std::string> destinations;
    destinations.reserve(mounts.size());
    for (const NamespaceMount& mount : mounts) {
        if (!IsDescriptorNumber(mount.snapshot_fd) ||
            !SafeNamespaceDestination(mount.destination) ||
            (require_sealed && !SafeAuthenticatedSealedDestination(mount.destination)) ||
            ReservedNamespaceDestination(mount.destination) ||
            std::find(destinations.begin(), destinations.end(), mount.destination) !=
                destinations.end() ||
            (require_sealed &&
             (!IsSealedSnapshotInternal(mount.snapshot_fd, mount.size,
                                         mount.sha256) ||
              ::lseek(mount.snapshot_fd, 0, SEEK_SET) < 0 ||
              !MakeInheritable(mount.snapshot_fd)))) {
            return {};
        }
        destinations.push_back(mount.destination);
        if (require_sealed) {
            struct stat source_info{};
            if (::fstat(mount.snapshot_fd, &source_info) != 0 ||
                !S_ISREG(source_info.st_mode)) {
                return {};
            }
            std::ostringstream permissions;
            permissions << std::oct << (source_info.st_mode & 07777U);
            command.emplace_back("--perms");
            command.emplace_back(permissions.str());
        }
        command.emplace_back("--ro-bind-data");
        command.emplace_back(std::to_string(mount.snapshot_fd));
        command.emplace_back(mount.destination);
    }
    command.emplace_back("--");
    command.emplace_back("/usr/bin/true");
    return command;
}

struct BootstrapInvocation {
    std::string action;
    std::string project_root;
    bool has_project_root{false};
};

bool ParseInvocation(int argc, char** argv, BootstrapInvocation& invocation)
{
    if (argv == nullptr || argc < 2 || argc > 4 || argv[1] == nullptr) {
        return false;
    }
    invocation.action = argv[1];
    if (invocation.action != "--preflight" &&
        invocation.action != "--print-command" &&
        invocation.action != "--launch") {
        return false;
    }
    if (argc == 2) {
        return true;
    }
    if (argc != 4 || argv[2] == nullptr || argv[3] == nullptr ||
        std::string_view(argv[2]) != "--project-root") {
        return false;
    }
    invocation.project_root = argv[3];
    if (invocation.project_root.empty() || invocation.project_root.size() > 4096 ||
        invocation.project_root.front() != '/' ||
        invocation.project_root.find('\0') != std::string::npos) {
        return false;
    }
    char resolved[PATH_MAX]{};
    if (::realpath(invocation.project_root.c_str(), resolved) == nullptr ||
        invocation.project_root != resolved) {
        return false;
    }
    invocation.has_project_root = true;
    return true;
}

struct SnapshotSet {
    SnapshotResult manifest;
    std::vector<SnapshotResult> components;
};

void CloseSnapshotSet(SnapshotSet& snapshots)
{
    CloseSnapshot(snapshots.manifest);
    for (SnapshotResult& snapshot : snapshots.components) {
        CloseSnapshot(snapshot);
    }
}

bool SnapshotProjectSources(std::string_view project_root, SnapshotSet& snapshots)
{
    const std::string root(project_root);
    const std::string manifest_path =
        root + "/tools/loaded_code_attestation_launch_manifest_f284b.json";
    snapshots.manifest = SnapshotAuthenticatedFile(
        manifest_path, detail::kFixedManifestSha256, detail::kFixedManifestSize,
        0644, static_cast<std::uint32_t>(::getuid()));
    if (snapshots.manifest.status != SnapshotStatus::kOk) {
        CloseSnapshotSet(snapshots);
        return false;
    }
    snapshots.components.reserve(detail::kFixedSourceIdentities.size());
    for (const detail::FixedSourceIdentity& identity : detail::kFixedSourceIdentities) {
        const std::string path = root + "/" + std::string(identity.relative_path);
        SnapshotResult snapshot = SnapshotAuthenticatedFile(
            path, identity.sha256, identity.size, identity.mode,
            static_cast<std::uint32_t>(::getuid()));
        if (snapshot.status != SnapshotStatus::kOk) {
            CloseSnapshotSet(snapshots);
            return false;
        }
        snapshots.components.push_back(std::move(snapshot));
    }
    return true;
}

int FindComponentFd(const SnapshotSet& snapshots, std::string_view label)
{
    for (std::size_t index = 0; index < detail::kFixedSourceIdentities.size(); ++index) {
        if (detail::kFixedSourceIdentities[index].label == label) {
            return snapshots.components[index].fd;
        }
    }
    return -1;
}

bool CloseUnlistedDescriptors(const SnapshotSet& snapshots)
{
    std::vector<int> keep;
    keep.reserve(snapshots.components.size() + 1U);
    keep.push_back(snapshots.manifest.fd);
    for (const SnapshotResult& snapshot : snapshots.components) {
        keep.push_back(snapshot.fd);
    }
    DIR* directory = ::opendir("/proc/self/fd");
    if (directory == nullptr) {
        return false;
    }
    const int directory_fd = ::dirfd(directory);
    std::vector<int> close_list;
    while (const dirent* entry = ::readdir(directory)) {
        if (entry->d_name[0] == '\0') {
            continue;
        }
        char* end = nullptr;
        errno = 0;
        const long value = std::strtol(entry->d_name, &end, 10);
        if (errno != 0 || end == entry->d_name || *end != '\0' || value < 3 ||
            value > 1048575 || value == directory_fd) {
            continue;
        }
        const int fd = static_cast<int>(value);
        if (std::find(keep.begin(), keep.end(), fd) == keep.end()) {
            close_list.push_back(fd);
        }
    }
    const int read_error = errno;
    ::closedir(directory);
    if (read_error != 0) {
        return false;
    }
    for (const int fd : close_list) {
        if (::close(fd) != 0 && errno != EBADF) {
            return false;
        }
    }
    return true;
}

bool SetPythonEnvironment(const SnapshotSet& snapshots, std::string& component_fds,
                          std::string& manifest_path)
{
    component_fds.clear();
    for (std::size_t index = 0; index < detail::kFixedSourceIdentities.size(); ++index) {
        if (!MakeInheritable(snapshots.components[index].fd)) {
            return false;
        }
        if (!component_fds.empty()) {
            component_fds.push_back(',');
        }
        component_fds.append(detail::kFixedSourceIdentities[index].label);
        component_fds.push_back('=');
        component_fds.append(std::to_string(snapshots.components[index].fd));
    }
    if (!MakeInheritable(snapshots.manifest.fd)) {
        return false;
    }
    manifest_path = "/proc/self/fd/" + std::to_string(snapshots.manifest.fd);
    return ::setenv("PATH", "/usr/bin:/bin", 1) == 0 &&
           ::setenv("LC_ALL", "C", 1) == 0;
}

int ExecutePacket(const BootstrapInvocation& invocation, SnapshotSet& snapshots)
{
    std::string component_fds;
    std::string manifest_path;
    if (!SetPythonEnvironment(snapshots, component_fds, manifest_path) ||
        ::setenv("F284B_COMPONENT_FDS", component_fds.c_str(), 1) != 0 ||
        ::setenv("F284B_MANIFEST_PATH", manifest_path.c_str(), 1) != 0 ||
        ::setenv("F284B_MANIFEST_SHA256", detail::kFixedManifestSha256.data(), 1) != 0 ||
        ::setenv("F284B_IMMUTABLE_SNAPSHOT", "1", 1) != 0 ||
        ::setenv("F284B_PROJECT_ROOT", invocation.project_root.c_str(), 1) != 0) {
        return 2;
    }
    const int packet_fd = FindComponentFd(snapshots, "project-manifest-packet");
    if (!IsDescriptorNumber(packet_fd) || !CloseUnlistedDescriptors(snapshots)) {
        return 2;
    }
    const std::string packet_path = "/proc/self/fd/" + std::to_string(packet_fd);
    char* const args[] = {
        const_cast<char*>("/usr/bin/python3"), const_cast<char*>("-I"),
        const_cast<char*>(packet_path.c_str()),
        const_cast<char*>(invocation.action.c_str()), nullptr};
    ::execve("/usr/bin/python3", args, environ);
    return 2;
}

}  // namespace

SnapshotResult SnapshotAuthenticatedFile(std::string_view path,
                                         std::string_view expected_sha256,
                                         std::uint64_t expected_size,
                                         std::uint32_t expected_mode,
                                         std::uint32_t expected_uid)
{
    if (!IsHexDigest(expected_sha256) || expected_size > kMaxSnapshotBytes ||
        expected_mode > 07777U) {
        return Refuse(SnapshotStatus::kInvalidPath);
    }
    std::string canonical;
    if (!CanonicalRegularPath(path, canonical)) {
        return Refuse(SnapshotStatus::kInvalidPath);
    }
    const int source_fd = ::open(canonical.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (source_fd < 0) {
        return Refuse(SnapshotStatus::kReadFailure);
    }
    struct stat before{};
    struct stat path_stat{};
    if (::fstat(source_fd, &before) != 0) {
        ::close(source_fd);
        return Refuse(SnapshotStatus::kReadFailure);
    }
    if (!S_ISREG(before.st_mode)) {
        ::close(source_fd);
        return Refuse(SnapshotStatus::kNotRegular);
    }
    if (::stat(canonical.c_str(), &path_stat) != 0) {
        ::close(source_fd);
        return Refuse(SnapshotStatus::kReadFailure);
    }
    if (!SameStat(before, path_stat) || before.st_uid != expected_uid ||
        (before.st_mode & 07777U) != expected_mode) {
        ::close(source_fd);
        return Refuse(SnapshotStatus::kIdentityMismatch);
    }
    if (static_cast<std::uint64_t>(before.st_size) != expected_size) {
        ::close(source_fd);
        return Refuse(SnapshotStatus::kSizeMismatch);
    }
    const int snapshot_fd = ::memfd_create("ogc-f284b-snapshot", MFD_ALLOW_SEALING | MFD_CLOEXEC);
    if (snapshot_fd < 0 || ::fchmod(snapshot_fd, expected_mode) != 0) {
        if (snapshot_fd >= 0) {
            ::close(snapshot_fd);
        }
        ::close(source_fd);
        return Refuse(SnapshotStatus::kMemfdFailure);
    }
    std::string digest;
    const bool copied = HashFd(source_fd, expected_size, digest, snapshot_fd);
    struct stat after{};
    const bool stable = ::fstat(source_fd, &after) == 0 && SameStat(before, after) &&
                        ::stat(canonical.c_str(), &path_stat) == 0 && SameStat(before, path_stat);
    if (!copied || !stable) {
        ::close(snapshot_fd);
        ::close(source_fd);
        return Refuse(SnapshotStatus::kReadFailure);
    }
    ::close(source_fd);
    if (digest != expected_sha256 || ::fchmod(snapshot_fd, expected_mode) != 0) {
        ::close(snapshot_fd);
        return Refuse(digest == expected_sha256 ? SnapshotStatus::kReadFailure
                                                : SnapshotStatus::kDigestMismatch);
    }
    if (::fsync(snapshot_fd) != 0 || ::fcntl(snapshot_fd, F_ADD_SEALS, kRequiredSeals) != 0 ||
        !IsSealedSnapshot(snapshot_fd, expected_size, expected_sha256)) {
        ::close(snapshot_fd);
        return Refuse(SnapshotStatus::kSealFailure);
    }
    SnapshotResult result;
    result.status = SnapshotStatus::kOk;
    result.fd = snapshot_fd;
    result.size = expected_size;
    result.sha256 = digest;
    result.source_device = static_cast<std::uint64_t>(before.st_dev);
    result.source_inode = static_cast<std::uint64_t>(before.st_ino);
    result.source_uid = static_cast<std::uint32_t>(before.st_uid);
    result.source_mode = static_cast<std::uint32_t>(before.st_mode & 07777U);
    return result;
}

bool IsSealedSnapshot(int fd, std::uint64_t expected_size,
                      std::string_view expected_sha256)
{
    return IsSealedSnapshotInternal(fd, expected_size, expected_sha256);
}

void CloseSnapshot(SnapshotResult& snapshot)
{
    if (snapshot.fd >= 0) {
        ::close(snapshot.fd);
        snapshot.fd = -1;
    }
}

std::vector<std::string> BuildPrivateNamespaceCommand(
    int bwrap_fd, const std::vector<NamespaceMount>& mounts)
{
    // Legacy construction-only diagnostic API.  It is intentionally not
    // reachable from BootstrapMain or the authenticated executor.
    if (!IsDescriptorNumber(bwrap_fd)) {
        return {};
    }
    return BuildNamespaceCommand(std::string(kBwrapPath), mounts, false);
}

bool AuthenticateBwrapFd(int fd)
{
    return AuthenticateBwrapDescriptor(fd);
}

std::vector<std::string> BuildAuthenticatedPrivateNamespaceCommand(
    int bwrap_fd, const std::vector<NamespaceMount>& mounts)
{
    if (!AuthenticateBwrapDescriptor(bwrap_fd) || !MakeInheritable(bwrap_fd)) {
        return {};
    }
    // The authenticated API has a closed destination grammar.  This check is
    // deliberately at the public builder boundary, before any command is
    // emitted, so callers cannot use it to overlay host/runtime paths.
    for (const NamespaceMount& mount : mounts) {
        if (!SafeAuthenticatedSealedDestination(mount.destination)) {
            return {};
        }
    }
    // The public builder remains construction-only.  The test-linked core's
    // bounded executor below is the only Phase-2 proof caller and accepts no
    // mutable-path fallback.
    return BuildNamespaceCommand("/proc/self/fd/" + std::to_string(bwrap_fd), mounts,
                                 true);
}

#if defined(OGC_F284B_BOOTSTRAP_TESTING)

bool CloseUnlistedNamespaceDescriptors(int bwrap_fd, int verifier_fd,
                                       const std::vector<NamespaceMount>& mounts)
{
    std::vector<int> keep{bwrap_fd, verifier_fd};
    keep.reserve(mounts.size() + 2U);
    for (const NamespaceMount& mount : mounts) {
        keep.push_back(mount.snapshot_fd);
    }
    DIR* directory = ::opendir("/proc/self/fd");
    if (directory == nullptr) {
        return false;
    }
    const int directory_fd = ::dirfd(directory);
    std::vector<int> close_list;
    while (const dirent* entry = ::readdir(directory)) {
        if (entry->d_name[0] == '\0') {
            continue;
        }
        char* end = nullptr;
        errno = 0;
        const long value = std::strtol(entry->d_name, &end, 10);
        if (errno != 0 || end == entry->d_name || *end != '\0' || value < 3 ||
            value > 1048575 || value == directory_fd) {
            continue;
        }
        const int fd = static_cast<int>(value);
        if (std::find(keep.begin(), keep.end(), fd) == keep.end()) {
            close_list.push_back(fd);
        }
    }
    const int read_error = errno;
    ::closedir(directory);
    if (read_error != 0) {
        return false;
    }
    for (const int fd : close_list) {
        if (::close(fd) != 0 && errno != EBADF) {
            return false;
        }
    }
    return true;
}

bool ValidVerifierArguments(const std::vector<std::string>& arguments)
{
    if (arguments.size() > 160U) {
        return false;
    }
    for (const std::string& argument : arguments) {
        if (argument.size() > 4096U || argument.find('\0') != std::string::npos) {
            return false;
        }
    }
    return true;
}

enum class NamespaceOutputStatus { kOpen, kClosed, kError };

NamespaceOutputStatus DrainNamespaceOutput(int fd, std::string& output)
{
    char buffer[4096]{};
    while (true) {
        const ssize_t count = ::read(fd, buffer, sizeof(buffer));
        if (count > 0) {
            // Keep diagnostics bounded even if a test fixture supplies a
            // hostile verifier.  The child is still waited/reaped below.
            constexpr std::size_t kMaxOutput = 1U << 20;
            if (output.size() < kMaxOutput) {
                const std::size_t available = kMaxOutput - output.size();
                output.append(buffer, std::min<std::size_t>(available,
                                                            static_cast<std::size_t>(count)));
            }
            continue;
        }
        if (count == 0) {
            return NamespaceOutputStatus::kClosed;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return NamespaceOutputStatus::kOpen;
        }
        if (errno == EINTR) {
            continue;
        }
        return NamespaceOutputStatus::kError;
    }
}

bool NamespaceProcessGroupGone(const pid_t process_group)
{
    if (process_group <= 0) {
        return false;
    }
    errno = 0;
    if (::kill(-process_group, 0) == 0) {
        return false;
    }
    return errno == ESRCH;
}

NamespaceProofResult ExecuteAuthenticatedPrivateNamespaceProof(
    int bwrap_fd, const std::vector<NamespaceMount>& mounts, int verifier_fd,
    std::uint64_t verifier_size, std::string_view verifier_sha256,
    const std::vector<std::string>& verifier_arguments)
{
    NamespaceProofResult result;
    result.output = "f284b-phase2-namespace-refused\n";
    if (!ValidVerifierArguments(verifier_arguments) ||
        !IsDescriptorNumber(verifier_fd) ||
        !IsSealedSnapshotInternal(verifier_fd, verifier_size, verifier_sha256) ||
        ::lseek(verifier_fd, 0, SEEK_SET) < 0 ||
        !MakeInheritable(verifier_fd)) {
        return result;
    }
    for (const NamespaceMount& mount : mounts) {
        if (!SafeAuthenticatedSealedDestination(mount.destination) ||
            mount.destination == "/sealed/namespace-verifier.py" ||
            mount.snapshot_fd == verifier_fd) {
            return result;
        }
    }
    auto command = BuildAuthenticatedPrivateNamespaceCommand(bwrap_fd, mounts);
    if (command.empty()) {
        return result;
    }
    // The construction-only builder ends in "-- /usr/bin/true". Replace
    // that command with the sealed verifier, keeping all namespace options
    // descriptor-backed and retaining no public helper path.
    if (command.size() < 3U || command[command.size() - 2U] != "--" ||
        command.back() != "/usr/bin/true") {
        return result;
    }
    command.resize(command.size() - 2U);
    command.emplace_back("--ro-bind-data");
    command.emplace_back(std::to_string(verifier_fd));
    command.emplace_back("/sealed/namespace-verifier.py");
    command.emplace_back("--chdir");
    command.emplace_back("/");
    command.emplace_back("--setenv");
    command.emplace_back("OGC_PHASE2_NAMESPACE_PROOF");
    command.emplace_back("1");
    command.emplace_back("--setenv");
    command.emplace_back("LC_ALL");
    command.emplace_back("C");
    command.emplace_back("--");
    command.emplace_back("/usr/bin/python3");
    command.emplace_back("-I");
    command.emplace_back("/sealed/namespace-verifier.py");
    for (const std::string& argument : verifier_arguments) {
        command.push_back(argument);
    }
    if (!CloseUnlistedNamespaceDescriptors(bwrap_fd, verifier_fd, mounts)) {
        return result;
    }
    int output_pipe[2]{};
    if (::pipe(output_pipe) != 0) {
        result.status = NamespaceProofStatus::kForkFailure;
        result.output = "f284b-phase2-namespace-fork-refused\n";
        return result;
    }
    const int read_flags = ::fcntl(output_pipe[0], F_GETFL);
    if (read_flags < 0 || ::fcntl(output_pipe[0], F_SETFL, read_flags | O_NONBLOCK) != 0) {
        ::close(output_pipe[0]);
        ::close(output_pipe[1]);
        result.status = NamespaceProofStatus::kForkFailure;
        result.output = "f284b-phase2-namespace-pipe-refused\n";
        return result;
    }
    const pid_t child = ::fork();
    if (child < 0) {
        ::close(output_pipe[0]);
        ::close(output_pipe[1]);
        result.status = NamespaceProofStatus::kForkFailure;
        result.output = "f284b-phase2-namespace-fork-refused\n";
        return result;
    }
    if (child == 0) {
        ::close(output_pipe[0]);
        if (::setpgid(0, 0) != 0) {
            ::_exit(125);
        }
        if (::dup2(output_pipe[1], STDOUT_FILENO) < 0 ||
            ::dup2(output_pipe[1], STDERR_FILENO) < 0) {
            ::_exit(125);
        }
        ::close(output_pipe[1]);
        const pid_t parent = ::getppid();
        if (::prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || ::getppid() != parent) {
            ::_exit(125);
        }
        std::vector<char*> argv;
        argv.reserve(command.size() + 1U);
        for (std::string& argument : command) {
            argv.push_back(argument.data());
        }
        argv.push_back(nullptr);
        char* const clean_environment[] = {nullptr};
        ::execve(command.front().c_str(), argv.data(), clean_environment);
        ::_exit(126);
    }
    ::close(output_pipe[1]);
    result.output.clear();
    int child_status = 0;
    bool reaped = false;
    bool timed_out = false;
    bool output_closed = false;
    bool output_error = false;
    bool descendants_gone = false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (true) {
        if (!output_closed && !output_error) {
            const NamespaceOutputStatus drained =
                DrainNamespaceOutput(output_pipe[0], result.output);
            output_closed = drained == NamespaceOutputStatus::kClosed;
            output_error = drained == NamespaceOutputStatus::kError;
        }
        if (!reaped) {
            const pid_t waited = ::waitpid(child, &child_status, WNOHANG);
            if (waited == child) {
                reaped = true;
            } else if (waited < 0 && errno != EINTR) {
                output_error = true;
            }
        }
        if (reaped) {
            descendants_gone = NamespaceProcessGroupGone(child);
        }
        if (reaped && output_closed && !output_error && descendants_gone) {
            break;
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            timed_out = true;
            // The child created a private process group before exec.  Killing
            // that group is limited to this proof's process tree and closes
            // any descendant-held output descriptors.  bwrap's private PID
            // namespace then reaps the remaining namespace members.
            (void)::kill(-child, SIGKILL);
            if (!reaped) {
                pid_t waited_after_kill = -1;
                do {
                    waited_after_kill = ::waitpid(child, &child_status, 0);
                } while (waited_after_kill < 0 && errno == EINTR);
                if (waited_after_kill == child) {
                    reaped = true;
                } else {
                    output_error = true;
                }
            }
            const auto cleanup_deadline =
                std::chrono::steady_clock::now() + std::chrono::seconds(1);
            while (std::chrono::steady_clock::now() < cleanup_deadline) {
                if (!output_closed && !output_error) {
                    const NamespaceOutputStatus drained =
                        DrainNamespaceOutput(output_pipe[0], result.output);
                    output_closed = drained == NamespaceOutputStatus::kClosed;
                    output_error = drained == NamespaceOutputStatus::kError;
                }
                descendants_gone = NamespaceProcessGroupGone(child);
                if (output_closed && descendants_gone) {
                    break;
                }
                struct pollfd poll_descriptor{output_pipe[0], POLLIN, 0};
                (void)::poll(&poll_descriptor, 1, 10);
            }
            descendants_gone = NamespaceProcessGroupGone(child);
            break;
        }
        struct pollfd poll_descriptor{output_pipe[0], POLLIN, 0};
        (void)::poll(&poll_descriptor, 1, 10);
    }
    if (!output_closed && !output_error) {
        output_closed = DrainNamespaceOutput(output_pipe[0], result.output) ==
                       NamespaceOutputStatus::kClosed;
    }
    ::close(output_pipe[0]);
    result.child_reaped = reaped;
    result.output_closed = output_closed;
    result.descendants_gone = descendants_gone;
    if (timed_out) {
        result.status = NamespaceProofStatus::kTimeout;
        result.output.append("f284b-phase2-namespace-timeout\n");
    } else if (!reaped || !output_closed || output_error || !descendants_gone ||
               !WIFEXITED(child_status) || WEXITSTATUS(child_status) != 0) {
        result.status = NamespaceProofStatus::kChildFailure;
        result.output.append("f284b-phase2-namespace-child-refused\n");
    } else {
        result.status = NamespaceProofStatus::kOk;
    }
    return result;
}

bool FixedSealedLifecycleDescriptors(int manifest_fd, const int* component_fds,
                                     std::size_t component_count,
                                     std::vector<NamespaceMount>& mounts)
{
    if (!IsDescriptorNumber(manifest_fd) || component_fds == nullptr ||
        component_count != detail::kFixedSourceIdentities.size() ||
        !IsSealedSnapshotInternal(manifest_fd, detail::kFixedManifestSize,
                                  detail::kFixedManifestSha256)) {
        return false;
    }
    struct stat manifest_info{};
    if (::fstat(manifest_fd, &manifest_info) != 0 ||
        manifest_info.st_uid != ::getuid() ||
        (manifest_info.st_mode & 07777U) != 0644) {
        return false;
    }
    std::vector<int> seen;
    seen.reserve(component_count + 1U);
    seen.push_back(manifest_fd);
    mounts.clear();
    mounts.emplace_back(manifest_fd, "/sealed/manifest", detail::kFixedManifestSize,
                        std::string(detail::kFixedManifestSha256));
    for (std::size_t index = 0; index < component_count; ++index) {
        const auto& identity = detail::kFixedSourceIdentities[index];
        const int fd = component_fds[index];
        if (!IsDescriptorNumber(fd) ||
            std::find(seen.begin(), seen.end(), fd) != seen.end() ||
            !IsSealedSnapshotInternal(fd, identity.size, identity.sha256)) {
            return false;
        }
        struct stat info{};
        if (::fstat(fd, &info) != 0 || info.st_uid != ::getuid() ||
            (info.st_mode & 07777U) != identity.mode) {
            return false;
        }
        seen.push_back(fd);
        mounts.emplace_back(fd, "/sealed/" + std::string(identity.label), identity.size,
                            std::string(identity.sha256));
    }
    return ::lseek(manifest_fd, 0, SEEK_SET) >= 0 && MakeInheritable(manifest_fd);
}

SealedLifecycleResult RunSealedLifecycleCommand(const std::vector<std::string>& command,
                                                int bwrap_fd,
                                                const std::vector<NamespaceMount>& mounts)
{
    SealedLifecycleResult result;
    result.output = "f284b-sealed-lifecycle-refused\n";
    if (!CloseUnlistedNamespaceDescriptors(bwrap_fd, mounts.front().snapshot_fd, mounts)) {
        return result;
    }
    int output_pipe[2]{};
    if (::pipe(output_pipe) != 0) {
        result.status = SealedLifecycleStatus::kForkFailure;
        result.output = "f284b-sealed-lifecycle-fork-refused\n";
        return result;
    }
    const int read_flags = ::fcntl(output_pipe[0], F_GETFL);
    if (read_flags < 0 || ::fcntl(output_pipe[0], F_SETFL, read_flags | O_NONBLOCK) != 0) {
        ::close(output_pipe[0]);
        ::close(output_pipe[1]);
        result.status = SealedLifecycleStatus::kForkFailure;
        result.output = "f284b-sealed-lifecycle-pipe-refused\n";
        return result;
    }
    const pid_t child = ::fork();
    if (child < 0) {
        ::close(output_pipe[0]);
        ::close(output_pipe[1]);
        result.status = SealedLifecycleStatus::kForkFailure;
        result.output = "f284b-sealed-lifecycle-fork-refused\n";
        return result;
    }
    if (child == 0) {
        ::close(output_pipe[0]);
        if (::setpgid(0, 0) != 0) {
            ::_exit(125);
        }
        if (::dup2(output_pipe[1], STDOUT_FILENO) < 0 ||
            ::dup2(output_pipe[1], STDERR_FILENO) < 0) {
            ::_exit(125);
        }
        ::close(output_pipe[1]);
        const pid_t parent = ::getppid();
        if (::prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || ::getppid() != parent) {
            ::_exit(125);
        }
        std::vector<char*> argv;
        argv.reserve(command.size() + 1U);
        for (const std::string& argument : command) {
            argv.push_back(const_cast<char*>(argument.c_str()));
        }
        argv.push_back(nullptr);
        char* const clean_environment[] = {nullptr};
        ::execve(command.front().c_str(), argv.data(), clean_environment);
        ::_exit(126);
    }
    ::close(output_pipe[1]);
    result.output.clear();
    int child_status = 0;
    bool reaped = false;
    bool timed_out = false;
    bool output_closed = false;
    bool output_error = false;
    bool descendants_gone = false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (true) {
        if (!output_closed && !output_error) {
            const NamespaceOutputStatus drained = DrainNamespaceOutput(output_pipe[0], result.output);
            output_closed = drained == NamespaceOutputStatus::kClosed;
            output_error = drained == NamespaceOutputStatus::kError;
        }
        if (!reaped) {
            const pid_t waited = ::waitpid(child, &child_status, WNOHANG);
            if (waited == child) {
                reaped = true;
            } else if (waited < 0 && errno != EINTR) {
                output_error = true;
            }
        }
        if (reaped) {
            descendants_gone = NamespaceProcessGroupGone(child);
        }
        if (reaped && output_closed && !output_error && descendants_gone) {
            break;
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            timed_out = true;
            (void)::kill(-child, SIGKILL);
            if (!reaped) {
                pid_t waited_after_kill = -1;
                do {
                    waited_after_kill = ::waitpid(child, &child_status, 0);
                } while (waited_after_kill < 0 && errno == EINTR);
                reaped = waited_after_kill == child;
            }
            const auto cleanup_deadline = std::chrono::steady_clock::now() +
                                          std::chrono::seconds(1);
            while (std::chrono::steady_clock::now() < cleanup_deadline) {
                if (!output_closed && !output_error) {
                    const NamespaceOutputStatus drained = DrainNamespaceOutput(
                        output_pipe[0], result.output);
                    output_closed = drained == NamespaceOutputStatus::kClosed;
                    output_error = drained == NamespaceOutputStatus::kError;
                }
                descendants_gone = NamespaceProcessGroupGone(child);
                if (output_closed && descendants_gone) {
                    break;
                }
                struct pollfd poll_descriptor{output_pipe[0], POLLIN, 0};
                (void)::poll(&poll_descriptor, 1, 10);
            }
            descendants_gone = NamespaceProcessGroupGone(child);
            break;
        }
        struct pollfd poll_descriptor{output_pipe[0], POLLIN, 0};
        (void)::poll(&poll_descriptor, 1, 10);
    }
    if (!output_closed && !output_error) {
        output_closed = DrainNamespaceOutput(output_pipe[0], result.output) ==
                        NamespaceOutputStatus::kClosed;
    }
    ::close(output_pipe[0]);
    result.child_reaped = reaped;
    result.output_closed = output_closed;
    result.descendants_gone = descendants_gone;
    if (timed_out) {
        result.status = SealedLifecycleStatus::kTimeout;
        result.output.append("f284b-sealed-lifecycle-timeout\n");
    } else if (!reaped || !output_closed || output_error || !descendants_gone ||
               !WIFEXITED(child_status) || WEXITSTATUS(child_status) != 0) {
        result.status = SealedLifecycleStatus::kChildFailure;
        result.output.append("f284b-sealed-lifecycle-child-refused\n");
    } else {
        result.status = SealedLifecycleStatus::kOk;
    }
    return result;
}

SealedLifecycleResult ExecuteAuthenticatedSealedLifecycleProof(
    int bwrap_fd, int manifest_fd, const int* component_fds,
    std::size_t component_count)
{
    SealedLifecycleResult result;
    std::vector<NamespaceMount> mounts;
    if (!FixedSealedLifecycleDescriptors(manifest_fd, component_fds, component_count,
                                         mounts) || mounts.empty()) {
        return result;
    }
    auto command = BuildAuthenticatedPrivateNamespaceCommand(bwrap_fd, mounts);
    if (command.size() < 3U || command[command.size() - 2U] != "--" ||
        command.back() != "/usr/bin/true") {
        return result;
    }
    command.resize(command.size() - 2U);
    const std::string manifest_hash(detail::kFixedManifestSha256);
    command.insert(command.end(), {"--chdir", "/", "--setenv", "PATH", "/usr/bin:/bin",
                                   "--setenv", "LC_ALL", "C", "--setenv",
                                   "F284B_MANIFEST_PATH", "/sealed/manifest", "--setenv",
                                   "F284B_MANIFEST_SHA256", manifest_hash, "--setenv",
                                   "F284B_IMMUTABLE_SNAPSHOT", "1", "--setenv",
                                   "F284B_SEALED_COMPONENT_MODE", "1", "--setenv",
                                   "F284B_SEALED_COMPONENT_ROOT", "/sealed", "--setenv",
                                   "F284B_SEALED_LIFECYCLE_MODE", "1", "--setenv",
                                   "F284B_SEALED_CONTRACT_PATH", "/sealed/project-contract",
                                   "--setenv", "F284B_SEALED_SPEC_PATH",
                                   "/sealed/project-contract-spec", "--", "/usr/bin/bash",
                                   "--noprofile", "--norc", "-p", "-c",
                                   "set -euo pipefail; source /sealed/project-f284b-lifecycle; f284b_fixture_lifecycle /"});
    return RunSealedLifecycleCommand(command, bwrap_fd, mounts);
}

constexpr std::string_view kUserManagerVerifierSource = R"PY(import fcntl
import hashlib
import os
import stat
import sys
import time


def refuse(reason):
    print("f284b-user-manager-transport-refused:" + reason, flush=True)
    raise SystemExit(41)


if sys.flags.isolated != 1 or os.getcwd() != "/":
    refuse("interpreter-boundary")
required_environment = {
    "PATH": "/usr/bin:/bin",
    "LC_ALL": "C",
    "F284B_USER_MANAGER_TRANSPORT": "1",
}
for name in ("BASH_ENV", "ENV", "CDPATH", "SHELLOPTS", "BASHOPTS",
             "PYTHONPATH", "PYTHONHOME", "F284B_PROJECT_ROOT",
             "F284B_HOSTILE_MARKER"):
    if name in os.environ:
        refuse("hostile-environment")
if any(name.startswith("BASH_FUNC_") for name in os.environ):
    refuse("exported-function")
for key, value in required_environment.items():
    if os.environ.get(key) != value:
        refuse("clean-environment")
if set(os.environ) != set(required_environment) | {
        "LISTEN_PID", "LISTEN_FDS", "LISTEN_FDNAMES"}:
    refuse("unexpected-environment")
if os.environ.get("LISTEN_PID") != str(os.getpid()):
    refuse("listen-pid")
try:
    descriptor_count = int(os.environ["LISTEN_FDS"], 10)
except (KeyError, ValueError):
    refuse("listen-fds")
if descriptor_count != 22:
    refuse("descriptor-count")

args = sys.argv[1:]
behaviors = {
    "f284b-user-manager-transport-v1",
    "f284b-user-manager-transport-fork-complete-v1",
    "f284b-user-manager-transport-fork-timeout-v1",
}
if len(args) != 1 + descriptor_count * 4 or args[0] not in behaviors:
    refuse("argument-contract")
expected = []
cursor = 1
for _ in range(descriptor_count):
    name, size_text, digest, mode_text = args[cursor:cursor + 4]
    cursor += 4
    if (not name or ":" in name or "/" in name or
            not size_text.isdecimal() or len(digest) != 64 or
            any(character not in "0123456789abcdef" for character in digest) or
            not mode_text.isdecimal()):
        refuse("argument-identity")
    expected.append((name, int(size_text, 10), digest, int(mode_text, 8)))
names = [item[0] for item in expected]
if os.environ.get("LISTEN_FDNAMES", "").split(":") != names:
    refuse("listen-names")
if len(set(names)) != descriptor_count:
    refuse("duplicate-name")

required_seals = (fcntl.F_SEAL_WRITE | fcntl.F_SEAL_GROW |
                  fcntl.F_SEAL_SHRINK | fcntl.F_SEAL_SEAL)
for index, (_, expected_size, expected_digest, expected_mode) in enumerate(expected):
    fd = 3 + index
    try:
        info = os.fstat(fd)
        seals = fcntl.fcntl(fd, fcntl.F_GET_SEALS)
        data = os.pread(fd, expected_size + 1, 0)
    except OSError:
        refuse("descriptor-read")
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) != expected_mode or
            (seals & required_seals) != required_seals or
            len(data) != expected_size or
            hashlib.sha256(data).hexdigest() != expected_digest):
        refuse("descriptor-identity")
    try:
        os.write(fd, b"x")
    except OSError:
        pass
    else:
        refuse("descriptor-writable")

allowed_fds = set(range(3, 3 + descriptor_count))
for entry in os.listdir("/proc/self/fd"):
    try:
        fd = int(entry, 10)
    except ValueError:
        continue
    if fd <= 2 or fd in allowed_fds:
        continue
    try:
        target = os.readlink("/proc/self/fd/" + entry)
    except FileNotFoundError:
        continue
    if target != "/proc/%d/fd" % os.getpid():
        refuse("unexpected-inherited-fd")

name_digest = hashlib.sha256(("\n".join(names) + "\n").encode("ascii")).hexdigest()
print("f284b-user-manager-transport-v1 descriptors=%d names_sha256=%s "
      "seals=all identities=exact runtime_launched=false "
      "service_role=sealed-descriptor-verifier" % (descriptor_count, name_digest),
      flush=True)
if args[0] == "f284b-user-manager-transport-fork-complete-v1":
    child = os.fork()
    if child == 0:
        time.sleep(0.2)
        os._exit(0)
    waited, status = os.waitpid(child, 0)
    if waited != child or status != 0:
        refuse("descendant-completion")
    print("f284b-user-manager-transport-descendant=completed", flush=True)
elif args[0] == "f284b-user-manager-transport-fork-timeout-v1":
    child = os.fork()
    if child == 0:
        time.sleep(120)
        os._exit(0)
    print("f284b-user-manager-transport-descendant=holds-output", flush=True)
    # Keep the service's main process alive while the descendant owns the
    # output path.  The bounded parent timeout then has to clean up the exact
    # unit and its control group before it can report completion.
    os.waitpid(child, 0)
)PY";

constexpr std::string_view kUserManagerVerifierLauncher = R"PY(import os
import sys


def refuse(reason):
    print("f284b-user-manager-transport-refused:" + reason, flush=True)
    raise SystemExit(41)


if sys.flags.isolated != 1 or len(sys.argv) < 2:
    refuse("launcher-boundary")
for name in ("BASH_ENV", "ENV", "CDPATH", "SHELLOPTS", "BASHOPTS",
             "PYTHONPATH", "PYTHONHOME", "F284B_PROJECT_ROOT",
             "F284B_HOSTILE_MARKER"):
    if name in os.environ:
        refuse("launcher-hostile-environment")
if any(name.startswith("BASH_FUNC_") for name in os.environ):
    refuse("launcher-exported-function")
for name in ("LISTEN_PID", "LISTEN_FDS", "LISTEN_FDNAMES"):
    if name not in os.environ or not os.environ[name]:
        refuse("launcher-listen-contract")
try:
    if int(os.environ["LISTEN_PID"], 10) <= 0 or int(os.environ["LISTEN_FDS"], 10) != 22:
        refuse("launcher-listen-values")
except ValueError:
    refuse("launcher-listen-values")
if ":" not in os.environ["LISTEN_FDNAMES"]:
    refuse("launcher-listen-names")
script = sys.argv[1]
if not script.startswith("/proc/self/fd/") or "/" in script[len("/proc/self/fd/"):]:
    refuse("launcher-script-source")
clean = {
    "PATH": "/usr/bin:/bin",
    "LC_ALL": "C",
    "F284B_USER_MANAGER_TRANSPORT": "1",
    "LISTEN_PID": os.environ["LISTEN_PID"],
    "LISTEN_FDS": os.environ["LISTEN_FDS"],
    "LISTEN_FDNAMES": os.environ["LISTEN_FDNAMES"],
}
os.execve("/usr/bin/python3",
          ["/usr/bin/python3", "-I", script, *sys.argv[2:]], clean)
)PY";

// This verifier is deliberately test-linked and embedded.  It is the only
// service-side bridge in the joined proof: systemd opens the fixed descriptor
// map, this source authenticates that map, and bwrap is then executed through
// the held descriptor.  No project pathname is resolved after the native
// snapshot barrier.
constexpr std::string_view kJoinedUserManagerVerifierSource = R"PY(import fcntl
import hashlib
import os
import stat
import sys


def refuse(reason):
    print("f284b-joined-refused:" + reason, flush=True)
    raise SystemExit(41)


if sys.flags.isolated != 1 or os.getcwd() != "/":
    refuse("interpreter-boundary")
required_environment = {
    "PATH": "/usr/bin:/bin",
    "LC_ALL": "C",
    "F284B_USER_MANAGER_JOINED": "1",
}
for name in ("BASH_ENV", "ENV", "CDPATH", "SHELLOPTS", "BASHOPTS",
             "PYTHONPATH", "PYTHONHOME", "F284B_PROJECT_ROOT",
             "F284B_HOSTILE_MARKER"):
    if name in os.environ:
        refuse("hostile-environment")
if any(name.startswith("BASH_FUNC_") for name in os.environ):
    refuse("exported-function")
if set(os.environ) != set(required_environment) | {
        "LISTEN_PID", "LISTEN_FDS", "LISTEN_FDNAMES"}:
    refuse("unexpected-environment")
for key, value in required_environment.items():
    if os.environ.get(key) != value:
        refuse("clean-environment")
if os.environ.get("LISTEN_PID") != str(os.getpid()):
    refuse("listen-pid")
try:
    descriptor_count = int(os.environ["LISTEN_FDS"], 10)
except (KeyError, ValueError):
    refuse("listen-fds")
if descriptor_count != 23:
    refuse("descriptor-count")

args = sys.argv[1:]
if (len(args) != 2 + descriptor_count * 4 or
        args[0] != "f284b-user-manager-sealed-lifecycle-v1" or
        args[1] not in ("normal", "completion", "timeout",
                        "child-before-ready", "stall-before-release",
                        "no-done", "scanner-failure")):
    refuse("argument-contract")
joined_mode = args[1]
expected = []
cursor = 2
for _ in range(descriptor_count):
    name, size_text, digest, mode_text = args[cursor:cursor + 4]
    cursor += 4
    if (not name or ":" in name or "/" in name or
            not size_text.isdecimal() or len(digest) != 64 or
            any(character not in "0123456789abcdef" for character in digest) or
            not mode_text.isdecimal()):
        refuse("argument-identity")
    expected.append((name, int(size_text, 10), digest, int(mode_text, 8)))
names = [item[0] for item in expected]
fixed_names = ["manifest",
               "project-cgroup-scope-python", "project-cgroup-scope-shell",
               "project-contract", "project-contract-spec",
               "project-f284b-lifecycle", "project-fake-child",
               "project-land-private-root", "project-lifecycle",
               "project-lifecycle-writer", "project-manifest-packet",
               "project-native-probe", "project-normalizer",
               "project-prefix-scanner", "project-prefix-scan-capture",
               "project-root-helper", "project-runner",
               "project-runner-outcome-writer", "project-shell-runner",
               "project-validator", "project-descriptor-io", "verifier", "bwrap"]
if names != fixed_names or os.environ.get("LISTEN_FDNAMES", "").split(":") != names:
    refuse("listen-names")
if len(set(names)) != descriptor_count:
    refuse("duplicate-name")

required_seals = (fcntl.F_SEAL_WRITE | fcntl.F_SEAL_GROW |
                  fcntl.F_SEAL_SHRINK | fcntl.F_SEAL_SEAL)
for index, (_, expected_size, expected_digest, expected_mode) in enumerate(expected[:22]):
    fd = 3 + index
    try:
        info = os.fstat(fd)
        seals = fcntl.fcntl(fd, fcntl.F_GET_SEALS)
        data = os.pread(fd, expected_size + 1, 0)
    except OSError:
        refuse("descriptor-read")
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) != expected_mode or
            (seals & required_seals) != required_seals or
            len(data) != expected_size or
            hashlib.sha256(data).hexdigest() != expected_digest):
        refuse("sealed-identity")
    try:
        os.write(fd, b"x")
    except OSError:
        pass
    else:
        refuse("sealed-writable")

# bwrap is an authenticated held host tool, not a sealed project memfd.  Its
# root ownership/mode/size/digest are fixed by the native caller before
# manager admission.  An unprivileged user-manager namespace can project the
# root-owned descriptor as uid 65534 (nobody), so the service accepts only
# uid 0, its own uid, or that observed projection while still requiring exact
# mode/size/digest.  It remains part of the broad trusted-host execution
# surface documented by this experiment.
bwrap_fd = 3 + 22
bwrap_expected = expected[22]
try:
    bwrap_info = os.fstat(bwrap_fd)
    bwrap_data = os.pread(bwrap_fd, bwrap_expected[1] + 1, 0)
except OSError:
    refuse("bwrap-read")
if (not stat.S_ISREG(bwrap_info.st_mode) or
        bwrap_info.st_uid not in (0, os.getuid(), 65534) or
        stat.S_IMODE(bwrap_info.st_mode) != bwrap_expected[3] or
        len(bwrap_data) != bwrap_expected[1] or
        hashlib.sha256(bwrap_data).hexdigest() != bwrap_expected[2]):
    refuse("bwrap-identity")
try:
    bwrap_seals = fcntl.fcntl(bwrap_fd, fcntl.F_GET_SEALS)
except OSError:
    bwrap_seals = -1
if bwrap_seals >= 0 and (bwrap_seals & required_seals) == required_seals:
    refuse("bwrap-role")

allowed_fds = set(range(3, 3 + descriptor_count))
for entry in os.listdir("/proc/self/fd"):
    try:
        fd = int(entry, 10)
    except ValueError:
        continue
    if fd <= 2 or fd in allowed_fds:
        continue
    try:
        target = os.readlink("/proc/self/fd/" + entry)
    except FileNotFoundError:
        continue
    if target != "/proc/%d/fd" % os.getpid():
        refuse("unexpected-inherited-fd")

for fd in range(3, 3 + descriptor_count):
    try:
        os.lseek(fd, 0, os.SEEK_SET)
        flags = fcntl.fcntl(fd, fcntl.F_GETFD)
        fcntl.fcntl(fd, fcntl.F_SETFD, flags & ~fcntl.FD_CLOEXEC)
    except OSError:
        refuse("descriptor-inherit")

sealed_destinations = ["/sealed/manifest"] + ["/sealed/" + name
                     for name in names[1:22]]
bwrap = "/proc/self/fd/%d" % bwrap_fd
command = [bwrap, "--clearenv", "--die-with-parent", "--unshare-all",
           "--unshare-user", "--disable-userns", "--new-session", "--tmpfs", "/",
           "--ro-bind", "/usr", "/usr", "--ro-bind", "/bin", "/bin",
           "--ro-bind", "/lib", "/lib", "--ro-bind", "/lib64", "/lib64",
           "--ro-bind", "/etc", "/etc", "--proc", "/proc", "--dev", "/dev",
           "--tmpfs", "/home", "--tmpfs", "/prefix", "--tmpfs", "/runtime",
           "--dir", "/sealed"]
for index, destination in enumerate(sealed_destinations):
    command += ["--perms", format(expected[index][3], "04o"),
                "--ro-bind-data", str(3 + index), destination]
command += ["--chdir", "/", "--setenv", "PATH", "/usr/bin:/bin",
            "--setenv", "LC_ALL", "C", "--setenv", "F284B_MANIFEST_PATH",
            "/sealed/manifest", "--setenv", "F284B_MANIFEST_SHA256",
            expected[0][2], "--setenv", "F284B_IMMUTABLE_SNAPSHOT", "1",
            "--setenv", "F284B_SEALED_COMPONENT_MODE", "1",
            "--setenv", "F284B_SEALED_COMPONENT_ROOT", "/sealed",
            "--setenv", "F284B_SEALED_LIFECYCLE_MODE", "1",
            "--setenv", "F284B_SEALED_CONTRACT_PATH", "/sealed/project-contract",
            "--setenv", "F284B_SEALED_SPEC_PATH", "/sealed/project-contract-spec",
            "--setenv", "F284B_JOINED_PREFIX_MODE", joined_mode,
            "--setenv", "F284B_JOINED_DESCENDANT_MODE",
            joined_mode if joined_mode in ("normal", "completion", "timeout") else "normal",
            "--", "/usr/bin/bash", "--noprofile", "--norc", "-p", "-c",
            "set -eEuo pipefail; source /sealed/project-f284b-lifecycle; f284b_fixture_lifecycle /"]
clean = {
    "PATH": "/usr/bin:/bin",
    "LC_ALL": "C",
    "F284B_MANIFEST_PATH": "/sealed/manifest",
    "F284B_MANIFEST_SHA256": expected[0][2],
    "F284B_IMMUTABLE_SNAPSHOT": "1",
    "F284B_SEALED_COMPONENT_MODE": "1",
    "F284B_SEALED_COMPONENT_ROOT": "/sealed",
    "F284B_SEALED_LIFECYCLE_MODE": "1",
    "F284B_SEALED_CONTRACT_PATH": "/sealed/project-contract",
    "F284B_SEALED_SPEC_PATH": "/sealed/project-contract-spec",
}
os.execve(bwrap, command, clean)
)PY";

// F-284C is a separate fixed verifier rather than an extension of the
// process-free transport fixture.  It authenticates the 23 accepted joined
// descriptors plus the manifest's eleven private inputs and the pinned
// GrassOracle artifact, then invokes only the sealed staging continuation.
constexpr std::string_view kF284CStagingVerifierSource = R"PY(import fcntl
import hashlib
import os
import stat
import sys


def refuse(reason):
    print("f284c-staging-refused:" + reason, flush=True)
    raise SystemExit(41)


if sys.flags.isolated != 1 or os.getcwd() != "/":
    refuse("interpreter-boundary")
required = {"PATH": "/usr/bin:/bin", "LC_ALL": "C",
            "F284B_USER_MANAGER_STAGING": "1"}
if os.environ.get("F284B_F284C_REAL_PARENT") == "1":
    required.update({"F284B_F284C_REAL_PARENT": "1"})
for name in ("BASH_ENV", "ENV", "CDPATH", "SHELLOPTS", "BASHOPTS",
             "PYTHONPATH", "PYTHONHOME", "F284B_PROJECT_ROOT",
             "F284B_HOSTILE_MARKER"):
    if name in os.environ:
        refuse("hostile-environment")
if any(name.startswith("BASH_FUNC_") for name in os.environ):
    refuse("exported-function")
if set(os.environ) != set(required) | {"LISTEN_PID", "LISTEN_FDS", "LISTEN_FDNAMES"}:
    refuse("unexpected-environment")
if any(os.environ.get(key) != value for key, value in required.items()):
    refuse("clean-environment")
if os.environ.get("LISTEN_PID") != str(os.getpid()):
    refuse("listen-pid")
try:
    count = int(os.environ["LISTEN_FDS"], 10)
except (KeyError, ValueError):
    refuse("listen-fds")
if count not in (35, 37):
    refuse("descriptor-count")
args = sys.argv[1:]
if len(args) < 2 or args[0] != "f284c-staging-v1" or args[1] not in {"normal", "real-parent"}:
    refuse("argument-contract")
real_parent = args[1] == "real-parent"
if (real_parent and count != 37) or (not real_parent and count != 35) or len(args) != 2 + count * 4:
    refuse("descriptor-count")
expected = []
cursor = 2
for _ in range(count):
    name, size_text, digest, mode_text = args[cursor:cursor + 4]
    cursor += 4
    if (not name.isascii() or not name or ":" in name or "/" in name or
            not size_text.isdecimal() or len(digest) != 64 or
            any(ch not in "0123456789abcdef" for ch in digest) or
            not mode_text.isdecimal()):
        refuse("argument-identity")
    expected.append((name, int(size_text, 10), digest, int(mode_text, 8)))
fixed = ["manifest", "project-cgroup-scope-python", "project-cgroup-scope-shell",
         "project-contract", "project-contract-spec", "project-f284b-lifecycle",
         "project-fake-child", "project-land-private-root", "project-lifecycle",
         "project-lifecycle-writer", "project-manifest-packet", "project-native-probe",
         "project-normalizer", "project-prefix-scanner", "project-prefix-scan-capture",
         "project-root-helper", "project-runner", "project-runner-outcome-writer",
         "project-shell-runner", "project-validator", "project-descriptor-io", "verifier",
         "bwrap", "input-address-library", "input-gamescope", "input-ntdll-unix",
         "input-ntdll-windows", "input-proton", "input-skse-loader", "input-skyrim-image",
         "input-steamclient32", "input-steamclient64", "input-wine64", "input-wineserver",
         "input-grassoracle"]
if real_parent:
    fixed += ["runtime-parent", "capture-parent"]
if [item[0] for item in expected] != fixed or os.environ.get("LISTEN_FDNAMES", "").split(":") != fixed:
    refuse("listen-names")
if len(set(fixed)) != count:
    refuse("duplicate-name")
required_seals = (fcntl.F_SEAL_WRITE | fcntl.F_SEAL_GROW |
                  fcntl.F_SEAL_SHRINK | fcntl.F_SEAL_SEAL)
for index, (name, size, digest, mode) in enumerate(expected):
    fd = 3 + index
    parent_slot = real_parent and index in {35, 36}
    try:
        info = os.fstat(fd)
        raw = b"" if parent_slot else os.pread(fd, size + 1, 0)
        seals = -1 if index == 22 or parent_slot else fcntl.fcntl(fd, fcntl.F_GET_SEALS)
    except OSError as exc:
        refuse("descriptor-read-" + name + "-" + str(exc.errno))
    if parent_slot:
        if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
            refuse("parent-identity")
        continue
    if not stat.S_ISREG(info.st_mode) or stat.S_IMODE(info.st_mode) != mode or len(raw) != size:
        refuse("descriptor-identity")
    if index == 22:
        # bwrap is the authenticated root-owned host tool; systemd may expose
        # it under the service UID.  It is not a sealed project component.
        if info.st_uid not in (0, os.getuid(), 65534) or (seals >= 0 and seals & required_seals):
            refuse("bwrap-identity")
    else:
        if info.st_uid not in (os.getuid(), 65534, 0) or seals & required_seals != required_seals:
            refuse("sealed-identity")
    if hashlib.sha256(raw).hexdigest() != digest:
        refuse("descriptor-digest")
    if index != 22:
        try:
            os.write(fd, b"x")
        except OSError:
            pass
        else:
            refuse("descriptor-writable")
allowed = set(range(3, 3 + count))
for entry in os.listdir("/proc/self/fd"):
    try:
        fd = int(entry, 10)
    except ValueError:
        continue
    if fd <= 2 or fd in allowed:
        continue
    try:
        target = os.readlink("/proc/self/fd/" + entry)
    except FileNotFoundError:
        continue
    if target != "/proc/%d/fd" % os.getpid():
        refuse("unexpected-inherited-fd")
for fd in allowed:
    try:
        flags = fcntl.fcntl(fd, fcntl.F_GETFD)
        fcntl.fcntl(fd, fcntl.F_SETFD, flags & ~fcntl.FD_CLOEXEC)
    except OSError:
        refuse("descriptor-inherit")

# The bwrap descriptor is consumed directly.  Every source used by the
# staging continuation is a read-only descriptor-backed /sealed mount.
bwrap_fd = 3 + 22
command = ["/proc/self/fd/%d" % bwrap_fd, "--clearenv", "--die-with-parent",
           "--unshare-all", "--unshare-user", "--disable-userns", "--new-session",
           "--tmpfs", "/", "--ro-bind", "/usr", "/usr", "--ro-bind", "/bin", "/bin",
           "--ro-bind", "/lib", "/lib", "--ro-bind", "/lib64", "/lib64", "--ro-bind",
           "/etc", "/etc", "--proc", "/proc", "--dev", "/dev", "--tmpfs", "/home",
           "--tmpfs", "/prefix", "--tmpfs", "/runtime", "--dir", "/sealed"]
for index, item in enumerate(expected[:22]):
    command += ["--perms", format(item[3], "04o"), "--ro-bind-data",
                str(3 + index), "/sealed/" + item[0]]
for index, item in enumerate(expected[23:35], 23):
    command += ["--perms", format(item[3], "04o"), "--ro-bind-data",
                str(3 + index), "/sealed/" + item[0]]
if real_parent:
    # The user manager transports the already-open directory descriptions.
    # The private parents are mounted from those descriptors directly; no
    # host pathname lookup is needed after manager admission.
    command += ["--bind-fd", "38", "/host-runtime-parent",
                "--bind-fd", "39", "/host-capture-parent"]
command += ["--chdir", "/", "--setenv", "PATH", "/usr/bin:/bin", "--setenv", "LC_ALL", "C",
            "--setenv", "F284B_MANIFEST_PATH", "/sealed/manifest", "--setenv",
            "F284B_MANIFEST_SHA256", expected[0][2], "--setenv", "F284B_IMMUTABLE_SNAPSHOT", "1",
            "--setenv", "F284B_LIFECYCLE_SHA256", expected[5][2], "--setenv",
            "F284B_LIFECYCLE_SIZE", str(expected[5][1]),
            "--setenv", "F284B_SEALED_COMPONENT_MODE", "1", "--setenv",
            "F284B_SEALED_COMPONENT_ROOT", "/sealed", "--setenv", "F284B_SEALED_LIFECYCLE_MODE", "1",
            "--setenv", "F284B_SEALED_CONTRACT_PATH", "/sealed/project-contract",
            "--setenv", "F284B_SEALED_SPEC_PATH", "/sealed/project-contract-spec",
            "--setenv", "F284B_F284C_STAGING_MODE", "1", "--setenv",
            "F284B_USER_MANAGER_STAGING", "1", "--setenv", "F284B_F284C_REAL_PARENT",
            "1" if real_parent else "0", "--", "/usr/bin/bash", "--noprofile", "--norc",
            "-p", "-c", "set -eEuo pipefail; source /sealed/project-f284b-lifecycle; " +
            ("f284b_f284c_real_parent_sealed" if real_parent else "f284b_f284c_staging_sealed")]
clean = {"PATH": "/usr/bin:/bin", "LC_ALL": "C",
         "F284B_MANIFEST_PATH": "/sealed/manifest", "F284B_MANIFEST_SHA256": expected[0][2],
         "F284B_LIFECYCLE_SHA256": expected[5][2], "F284B_LIFECYCLE_SIZE": str(expected[5][1]),
         "F284B_IMMUTABLE_SNAPSHOT": "1", "F284B_SEALED_COMPONENT_MODE": "1",
         "F284B_SEALED_COMPONENT_ROOT": "/sealed", "F284B_SEALED_LIFECYCLE_MODE": "1",
         "F284B_SEALED_CONTRACT_PATH": "/sealed/project-contract",
         "F284B_SEALED_SPEC_PATH": "/sealed/project-contract-spec",
         "F284B_F284C_STAGING_MODE": "1", "F284B_USER_MANAGER_STAGING": "1"}
if real_parent:
    clean["F284B_F284C_REAL_PARENT"] = "1"
os.execve(command[0], command, clean)
)PY";

constexpr std::string_view kF284CStagingVerifierLauncher = R"PY(import os
import sys


def refuse(reason):
    print("f284c-staging-refused:" + reason, flush=True)
    raise SystemExit(41)


if sys.flags.isolated != 1 or len(sys.argv) < 2:
    refuse("launcher-boundary")
for name in ("BASH_ENV", "ENV", "CDPATH", "SHELLOPTS", "BASHOPTS",
             "PYTHONPATH", "PYTHONHOME", "F284B_PROJECT_ROOT",
             "F284B_HOSTILE_MARKER"):
    if name in os.environ:
        refuse("launcher-hostile-environment")
if any(name.startswith("BASH_FUNC_") for name in os.environ):
    refuse("launcher-exported-function")
if os.environ.get("F284B_USER_MANAGER_STAGING") != "1":
    refuse("launcher-clean-environment")
try:
    if (int(os.environ["LISTEN_PID"], 10) <= 0 or
            int(os.environ["LISTEN_FDS"], 10) not in (35, 37)):
        refuse("launcher-listen-values")
except (KeyError, ValueError):
    refuse("launcher-listen-values")
script = sys.argv[1]
if not script.startswith("/proc/self/fd/") or "/" in script[len("/proc/self/fd/"):]:
    refuse("launcher-script-source")
clean = {"PATH": "/usr/bin:/bin", "LC_ALL": "C",
         "F284B_USER_MANAGER_STAGING": "1",
         "LISTEN_PID": os.environ["LISTEN_PID"],
         "LISTEN_FDS": os.environ["LISTEN_FDS"],
         "LISTEN_FDNAMES": os.environ["LISTEN_FDNAMES"]}
if os.environ.get("F284B_F284C_REAL_PARENT") == "1":
    clean["F284B_F284C_REAL_PARENT"] = "1"
os.execve("/usr/bin/python3", ["/usr/bin/python3", "-I", script, *sys.argv[2:]], clean)
)PY";

constexpr std::string_view kJoinedUserManagerVerifierLauncher = R"PY(import os
import sys


def refuse(reason):
    print("f284b-joined-refused:" + reason, flush=True)
    raise SystemExit(41)


if sys.flags.isolated != 1 or len(sys.argv) < 2:
    refuse("launcher-boundary")
for name in ("BASH_ENV", "ENV", "CDPATH", "SHELLOPTS", "BASHOPTS",
             "PYTHONPATH", "PYTHONHOME", "F284B_PROJECT_ROOT",
             "F284B_HOSTILE_MARKER"):
    if name in os.environ:
        refuse("launcher-hostile-environment")
if any(name.startswith("BASH_FUNC_") for name in os.environ):
    refuse("launcher-exported-function")
if os.environ.get("F284B_USER_MANAGER_JOINED") != "1":
    refuse("launcher-clean-environment")
try:
    if (int(os.environ["LISTEN_PID"], 10) <= 0 or
            int(os.environ["LISTEN_FDS"], 10) != 23):
        refuse("launcher-listen-values")
except (KeyError, ValueError):
    refuse("launcher-listen-values")
script = sys.argv[1]
if not script.startswith("/proc/self/fd/") or "/" in script[len("/proc/self/fd/"):]:
    refuse("launcher-script-source")
clean = {
    "PATH": "/usr/bin:/bin",
    "LC_ALL": "C",
    "F284B_USER_MANAGER_JOINED": "1",
    "LISTEN_PID": os.environ["LISTEN_PID"],
    "LISTEN_FDS": os.environ["LISTEN_FDS"],
    "LISTEN_FDNAMES": os.environ["LISTEN_FDNAMES"],
}
os.execve("/usr/bin/python3",
          ["/usr/bin/python3", "-I", script, *sys.argv[2:]], clean)
)PY";

constexpr std::string_view kSystemdRunPath = "/usr/bin/systemd-run";
#if defined(OGC_F284B_HOST_CACHYOS_SEP12)
constexpr std::string_view kSystemdRunSha256 =
    "11d6ca2189f5b3e62dc34cc3096ce0607c335ad1c82f8bad5869dede97d2a036";
constexpr std::uint64_t kSystemdRunSize = 101264;
constexpr std::string_view kSystemctlPath = "/usr/bin/systemctl";
constexpr std::string_view kSystemctlSha256 =
    "453867b877a2ea336e77204748cf967ae6e3a95f46e8a4b7c6f7f3d444e88d2e";
constexpr std::uint64_t kSystemctlSize = 311960;
#else
constexpr std::string_view kSystemdRunSha256 =
    "19ec11bf309a5df0a38328f03947f024937f2b22d09bcff0bfe7512eded37b02";
constexpr std::uint64_t kSystemdRunSize = 103128;
constexpr std::string_view kSystemctlPath = "/usr/bin/systemctl";
constexpr std::string_view kSystemctlSha256 =
    "1829004af3ea13fff8146b8accef95156f9c81902b60c42a51f5a9c8d143a8b6";
constexpr std::uint64_t kSystemctlSize = 326512;
#endif
constexpr std::size_t kUserManagerDescriptorCount = 22U;
constexpr std::size_t kJoinedUserManagerDescriptorCount = 23U;

// F-284C private-input authority.  These are fixed source bindings, not
// caller-provided paths or identities.  The first eleven entries correspond
// exactly to manifest ``inputs``; the final artifact is the pinned
// GrassOracle build used by the dormant staging surface.  Gamescope is a
// root-owned host tool and is authenticated but intentionally never copied
// or executed by the staging proof.
struct FixedPrivateIdentity {
    std::string_view label;
    std::string_view source_relative;
    std::string_view sha256;
    std::uint64_t size;
    std::uint32_t mode;
    std::uint32_t uid_class;  // 0 = caller uid, 1 = root
};

constexpr std::array<FixedPrivateIdentity, 12> kFixedPrivateIdentities{{
    {"input-address-library", "", "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452", 795129ULL, 0644U, 0U},
    {"input-gamescope", "", "b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082", 3396272ULL, 0755U, 1U},
    {"input-ntdll-unix", "", "fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3", 725048ULL, 0555U, 0U},
    {"input-ntdll-windows", "", "99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f", 1121318ULL, 0555U, 0U},
    {"input-proton", "", "f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e", 88099ULL, 0755U, 0U},
    {"input-skse-loader", "Skyrim Special Edition/skse64_loader.exe", "730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc", 225792ULL, 0644U, 0U},
    {"input-skyrim-image", "Skyrim Special Edition/SkyrimSE.exe", "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9", 37157144ULL, 0755U, 0U},
    {"input-steamclient32", "", "79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b", 48880896ULL, 0755U, 0U},
    {"input-steamclient64", "", "abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7", 46520512ULL, 0755U, 0U},
    {"input-wine64", "", "0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35", 16904ULL, 0755U, 0U},
    {"input-wineserver", "", "e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149", 729712ULL, 0755U, 0U},
    {"input-grassoracle", "build/validation-win-f284/GrassOracle.dll", "3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b", 1527296ULL, 0755U, 0U},
}};
constexpr std::size_t kF284CStagingDescriptorCount =
    kJoinedUserManagerDescriptorCount + kFixedPrivateIdentities.size();

std::vector<std::string> UserManagerTransportNames()
{
    std::vector<std::string> names;
    names.reserve(kUserManagerDescriptorCount);
    names.emplace_back("manifest");
    for (const auto& identity : detail::kFixedSourceIdentities) {
        names.emplace_back(identity.label);
    }
    names.emplace_back("verifier");
    return names;
}

std::vector<std::string> JoinedUserManagerTransportNames()
{
    std::vector<std::string> names = UserManagerTransportNames();
    names.emplace_back("bwrap");
    return names;
}

std::vector<std::string> F284CStagingTransportNames()
{
    std::vector<std::string> names = JoinedUserManagerTransportNames();
    for (const auto& identity : kFixedPrivateIdentities) {
        names.emplace_back(identity.label);
    }
    return names;
}

struct F284CStagingSnapshots {
    SnapshotSet project;
    std::vector<SnapshotResult> private_inputs;
};

struct F284CPrivateParents {
    int runtime_fd{-1};
    int capture_fd{-1};
};

void CloseF284CPrivateParents(F284CPrivateParents& parents)
{
    if (parents.runtime_fd >= 0) {
        ::close(parents.runtime_fd);
        parents.runtime_fd = -1;
    }
    if (parents.capture_fd >= 0) {
        ::close(parents.capture_fd);
        parents.capture_fd = -1;
    }
}

bool OpenF284CPrivateParents(std::string_view project_root,
                             F284CPrivateParents& parents)
{
    const std::array<std::string, 2> paths = {
        std::string(project_root) + "/runtime/private",
        std::string(project_root) + "/captures/private",
    };
    int* output[] = {&parents.runtime_fd, &parents.capture_fd};
    for (std::size_t index = 0; index < paths.size(); ++index) {
        std::string canonical;
        if (!CanonicalRegularPath(paths[index], canonical)) {
            CloseF284CPrivateParents(parents);
            return false;
        }
        struct stat info{};
        if (::lstat(paths[index].c_str(), &info) != 0 || !S_ISDIR(info.st_mode) ||
            info.st_uid != ::getuid() || (info.st_mode & 07777U) != 0700) {
            CloseF284CPrivateParents(parents);
            return false;
        }
        const int fd = ::open(paths[index].c_str(), O_RDONLY | O_DIRECTORY |
                                                     O_NOFOLLOW | O_CLOEXEC);
        if (fd < 0 || ::fstat(fd, &info) != 0 || !S_ISDIR(info.st_mode) ||
            info.st_uid != ::getuid() || (info.st_mode & 07777U) != 0700) {
            if (fd >= 0) {
                ::close(fd);
            }
            CloseF284CPrivateParents(parents);
            return false;
        }
        *output[index] = fd;
    }
    return true;
}

// The source map is a local locator configuration, never an identity source.
// It is deliberately outside the tracked tree (runtime/private is ignored).
// Native code accepts only this versioned line format so a JSON parser or
// caller-controlled label/path pair cannot silently widen the authority:
//   ogc-f284c-source-map-v1
//   input-label<TAB>/absolute/canonical/locator
struct F284CSourceMap {
    std::array<std::string, kFixedPrivateIdentities.size()> paths{};
};

bool ReadF284CSourceMap(std::string_view project_root, F284CSourceMap& map)
{
    const std::string path = std::string(project_root) +
                             "/runtime/private/f284c-source-map.json";
    std::string canonical;
    if (!CanonicalRegularPath(path, canonical) || canonical != path) {
        return false;
    }
    struct stat info{};
    if (::lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) ||
        info.st_uid != ::getuid() || (info.st_mode & 07777U) != 0600 ||
        info.st_size <= 0 || info.st_size > 65536) {
        return false;
    }
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return false;
    }
    std::string line;
    if (!std::getline(input, line) || line != "ogc-f284c-source-map-v1") {
        return false;
    }
    std::array<bool, kFixedPrivateIdentities.size()> seen{};
    std::size_t rows = 0;
    while (std::getline(input, line)) {
        if (line.empty() || line.find('\0') != std::string::npos) {
            return false;
        }
        const std::size_t tab = line.find('\t');
        if (tab == std::string::npos || tab == 0 ||
            line.find('\t', tab + 1) != std::string::npos) {
            return false;
        }
        const std::string_view label(line.data(), tab);
        const std::string_view locator(line.data() + tab + 1,
                                       line.size() - tab - 1);
        std::size_t index = kFixedPrivateIdentities.size();
        for (std::size_t candidate = 0; candidate < kFixedPrivateIdentities.size();
             ++candidate) {
            if (label == kFixedPrivateIdentities[candidate].label) {
                index = candidate;
                break;
            }
        }
        if (index == kFixedPrivateIdentities.size() || seen[index] ||
            locator.empty() || locator.size() > PATH_MAX || locator.front() != '/') {
            return false;
        }
        std::string resolved;
        if (!CanonicalRegularPath(locator, resolved) || resolved != locator) {
            return false;
        }
        struct stat source_info{};
        if (::lstat(locator.data(), &source_info) != 0 ||
            !S_ISREG(source_info.st_mode) || (source_info.st_mode & S_IFMT) != S_IFREG) {
            return false;
        }
        map.paths[index] = std::string(locator);
        seen[index] = true;
        ++rows;
    }
    if (input.bad() || rows != kFixedPrivateIdentities.size()) {
        return false;
    }
    return std::all_of(seen.begin(), seen.end(), [](bool value) { return value; });
}

void CloseF284CStagingSnapshots(F284CStagingSnapshots& snapshots)
{
    CloseSnapshotSet(snapshots.project);
    for (auto& input : snapshots.private_inputs) {
        CloseSnapshot(input);
    }
}

bool SnapshotF284CPrivateInputs(std::string_view project_root,
                                F284CStagingSnapshots& snapshots)
{
    F284CSourceMap source_map;
    if (!ReadF284CSourceMap(project_root, source_map)) {
        return false;
    }
    snapshots.private_inputs.reserve(kFixedPrivateIdentities.size());
    const std::uint32_t caller_uid = static_cast<std::uint32_t>(::getuid());
    for (const auto& identity : kFixedPrivateIdentities) {
        const std::string& path = source_map.paths[&identity - kFixedPrivateIdentities.data()];
        const std::uint32_t expected_uid = identity.uid_class == 1U ? 0U : caller_uid;
        SnapshotResult snapshot = SnapshotAuthenticatedFile(
            path, identity.sha256, identity.size, identity.mode, expected_uid);
        if (snapshot.status != SnapshotStatus::kOk) {
            CloseF284CStagingSnapshots(snapshots);
            return false;
        }
        snapshots.private_inputs.push_back(std::move(snapshot));
    }
    return true;
}

bool UserManagerUnitNameMatches(std::string_view unit)
{
    constexpr std::string_view prefix = "ogc-f284b-transport-";
    constexpr std::size_t nonce_size = 32U;
    if (unit.size() <= prefix.size() + nonce_size + 2U ||
        unit.size() > 255U || unit.substr(0, prefix.size()) != prefix ||
        unit.substr(unit.size() - 8U) != ".service") {
        return false;
    }
    const std::string_view body = unit.substr(prefix.size(),
                                              unit.size() - prefix.size() - 8U);
    const std::size_t separator = body.find('-');
    if (separator == std::string_view::npos || separator == 0U ||
        body.size() - separator - 1U != nonce_size) {
        return false;
    }
    for (const char character : body.substr(0, separator)) {
        if (character < '0' || character > '9') {
            return false;
        }
    }
    for (const char character : body.substr(separator + 1U)) {
        const bool digit = character >= '0' && character <= '9';
        const bool lower = character >= 'a' && character <= 'f';
        if (!digit && !lower) {
            return false;
        }
    }
    return true;
}

std::string TrimAscii(std::string value)
{
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r' ||
                              value.back() == ' ' || value.back() == '\t')) {
        value.pop_back();
    }
    std::size_t begin = 0;
    while (begin < value.size() &&
           (value[begin] == '\n' || value[begin] == '\r' || value[begin] == ' ' ||
            value[begin] == '\t')) {
        ++begin;
    }
    return value.substr(begin);
}

bool ValidateUserManagerTransportMapInternal(
    int manifest_fd, const int* component_fds, std::size_t component_count,
    int verifier_fd, std::uint64_t verifier_size, std::string_view verifier_sha256,
    const std::vector<std::string>& names)
{
    const std::vector<std::string> expected_names = UserManagerTransportNames();
    if (component_fds == nullptr || component_count != detail::kFixedSourceIdentities.size() ||
        names != expected_names || !IsDescriptorNumber(manifest_fd) ||
        !IsDescriptorNumber(verifier_fd) || manifest_fd == verifier_fd ||
        !IsSealedSnapshotInternal(manifest_fd, detail::kFixedManifestSize,
                                  detail::kFixedManifestSha256) ||
        !IsSealedSnapshotInternal(verifier_fd, verifier_size, verifier_sha256)) {
        return false;
    }
    struct stat manifest_info{};
    struct stat verifier_info{};
    if (::fstat(manifest_fd, &manifest_info) != 0 ||
        manifest_info.st_uid != ::getuid() || (manifest_info.st_mode & 07777U) != 0644 ||
        ::fstat(verifier_fd, &verifier_info) != 0 || verifier_info.st_uid != ::getuid() ||
        (verifier_info.st_mode & 07777U) != 0644) {
        return false;
    }
    std::vector<int> seen{manifest_fd, verifier_fd};
    for (std::size_t index = 0; index < component_count; ++index) {
        const int fd = component_fds[index];
        const auto& identity = detail::kFixedSourceIdentities[index];
        if (!IsDescriptorNumber(fd) ||
            std::find(seen.begin(), seen.end(), fd) != seen.end() ||
            !IsSealedSnapshotInternal(fd, identity.size, identity.sha256)) {
            return false;
        }
        struct stat info{};
        if (::fstat(fd, &info) != 0 || info.st_uid != ::getuid() ||
            (info.st_mode & 07777U) != identity.mode) {
            return false;
        }
        seen.push_back(fd);
    }
    return seen.size() == kUserManagerDescriptorCount;
}

SnapshotResult SnapshotEmbeddedTransportVerifier(std::string_view source)
{
    SnapshotResult result = Refuse(SnapshotStatus::kMemfdFailure);
    const int fd = ::memfd_create("ogc-f284b-user-manager-verifier",
                                  MFD_ALLOW_SEALING | MFD_CLOEXEC);
    if (fd < 0 || ::fchmod(fd, 0644) != 0) {
        if (fd >= 0) {
            ::close(fd);
        }
        return result;
    }
    std::size_t written = 0;
    while (written < source.size()) {
        const ssize_t count = ::write(fd, source.data() + written,
                                      source.size() - written);
        if (count <= 0) {
            ::close(fd);
            return Refuse(SnapshotStatus::kReadFailure);
        }
        written += static_cast<std::size_t>(count);
    }
    std::string digest;
    if (::fsync(fd) != 0 || !HashFd(fd, source.size(), digest) ||
        ::fcntl(fd, F_ADD_SEALS, kRequiredSeals) != 0 ||
        !IsSealedSnapshotInternal(fd, source.size(), digest)) {
        ::close(fd);
        return Refuse(SnapshotStatus::kSealFailure);
    }
    struct stat info{};
    if (::fstat(fd, &info) != 0) {
        ::close(fd);
        return Refuse(SnapshotStatus::kReadFailure);
    }
    result.status = SnapshotStatus::kOk;
    result.fd = fd;
    result.size = source.size();
    result.sha256 = std::move(digest);
    result.source_device = static_cast<std::uint64_t>(info.st_dev);
    result.source_inode = static_cast<std::uint64_t>(info.st_ino);
    result.source_uid = static_cast<std::uint32_t>(info.st_uid);
    result.source_mode = static_cast<std::uint32_t>(info.st_mode & 07777U);
    return result;
}

int OpenAuthenticatedSystemdClient(std::string_view path, std::uint64_t expected_size,
                                   std::string_view expected_sha256)
{
    if (path != kSystemdRunPath && path != kSystemctlPath) {
        return -1;
    }
    const int fd = ::open(std::string(path).c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return -1;
    }
    struct stat held{};
    struct stat public_path{};
    if (::fstat(fd, &held) != 0 || ::lstat(std::string(path).c_str(), &public_path) != 0 ||
        !S_ISREG(held.st_mode) || !SameStat(held, public_path) || held.st_uid != 0 ||
        (held.st_mode & 07777U) != 0755 || static_cast<std::uint64_t>(held.st_size) != expected_size) {
        ::close(fd);
        return -1;
    }
    std::string digest;
    struct stat after{};
    struct stat public_after{};
    const bool authenticated =
        HashFd(fd, expected_size, digest) && digest == expected_sha256 &&
        ::fstat(fd, &after) == 0 && ::lstat(std::string(path).c_str(), &public_after) == 0 &&
        SameStat(held, after) && SameStat(held, public_after) && ::lseek(fd, 0, SEEK_SET) >= 0;
    if (!authenticated) {
        ::close(fd);
        return -1;
    }
    return fd;
}

int OpenAuthenticatedBwrapClient()
{
    const int fd = ::open(std::string(kBwrapPath).c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0 || !AuthenticateBwrapDescriptor(fd) || ::lseek(fd, 0, SEEK_SET) < 0) {
        if (fd >= 0) {
            ::close(fd);
        }
        return -1;
    }
    // The manager opens /proc/<caller>/fd/N while this process is alive.  It
    // does not require the descriptor to survive an exec in this process, but
    // retaining the descriptor as one held object avoids any public-path
    // lookup after this point.
    return fd;
}

bool UserManagerRuntimeReady()
{
    const std::uint32_t uid = static_cast<std::uint32_t>(::getuid());
    const std::string runtime = "/run/user/" + std::to_string(uid);
    const std::string bus = runtime + "/bus";
    struct stat runtime_info{};
    struct stat bus_info{};
    if (::lstat(runtime.c_str(), &runtime_info) != 0 ||
        ::lstat(bus.c_str(), &bus_info) != 0 || !S_ISDIR(runtime_info.st_mode) ||
        !S_ISSOCK(bus_info.st_mode) || runtime_info.st_uid != uid || bus_info.st_uid != uid ||
        (runtime_info.st_mode & 0777U) != 0700) {
        return false;
    }
    return true;
}

bool CloseUnlistedTransportDescriptors(const std::vector<int>& keep)
{
    DIR* directory = ::opendir("/proc/self/fd");
    if (directory == nullptr) {
        return false;
    }
    const int directory_fd = ::dirfd(directory);
    std::vector<int> close_list;
    errno = 0;
    while (const dirent* entry = ::readdir(directory)) {
        char* end = nullptr;
        errno = 0;
        const long value = std::strtol(entry->d_name, &end, 10);
        if (errno != 0 || end == entry->d_name || *end != '\0' || value < 3 ||
            value > 1048575 || value == directory_fd) {
            continue;
        }
        const int fd = static_cast<int>(value);
        if (std::find(keep.begin(), keep.end(), fd) == keep.end()) {
            close_list.push_back(fd);
        }
    }
    const int read_error = errno;
    ::closedir(directory);
    if (read_error != 0) {
        return false;
    }
    for (const int fd : close_list) {
        if (::close(fd) != 0 && errno != EBADF) {
            return false;
        }
    }
    return true;
}

struct TransportClientResult {
    int exit_code{-1};
    std::string output;
    bool reaped{false};
    bool output_closed{false};
    bool process_group_gone{false};
    bool timed_out{false};
};

TransportClientResult RunHeldTransportClient(int executable_fd,
                                              const std::vector<std::string>& arguments,
                                              const std::vector<std::string>& environment,
                                              const std::chrono::seconds timeout,
                                              const std::function<void()>& timeout_cleanup = {})
{
    TransportClientResult result;
    if (!IsDescriptorNumber(executable_fd) || arguments.empty() ||
        !MakeInheritable(executable_fd)) {
        return result;
    }
    int output_pipe[2]{};
    if (::pipe(output_pipe) != 0) {
        return result;
    }
    const int flags = ::fcntl(output_pipe[0], F_GETFL);
    if (flags < 0 || ::fcntl(output_pipe[0], F_SETFL, flags | O_NONBLOCK) != 0) {
        ::close(output_pipe[0]);
        ::close(output_pipe[1]);
        return result;
    }
    const pid_t child = ::fork();
    if (child < 0) {
        ::close(output_pipe[0]);
        ::close(output_pipe[1]);
        return result;
    }
    if (child == 0) {
        ::close(output_pipe[0]);
        if (::setpgid(0, 0) != 0 || ::dup2(output_pipe[1], STDOUT_FILENO) < 0 ||
            ::dup2(output_pipe[1], STDERR_FILENO) < 0) {
            ::_exit(125);
        }
        ::close(output_pipe[1]);
        const pid_t parent = ::getppid();
        if (::prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || ::getppid() != parent ||
            !CloseUnlistedTransportDescriptors({executable_fd})) {
            ::_exit(125);
        }
        std::vector<char*> argv;
        argv.reserve(arguments.size() + 1U);
        for (const std::string& argument : arguments) {
            argv.push_back(const_cast<char*>(argument.c_str()));
        }
        argv.push_back(nullptr);
        std::vector<char*> envp;
        envp.reserve(environment.size() + 1U);
        for (const std::string& variable : environment) {
            envp.push_back(const_cast<char*>(variable.c_str()));
        }
        envp.push_back(nullptr);
        ::fexecve(executable_fd, argv.data(), envp.data());
        ::_exit(126);
    }
    ::close(output_pipe[1]);
    int child_status = 0;
    bool output_error = false;
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (true) {
        if (!result.output_closed && !output_error) {
            const NamespaceOutputStatus drained = DrainNamespaceOutput(output_pipe[0], result.output);
            result.output_closed = drained == NamespaceOutputStatus::kClosed;
            output_error = drained == NamespaceOutputStatus::kError;
        }
        if (!result.reaped) {
            const pid_t waited = ::waitpid(child, &child_status, WNOHANG);
            if (waited == child) {
                result.reaped = true;
                result.exit_code = WIFEXITED(child_status) ? WEXITSTATUS(child_status) : -1;
            } else if (waited < 0 && errno != EINTR) {
                output_error = true;
            }
        }
        if (result.reaped) {
            result.process_group_gone = NamespaceProcessGroupGone(child);
        }
        if (result.reaped && result.output_closed && !output_error &&
            result.process_group_gone) {
            break;
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            result.timed_out = true;
            (void)::kill(-child, SIGKILL);
            if (!result.reaped) {
                pid_t waited = -1;
                do {
                    waited = ::waitpid(child, &child_status, 0);
                } while (waited < 0 && errno == EINTR);
                if (waited == child) {
                    result.reaped = true;
                    result.exit_code = WIFEXITED(child_status) ? WEXITSTATUS(child_status) : -1;
                }
            }
            if (timeout_cleanup) {
                timeout_cleanup();
            }
            const auto cleanup_deadline = std::chrono::steady_clock::now() +
                                          std::chrono::seconds(5);
            while (std::chrono::steady_clock::now() < cleanup_deadline) {
                if (!result.output_closed && !output_error) {
                    const NamespaceOutputStatus drained =
                        DrainNamespaceOutput(output_pipe[0], result.output);
                    result.output_closed = drained == NamespaceOutputStatus::kClosed;
                    output_error = drained == NamespaceOutputStatus::kError;
                }
                result.process_group_gone = NamespaceProcessGroupGone(child);
                if (result.output_closed && result.process_group_gone) {
                    break;
                }
                struct pollfd descriptor{output_pipe[0], POLLIN, 0};
                (void)::poll(&descriptor, 1, 10);
            }
            break;
        }
        struct pollfd descriptor{output_pipe[0], POLLIN, 0};
        (void)::poll(&descriptor, 1, 10);
    }
    if (!result.output_closed && !output_error) {
        result.output_closed = DrainNamespaceOutput(output_pipe[0], result.output) ==
                               NamespaceOutputStatus::kClosed;
    }
    ::close(output_pipe[0]);
    return result;
}

std::vector<std::string> UserManagerClientEnvironment()
{
    const std::string runtime = "/run/user/" + std::to_string(::getuid());
    return {"PATH=/usr/bin:/bin", "LC_ALL=C", "SYSTEMD_COLORS=0",
            "SYSTEMD_PAGER=cat", "XDG_RUNTIME_DIR=" + runtime,
            "DBUS_SESSION_BUS_ADDRESS=unix:path=" + runtime + "/bus"};
}

std::string UserManagerOpenFileProperty(int fd, std::string_view name)
{
    const std::string source = "/proc/" + std::to_string(::getpid()) + "/fd/" +
                               std::to_string(fd);
    if (!ValidateUserManagerOpenFileSourceForTesting(
            source, static_cast<std::uint64_t>(::getpid()), fd) || name.empty() ||
        name.find(':') != std::string_view::npos || name.find('/') != std::string_view::npos) {
        return {};
    }
    return "OpenFile=" + source + ":" + std::string(name) + ":read-only";
}

bool GenerateTransportUnit(std::string& unit)
{
    std::array<unsigned char, 16> random_bytes{};
    std::size_t offset = 0;
    while (offset < random_bytes.size()) {
        const ssize_t count = ::getrandom(random_bytes.data() + offset,
                                           random_bytes.size() - offset, 0);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return false;
        }
        offset += static_cast<std::size_t>(count);
    }
    std::ostringstream suffix;
    suffix << std::hex << std::setfill('0');
    for (const unsigned char byte : random_bytes) {
        suffix << std::setw(2) << static_cast<unsigned int>(byte);
    }
    unit = "ogc-f284b-transport-" + std::to_string(::getpid()) + "-" + suffix.str() +
           ".service";
    return ValidateUserManagerUnitNameForTesting(unit);
}

bool UserManagerUnitIsNotFound(int systemctl_fd, const std::string& unit,
                               const std::vector<std::string>& environment)
{
    const auto result = RunHeldTransportClient(
        systemctl_fd,
        {"systemctl", "--user", "--no-pager", "--plain", "--value", "--property=LoadState",
         "show", unit},
        environment, std::chrono::seconds(5));
    return result.reaped && !result.timed_out && result.exit_code == 0 &&
           TrimAscii(result.output) == "not-found";
}

void CleanupTransportUnit(int systemctl_fd, const std::string& unit,
                          const std::vector<std::string>& environment)
{
    (void)RunHeldTransportClient(systemctl_fd,
        {"systemctl", "--user", "--no-pager", "--quiet", "kill",
                                  "--kill-who=all", "--signal=SIGKILL", unit},
                                 environment, std::chrono::seconds(5));
    (void)RunHeldTransportClient(systemctl_fd,
                                 {"systemctl", "--user", "--no-pager", "--quiet", "stop", unit},
                                 environment, std::chrono::seconds(5));
}

std::vector<std::string> UserManagerVerifierArguments(
    const SnapshotResult& verifier, const std::vector<std::string>& names,
    std::string_view behavior)
{
    const auto mode_string = [](std::uint32_t mode) {
        std::ostringstream stream;
        stream << std::oct << mode;
        return stream.str();
    };
    std::vector<std::string> arguments{std::string(behavior)};
    arguments.reserve(1U + names.size() * 4U);
    arguments.insert(arguments.end(), {"manifest", std::to_string(detail::kFixedManifestSize),
                                       std::string(detail::kFixedManifestSha256), "644"});
    for (std::size_t index = 0; index < detail::kFixedSourceIdentities.size(); ++index) {
        const auto& identity = detail::kFixedSourceIdentities[index];
        arguments.emplace_back(names[index + 1U]);
        arguments.emplace_back(std::to_string(identity.size));
        arguments.emplace_back(std::string(identity.sha256));
        arguments.emplace_back(mode_string(identity.mode));
    }
    arguments.insert(arguments.end(), {"verifier", std::to_string(verifier.size), verifier.sha256,
                                       "644"});
    return arguments;
}

std::vector<std::string> JoinedUserManagerVerifierArguments(
    const SnapshotResult& verifier, const std::vector<std::string>& names,
    std::string_view behavior)
{
    const auto mode_string = [](std::uint32_t mode) {
        std::ostringstream stream;
        stream << std::oct << mode;
        return stream.str();
    };
    std::vector<std::string> arguments{"f284b-user-manager-sealed-lifecycle-v1",
                                       std::string(behavior)};
    arguments.reserve(2U + names.size() * 4U);
    arguments.insert(arguments.end(), {"manifest", std::to_string(detail::kFixedManifestSize),
                                       std::string(detail::kFixedManifestSha256), "644"});
    for (std::size_t index = 0; index < detail::kFixedSourceIdentities.size(); ++index) {
        const auto& identity = detail::kFixedSourceIdentities[index];
        arguments.emplace_back(names[index + 1U]);
        arguments.emplace_back(std::to_string(identity.size));
        arguments.emplace_back(std::string(identity.sha256));
        arguments.emplace_back(mode_string(identity.mode));
    }
    arguments.insert(arguments.end(), {"verifier", std::to_string(verifier.size), verifier.sha256,
                                       "644"});
    arguments.insert(arguments.end(), {"bwrap", std::to_string(kBwrapSize),
                                       std::string(kBwrapSha256), "755"});
    return arguments;
}

std::vector<std::string> F284CStagingVerifierArguments(
    const SnapshotResult& verifier, const std::vector<std::string>& names,
    F284CStagingMode mode = F284CStagingMode::kNormal)
{
    const auto mode_string = [](std::uint32_t mode) {
        std::ostringstream stream;
        stream << std::oct << mode;
        return stream.str();
    };
    const bool real_parent = mode == F284CStagingMode::kRealParent;
    std::vector<std::string> arguments{"f284c-staging-v1",
                                       real_parent ? "real-parent" : "normal"};
    arguments.reserve(2U + names.size() * 4U);
    arguments.insert(arguments.end(), {"manifest", std::to_string(detail::kFixedManifestSize),
                                       std::string(detail::kFixedManifestSha256), "644"});
    for (std::size_t index = 0; index < detail::kFixedSourceIdentities.size(); ++index) {
        const auto& identity = detail::kFixedSourceIdentities[index];
        arguments.emplace_back(names[index + 1U]);
        arguments.emplace_back(std::to_string(identity.size));
        arguments.emplace_back(std::string(identity.sha256));
        arguments.emplace_back(mode_string(identity.mode));
    }
    arguments.insert(arguments.end(), {"verifier", std::to_string(verifier.size), verifier.sha256,
                                       "644", "bwrap", std::to_string(kBwrapSize),
                                       std::string(kBwrapSha256), "755"});
    for (const auto& identity : kFixedPrivateIdentities) {
        arguments.emplace_back(identity.label);
        arguments.emplace_back(std::to_string(identity.size));
        arguments.emplace_back(std::string(identity.sha256));
        arguments.emplace_back(mode_string(identity.mode));
    }
    if (real_parent) {
        arguments.insert(arguments.end(), {"runtime-parent", "0", std::string(64, '0'), "700",
                                            "capture-parent", "0", std::string(64, '0'), "700"});
    }
    return arguments;
}

bool ValidateJoinedUserManagerTransportMapInternal(
    int manifest_fd, const int* component_fds, std::size_t component_count,
    int verifier_fd, const SnapshotResult& verifier, int bwrap_fd,
    const std::vector<std::string>& names)
{
    const std::vector<std::string> expected_names = JoinedUserManagerTransportNames();
    if (component_fds == nullptr || component_count != detail::kFixedSourceIdentities.size() ||
        names != expected_names || !IsDescriptorNumber(manifest_fd) ||
        !IsDescriptorNumber(verifier_fd) || !IsDescriptorNumber(bwrap_fd) ||
        manifest_fd == verifier_fd || manifest_fd == bwrap_fd || verifier_fd == bwrap_fd ||
        !IsSealedSnapshotInternal(manifest_fd, detail::kFixedManifestSize,
                                  detail::kFixedManifestSha256) ||
        !IsSealedSnapshotInternal(verifier_fd, verifier.size, verifier.sha256) ||
        !AuthenticateBwrapDescriptor(bwrap_fd)) {
        return false;
    }
    struct stat manifest_info{};
    struct stat verifier_info{};
    if (::fstat(manifest_fd, &manifest_info) != 0 ||
        manifest_info.st_uid != ::getuid() || (manifest_info.st_mode & 07777U) != 0644 ||
        ::fstat(verifier_fd, &verifier_info) != 0 || verifier_info.st_uid != ::getuid() ||
        (verifier_info.st_mode & 07777U) != 0644) {
        return false;
    }
    std::vector<int> seen{manifest_fd, verifier_fd, bwrap_fd};
    for (std::size_t index = 0; index < component_count; ++index) {
        const int fd = component_fds[index];
        const auto& identity = detail::kFixedSourceIdentities[index];
        if (!IsDescriptorNumber(fd) ||
            std::find(seen.begin(), seen.end(), fd) != seen.end() ||
            !IsSealedSnapshotInternal(fd, identity.size, identity.sha256)) {
            return false;
        }
        struct stat info{};
        if (::fstat(fd, &info) != 0 || info.st_uid != ::getuid() ||
            (info.st_mode & 07777U) != identity.mode) {
            return false;
        }
        seen.push_back(fd);
    }
    return seen.size() == kJoinedUserManagerDescriptorCount;
}

bool ValidateF284CStagingMapInternal(
    const F284CStagingSnapshots& snapshots, int verifier_fd,
    const SnapshotResult& verifier, int bwrap_fd,
    const std::vector<std::string>& names)
{
    const std::vector<std::string> expected_names = F284CStagingTransportNames();
    std::vector<int> component_fds;
    component_fds.reserve(snapshots.project.components.size());
    for (const auto& component : snapshots.project.components) {
        component_fds.push_back(component.fd);
    }
    if (names != expected_names || snapshots.private_inputs.size() != kFixedPrivateIdentities.size() ||
        !ValidateJoinedUserManagerTransportMapInternal(
            snapshots.project.manifest.fd, component_fds.data(), component_fds.size(),
            verifier_fd, verifier, bwrap_fd,
            std::vector<std::string>(expected_names.begin(), expected_names.begin() + 23))) {
        return false;
    }
    std::vector<int> seen;
    seen.reserve(kF284CStagingDescriptorCount);
    seen.push_back(snapshots.project.manifest.fd);
    seen.push_back(verifier_fd);
    seen.push_back(bwrap_fd);
    for (const int fd : component_fds) {
        seen.push_back(fd);
    }
    for (std::size_t index = 0; index < snapshots.private_inputs.size(); ++index) {
        const auto& snapshot = snapshots.private_inputs[index];
        const auto& identity = kFixedPrivateIdentities[index];
        if (!IsDescriptorNumber(snapshot.fd) ||
            std::find(seen.begin(), seen.end(), snapshot.fd) != seen.end() ||
            !IsSealedSnapshotInternal(snapshot.fd, identity.size, identity.sha256)) {
            return false;
        }
        struct stat info{};
        // memfd ownership is the caller's UID even when the authenticated
        // source was root-owned (Gamescope).  Source ownership was checked
        // before copying; transport ownership is intentionally caller-owned.
        const std::uint32_t expected_uid = static_cast<std::uint32_t>(::getuid());
        if (::fstat(snapshot.fd, &info) != 0 || info.st_uid != expected_uid ||
            (info.st_mode & 07777U) != identity.mode) {
            return false;
        }
        seen.push_back(snapshot.fd);
    }
    std::sort(seen.begin(), seen.end());
    const bool valid = seen.size() == kF284CStagingDescriptorCount &&
                       std::adjacent_find(seen.begin(), seen.end()) == seen.end();
    return valid;
}

bool ValidateF284CRealParentMapInternal(
    const F284CStagingSnapshots& snapshots, int verifier_fd,
    const SnapshotResult& verifier, int bwrap_fd,
    const std::vector<std::string>& names, const F284CPrivateParents& parents)
{
    const std::vector<std::string> expected = F284CStagingTransportNames();
    const std::vector<std::string> base(expected.begin(), expected.end());
    if (names.size() != kF284CStagingDescriptorCount + 2U ||
        std::vector<std::string>(names.begin(), names.begin() + kF284CStagingDescriptorCount) != base ||
        names[kF284CStagingDescriptorCount] != "runtime-parent" ||
        names[kF284CStagingDescriptorCount + 1U] != "capture-parent" ||
        !ValidateF284CStagingMapInternal(snapshots, verifier_fd, verifier, bwrap_fd, base)) {
        return false;
    }
    if (!IsDescriptorNumber(parents.runtime_fd) ||
        !IsDescriptorNumber(parents.capture_fd) || parents.runtime_fd == parents.capture_fd) {
        return false;
    }
    struct stat runtime{}, capture{};
    return ::fstat(parents.runtime_fd, &runtime) == 0 &&
           ::fstat(parents.capture_fd, &capture) == 0 &&
           S_ISDIR(runtime.st_mode) && S_ISDIR(capture.st_mode) &&
           runtime.st_uid == ::getuid() && capture.st_uid == ::getuid() &&
           (runtime.st_mode & 07777U) == 0700 && (capture.st_mode & 07777U) == 0700;
}

bool ValidateAuthenticatedUserManagerTransportMapForTesting(
    int bwrap_fd, int manifest_fd, const int* component_fds, std::size_t component_count,
    int verifier_fd, std::uint64_t verifier_size, std::string_view verifier_sha256,
    const std::vector<std::string>& names)
{
    return AuthenticateBwrapFd(bwrap_fd) && ValidateUserManagerTransportMapInternal(
        manifest_fd, component_fds, component_count, verifier_fd, verifier_size,
        verifier_sha256, names);
}

bool ValidateAuthenticatedJoinedTransportMapForTesting(
    int bwrap_fd, int manifest_fd, const int* component_fds, std::size_t component_count,
    int verifier_fd, std::uint64_t verifier_size, std::string_view verifier_sha256,
    const std::vector<std::string>& names)
{
    SnapshotResult verifier;
    verifier.status = SnapshotStatus::kOk;
    verifier.size = verifier_size;
    verifier.sha256 = std::string(verifier_sha256);
    return ValidateJoinedUserManagerTransportMapInternal(
        manifest_fd, component_fds, component_count, verifier_fd, verifier, bwrap_fd, names);
}

std::vector<SnapshotResult> SnapshotAuthenticatedF284CPrivateInputsForTesting(
    std::string_view project_root)
{
    F284CStagingSnapshots snapshots;
    if (!SnapshotF284CPrivateInputs(project_root, snapshots)) {
        return {};
    }
    CloseSnapshotSet(snapshots.project);
    return std::move(snapshots.private_inputs);
}

bool ValidateAuthenticatedF284CStagingMapForTesting(
    int bwrap_fd, int manifest_fd, const int* component_fds,
    std::size_t component_count, int verifier_fd, std::uint64_t verifier_size,
    std::string_view verifier_sha256, const int* private_fds,
    std::size_t private_count, const std::vector<std::string>& names)
{
    if (component_fds == nullptr || private_fds == nullptr ||
        component_count != detail::kFixedSourceIdentities.size() ||
        private_count != kFixedPrivateIdentities.size()) {
        return false;
    }
    F284CStagingSnapshots snapshots;
    snapshots.project.manifest.status = SnapshotStatus::kOk;
    snapshots.project.manifest.fd = manifest_fd;
    snapshots.project.components.reserve(component_count);
    for (std::size_t index = 0; index < component_count; ++index) {
        SnapshotResult component;
        component.status = SnapshotStatus::kOk;
        component.fd = component_fds[index];
        snapshots.project.components.push_back(std::move(component));
    }
    snapshots.private_inputs.reserve(private_count);
    for (std::size_t index = 0; index < private_count; ++index) {
        SnapshotResult input;
        input.status = SnapshotStatus::kOk;
        input.fd = private_fds[index];
        snapshots.private_inputs.push_back(std::move(input));
    }
    SnapshotResult verifier;
    verifier.status = SnapshotStatus::kOk;
    verifier.fd = verifier_fd;
    verifier.size = verifier_size;
    verifier.sha256 = std::string(verifier_sha256);
    return ValidateF284CStagingMapInternal(
        snapshots, verifier_fd, verifier, bwrap_fd, names);
}

bool ValidateUserManagerOpenFileSourceForTesting(std::string_view source,
                                                 std::uint64_t caller_pid,
                                                 int caller_fd)
{
    if (caller_pid == 0U || caller_pid > 4194304U || caller_fd < 3 || caller_fd > 1048575) {
        return false;
    }
    return source == "/proc/" + std::to_string(caller_pid) + "/fd/" +
                       std::to_string(caller_fd);
}

bool ValidateUserManagerUnitNameForTesting(std::string_view unit)
{
    return UserManagerUnitNameMatches(unit);
}

UserManagerTransportResult ExecuteAuthenticatedUserManagerTransportProofInternal(
    std::string_view project_root, SnapshotBarrierCallback callback,
    std::string_view behavior, std::chrono::seconds client_timeout)
{
    UserManagerTransportResult result;
    result.descriptor_count = kUserManagerDescriptorCount;
    if (!UserManagerRuntimeReady()) {
        result.status = UserManagerTransportStatus::kUnavailable;
        result.output = "f284b-user-manager-transport-unavailable\n";
        return result;
    }
    SnapshotSet snapshots;
    if (!SnapshotProjectSources(project_root, snapshots)) {
        result.output = "f284b-user-manager-transport-snapshot-refused\n";
        return result;
    }
    std::vector<int> component_fds;
    component_fds.reserve(snapshots.components.size());
    for (const SnapshotResult& snapshot : snapshots.components) {
        component_fds.push_back(snapshot.fd);
    }
    const std::string callback_root(project_root);
    if (callback != nullptr) {
        callback(callback_root.c_str(), snapshots.manifest.fd, component_fds.data(),
                 component_fds.size());
    }
    if (!CloseUnlistedDescriptors(snapshots)) {
        CloseSnapshotSet(snapshots);
        result.output = "f284b-user-manager-transport-descriptor-refused\n";
        return result;
    }
    SnapshotResult verifier = SnapshotEmbeddedTransportVerifier(kUserManagerVerifierSource);
    if (verifier.status != SnapshotStatus::kOk) {
        CloseSnapshotSet(snapshots);
        result.output = "f284b-user-manager-transport-verifier-refused\n";
        return result;
    }
    const std::vector<std::string> names = UserManagerTransportNames();
    if (!ValidateUserManagerTransportMapInternal(
            snapshots.manifest.fd, component_fds.data(), component_fds.size(), verifier.fd,
            verifier.size, verifier.sha256, names)) {
        CloseSnapshot(verifier);
        CloseSnapshotSet(snapshots);
        result.output = "f284b-user-manager-transport-map-refused\n";
        return result;
    }
    const int systemd_run_fd = OpenAuthenticatedSystemdClient(
        kSystemdRunPath, kSystemdRunSize, kSystemdRunSha256);
    const int systemctl_fd = OpenAuthenticatedSystemdClient(
        kSystemctlPath, kSystemctlSize, kSystemctlSha256);
    if (systemd_run_fd < 0 || systemctl_fd < 0 || !GenerateTransportUnit(result.unit)) {
        if (systemd_run_fd >= 0) {
            ::close(systemd_run_fd);
        }
        if (systemctl_fd >= 0) {
            ::close(systemctl_fd);
        }
        CloseSnapshot(verifier);
        CloseSnapshotSet(snapshots);
        result.output = "f284b-user-manager-transport-client-refused\n";
        return result;
    }
    const std::vector<std::string> environment = UserManagerClientEnvironment();
    const auto before = RunHeldTransportClient(
        systemctl_fd,
        {"systemctl", "--user", "--no-pager", "--plain", "--value", "--property=LoadState",
         "show", result.unit},
        environment, std::chrono::seconds(5));
    if (!before.reaped || before.timed_out || before.exit_code != 0 ||
        TrimAscii(before.output) != "not-found") {
        ::close(systemd_run_fd);
        ::close(systemctl_fd);
        CloseSnapshot(verifier);
        CloseSnapshotSet(snapshots);
        result.output = "f284b-user-manager-transport-collision-refused\n";
        return result;
    }
    std::vector<std::string> arguments{
        "systemd-run", "--user", "--no-ask-password", "--no-pager",
        "--unit=" + result.unit, "--service-type=exec", "--collect", "--wait", "--pipe",
        "--quiet", "--working-directory=/", "--property=KillMode=control-group",
        "--property=TimeoutStartSec=15s", "--property=TimeoutStopSec=15s",
        "--property=RuntimeMaxSec=15s", "--property=PrivateTmp=yes",
        "--property=ProtectHome=yes", "--property=ProtectSystem=strict",
        "--property=NoNewPrivileges=yes", "--property=PrivateNetwork=yes",
        "--property=UMask=0077"};
    arguments.reserve(arguments.size() + kUserManagerDescriptorCount + 18U);
    const auto add_property = [&](int fd, std::string_view name) {
        const std::string property = UserManagerOpenFileProperty(fd, name);
        if (!property.empty()) {
            arguments.emplace_back("--property=" + property);
        }
    };
    add_property(snapshots.manifest.fd, names[0]);
    for (std::size_t index = 0; index < component_fds.size(); ++index) {
        add_property(component_fds[index], names[index + 1U]);
    }
    add_property(verifier.fd, names.back());
    const std::size_t expected_argument_count =
        21U + kUserManagerDescriptorCount;
    if (arguments.size() != expected_argument_count) {
        CleanupTransportUnit(systemctl_fd, result.unit, environment);
        ::close(systemd_run_fd);
        ::close(systemctl_fd);
        CloseSnapshot(verifier);
        CloseSnapshotSet(snapshots);
        result.output = "f284b-user-manager-transport-command-refused\n";
        result.unit.clear();
        return result;
    }
    arguments.emplace_back("--");
    arguments.emplace_back("/usr/bin/python3");
    arguments.emplace_back("-I");
    arguments.emplace_back("-c");
    arguments.emplace_back(kUserManagerVerifierLauncher);
    arguments.emplace_back("/proc/self/fd/" +
                           std::to_string(3U + names.size() - 1U));
    const std::vector<std::string> verifier_arguments =
        UserManagerVerifierArguments(verifier, names, behavior);
    arguments.insert(arguments.end(), verifier_arguments.begin(), verifier_arguments.end());
    const TransportClientResult run = RunHeldTransportClient(
        systemd_run_fd, arguments, environment, client_timeout,
        [&]() { CleanupTransportUnit(systemctl_fd, result.unit, environment); });
    result.output = run.output;
    result.client_reaped = run.reaped;
    result.output_closed = run.output_closed;
    result.manager_admitted =
        run.output.find("f284b-user-manager-transport-v1") != std::string::npos;
    if (run.timed_out || !run.reaped) {
        CleanupTransportUnit(systemctl_fd, result.unit, environment);
    }
    auto collected = UserManagerUnitIsNotFound(systemctl_fd, result.unit, environment);
    if (!collected) {
        CleanupTransportUnit(systemctl_fd, result.unit, environment);
        collected = UserManagerUnitIsNotFound(systemctl_fd, result.unit, environment);
    }
    result.unit_collected = collected;
    if (!result.unit_collected) {
        result.status = UserManagerTransportStatus::kCleanupFailure;
        result.output.append("f284b-user-manager-transport-cleanup-refused\n");
    } else if (run.timed_out) {
        result.status = UserManagerTransportStatus::kTimeout;
        result.output.append("f284b-user-manager-transport-timeout\n");
    } else if (!run.reaped || !run.output_closed || run.exit_code != 0 ||
               result.output.find("f284b-user-manager-transport-v1") == std::string::npos) {
        result.status = UserManagerTransportStatus::kServiceFailure;
        result.output.append("f284b-user-manager-transport-service-refused\n");
    } else {
        result.status = UserManagerTransportStatus::kOk;
    }
    ::close(systemd_run_fd);
    ::close(systemctl_fd);
    CloseSnapshot(verifier);
    CloseSnapshotSet(snapshots);
    return result;
}

UserManagerTransportResult ExecuteAuthenticatedUserManagerTransportProof(
    std::string_view project_root, SnapshotBarrierCallback callback)
{
    return ExecuteAuthenticatedUserManagerTransportProofInternal(
        project_root, callback, "f284b-user-manager-transport-v1", std::chrono::seconds(25));
}

UserManagerTransportResult ExecuteAuthenticatedUserManagerTransportDescendantProofForTesting(
    std::string_view project_root, UserManagerTransportVerifierMode mode,
    SnapshotBarrierCallback callback)
{
    switch (mode) {
    case UserManagerTransportVerifierMode::kForkCompletion:
        return ExecuteAuthenticatedUserManagerTransportProofInternal(
            project_root, callback, "f284b-user-manager-transport-fork-complete-v1",
            std::chrono::seconds(25));
    case UserManagerTransportVerifierMode::kForkTimeout:
        return ExecuteAuthenticatedUserManagerTransportProofInternal(
            project_root, callback, "f284b-user-manager-transport-fork-timeout-v1",
            std::chrono::seconds(3));
    case UserManagerTransportVerifierMode::kNormal:
        return ExecuteAuthenticatedUserManagerTransportProofInternal(
            project_root, callback, "f284b-user-manager-transport-v1", std::chrono::seconds(25));
    }
    UserManagerTransportResult result;
    result.output = "f284b-user-manager-transport-mode-refused\n";
    return result;
}

std::string_view JoinedLifecycleVerifierBehavior(
    JoinedSealedLifecycleVerifierMode mode)
{
    switch (mode) {
    case JoinedSealedLifecycleVerifierMode::kNormal:
        return "normal";
    case JoinedSealedLifecycleVerifierMode::kForkCompletion:
        return "completion";
    case JoinedSealedLifecycleVerifierMode::kForkTimeout:
        return "timeout";
    case JoinedSealedLifecycleVerifierMode::kChildBeforeReady:
        return "child-before-ready";
    case JoinedSealedLifecycleVerifierMode::kStallBeforeRelease:
        return "stall-before-release";
    case JoinedSealedLifecycleVerifierMode::kNoDone:
        return "no-done";
    case JoinedSealedLifecycleVerifierMode::kScannerFailure:
        return "scanner-failure";
    }
    return {};
}

UserManagerTransportResult ExecuteAuthenticatedJoinedSealedLifecycleProofInternal(
    std::string_view project_root, SnapshotBarrierCallback callback,
    JoinedSealedLifecycleVerifierMode mode)
{
    UserManagerTransportResult result;
    result.descriptor_count = kJoinedUserManagerDescriptorCount;
    const std::string_view behavior = JoinedLifecycleVerifierBehavior(mode);
    if (behavior.empty()) {
        result.output = "f284b-joined-mode-refused\n";
        return result;
    }
    if (!UserManagerRuntimeReady()) {
        result.status = UserManagerTransportStatus::kUnavailable;
        result.output = "f284b-joined-user-manager-unavailable\n";
        return result;
    }

    SnapshotSet snapshots;
    if (!SnapshotProjectSources(project_root, snapshots)) {
        result.output = "f284b-joined-snapshot-refused\n";
        return result;
    }
    std::vector<int> component_fds;
    component_fds.reserve(snapshots.components.size());
    for (const SnapshotResult& snapshot : snapshots.components) {
        component_fds.push_back(snapshot.fd);
    }
    const std::string callback_root(project_root);
    if (callback != nullptr) {
        callback(callback_root.c_str(), snapshots.manifest.fd, component_fds.data(),
                 component_fds.size());
    }
    if (!CloseUnlistedDescriptors(snapshots)) {
        CloseSnapshotSet(snapshots);
        result.output = "f284b-joined-descriptor-refused\n";
        return result;
    }

    SnapshotResult verifier = SnapshotEmbeddedTransportVerifier(
        kJoinedUserManagerVerifierSource);
    if (verifier.status != SnapshotStatus::kOk) {
        CloseSnapshotSet(snapshots);
        result.output = "f284b-joined-verifier-refused\n";
        return result;
    }
    const int bwrap_fd = OpenAuthenticatedBwrapClient();
    const std::vector<std::string> names = JoinedUserManagerTransportNames();
    if (bwrap_fd < 0 || !ValidateJoinedUserManagerTransportMapInternal(
                           snapshots.manifest.fd, component_fds.data(), component_fds.size(),
                           verifier.fd, verifier, bwrap_fd, names)) {
        if (bwrap_fd >= 0) {
            ::close(bwrap_fd);
        }
        CloseSnapshot(verifier);
        CloseSnapshotSet(snapshots);
        result.output = "f284b-joined-map-refused\n";
        return result;
    }
    const int systemd_run_fd = OpenAuthenticatedSystemdClient(
        kSystemdRunPath, kSystemdRunSize, kSystemdRunSha256);
    const int systemctl_fd = OpenAuthenticatedSystemdClient(
        kSystemctlPath, kSystemctlSize, kSystemctlSha256);
    if (systemd_run_fd < 0 || systemctl_fd < 0 || !GenerateTransportUnit(result.unit)) {
        if (systemd_run_fd >= 0) {
            ::close(systemd_run_fd);
        }
        if (systemctl_fd >= 0) {
            ::close(systemctl_fd);
        }
        ::close(bwrap_fd);
        CloseSnapshot(verifier);
        CloseSnapshotSet(snapshots);
        result.output = "f284b-joined-client-refused\n";
        return result;
    }

    const std::vector<std::string> environment = UserManagerClientEnvironment();
    const auto before = RunHeldTransportClient(
        systemctl_fd,
        {"systemctl", "--user", "--no-pager", "--plain", "--value", "--property=LoadState",
         "show", result.unit},
        environment, std::chrono::seconds(5));
    if (!before.reaped || before.timed_out || before.exit_code != 0 ||
        TrimAscii(before.output) != "not-found") {
        ::close(systemd_run_fd);
        ::close(systemctl_fd);
        ::close(bwrap_fd);
        CloseSnapshot(verifier);
        CloseSnapshotSet(snapshots);
        result.output = "f284b-joined-collision-refused\n";
        return result;
    }

    std::vector<std::string> arguments{
        "systemd-run", "--user", "--no-ask-password", "--no-pager",
        "--unit=" + result.unit, "--service-type=exec", "--collect", "--wait", "--pipe",
        "--quiet", "--setenv=PATH=/usr/bin:/bin",
        "--setenv=LC_ALL=C", "--setenv=F284B_USER_MANAGER_JOINED=1",
        "--property=WorkingDirectory=/", "--property=KillMode=control-group",
        "--property=TimeoutStartSec=15s",
        "--property=TimeoutStopSec=15s", "--property=RuntimeMaxSec=15s",
        "--property=PrivateTmp=no", "--property=ProtectHome=no",
        "--property=ProtectSystem=full", "--property=NoNewPrivileges=yes",
        "--property=PrivateNetwork=yes",
        "--property=UMask=0077"};
    arguments.reserve(arguments.size() + kJoinedUserManagerDescriptorCount + 18U);
    const auto add_property = [&](int fd, std::string_view name) {
        const std::string property = UserManagerOpenFileProperty(fd, name);
        if (!property.empty()) {
            arguments.emplace_back("--property=" + property);
        }
    };
    add_property(snapshots.manifest.fd, names[0]);
    for (std::size_t index = 0; index < component_fds.size(); ++index) {
        add_property(component_fds[index], names[index + 1U]);
    }
    add_property(verifier.fd, names[21]);
    add_property(bwrap_fd, names[22]);
    const std::size_t expected_argument_count =
        24U + kJoinedUserManagerDescriptorCount;
    if (arguments.size() != expected_argument_count) {
        CleanupTransportUnit(systemctl_fd, result.unit, environment);
        ::close(systemd_run_fd);
        ::close(systemctl_fd);
        ::close(bwrap_fd);
        CloseSnapshot(verifier);
        CloseSnapshotSet(snapshots);
        result.output = "f284b-joined-command-refused\n";
        result.unit.clear();
        return result;
    }
    arguments.emplace_back("--");
    arguments.emplace_back("/usr/bin/python3");
    arguments.emplace_back("-I");
    arguments.emplace_back("-c");
    arguments.emplace_back(kJoinedUserManagerVerifierLauncher);
    // Descriptor 21 is the verifier after systemd's LISTEN_FDS remapping;
    // the held bwrap descriptor is descriptor 22.
    arguments.emplace_back("/proc/self/fd/24");
    const std::vector<std::string> verifier_arguments =
        JoinedUserManagerVerifierArguments(verifier, names, behavior);
    arguments.insert(arguments.end(), verifier_arguments.begin(), verifier_arguments.end());

    const TransportClientResult run = RunHeldTransportClient(
        systemd_run_fd, arguments, environment,
        mode == JoinedSealedLifecycleVerifierMode::kForkTimeout ?
            std::chrono::seconds(4) : std::chrono::seconds(25),
        [&]() { CleanupTransportUnit(systemctl_fd, result.unit, environment); });
    result.output = run.output;
    result.client_reaped = run.reaped;
    result.output_closed = run.output_closed;
    const bool has_prefix_proof =
        run.output.find("f284b-joined-prefix-observed") != std::string::npos &&
        run.output.find("f284b-joined-prefix-zero-survivors") != std::string::npos;
    const bool has_descendant_proof =
        mode == JoinedSealedLifecycleVerifierMode::kNormal ||
        (mode == JoinedSealedLifecycleVerifierMode::kForkCompletion &&
         run.output.find("f284b-joined-descendant=completed") != std::string::npos) ||
        (mode == JoinedSealedLifecycleVerifierMode::kForkTimeout &&
         run.output.find("f284b-joined-descendant=holds-output") != std::string::npos);
    result.manager_admitted =
        run.output.find("f284b-joined-sealed-lifecycle-started") != std::string::npos &&
        has_prefix_proof && has_descendant_proof &&
        (mode == JoinedSealedLifecycleVerifierMode::kForkTimeout ||
         (run.output.find("f284b-sealed-lifecycle-v1") != std::string::npos &&
          run.output.find("\"runtime_launched\":false") != std::string::npos));
    if (run.timed_out || !run.reaped) {
        CleanupTransportUnit(systemctl_fd, result.unit, environment);
    }
    auto collected = UserManagerUnitIsNotFound(systemctl_fd, result.unit, environment);
    if (!collected) {
        CleanupTransportUnit(systemctl_fd, result.unit, environment);
        collected = UserManagerUnitIsNotFound(systemctl_fd, result.unit, environment);
    }
    result.unit_collected = collected;
    if (!result.unit_collected) {
        result.status = UserManagerTransportStatus::kCleanupFailure;
        result.output.append("f284b-joined-cleanup-refused\n");
    } else if (run.timed_out) {
        result.status = UserManagerTransportStatus::kTimeout;
        result.output.append("f284b-joined-timeout\n");
    } else if (!run.reaped || !run.output_closed || run.exit_code != 0 ||
               !result.manager_admitted) {
        result.status = UserManagerTransportStatus::kServiceFailure;
        result.output.append("f284b-joined-service-refused\n");
    } else {
        result.status = UserManagerTransportStatus::kOk;
    }
    ::close(systemd_run_fd);
    ::close(systemctl_fd);
    ::close(bwrap_fd);
    CloseSnapshot(verifier);
    CloseSnapshotSet(snapshots);
    return result;
}

F284CStagingResult ExecuteAuthenticatedF284CStagingProofInternal(
    std::string_view project_root, SnapshotBarrierCallback callback,
    F284CStagingMode mode)
{
    F284CStagingResult staging;
    const bool real_parent = mode == F284CStagingMode::kRealParent;
    staging.descriptor_count = kF284CStagingDescriptorCount + (real_parent ? 2U : 0U);
    if (!UserManagerRuntimeReady()) {
        staging.status = UserManagerTransportStatus::kUnavailable;
        staging.output = "f284c-staging-user-manager-unavailable\n";
        return staging;
    }
    F284CStagingSnapshots snapshots;
    F284CPrivateParents parents;
    if (!SnapshotProjectSources(project_root, snapshots.project)) {
        CloseF284CStagingSnapshots(snapshots);
        staging.output = "f284c-staging-project-snapshot-refused\n";
        return staging;
    }
    if (!SnapshotF284CPrivateInputs(project_root, snapshots)) {
        CloseF284CStagingSnapshots(snapshots);
        staging.output = "f284c-staging-input-snapshot-refused\n";
        return staging;
    }
    if (real_parent && !OpenF284CPrivateParents(project_root, parents)) {
        CloseF284CStagingSnapshots(snapshots);
        staging.output = "f284c-staging-private-parent-refused\n";
        return staging;
    }
    std::vector<int> component_fds;
    component_fds.reserve(snapshots.project.components.size());
    for (const auto& snapshot : snapshots.project.components) {
        component_fds.push_back(snapshot.fd);
    }
    if (callback != nullptr) {
        const std::string callback_root(project_root);
        callback(callback_root.c_str(), snapshots.project.manifest.fd,
                 component_fds.data(), component_fds.size());
    }
    // Preserve every fixed descriptor through the census.  The barrier is
    // the last point at which the mutable project/private source paths are
    // relevant; all following operations consume only these snapshots.
    std::vector<int> keep{snapshots.project.manifest.fd};
    keep.insert(keep.end(), component_fds.begin(), component_fds.end());
    for (const auto& input : snapshots.private_inputs) {
        keep.push_back(input.fd);
    }
    if (real_parent) {
        keep.push_back(parents.runtime_fd);
        keep.push_back(parents.capture_fd);
    }
    if (!CloseUnlistedTransportDescriptors(keep)) {
        CloseF284CPrivateParents(parents);
        CloseF284CStagingSnapshots(snapshots);
        staging.output = "f284c-staging-descriptor-refused\n";
        return staging;
    }
    SnapshotResult verifier = SnapshotEmbeddedTransportVerifier(kF284CStagingVerifierSource);
    const int bwrap_fd = OpenAuthenticatedBwrapClient();
    std::vector<std::string> names = F284CStagingTransportNames();
    if (real_parent) {
        names.emplace_back("runtime-parent");
        names.emplace_back("capture-parent");
    }
    if (verifier.status != SnapshotStatus::kOk || bwrap_fd < 0 ||
        (real_parent ? !ValidateF284CRealParentMapInternal(
                           snapshots, verifier.fd, verifier, bwrap_fd, names, parents)
                     : !ValidateF284CStagingMapInternal(
                           snapshots, verifier.fd, verifier, bwrap_fd, names))) {
        if (bwrap_fd >= 0) {
            ::close(bwrap_fd);
        }
        CloseF284CPrivateParents(parents);
        CloseSnapshot(verifier);
        CloseF284CStagingSnapshots(snapshots);
        staging.output = "f284c-staging-map-refused\n";
        return staging;
    }
    const int systemd_run_fd = OpenAuthenticatedSystemdClient(
        kSystemdRunPath, kSystemdRunSize, kSystemdRunSha256);
    const int systemctl_fd = OpenAuthenticatedSystemdClient(
        kSystemctlPath, kSystemctlSize, kSystemctlSha256);
    if (systemd_run_fd < 0 || systemctl_fd < 0 || !GenerateTransportUnit(staging.unit)) {
        if (systemd_run_fd >= 0) {
            ::close(systemd_run_fd);
        }
        if (systemctl_fd >= 0) {
            ::close(systemctl_fd);
        }
        ::close(bwrap_fd);
        CloseF284CPrivateParents(parents);
        CloseSnapshot(verifier);
        CloseF284CStagingSnapshots(snapshots);
        staging.output = "f284c-staging-client-refused\n";
        staging.unit.clear();
        return staging;
    }
    const std::vector<std::string> environment = UserManagerClientEnvironment();
    const auto before = RunHeldTransportClient(
        systemctl_fd,
        {"systemctl", "--user", "--no-pager", "--plain", "--value",
         "--property=LoadState", "show", staging.unit},
        environment, std::chrono::seconds(5));
    if (!before.reaped || before.timed_out || before.exit_code != 0 ||
        TrimAscii(before.output) != "not-found") {
        ::close(systemd_run_fd);
        ::close(systemctl_fd);
        ::close(bwrap_fd);
        CloseF284CPrivateParents(parents);
        CloseSnapshot(verifier);
        CloseF284CStagingSnapshots(snapshots);
        staging.output = "f284c-staging-collision-refused\n";
        return staging;
    }
    std::vector<std::string> arguments{
        "systemd-run", "--user", "--no-ask-password", "--no-pager",
        "--unit=" + staging.unit, "--service-type=exec", "--collect", "--wait", "--pipe",
        "--quiet", "--setenv=PATH=/usr/bin:/bin", "--setenv=LC_ALL=C",
        "--setenv=F284B_USER_MANAGER_STAGING=1", "--property=WorkingDirectory=/",
        "--property=KillMode=control-group", "--property=TimeoutStartSec=90s",
        "--property=TimeoutStopSec=15s", "--property=RuntimeMaxSec=90s",
        "--property=PrivateTmp=yes", "--property=ProtectHome=yes",
        "--property=ProtectSystem=strict", "--property=NoNewPrivileges=yes",
        "--property=PrivateNetwork=yes", "--property=UMask=0077"};
    if (real_parent) {
        // bwrap consumes the already-authenticated directory descriptors for
        // the private-parent mounts. No mutable project path is passed to the
        // service or reopened after the snapshot barrier.
        arguments.emplace_back("--setenv=F284B_F284C_REAL_PARENT=1");
        // This test-linked boundary allows bwrap to establish the explicit
        // descriptor-backed mounts while retaining the established namespace
        // hardening and no runtime admission.
        arguments.emplace_back("--property=PrivateTmp=no");
        arguments.emplace_back("--property=ProtectHome=no");
        arguments.emplace_back("--property=ProtectSystem=full");
    }
    arguments.reserve(arguments.size() + names.size() + 24U);
    const auto add_property = [&](int fd, std::string_view name) {
        const std::string property = UserManagerOpenFileProperty(fd, name);
        if (!property.empty()) {
            arguments.emplace_back("--property=" + property);
        }
    };
    add_property(snapshots.project.manifest.fd, names[0]);
    for (std::size_t index = 0; index < component_fds.size(); ++index) {
        add_property(component_fds[index], names[index + 1U]);
    }
    add_property(verifier.fd, names[21]);
    add_property(bwrap_fd, names[22]);
    for (std::size_t index = 0; index < snapshots.private_inputs.size(); ++index) {
        add_property(snapshots.private_inputs[index].fd, names[23U + index]);
    }
    if (real_parent) {
        // Directory OpenFile entries are intentionally read-only at manager
        // admission. The verifier compares their identity to the private
        // locator before bwrap binds that exact private parent writable;
        // project and private input descriptors remain read-only.
        add_property(parents.runtime_fd, names[35]);
        add_property(parents.capture_fd, names[36]);
    }
    if (arguments.size() != 24U + staging.descriptor_count + (real_parent ? 4U : 0U)) {
        CleanupTransportUnit(systemctl_fd, staging.unit, environment);
        ::close(systemd_run_fd);
        ::close(systemctl_fd);
        ::close(bwrap_fd);
        CloseF284CPrivateParents(parents);
        CloseSnapshot(verifier);
        CloseF284CStagingSnapshots(snapshots);
        staging.output = "f284c-staging-command-refused\n";
        staging.unit.clear();
        return staging;
    }
    arguments.emplace_back("--");
    arguments.emplace_back("/usr/bin/python3");
    arguments.emplace_back("-I");
    arguments.emplace_back("-c");
    arguments.emplace_back(kF284CStagingVerifierLauncher);
    // The verifier remains the first descriptor after the 21 project slots.
    arguments.emplace_back("/proc/self/fd/24");
    const std::vector<std::string> verifier_arguments =
        F284CStagingVerifierArguments(verifier, names, mode);
    arguments.insert(arguments.end(), verifier_arguments.begin(), verifier_arguments.end());
    const TransportClientResult run = RunHeldTransportClient(
        systemd_run_fd, arguments, environment, std::chrono::seconds(105),
        [&]() { CleanupTransportUnit(systemctl_fd, staging.unit, environment); });
    staging.output = run.output;
    staging.client_reaped = run.reaped;
    staging.output_closed = run.output_closed;
    if (real_parent) {
        staging.manager_admitted =
            run.output.find("f284c-real-parent-cgroup=observed") != std::string::npos &&
            run.output.find("f284c-real-parent-surface-reverified") != std::string::npos &&
            run.output.find("f284c-real-parent-prefix-zero-survivors") != std::string::npos &&
            run.output.find("\"runtime_launched\":false") != std::string::npos &&
            run.output.find("\"staging_integration\":true") != std::string::npos;
    } else {
        staging.manager_admitted =
            run.output.find("f284c-staging-started") != std::string::npos &&
            run.output.find("f284c-staging-surface-verified") != std::string::npos &&
            run.output.find("\"runtime_launched\":false") != std::string::npos &&
            run.output.find("\"staging_layout\":true") != std::string::npos &&
            run.output.find("f284b-joined-prefix-zero-survivors") != std::string::npos;
    }
    if (run.timed_out || !run.reaped) {
        CleanupTransportUnit(systemctl_fd, staging.unit, environment);
    }
    staging.unit_collected = UserManagerUnitIsNotFound(
        systemctl_fd, staging.unit, environment);
    if (!staging.unit_collected) {
        CleanupTransportUnit(systemctl_fd, staging.unit, environment);
        staging.unit_collected = UserManagerUnitIsNotFound(
            systemctl_fd, staging.unit, environment);
    }
    if (!staging.unit_collected) {
        staging.status = UserManagerTransportStatus::kCleanupFailure;
        staging.output.append("f284c-staging-cleanup-refused\n");
    } else if (run.timed_out) {
        staging.status = UserManagerTransportStatus::kTimeout;
        staging.output.append("f284c-staging-timeout\n");
    } else if (!run.reaped || !run.output_closed || run.exit_code != 0 ||
               !staging.manager_admitted) {
        staging.status = UserManagerTransportStatus::kServiceFailure;
        staging.output.append("f284c-staging-service-refused\n");
    } else {
        staging.status = UserManagerTransportStatus::kOk;
    }
    ::close(systemd_run_fd);
    ::close(systemctl_fd);
    ::close(bwrap_fd);
    CloseF284CPrivateParents(parents);
    CloseSnapshot(verifier);
    CloseF284CStagingSnapshots(snapshots);
    return staging;
}

F284CStagingResult ExecuteAuthenticatedF284CStagingProofForTesting(
    std::string_view project_root, SnapshotBarrierCallback callback, F284CStagingMode mode)
{
    if (mode != F284CStagingMode::kNormal && mode != F284CStagingMode::kRealParent) {
        F284CStagingResult result;
        result.output = "f284c-staging-mode-refused\n";
        return result;
    }
    return ExecuteAuthenticatedF284CStagingProofInternal(project_root, callback, mode);
}

UserManagerTransportResult ExecuteAuthenticatedJoinedSealedLifecycleProofForTesting(
    std::string_view project_root, SnapshotBarrierCallback callback)
{
    return ExecuteAuthenticatedJoinedSealedLifecycleProofInternal(
        project_root, callback, JoinedSealedLifecycleVerifierMode::kNormal);
}

UserManagerTransportResult ExecuteAuthenticatedJoinedSealedLifecycleProofForTesting(
    std::string_view project_root, JoinedSealedLifecycleVerifierMode mode,
    SnapshotBarrierCallback callback)
{
    return ExecuteAuthenticatedJoinedSealedLifecycleProofInternal(project_root, callback, mode);
}

#endif

bool AuthenticateBwrap()
{
    const int fd = ::open(std::string(kBwrapPath).c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    const bool valid = AuthenticateBwrapDescriptor(fd);
    ::close(fd);
    return valid;
}

int BootstrapMain(int argc, char** argv)
{
    // This is the clean boundary.  No caller-provided environment survives
    // into packet validation or any later interpreted helper.
    if (::clearenv() != 0 || ::setenv("PATH", "/usr/bin:/bin", 1) != 0 ||
        ::setenv("LC_ALL", "C", 1) != 0) {
        return 2;
    }
    BootstrapInvocation invocation;
    if (!ParseInvocation(argc, argv, invocation)) {
        return 2;
    }

    if (invocation.has_project_root) {
        if (!AuthenticateBwrap()) {
            std::cerr << "f284b-native-namespace-helper-refused\n";
            return 1;
        }
        SnapshotSet snapshots;
        if (!SnapshotProjectSources(invocation.project_root, snapshots)) {
            CloseSnapshotSet(snapshots);
            std::cerr << "f284b-native-snapshot-refused\n";
            return 1;
        }
        if (invocation.action == "--launch") {
            // Gate 0 is literal.  Snapshots are still authenticated before
            // refusal, so a changed helper cannot be blessed by this path.
            CloseSnapshotSet(snapshots);
            std::cerr << "f284b-native-launch-closed\n";
            return 3;
        }
        const int result = ExecutePacket(invocation, snapshots);
        CloseSnapshotSet(snapshots);
        return result;
    }

    if (invocation.action == "--preflight") {
        if (!AuthenticateBwrap()) {
            return 1;
        }
        std::cout << "{\"mode\":\"loaded-code-attestation-f284b\","
                     "\"launch\":\"closed\",\"real_launch_enabled\":false,"
                     "\"roots_created\":false,\"production_integration\":false,"
                     "\"namespace_helper_authenticated\":true}\n";
        return 0;
    }
    if (invocation.action == "--print-command") {
        if (!AuthenticateBwrap()) {
            return 1;
        }
        std::cout << "{\"mode\":\"loaded-code-attestation-f284b\","
                     "\"command\":\"admission-only\",\"launch\":\"closed\"}\n";
        return 0;
    }
    if (invocation.action == "--launch") {
        std::cerr << "f284b-native-launch-closed\n";
        return 3;
    }
    return 2;
}

#if defined(OGC_F284B_BOOTSTRAP_TESTING)

int BootstrapMainForTesting(int argc, char** argv,
                            SnapshotBarrierCallback callback,
                            SnapshotBarrierCallback after_close_callback)
{
    if (::clearenv() != 0 || ::setenv("PATH", "/usr/bin:/bin", 1) != 0 ||
        ::setenv("LC_ALL", "C", 1) != 0) {
        return 2;
    }
    BootstrapInvocation invocation;
    if (!ParseInvocation(argc, argv, invocation) || !invocation.has_project_root) {
        return 2;
    }
    if (!AuthenticateBwrap()) {
        return 1;
    }
    SnapshotSet snapshots;
    if (!SnapshotProjectSources(invocation.project_root, snapshots)) {
        CloseSnapshotSet(snapshots);
        return 1;
    }
    std::vector<int> component_fds;
    component_fds.reserve(snapshots.components.size());
    for (const SnapshotResult& snapshot : snapshots.components) {
        component_fds.push_back(snapshot.fd);
    }
    if (callback != nullptr) {
        callback(invocation.project_root.c_str(), snapshots.manifest.fd,
                 component_fds.data(), component_fds.size());
    }
    if (!CloseUnlistedDescriptors(snapshots)) {
        CloseSnapshotSet(snapshots);
        return 2;
    }
    if (after_close_callback != nullptr) {
        after_close_callback(invocation.project_root.c_str(), snapshots.manifest.fd,
                             component_fds.data(), component_fds.size());
    }
    if (invocation.action == "--launch") {
        CloseSnapshotSet(snapshots);
        return 3;
    }
    const int result = ExecutePacket(invocation, snapshots);
    CloseSnapshotSet(snapshots);
    return result;
}

#endif

}  // namespace ogc::f284b

#else

namespace ogc::f284b {
SnapshotResult SnapshotAuthenticatedFile(std::string_view, std::string_view,
                                         std::uint64_t, std::uint32_t,
                                         std::uint32_t)
{
    return {};
}
bool IsSealedSnapshot(int, std::uint64_t, std::string_view) { return false; }
void CloseSnapshot(SnapshotResult&) {}
std::vector<std::string> BuildPrivateNamespaceCommand(
    int, const std::vector<NamespaceMount>&)
{
    return {};
}
bool AuthenticateBwrap() { return false; }
int BootstrapMain(int, char**) { return 2; }
}  // namespace ogc::f284b

#endif
