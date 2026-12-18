#include "ogc/F284bBootstrap.h"
#include "ogc/F284bBootstrapIdentities.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    int failures = 0;

    void Check(const bool condition, const char* expression, const int line)
    {
        if (!condition) {
            std::cerr << "FAIL line " << line << ": " << expression << '\n';
            ++failures;
        }
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    std::filesystem::path TemporaryDirectory()
    {
        char name[] = "/tmp/ogc-f284b-bootstrap-XXXXXX";
        const int fd = ::mkstemp(name);
        CHECK(fd >= 0);
        if (fd >= 0) {
            ::close(fd);
            CHECK(::unlink(name) == 0);
            CHECK(::mkdir(name, 0700) == 0);
        }
        return name;
    }

    void WriteFile(const std::filesystem::path& path, std::string_view bytes,
                   const mode_t mode = 0644)
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        output.close();
        CHECK(::chmod(path.c_str(), mode) == 0);
    }

    std::filesystem::path SourceProjectRoot()
    {
        std::filesystem::path root;
        if (const char* environment_root = ::getenv("OGC_F284B_PROJECT_ROOT");
            environment_root != nullptr && *environment_root != '\0') {
            root = environment_root;
        } else {
#ifdef OGC_F284B_SOURCE_ROOT
            root = OGC_F284B_SOURCE_ROOT;
#else
            root = std::filesystem::current_path();
#endif
        }
        return std::filesystem::weakly_canonical(root);
    }

    bool CopySyntheticProjectTree(const std::filesystem::path& source_root,
                                  const std::filesystem::path& destination)
    {
        std::error_code error;
        std::filesystem::create_directories(destination / "tools", error);
        if (error) {
            return false;
        }
        for (const auto& identity : ogc::f284b::detail::kFixedSourceIdentities) {
            const auto source = source_root / std::string(identity.relative_path);
            const auto target = destination / std::string(identity.relative_path);
            std::filesystem::create_directories(target.parent_path(), error);
            if (error || !std::filesystem::copy_file(
                              source, target, std::filesystem::copy_options::overwrite_existing,
                              error) || error ||
                ::chmod(target.c_str(), static_cast<mode_t>(identity.mode)) != 0) {
                return false;
            }
        }
        const auto source_manifest =
            source_root / "tools/loaded_code_attestation_launch_manifest_f284b.json";
        const auto target_manifest =
            destination / "tools/loaded_code_attestation_launch_manifest_f284b.json";
        return std::filesystem::copy_file(
                   source_manifest, target_manifest,
                   std::filesystem::copy_options::overwrite_existing, error) &&
               !error && ::chmod(target_manifest.c_str(), 0644) == 0;
    }

    struct ChildResult {
        int status{0};
        std::string output;
    };

    ChildResult RunTestingBootstrap(const std::filesystem::path& project_root,
                                   std::string_view action,
                                   ogc::f284b::SnapshotBarrierCallback callback,
                                   ogc::f284b::SnapshotBarrierCallback after_close_callback)
    {
        int output_pipe[2]{};
        CHECK(::pipe(output_pipe) == 0);
        if (output_pipe[0] < 0 || output_pipe[1] < 0) {
            return {};
        }
        const pid_t child = ::fork();
        CHECK(child >= 0);
        if (child == 0) {
            ::close(output_pipe[0]);
            ::dup2(output_pipe[1], STDOUT_FILENO);
            ::dup2(output_pipe[1], STDERR_FILENO);
            ::close(output_pipe[1]);
            std::string root = project_root.string();
            std::string action_text(action);
            char program[] = "ogc_f284b_bootstrap";
            char project_option[] = "--project-root";
            char* arguments[] = {
                program, const_cast<char*>(action_text.c_str()), project_option,
                const_cast<char*>(root.c_str()), nullptr};
            const int result = ogc::f284b::BootstrapMainForTesting(
                4, arguments, callback, after_close_callback);
            ::_exit(result);
        }
        ::close(output_pipe[1]);
        std::string output;
        char buffer[4096]{};
        ssize_t count = 0;
        while ((count = ::read(output_pipe[0], buffer, sizeof(buffer))) > 0) {
            output.append(buffer, static_cast<std::size_t>(count));
        }
        ::close(output_pipe[0]);
        int status = 0;
        CHECK(::waitpid(child, &status, 0) == child);
        ChildResult result;
        result.status = status;
        result.output = std::move(output);
        return result;
    }

    bool HasRequiredSeals(const int fd)
    {
        constexpr int required = F_SEAL_WRITE | F_SEAL_GROW |
                                 F_SEAL_SHRINK | F_SEAL_SEAL;
        const int seals = ::fcntl(fd, F_GET_SEALS);
        return seals >= 0 && (seals & required) == required;
    }

    std::size_t CountSourcePathDescriptors(const std::filesystem::path& root)
    {
        std::vector<std::string> source_paths;
        source_paths.reserve(ogc::f284b::detail::kFixedSourceIdentities.size() + 1U);
        for (const auto& identity : ogc::f284b::detail::kFixedSourceIdentities) {
            source_paths.push_back(
                (root / std::string(identity.relative_path)).string());
        }
        source_paths.push_back(
            (root / "tools/loaded_code_attestation_launch_manifest_f284b.json").string());

        DIR* directory = ::opendir("/proc/self/fd");
        if (directory == nullptr) {
            return source_paths.size() + 1U;
        }
        const int directory_fd = ::dirfd(directory);
        std::size_t count = 0;
        while (const dirent* entry = ::readdir(directory)) {
            char* end = nullptr;
            errno = 0;
            const long value = std::strtol(entry->d_name, &end, 10);
            if (errno != 0 || end == entry->d_name || *end != '\0' ||
                value < 3 || value > 1048575 || value == directory_fd) {
                continue;
            }
            char target[4096]{};
            const std::string descriptor =
                "/proc/self/fd/" + std::string(entry->d_name);
            const ssize_t length = ::readlink(
                descriptor.c_str(), target, sizeof(target) - 1U);
            if (length < 0) {
                continue;
            }
            target[length] = '\0';
            for (const std::string& source_path : source_paths) {
                if (source_path == target) {
                    ++count;
                    break;
                }
            }
        }
        ::closedir(directory);
        return count;
    }

    std::size_t CountUnlistedDescriptors(const int manifest_fd,
                                         const int* component_fds,
                                         const std::size_t component_count)
    {
        std::vector<int> keep{manifest_fd};
        keep.reserve(component_count + 1U);
        for (std::size_t index = 0; index < component_count; ++index) {
            keep.push_back(component_fds[index]);
        }
        DIR* directory = ::opendir("/proc/self/fd");
        if (directory == nullptr) {
            return keep.size() + 1U;
        }
        const int directory_fd = ::dirfd(directory);
        std::size_t count = 0;
        while (const dirent* entry = ::readdir(directory)) {
            char* end = nullptr;
            errno = 0;
            const long value = std::strtol(entry->d_name, &end, 10);
            if (errno != 0 || end == entry->d_name || *end != '\0' ||
                value < 3 || value > 1048575 || value == directory_fd) {
                continue;
            }
            if (std::find(keep.begin(), keep.end(), static_cast<int>(value)) == keep.end()) {
                ++count;
            }
        }
        ::closedir(directory);
        return count;
    }

    void MutateSyntheticProjectAfterSnapshot(
        const char* project_root, const int manifest_fd, const int* component_fds,
        const std::size_t component_count)
    {
        const std::filesystem::path root(project_root);
        const auto packet = root / "tools/loaded_code_attestation_launch_packet_f284b.py";
        const auto manifest = root / "tools/loaded_code_attestation_launch_manifest_f284b.json";
        const auto manifest_original = root / "tools/manifest.original";
        const std::string malicious = "raise SystemExit('malicious-public-packet')\n";
        const int packet_fd = ::open(packet.c_str(), O_WRONLY | O_CLOEXEC);
        const bool packet_opened = packet_fd >= 0;
        bool packet_mutated = false;
        if (packet_opened) {
            packet_mutated = ::ftruncate(packet_fd, 0) == 0 &&
                             ::write(packet_fd, malicious.data(), malicious.size()) ==
                                 static_cast<ssize_t>(malicious.size());
            ::close(packet_fd);
        }
        const bool manifest_renamed = ::rename(manifest.c_str(), manifest_original.c_str()) == 0;
        const bool manifest_replaced = manifest_renamed &&
                                       ::symlink("manifest.original", manifest.c_str()) == 0;

        std::size_t component_mutated_count = 0;
        std::size_t component_replaced_count = 0;
        bool lifecycle_replaced = false;
        for (const auto& identity : ogc::f284b::detail::kFixedSourceIdentities) {
            const auto path = root / std::string(identity.relative_path);
            const int fd = ::open(path.c_str(), O_WRONLY | O_CLOEXEC);
            if (fd >= 0) {
                const std::string marker = "MALICIOUS_PUBLIC_HELPER_MARKER\n";
                if (::ftruncate(fd, 0) == 0 &&
                    ::write(fd, marker.data(), marker.size()) ==
                        static_cast<ssize_t>(marker.size())) {
                    ++component_mutated_count;
                }
                ::close(fd);
            }
            const auto original = std::filesystem::path(path.string() + ".original");
            if (::rename(path.c_str(), original.c_str()) == 0) {
                const auto malicious_path =
                    std::filesystem::path(path.string() + ".replacement");
                WriteFile(malicious_path, "echo MALICIOUS_REPLACED_HELPER_MARKER\n",
                          static_cast<mode_t>(identity.mode));
                if (identity.label == "project-lifecycle") {
                    lifecycle_replaced =
                        ::symlink(malicious_path.filename().c_str(), path.c_str()) == 0;
                } else {
                    CHECK(::rename(malicious_path.c_str(), path.c_str()) == 0);
                }
                ++component_replaced_count;
            }
        }

        std::size_t sealed_count = HasRequiredSeals(manifest_fd) ? 1U : 0U;
        int maximum_fd = manifest_fd;
        bool components_sealed = true;
        for (std::size_t index = 0; index < component_count; ++index) {
            components_sealed = components_sealed && HasRequiredSeals(component_fds[index]);
            sealed_count += HasRequiredSeals(component_fds[index]) ? 1U : 0U;
            maximum_fd = std::max(maximum_fd, component_fds[index]);
        }
        const auto census = root / ".f284b-fd-census";
        std::ofstream output(census, std::ios::trunc);
        output << "component_count=" << component_count << '\n'
               << "sealed_count=" << sealed_count << '\n'
               << "components_sealed=" << (components_sealed ? 1 : 0) << '\n'
               << "max_snapshot_fd=" << maximum_fd << '\n'
               << "mutable_source_fds=" << CountSourcePathDescriptors(root) << '\n'
               << "packet_mutated=" << (packet_mutated ? 1 : 0) << '\n'
               << "manifest_replaced=" << (manifest_replaced ? 1 : 0) << '\n'
               << "component_mutated_count=" << component_mutated_count << '\n'
               << "component_replaced_count=" << component_replaced_count << '\n'
               << "lifecycle_replaced=" << (lifecycle_replaced ? 1 : 0) << '\n';
    }

    void CensusAfterSnapshotClosure(
        const char* project_root, const int manifest_fd, const int* component_fds,
        const std::size_t component_count)
    {
        std::size_t open_count = HasRequiredSeals(manifest_fd) ? 1U : 0U;
        for (std::size_t index = 0; index < component_count; ++index) {
            open_count += HasRequiredSeals(component_fds[index]) ? 1U : 0U;
        }
        const std::size_t unlisted_count =
            CountUnlistedDescriptors(manifest_fd, component_fds, component_count);
        std::ofstream output(
            std::filesystem::path(project_root) / ".f284b-fd-census", std::ios::app);
        output << "after_close_sealed_open=" << open_count << '\n'
               << "after_close_unlisted=" << unlisted_count << '\n';
    }

    constexpr std::string_view kNamespaceVerifier = R"PY(import hashlib
import os
import sys


def refuse(reason):
    print("f284b-phase2-namespace-refused:" + reason)
    raise SystemExit(41)


if sys.flags.isolated != 1:
    refuse("interpreter-not-isolated")
if dict(os.environ) != {"OGC_PHASE2_NAMESPACE_PROOF": "1", "LC_ALL": "C",
                       "PWD": "/"}:
    refuse("environment-not-cleared")
if os.getcwd() != "/":
    refuse("unexpected-cwd")
for name in ("BASH_ENV", "ENV", "CDPATH", "SHELLOPTS", "BASHOPTS",
             "PYTHONPATH", "PYTHONHOME", "F284B_HOSTILE_MARKER"):
    if name in os.environ:
        refuse("startup-hook")
if any(name.startswith("BASH_FUNC_") for name in os.environ):
    refuse("exported-function")
if os.path.exists("/host-project") or os.path.exists("/project-root"):
    refuse("project-path-exposed")
if os.path.exists("/tmp/ogc-f284b-hostile-marker"):
    refuse("hostile-marker")

args = sys.argv[1:]
if len(args) < 4 or args[0] != "--manifest":
    refuse("bad-contract")
manifest_path = args[1]
manifest_size = int(args[2])
manifest_sha = args[3]
components = []
cursor = 4
while cursor < len(args):
    if cursor + 4 >= len(args) or args[cursor] != "--component":
        refuse("bad-component-contract")
    components.append((args[cursor + 1], args[cursor + 2],
                       int(args[cursor + 3]), args[cursor + 4]))
    cursor += 5
if len(components) != 20 or len({label for label, _, _, _ in components}) != 20:
    refuse("component-count")


def verify(path, expected_size, expected_sha):
    if not path.startswith("/sealed/") or "/../" in path or path.endswith("/"):
        refuse("unsafe-destination")
    with open(path, "rb") as stream:
        data = stream.read(expected_size + 1)
    if len(data) != expected_size or hashlib.sha256(data).hexdigest() != expected_sha:
        refuse("sealed-identity")
    try:
        with open(path, "ab"):
            refuse("mount-write-open")
    except (OSError, IOError):
        pass


verify(manifest_path, manifest_size, manifest_sha)
for _, path, size, sha in components:
    verify(path, size, sha)

for root in ("/home", "/prefix", "/runtime"):
    if os.stat(root).st_dev == os.stat("/").st_dev:
        refuse("root-not-private")
    marker = root + "/f284b-proof"
    with open(marker, "xb") as stream:
        stream.write(b"private")
    if open(marker, "rb").read() != b"private":
        refuse("root-not-writable")

for entry in os.listdir("/proc/self/fd"):
    try:
        fd = int(entry)
    except ValueError:
        continue
    if fd <= 2:
        continue
    try:
        target = os.readlink("/proc/self/fd/" + entry)
    except FileNotFoundError:
        continue
    if (target != "/proc/%d/fd" % os.getpid() and
            target != "/usr/bin/bwrap" and
            not target.startswith("/memfd:ogc-f284b-snapshot")):
        refuse("inherited-fd:" + target)

print("f284b-phase2-namespace-ok components=20 manifest=sealed roots=private")
)PY";

    void RunNamespaceProofAfterMutation(
        const char* project_root, const int manifest_fd, const int* component_fds,
        const std::size_t component_count)
    {
        MutateSyntheticProjectAfterSnapshot(project_root, manifest_fd, component_fds,
                                            component_count);
        const auto root = std::filesystem::path(project_root);
        const auto verifier_path = root / ".f284b-namespace-verifier.py";
        WriteFile(verifier_path, kNamespaceVerifier, 0644);
        constexpr std::string_view verifier_digest =
            "e1273b055f8fd8bab6b9969b4845d0382d93f3a946c105b099b3e12d533ef767";
        auto verifier = ogc::f284b::SnapshotAuthenticatedFile(
            verifier_path.string(), verifier_digest, kNamespaceVerifier.size(), 0644,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(verifier.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(::unlink(verifier_path.c_str()) == 0);
        if (verifier.status != ogc::f284b::SnapshotStatus::kOk) {
            return;
        }
        // Keep real hostile startup/import fixtures on the host throughout
        // the namespace execution.  If a shell or non-isolated Python were
        // accidentally activated with the inherited environment, these
        // files would leave observable host markers.  The verifier receives
        // neither the paths nor the environment, and cleanup is exact below.
        const auto hostile_directory = root / ".f284b-hostile-startup";
        std::filesystem::create_directories(hostile_directory);
        const auto bash_env = hostile_directory / "bash-env.sh";
        const auto env_file = hostile_directory / "env.sh";
        const auto sitecustomize = hostile_directory / "sitecustomize.py";
        constexpr std::string_view bash_marker =
            "/tmp/ogc-f284b-hostile-bash-startup-marker";
        constexpr std::string_view python_marker =
            "/tmp/ogc-f284b-hostile-python-sitecustomize-marker";
        ::unlink(bash_marker.data());
        ::unlink(python_marker.data());
        WriteFile(bash_env,
                  "#!/usr/bin/bash\n/usr/bin/touch " + std::string(bash_marker) +
                      "\n",
                  0700);
        WriteFile(env_file,
                  "#!/usr/bin/bash\n/usr/bin/touch " + std::string(bash_marker) +
                      "\n",
                  0700);
        WriteFile(sitecustomize,
                  "open('" + std::string(python_marker) +
                      "', 'w', encoding='ascii').write('activated')\n",
                  0644);
        const bool hostile_fixtures_present_before =
            std::filesystem::exists(bash_env) && std::filesystem::exists(env_file) &&
            std::filesystem::exists(sitecustomize);
        // Reintroduce hostile startup state after the native clean boundary;
        // the proof executor must pass an empty environment to bwrap and the
        // verifier must observe only its fixed contract variables.
        ::setenv("PATH", "/tmp/ogc-f284b-hostile-path", 1);
        ::setenv("BASH_ENV", bash_env.c_str(), 1);
        ::setenv("ENV", env_file.c_str(), 1);
        ::setenv("CDPATH", "/tmp/ogc-f284b-hostile-cdpath", 1);
        ::setenv("SHELLOPTS", "xtrace", 1);
        ::setenv("BASHOPTS", "checkwinsize", 1);
        ::setenv("PYTHONPATH", hostile_directory.c_str(), 1);
        ::setenv("BASH_FUNC_ogc_phase2%%", "() { touch /tmp/ogc-f284b-hostile-marker; }", 1);
        ::setenv("F284B_HOSTILE_MARKER", "/tmp/ogc-f284b-hostile-marker", 1);
        std::vector<ogc::f284b::NamespaceMount> mounts;
        mounts.reserve(component_count + 1U);
        mounts.emplace_back(manifest_fd, "/sealed/manifest",
                            ogc::f284b::detail::kFixedManifestSize,
                            std::string(ogc::f284b::detail::kFixedManifestSha256));
        std::vector<std::string> arguments{
            "--manifest", "/sealed/manifest",
            std::to_string(ogc::f284b::detail::kFixedManifestSize),
            std::string(ogc::f284b::detail::kFixedManifestSha256)};
        for (std::size_t index = 0; index < component_count; ++index) {
            const auto& identity = ogc::f284b::detail::kFixedSourceIdentities[index];
            const std::string destination = "/sealed/component-" + std::to_string(index);
            mounts.emplace_back(component_fds[index], destination, identity.size,
                                std::string(identity.sha256));
            arguments.emplace_back("--component");
            arguments.emplace_back(std::string(identity.label));
            arguments.emplace_back(destination);
            arguments.emplace_back(std::to_string(identity.size));
            arguments.emplace_back(std::string(identity.sha256));
        }
        const int bwrap_fd = ::open("/usr/bin/bwrap", O_RDONLY | O_CLOEXEC);
        CHECK(bwrap_fd >= 0);
        if (bwrap_fd >= 0) {
            const auto result = ogc::f284b::ExecuteAuthenticatedPrivateNamespaceProof(
                bwrap_fd, mounts, verifier.fd, verifier.size, verifier.sha256, arguments);
            std::ofstream output(root / ".f284b-namespace-proof", std::ios::trunc);
            output << "status=" << static_cast<int>(result.status) << '\n'
                   << "child_reaped=" << (result.child_reaped ? 1 : 0) << '\n'
                   << "output_closed=" << (result.output_closed ? 1 : 0) << '\n'
                   << "descendants_gone=" << (result.descendants_gone ? 1 : 0) << '\n'
                   << result.output;
            CHECK(result.status == ogc::f284b::NamespaceProofStatus::kOk);
            CHECK(result.child_reaped);
            CHECK(result.output.find("f284b-phase2-namespace-ok components=20") !=
                  std::string::npos);
            ::close(bwrap_fd);
        }
        const int sealed_bwrap_fd = ::open("/usr/bin/bwrap", O_RDONLY | O_CLOEXEC);
        CHECK(sealed_bwrap_fd >= 0);
        if (sealed_bwrap_fd >= 0) {
            const auto lifecycle =
                ogc::f284b::ExecuteAuthenticatedSealedLifecycleProof(
                    sealed_bwrap_fd, manifest_fd, component_fds, component_count);
            std::ofstream lifecycle_output(root / ".f284b-sealed-lifecycle-proof",
                                           std::ios::trunc);
            lifecycle_output << "status=" << static_cast<int>(lifecycle.status) << '\n'
                             << "child_reaped=" << (lifecycle.child_reaped ? 1 : 0) << '\n'
                             << "output_closed=" << (lifecycle.output_closed ? 1 : 0) << '\n'
                             << "descendants_gone=" << (lifecycle.descendants_gone ? 1 : 0)
                             << '\n' << lifecycle.output;
            CHECK(lifecycle.status == ogc::f284b::SealedLifecycleStatus::kOk);
            CHECK(lifecycle.child_reaped);
            CHECK(lifecycle.output_closed);
            CHECK(lifecycle.descendants_gone);
            CHECK(lifecycle.output.find("\"mode\":\"sealed-lifecycle\"") !=
                  std::string::npos);
            CHECK(lifecycle.output.find("packet-executed") != std::string::npos);
            CHECK(lifecycle.output.find("scanner-capture-executed") != std::string::npos);
            CHECK(lifecycle.output.find("MALICIOUS") == std::string::npos);
            ::close(sealed_bwrap_fd);
        }
        // A valid authenticated bwrap descriptor is deliberately shared by
        // every malformed-map case.  Otherwise an invalid bwrap argument
        // would mask map validation and leave the lifecycle barrier
        // untested.  All of these cases must refuse before fork/exec and
        // therefore leave no lifecycle trace or child state.
        const int malformed_bwrap_fd = ::open("/usr/bin/bwrap", O_RDONLY | O_CLOEXEC);
        CHECK(malformed_bwrap_fd >= 0);
        if (malformed_bwrap_fd >= 0) {
            CHECK(ogc::f284b::AuthenticateBwrapFd(malformed_bwrap_fd));
        }
        const auto check_refused_map = [&](const char* case_name, const int* fds,
                                           const std::size_t count) {
            (void)case_name;
            CHECK(malformed_bwrap_fd >= 0);
            if (malformed_bwrap_fd < 0) {
                return;
            }
            const auto malformed =
                ogc::f284b::ExecuteAuthenticatedSealedLifecycleProof(
                    malformed_bwrap_fd, manifest_fd, fds, count);
            CHECK(malformed.status == ogc::f284b::SealedLifecycleStatus::kRefused);
            CHECK(!malformed.child_reaped);
            CHECK(!malformed.output_closed);
            CHECK(!malformed.descendants_gone);
            CHECK(malformed.output.empty());
            CHECK(malformed.output.find("\"mode\":\"sealed-lifecycle\"") ==
                  std::string::npos);
            CHECK(malformed.output.find("packet-executed") == std::string::npos);
            CHECK(malformed.output.find("scanner-capture-executed") == std::string::npos);
            CHECK(malformed.output.find("MALICIOUS") == std::string::npos);
        };

        // Invalid bwrap is a separate control: the otherwise valid map must
        // still refuse, but this result is not used as evidence for map
        // validation below.
        const auto invalid_bwrap =
            ogc::f284b::ExecuteAuthenticatedSealedLifecycleProof(
                -1, manifest_fd, component_fds, component_count);
        CHECK(invalid_bwrap.status == ogc::f284b::SealedLifecycleStatus::kRefused);
        CHECK(!invalid_bwrap.child_reaped);
        CHECK(!invalid_bwrap.output_closed);
        CHECK(!invalid_bwrap.descendants_gone);
        CHECK(invalid_bwrap.output.empty());
        CHECK(invalid_bwrap.output.find("packet-executed") == std::string::npos);

        // The native lifecycle API owns the closed map contract: truncated,
        // swapped, duplicated, and unsealed descriptor sets refuse before
        // bwrap construction and therefore cannot reach the fixture.
        check_refused_map("truncated", component_fds, component_count - 1U);
        std::vector<int> swapped(component_fds, component_fds + component_count);
        std::swap(swapped[0], swapped[1]);
        check_refused_map("swapped", swapped.data(), swapped.size());
        std::vector<int> duplicate(component_fds, component_fds + component_count);
        duplicate[1] = duplicate[0];
        check_refused_map("duplicate", duplicate.data(), duplicate.size());
        const int unsealed_fd = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        if (unsealed_fd >= 0) {
            std::vector<int> unsealed(component_fds, component_fds + component_count);
            unsealed[0] = unsealed_fd;
            check_refused_map("unsealed", unsealed.data(), unsealed.size());
            ::close(unsealed_fd);
        }

        // These are real, root-owned, correctly-modeled sealed snapshots,
        // not /dev/null stand-ins.  Their descriptors pass the generic seal
        // contract but cannot satisfy the fixed slot's exact size/digest.
        const auto& first_identity = ogc::f284b::detail::kFixedSourceIdentities[0];
        constexpr std::string_view wrong_size_digest =
            "63442d25329b61bccfffae2751f487e16892a85d5d2ced114477d5ffdade3f83";
        const auto wrong_size_path = root / ".f284b-wrong-size-snapshot";
        const std::string wrong_size_bytes(first_identity.size + 1U, '\0');
        WriteFile(wrong_size_path, wrong_size_bytes, static_cast<mode_t>(first_identity.mode));
        auto wrong_size = ogc::f284b::SnapshotAuthenticatedFile(
            wrong_size_path.string(), wrong_size_digest, wrong_size_bytes.size(),
            first_identity.mode, static_cast<std::uint32_t>(::getuid()));
        CHECK(wrong_size.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(wrong_size.fd >= 0);
        CHECK(wrong_size.source_uid == static_cast<std::uint32_t>(::getuid()));
        CHECK(wrong_size.source_mode == first_identity.mode);
        CHECK(HasRequiredSeals(wrong_size.fd));
        CHECK(ogc::f284b::IsSealedSnapshot(wrong_size.fd, wrong_size_bytes.size(),
                                           wrong_size_digest));
        CHECK(::unlink(wrong_size_path.c_str()) == 0);
        if (wrong_size.status == ogc::f284b::SnapshotStatus::kOk) {
            std::vector<int> wrong_size_map(component_fds, component_fds + component_count);
            wrong_size_map[0] = wrong_size.fd;
            check_refused_map("wrong-size-sealed-substitute", wrong_size_map.data(),
                              wrong_size_map.size());
        }
        ogc::f284b::CloseSnapshot(wrong_size);
        CHECK(wrong_size.fd == -1);
        CHECK(!std::filesystem::exists(wrong_size_path));

        constexpr std::string_view wrong_digest_digest =
            "e7f86c644c58528b89fa3023f7862b67b4acd9ebd07eafe1eb19d42b12f2ba8d";
        const auto wrong_digest_path = root / ".f284b-wrong-digest-snapshot";
        const std::string wrong_digest_bytes(first_identity.size, '\0');
        WriteFile(wrong_digest_path, wrong_digest_bytes,
                  static_cast<mode_t>(first_identity.mode));
        auto wrong_digest = ogc::f284b::SnapshotAuthenticatedFile(
            wrong_digest_path.string(), wrong_digest_digest, wrong_digest_bytes.size(),
            first_identity.mode, static_cast<std::uint32_t>(::getuid()));
        CHECK(wrong_digest.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(wrong_digest.fd >= 0);
        CHECK(wrong_digest.source_uid == static_cast<std::uint32_t>(::getuid()));
        CHECK(wrong_digest.source_mode == first_identity.mode);
        CHECK(HasRequiredSeals(wrong_digest.fd));
        CHECK(ogc::f284b::IsSealedSnapshot(wrong_digest.fd, wrong_digest_bytes.size(),
                                           wrong_digest_digest));
        CHECK(::unlink(wrong_digest_path.c_str()) == 0);
        if (wrong_digest.status == ogc::f284b::SnapshotStatus::kOk) {
            std::vector<int> wrong_digest_map(component_fds, component_fds + component_count);
            wrong_digest_map[0] = wrong_digest.fd;
            check_refused_map("wrong-digest-sealed-substitute", wrong_digest_map.data(),
                              wrong_digest_map.size());
            // The same valid sealed descriptor is also an explicit
            // valid-sealed-but-unregistered substitution: it has plausible
            // owner/mode/size but is absent from the generated identity table.
            check_refused_map("valid-sealed-unregistered", wrong_digest_map.data(),
                              wrong_digest_map.size());
        }
        ogc::f284b::CloseSnapshot(wrong_digest);
        CHECK(wrong_digest.fd == -1);
        CHECK(!std::filesystem::exists(wrong_digest_path));
        if (malformed_bwrap_fd >= 0) {
            ::close(malformed_bwrap_fd);
        }
        const bool hostile_fixtures_present_after =
            std::filesystem::exists(bash_env) && std::filesystem::exists(env_file) &&
            std::filesystem::exists(sitecustomize);
        const bool hostile_markers_absent =
            !std::filesystem::exists(bash_marker) &&
            !std::filesystem::exists(python_marker) &&
            !std::filesystem::exists("/tmp/ogc-f284b-hostile-marker");
        std::ofstream census(root / ".f284b-fd-census", std::ios::app);
        census << "hostile_fixtures_present_before="
               << (hostile_fixtures_present_before ? 1 : 0) << '\n'
               << "hostile_fixtures_present_after="
               << (hostile_fixtures_present_after ? 1 : 0) << '\n'
               << "hostile_markers_absent=" << (hostile_markers_absent ? 1 : 0) << '\n';
        std::filesystem::remove_all(hostile_directory);
        ::unlink(bash_marker.data());
        ::unlink(python_marker.data());
        ::unlink("/tmp/ogc-f284b-hostile-marker");
        ogc::f284b::CloseSnapshot(verifier);
    }

    void TestNativeSyntheticProjectRootBarrier()
    {
        const auto source_root = SourceProjectRoot();
        CHECK(std::filesystem::is_directory(source_root));
        struct rlimit limit{};
        CHECK(::getrlimit(RLIMIT_NOFILE, &limit) == 0);
        const std::size_t high_fd_count =
            limit.rlim_cur > 950 ? 890U : 64U;
        for (const std::string_view action : {"--preflight", "--print-command", "--launch"}) {
            const auto directory = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(source_root, directory));
            std::vector<int> inherited_fds;
            inherited_fds.reserve(high_fd_count);
            for (std::size_t index = 0; index < high_fd_count; ++index) {
                const int fd = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
                if (fd < 0) {
                    break;
                }
                inherited_fds.push_back(fd);
            }
            const ChildResult result = RunTestingBootstrap(
                directory, action, RunNamespaceProofAfterMutation,
                CensusAfterSnapshotClosure);
            for (const int fd : inherited_fds) {
                ::close(fd);
            }
            CHECK(WIFEXITED(result.status));
            const int expected_status = action == "--launch" ? 3 : 0;
            CHECK(WIFEXITED(result.status) && WEXITSTATUS(result.status) == expected_status);
            if (action != "--launch") {
                CHECK(result.output.find("\"manifest_component_count\":20") !=
                      std::string::npos);
                CHECK(result.output.find("malicious-public-packet") == std::string::npos);
                CHECK(result.output.find(
                          "\"manifest_sha256\":\"" +
                          std::string(ogc::f284b::detail::kFixedManifestSha256) + "\"") !=
                      std::string::npos);
                CHECK(result.output.find("\"runtime_launched\":false") !=
                      std::string::npos);
            }
            std::ifstream census(directory / ".f284b-fd-census");
            const std::string census_text(
                (std::istreambuf_iterator<char>(census)), std::istreambuf_iterator<char>());
            CHECK(census_text.find("component_count=20") != std::string::npos);
            CHECK(census_text.find("sealed_count=21") != std::string::npos);
            CHECK(census_text.find("components_sealed=1") != std::string::npos);
            CHECK(census_text.find("mutable_source_fds=0") != std::string::npos);
            CHECK(census_text.find("packet_mutated=1") != std::string::npos);
            CHECK(census_text.find("manifest_replaced=1") != std::string::npos);
            CHECK(census_text.find("component_mutated_count=20") != std::string::npos);
            CHECK(census_text.find("lifecycle_replaced=1") != std::string::npos);
            CHECK(census_text.find("hostile_fixtures_present_before=1") !=
                  std::string::npos);
            CHECK(census_text.find("hostile_fixtures_present_after=1") !=
                  std::string::npos);
            CHECK(census_text.find("hostile_markers_absent=1") != std::string::npos);
            CHECK(result.output.find("MALICIOUS_PUBLIC_HELPER_MARKER") == std::string::npos);
            CHECK(result.output.find("MALICIOUS_REPLACED_HELPER_MARKER") == std::string::npos);
            CHECK(census_text.find("after_close_sealed_open=21") != std::string::npos);
            CHECK(census_text.find("after_close_unlisted=0") != std::string::npos);
            std::ifstream proof(directory / ".f284b-namespace-proof");
            const std::string proof_text(
                (std::istreambuf_iterator<char>(proof)), std::istreambuf_iterator<char>());
            CHECK(proof_text.find("status=0") != std::string::npos);
            CHECK(proof_text.find("child_reaped=1") != std::string::npos);
            CHECK(proof_text.find("output_closed=1") != std::string::npos);
            CHECK(proof_text.find("descendants_gone=1") != std::string::npos);
            CHECK(proof_text.find("f284b-phase2-namespace-ok components=20") !=
                  std::string::npos);
            CHECK(!std::filesystem::exists(directory / ".f284b-namespace-verifier.py"));
            CHECK(!std::filesystem::exists(directory / ".f284b-hostile-startup"));
            if (high_fd_count > 64U) {
                CHECK(census_text.find("max_snapshot_fd=9") != std::string::npos);
            }
            std::filesystem::remove_all(directory);
        }
    }

    void TestSealedSnapshot()
    {
        const auto directory = TemporaryDirectory();
        const auto source = directory / "source.txt";
        constexpr std::string_view payload = "project-owned snapshot fixture\n";
        WriteFile(source, payload);
        constexpr std::string_view digest =
            "d8b8362f172ee2b107ba0a894a07f82c0d442538d25aadd8d80c5497b8df3131";

        auto snapshot = ogc::f284b::SnapshotAuthenticatedFile(
            source.string(), digest, payload.size(), 0644, static_cast<std::uint32_t>(::getuid()));
        CHECK(snapshot.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(snapshot.fd >= 3);
        CHECK(snapshot.size == payload.size());
        CHECK(snapshot.sha256 == digest);
        CHECK(snapshot.source_device != 0);
        CHECK(snapshot.source_inode != 0);
        CHECK(snapshot.source_uid == static_cast<std::uint32_t>(::getuid()));
        CHECK(snapshot.source_mode == 0644);
        CHECK(ogc::f284b::IsSealedSnapshot(snapshot.fd, payload.size(), digest));
        CHECK(::write(snapshot.fd, "x", 1) == -1);
        CHECK(errno == EPERM);
        // Use a descriptor well above the stdio range while remaining valid
        // under the bounded CI RLIMIT_NOFILE used by this repository.
        const int high_snapshot_fd = ::fcntl(snapshot.fd, F_DUPFD_CLOEXEC, 900);
        CHECK(high_snapshot_fd >= 900);
        if (high_snapshot_fd >= 900) {
            CHECK(ogc::f284b::IsSealedSnapshot(high_snapshot_fd, payload.size(), digest));
            ::close(high_snapshot_fd);
        }

        WriteFile(source, "replacement bytes\n");
        CHECK(ogc::f284b::IsSealedSnapshot(snapshot.fd, payload.size(), digest));
        std::string retained(payload.size(), '\0');
        CHECK(::pread(snapshot.fd, retained.data(), retained.size(), 0) ==
              static_cast<ssize_t>(payload.size()));
        CHECK(retained == payload);

        // A replacement of the public leaf after authentication cannot alter
        // the already sealed descriptor.  This models the barrier between
        // source admission and a later interpreted consumer without ever
        // executing that consumer.
        const auto moved = directory / "source.original";
        CHECK(::rename(source.c_str(), moved.c_str()) == 0);
        CHECK(::symlink("source.original", source.c_str()) == 0);
        CHECK(ogc::f284b::IsSealedSnapshot(snapshot.fd, payload.size(), digest));
        retained.assign(payload.size(), '\0');
        CHECK(::pread(snapshot.fd, retained.data(), retained.size(), 0) ==
              static_cast<ssize_t>(payload.size()));
        CHECK(retained == payload);
        CHECK(::unlink(source.c_str()) == 0);
        CHECK(::rename(moved.c_str(), source.c_str()) == 0);

        ogc::f284b::CloseSnapshot(snapshot);
        CHECK(snapshot.fd == -1);

        const auto wrong_hash = ogc::f284b::SnapshotAuthenticatedFile(
            source.string(), digest, std::string_view("replacement bytes\n").size(), 0644,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(wrong_hash.status == ogc::f284b::SnapshotStatus::kDigestMismatch);
        CHECK(wrong_hash.fd == -1);

        CHECK(::chmod(source.c_str(), 0600) == 0);
        const auto wrong_mode = ogc::f284b::SnapshotAuthenticatedFile(
            source.string(), "464be09f0d245e58fdda9d115616eec459ec93a22666039fe5ffeb5edfc5835c",
            std::string_view("replacement bytes\n").size(), 0644,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(wrong_mode.status == ogc::f284b::SnapshotStatus::kIdentityMismatch);

        CHECK(ogc::f284b::SnapshotAuthenticatedFile(
                  source.string(), digest, ogc::f284b::kMaxSnapshotBytes + 1, 0644,
                  static_cast<std::uint32_t>(::getuid())).fd == -1);
        const auto directory_result = ogc::f284b::SnapshotAuthenticatedFile(
            directory.string(), digest, payload.size(), 0700,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(directory_result.status == ogc::f284b::SnapshotStatus::kNotRegular);
        const auto link = directory / "source-link";
        CHECK(::symlink(source.c_str(), link.c_str()) == 0);
        CHECK(ogc::f284b::SnapshotAuthenticatedFile(
                  link.string(), digest, payload.size(), 0644,
                  static_cast<std::uint32_t>(::getuid())).fd == -1);
        CHECK(ogc::f284b::SnapshotAuthenticatedFile(
                  std::string("/tmp/ogc-f284b-nul\0suffix", 26), digest, payload.size(),
                  0644, static_cast<std::uint32_t>(::getuid())).fd == -1);

        std::filesystem::remove_all(directory);
    }

    void TestNamespaceCommand()
    {
        const std::vector<ogc::f284b::NamespaceMount> mounts = {
            {17, "/game/SkyrimSE.exe"}, {18, "/game/Data/SKSE/Plugins/GrassOracle.dll"}};
        const auto command = ogc::f284b::BuildPrivateNamespaceCommand(16, mounts);
        CHECK(!command.empty());
        CHECK(!command.empty() && command.front() == "/usr/bin/bwrap");
        CHECK(std::find(command.begin(), command.end(), "--clearenv") != command.end());
        CHECK(std::find(command.begin(), command.end(), "--disable-userns") != command.end());
        CHECK(std::find(command.begin(), command.end(), "--ro-bind-data") != command.end());
        CHECK(ogc::f284b::BuildPrivateNamespaceCommand(16, {{17, "/game/../escape"}}).empty());
        const int source_fd = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        CHECK(source_fd >= 0);
        if (source_fd >= 0) {
            const int high_fd = ::fcntl(source_fd, F_DUPFD_CLOEXEC, 10);
            CHECK(high_fd >= 10);
            if (high_fd >= 10) {
                CHECK(!ogc::f284b::BuildPrivateNamespaceCommand(
                           high_fd, {{source_fd, "/game/file"}}).empty());
                ::close(high_fd);
            }
            ::close(source_fd);
        }
    }

    void TestAuthenticatedNamespaceCommandAndSameInodeBarrier()
    {
        const auto directory = TemporaryDirectory();
        const auto source = directory / "helper.py";
        constexpr std::string_view payload = "print('sealed-original')\n";
        constexpr std::string_view digest =
            "d84ae35f8aba48d25da0ac82be8c0b818bb50f299e44a7172a2cbb6f4eb1312d";
        WriteFile(source, payload, 0644);
        auto snapshot = ogc::f284b::SnapshotAuthenticatedFile(
            source.string(), digest, payload.size(), 0644,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(snapshot.status == ogc::f284b::SnapshotStatus::kOk);
        if (snapshot.fd >= 0) {
            const int source_fd = ::open(source.c_str(), O_RDWR | O_CLOEXEC);
            CHECK(source_fd >= 0);
            if (source_fd >= 0) {
                const std::string replacement(payload.size(), 'x');
                CHECK(::pwrite(source_fd, replacement.data(), replacement.size(), 0) ==
                      static_cast<ssize_t>(replacement.size()));
                ::close(source_fd);
            }
            std::string retained(payload.size(), '\0');
            CHECK(::pread(snapshot.fd, retained.data(), retained.size(), 0) ==
                  static_cast<ssize_t>(payload.size()));
            CHECK(retained == payload);
            CHECK(ogc::f284b::IsSealedSnapshot(snapshot.fd, payload.size(), digest));

            const int bwrap_fd = ::open("/usr/bin/bwrap", O_RDONLY | O_CLOEXEC);
            CHECK(bwrap_fd >= 0);
            if (bwrap_fd >= 0) {
                const auto command =
                    ogc::f284b::BuildAuthenticatedPrivateNamespaceCommand(
                        bwrap_fd, {{snapshot.fd, "/sealed/helper.py", payload.size(),
                                    std::string(digest)}});
                CHECK(!command.empty());
                CHECK(!command.empty() &&
                      command.front() == "/proc/self/fd/" + std::to_string(bwrap_fd));
                CHECK(std::find(command.begin(), command.end(), "/usr/bin/true") !=
                      command.end());
                const std::vector<std::string_view> rejected_destinations = {
                    "/sealed",          "/sealed/",          "/sealed/.",
                    "/sealed/..",       "/sealed/.hidden",   "/sealed/helper+bad",
                    "/sealed/helper.py/", "/sealed/nested/helper.py",
                    "/sealed/../escape", "/sealed/./helper.py", "/usr/helper.py",
                    "/etc/helper.py",   "/proc/helper.py",    "/dev/helper.py",
                    "/home/helper.py",  "/prefix/helper.py",  "/runtime/helper.py"};
                for (const std::string_view destination : rejected_destinations) {
                    CHECK(ogc::f284b::BuildAuthenticatedPrivateNamespaceCommand(
                              bwrap_fd,
                              {{snapshot.fd, std::string(destination), payload.size(),
                                std::string(digest)}})
                              .empty());
                }
                ::close(bwrap_fd);
            }
            std::error_code copy_error;
            const auto substituted_path = directory / "bwrap-substituted";
            CHECK(std::filesystem::copy_file(
                "/usr/bin/bwrap", substituted_path,
                std::filesystem::copy_options::overwrite_existing, copy_error) &&
                  !copy_error);
            CHECK(::chmod(substituted_path.c_str(), 0755) == 0);
            const int substituted_fd =
                ::open(substituted_path.c_str(), O_RDONLY | O_CLOEXEC);
            CHECK(substituted_fd >= 0);
            if (substituted_fd >= 0) {
                CHECK(!ogc::f284b::AuthenticateBwrapFd(substituted_fd));
                const auto result = ogc::f284b::ExecuteAuthenticatedPrivateNamespaceProof(
                    substituted_fd,
                    {{snapshot.fd, "/sealed/helper.py", payload.size(),
                      std::string(digest)}},
                    snapshot.fd, snapshot.size, snapshot.sha256, {});
                CHECK(result.status == ogc::f284b::NamespaceProofStatus::kRefused);
                CHECK(!result.child_reaped);
                ::close(substituted_fd);
            }
            const auto wrong_mode_path = directory / "bwrap-wrong-mode";
            copy_error.clear();
            CHECK(std::filesystem::copy_file(
                "/usr/bin/bwrap", wrong_mode_path,
                std::filesystem::copy_options::overwrite_existing, copy_error) &&
                  !copy_error);
            CHECK(::chmod(wrong_mode_path.c_str(), 0700) == 0);
            const int wrong_mode_fd =
                ::open(wrong_mode_path.c_str(), O_RDONLY | O_CLOEXEC);
            CHECK(wrong_mode_fd >= 0);
            if (wrong_mode_fd >= 0) {
                CHECK(!ogc::f284b::AuthenticateBwrapFd(wrong_mode_fd));
                ::close(wrong_mode_fd);
            }
            const int unsealed_fd = ::open(source.c_str(), O_RDONLY | O_CLOEXEC);
            CHECK(unsealed_fd >= 0);
            if (unsealed_fd >= 0) {
                const int unsealed_bwrap_fd =
                    ::open("/usr/bin/bwrap", O_RDONLY | O_CLOEXEC);
                CHECK(ogc::f284b::BuildAuthenticatedPrivateNamespaceCommand(
                          unsealed_bwrap_fd,
                          {{unsealed_fd, "/sealed/helper.py", payload.size(),
                            std::string(digest)}}).empty());
                CHECK(ogc::f284b::BuildAuthenticatedPrivateNamespaceCommand(
                          unsealed_bwrap_fd,
                          {{snapshot.fd, "/sealed/helper.py", payload.size(),
                            std::string(digest)},
                           {snapshot.fd, "/sealed/helper.py", payload.size(),
                            std::string(digest)}}).empty());
                if (unsealed_bwrap_fd >= 0) {
                    const auto missing_bwrap =
                        ogc::f284b::ExecuteAuthenticatedPrivateNamespaceProof(
                            -1, {{snapshot.fd, "/sealed/helper.py", payload.size(),
                                  std::string(digest)}},
                            snapshot.fd, snapshot.size, snapshot.sha256, {});
                    CHECK(missing_bwrap.status ==
                          ogc::f284b::NamespaceProofStatus::kRefused);
                    CHECK(!missing_bwrap.child_reaped);

                    const auto substituted_bwrap =
                        ogc::f284b::ExecuteAuthenticatedPrivateNamespaceProof(
                            unsealed_bwrap_fd,
                            {{unsealed_fd, "/sealed/helper.py", payload.size(),
                              std::string(digest)}},
                            snapshot.fd, snapshot.size, snapshot.sha256, {});
                    CHECK(substituted_bwrap.status ==
                          ogc::f284b::NamespaceProofStatus::kRefused);
                    CHECK(!substituted_bwrap.child_reaped);
                    ::close(unsealed_bwrap_fd);
                }
                ::close(unsealed_fd);
            }
        }
        ogc::f284b::CloseSnapshot(snapshot);
        std::filesystem::remove_all(directory);
    }

    void TestNamespaceBoundedFailure()
    {
        const auto directory = TemporaryDirectory();
        const auto verifier_path = directory / "timeout.py";
        constexpr std::string_view timeout_source = "while True:\n    pass\n";
        constexpr std::string_view timeout_digest =
            "d8b5c4b6751d495e5ffef53e4af21891adb500da0df28dc19727ca0cda213d8b";
        WriteFile(verifier_path, timeout_source, 0644);
        auto verifier = ogc::f284b::SnapshotAuthenticatedFile(
            verifier_path.string(), timeout_digest, timeout_source.size(), 0644,
            static_cast<std::uint32_t>(::getuid()));
        auto verifier_mount = ogc::f284b::SnapshotAuthenticatedFile(
            verifier_path.string(), timeout_digest, timeout_source.size(), 0644,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(verifier.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(verifier_mount.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(::unlink(verifier_path.c_str()) == 0);
        const int bwrap_fd = ::open("/usr/bin/bwrap", O_RDONLY | O_CLOEXEC);
        CHECK(bwrap_fd >= 0);
        if (bwrap_fd >= 0 && verifier.status == ogc::f284b::SnapshotStatus::kOk &&
            verifier_mount.status == ogc::f284b::SnapshotStatus::kOk) {
            const auto result = ogc::f284b::ExecuteAuthenticatedPrivateNamespaceProof(
                bwrap_fd,
                {{verifier_mount.fd, "/sealed/timeout.py", verifier_mount.size,
                  verifier_mount.sha256}},
                verifier.fd, verifier.size, verifier.sha256, {});
            CHECK(result.status == ogc::f284b::NamespaceProofStatus::kTimeout);
            CHECK(result.child_reaped);
            CHECK(result.output.find("f284b-phase2-namespace-timeout") != std::string::npos);
        }
        if (bwrap_fd >= 0) {
            ::close(bwrap_fd);
        }
        ogc::f284b::CloseSnapshot(verifier);
        ogc::f284b::CloseSnapshot(verifier_mount);
        std::filesystem::remove_all(directory);
    }

    void TestNamespaceDescendantCleanup()
    {
        const auto directory = TemporaryDirectory();
        constexpr std::string_view normal_source =
            "import os\n"
            "import time\n"
            "\n"
            "print(\"f284b-descendant-normal\", flush=True)\n"
            "pid = os.fork()\n"
            "if pid == 0:\n"
            "    time.sleep(0.2)\n"
            "    os._exit(0)\n"
            "os._exit(0)\n";
        constexpr std::string_view normal_digest =
            "2350c28b233c97fde63f03553fa91ae0726e250dcdfbf21ed0b50c4fe03a1964";
        constexpr std::string_view timeout_source =
            "import os\n"
            "import time\n"
            "\n"
            "print(\"f284b-descendant-timeout\", flush=True)\n"
            "pid = os.fork()\n"
            "if pid == 0:\n"
            "    while True:\n"
            "        time.sleep(1)\n"
            "while True:\n"
            "    time.sleep(1)\n";
        constexpr std::string_view timeout_digest =
            "ebdb2e60a65a43ff776b38a73c6f86a2e77e230683452da90e922af178b376a9";

        const auto run_case = [&](std::string_view source, std::string_view digest,
                                  ogc::f284b::NamespaceProofStatus expected_status) {
            const auto verifier_path = directory / "descendant-verifier.py";
            WriteFile(verifier_path, source, 0644);
            auto verifier = ogc::f284b::SnapshotAuthenticatedFile(
                verifier_path.string(), digest, source.size(), 0644,
                static_cast<std::uint32_t>(::getuid()));
            auto mounted_copy = ogc::f284b::SnapshotAuthenticatedFile(
                verifier_path.string(), digest, source.size(), 0644,
                static_cast<std::uint32_t>(::getuid()));
            CHECK(verifier.status == ogc::f284b::SnapshotStatus::kOk);
            CHECK(mounted_copy.status == ogc::f284b::SnapshotStatus::kOk);
            CHECK(::unlink(verifier_path.c_str()) == 0);
            const int bwrap_fd = ::open("/usr/bin/bwrap", O_RDONLY | O_CLOEXEC);
            CHECK(bwrap_fd >= 0);
            if (bwrap_fd >= 0 && verifier.status == ogc::f284b::SnapshotStatus::kOk &&
                mounted_copy.status == ogc::f284b::SnapshotStatus::kOk) {
                const auto result = ogc::f284b::ExecuteAuthenticatedPrivateNamespaceProof(
                    bwrap_fd,
                    {{mounted_copy.fd, "/sealed/descendant.py", mounted_copy.size,
                      mounted_copy.sha256}},
                    verifier.fd, verifier.size, verifier.sha256, {});
                CHECK(result.status == expected_status);
                CHECK(result.child_reaped);
                CHECK(result.output_closed);
                CHECK(result.descendants_gone);
                if (expected_status == ogc::f284b::NamespaceProofStatus::kOk) {
                    CHECK(result.output.find("f284b-descendant-normal") !=
                          std::string::npos);
                } else {
                    CHECK(result.output.find("f284b-descendant-timeout") !=
                          std::string::npos);
                    CHECK(result.output.find("f284b-phase2-namespace-timeout") !=
                          std::string::npos);
                }
                ::close(bwrap_fd);
            }
            ogc::f284b::CloseSnapshot(verifier);
            ogc::f284b::CloseSnapshot(mounted_copy);
        };

        // The verifier exits while its child briefly retains stdout/stderr.
        // Success is allowed only after the pipe reaches EOF and the private
        // process group is empty.
        run_case(normal_source, normal_digest,
                 ogc::f284b::NamespaceProofStatus::kOk);
        // This child attempts to outlive the verifier indefinitely.  The
        // bounded executor must kill only the proof process group, reap bwrap,
        // observe pipe closure, and report a typed timeout.
        run_case(timeout_source, timeout_digest,
                 ogc::f284b::NamespaceProofStatus::kTimeout);
        std::filesystem::remove_all(directory);
    }

    void TestNativeEntryAndHostileEnvironment(const char* self)
    {
        char marker[] = "/tmp/ogc-f284b-bash-env-XXXXXX";
        const int marker_fd = ::mkstemp(marker);
        CHECK(marker_fd >= 0);
        if (marker_fd >= 0) {
            ::close(marker_fd);
            CHECK(::unlink(marker) == 0);
        }
        const auto bootstrap = std::filesystem::path(self).parent_path() /
                               "ogc_f284b_bootstrap";
        const auto project_root = SourceProjectRoot();
        ::unlink("/tmp/ogc-f284b-bash-env-marker");
        for (const std::string_view action : {"--preflight", "--print-command", "--launch"}) {
            int output_pipe[2]{};
            CHECK(::pipe(output_pipe) == 0);
            const pid_t child = ::fork();
            CHECK(child >= 0);
            if (child == 0) {
                ::close(output_pipe[0]);
                ::dup2(output_pipe[1], STDOUT_FILENO);
                ::dup2(output_pipe[1], STDERR_FILENO);
                ::close(output_pipe[1]);
                ::setenv("PATH", "/tmp/ogc-f284b-no-such-bin", 1);
                ::setenv("BASH_ENV", marker, 1);
                ::setenv("ENV", marker, 1);
                ::setenv("CDPATH", "/tmp/ogc-f284b-no-such-dir", 1);
                ::setenv("SHELLOPTS", "xtrace:braceexpand", 1);
                ::setenv("BASHOPTS", "checkwinsize", 1);
                ::setenv("BASH_FUNC_ogc_hostile%%",
                         "() { touch /tmp/ogc-f284b-bash-env-marker; }", 1);
                ::setenv("F284B_REAL_LAUNCH_GATE", "1", 1);
                const std::string action_text(action);
                const std::string root_text = project_root.string();
                char program[] = "ogc_f284b_bootstrap";
                char project_option[] = "--project-root";
                char* arguments[] = {
                    program, const_cast<char*>(action_text.c_str()), project_option,
                    const_cast<char*>(root_text.c_str()), nullptr};
                ::execv(bootstrap.c_str(), arguments);
                ::_exit(127);
            }
            ::close(output_pipe[1]);
            std::string output;
            char output_buffer[4096]{};
            ssize_t output_count = 0;
            while ((output_count = ::read(output_pipe[0], output_buffer,
                                          sizeof(output_buffer))) > 0) {
                output.append(output_buffer, static_cast<std::size_t>(output_count));
            }
            ::close(output_pipe[0]);
            int status = 0;
            CHECK(::waitpid(child, &status, 0) == child);
            const int expected_status = action == "--launch" ? 3 : 0;
            CHECK(WIFEXITED(status) && WEXITSTATUS(status) == expected_status);
            if (action != "--launch") {
                CHECK(output.find("\"manifest_component_count\":20") !=
                      std::string::npos);
                CHECK(output.find("\"manifest_sha256\":\"") !=
                      std::string::npos);
                CHECK(output.find("\"runtime_launched\":false") !=
                      std::string::npos);
                CHECK(output.find("malicious-public-packet") == std::string::npos);
            } else {
                CHECK(output.find("f284b-native-launch-closed") != std::string::npos);
            }
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-bash-env-marker"));
            CHECK(!std::filesystem::exists(marker));
            ::unlink("/tmp/ogc-f284b-bash-env-marker");
        }
        char program[] = "bootstrap";
        char launch[] = "--launch";
        char* arguments[] = {program, launch};
        CHECK(ogc::f284b::BootstrapMain(2, arguments) == 3);
    }
}

int main(int argc, char** argv)
{
    CHECK(argc > 0 && argv != nullptr);
    if (argc == 2 && std::string_view(argv[1]) == "--snapshot-only") {
        TestSealedSnapshot();
        TestNamespaceCommand();
        return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (argc != 1) {
        std::cerr << "usage: offline_f284b_bootstrap_tests [--snapshot-only]\n";
        return EXIT_FAILURE;
    }
    // These integration tests execute the exact reviewed host helper. A
    // different installation is an unmet prerequisite, not a sealed-input
    // failure and not permission to bless the local helper automatically.
    // Check before fixtures are created or commands are dereferenced.
    if (!ogc::f284b::AuthenticateBwrap()) {
        std::cerr << "F-284B pinned-host prerequisite unavailable: /usr/bin/bwrap "
                     "must match the reviewed root-owned identity. "
                     "Run portable compiler tests with ctest -LE pinned-host.\n";
        return EXIT_FAILURE;
    }
    TestSealedSnapshot();
    TestNamespaceCommand();
    TestAuthenticatedNamespaceCommandAndSameInodeBarrier();
    TestNamespaceBoundedFailure();
    TestNamespaceDescendantCleanup();
    TestNativeSyntheticProjectRootBarrier();
    TestNativeEntryAndHostileEnvironment(argv[0]);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
