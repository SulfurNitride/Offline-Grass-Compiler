#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ogc::f284b {

inline constexpr std::uint64_t kMaxSnapshotBytes = 128ULL * 1024ULL * 1024ULL;
inline constexpr std::string_view kBwrapPath = "/usr/bin/bwrap";
#if defined(OGC_F284B_HOST_CACHYOS_SEP12)
inline constexpr std::string_view kHostProfileName = "cachyos-2026-09-12";
inline constexpr std::string_view kBwrapSha256 =
    "c80a86dbf86f4e855e99139b77024725636037d690ef0ac30e398f2272bfcd51";
inline constexpr std::uint64_t kBwrapSize = 88560;
#else
inline constexpr std::string_view kHostProfileName = "fedora-reviewed";
inline constexpr std::string_view kBwrapSha256 =
    "139bf12775025adf5c8523d119c5ad2950281335573708fd839c60181a3886dc";
inline constexpr std::uint64_t kBwrapSize = 86552;
#endif

enum class SnapshotStatus {
    kOk,
    kInvalidPath,
    kNotRegular,
    kIdentityMismatch,
    kSizeMismatch,
    kDigestMismatch,
    kReadFailure,
    kMemfdFailure,
    kSealFailure,
};

struct SnapshotResult {
    SnapshotStatus status{SnapshotStatus::kReadFailure};
    int fd{-1};
    std::uint64_t size{0};
    std::string sha256;
    // Identity of the canonical source observed at both copy barriers.
    std::uint64_t source_device{0};
    std::uint64_t source_inode{0};
    std::uint32_t source_uid{0};
    std::uint32_t source_mode{0};
};

struct NamespaceMount {
    int snapshot_fd{-1};
    std::string destination;
    // Authenticated builders require the descriptor's expected sealed
    // content.  The legacy construction-only builder leaves these empty.
    std::uint64_t size{0};
    std::string sha256;

    NamespaceMount() = default;
    NamespaceMount(int fd, std::string path) : snapshot_fd(fd), destination(std::move(path)) {}
    NamespaceMount(int fd, std::string path, std::uint64_t expected_size,
                   std::string expected_sha256) :
        snapshot_fd(fd),
        destination(std::move(path)),
        size(expected_size),
        sha256(std::move(expected_sha256))
    {}
};

// Open, hash, and copy one canonical regular file into a sealed memfd. The
// caller supplies the fixed authority; no caller pathname is retained by the
// returned snapshot.
SnapshotResult SnapshotAuthenticatedFile(std::string_view path,
                                         std::string_view expected_sha256,
                                         std::uint64_t expected_size,
                                         std::uint32_t expected_mode,
                                         std::uint32_t expected_uid);

bool IsSealedSnapshot(int fd, std::uint64_t expected_size,
                      std::string_view expected_sha256);
void CloseSnapshot(SnapshotResult& snapshot);

// Validate an already-open descriptor for the fixed root-owned bwrap helper.
// Consumers can then use /proc/self/fd/N without reopening the public path.
bool AuthenticateBwrapFd(int fd);

// Validate an already-open bwrap descriptor.  The descriptor must refer to
// the fixed root-owned host helper; callers may then execute the returned
// descriptor path without reopening the public pathname.
// Legacy diagnostic builder: build (but never execute) a namespace command.
// It is not a production trust boundary and may retain broad test fixture
// destinations; callers must use the authenticated variant below for any
// production-shaped command contract.
std::vector<std::string> BuildPrivateNamespaceCommand(
    int bwrap_fd, const std::vector<NamespaceMount>& mounts);

// Production-shaped variant.  Unlike the diagnostic command builder above,
// this variant authenticates the executable descriptor and uses its proc fd
// path as argv[0].  It never emits a pathname fallback and accepts only
// /sealed/<single-safe-name> destinations.
std::vector<std::string> BuildAuthenticatedPrivateNamespaceCommand(
    int bwrap_fd, const std::vector<NamespaceMount>& mounts);

// Authenticate the pinned root-owned host namespace helper without exposing
// its path or bytes in output.
bool AuthenticateBwrap();

// Native entry point used by the standalone ELF. It accepts only fixed modes.
int BootstrapMain(int argc, char** argv);

#if defined(OGC_F284B_BOOTSTRAP_TESTING)
// Test-only seam: the callback runs after the complete fixed source set has
// been sealed.  It is compiled only into the test-linked core, never into the
// production ELF.
using SnapshotBarrierCallback = void (*)(const char* project_root,
                                          int manifest_fd,
                                          const int* component_fds,
                                          std::size_t component_count);

// Test-only result for the inert Phase-2 proof.  The production ELF has no
// public action which calls this function: it exists to exercise the exact
// descriptor-backed bwrap boundary before any future runtime integration.
enum class NamespaceProofStatus {
    kOk = 0,
    kRefused = 1,
    kForkFailure = 2,
    kTimeout = 3,
    kChildFailure = 4,
};

struct NamespaceProofResult {
    NamespaceProofStatus status{NamespaceProofStatus::kRefused};
    std::string output;
    bool child_reaped{false};
    // True only after all output writers have closed and EOF was observed.
    bool output_closed{false};
    // True only after the dedicated proof process group has no members.
    bool descendants_gone{false};
};

// Test-only process-free lifecycle result.  This executes the existing
// f284b_fixture_lifecycle entry through the fixed sealed component map inside
// the authenticated inert namespace.  It is not a production launch path.
enum class SealedLifecycleStatus {
    kOk = 0,
    kRefused = 1,
    kForkFailure = 2,
    kTimeout = 3,
    kChildFailure = 4,
};

struct SealedLifecycleResult {
    SealedLifecycleStatus status{SealedLifecycleStatus::kRefused};
    std::string output;
    bool child_reaped{false};
    bool output_closed{false};
    bool descendants_gone{false};
};

// Test-only fixed behaviors for the joined manager -> bwrap -> sealed
// lifecycle proof.  These values are native-owned; no caller supplies a
// command, path, or arbitrary mode string.
enum class JoinedSealedLifecycleVerifierMode {
    kNormal = 0,
    kForkCompletion = 1,
    kForkTimeout = 2,
    kChildBeforeReady = 3,
    kStallBeforeRelease = 4,
    kNoDone = 5,
    kScannerFailure = 6,
};

// Test-only result for the opt-in live user-manager transport proof.  This
// crosses one transient user service boundary with the manifest and complete
// fixed component set as systemd OpenFile()/LISTEN_* descriptors.  It is not
// a production launch path and is never called by BootstrapMain.
enum class UserManagerTransportStatus {
    kOk = 0,
    kRefused = 1,
    kUnavailable = 2,
    kTimeout = 3,
    kServiceFailure = 4,
    kCleanupFailure = 5,
};

// Test-only verifier fixtures for the transport cleanup regression.  The
// normal public proof uses kNormal; the fork modes are never reachable from
// BootstrapMain and exist only to prove bounded completion/timeout handling.
enum class UserManagerTransportVerifierMode {
    kNormal = 0,
    kForkCompletion = 1,
    kForkTimeout = 2,
};

// Test-only fixed staging behaviors.  The staging boundary is deliberately
// separate from BootstrapMain: it admits only the reviewed private-input
// snapshot set and stops before any runtime child.  The caller cannot supply
// labels, source identities, or a launch command.
enum class F284CStagingMode {
    kNormal = 0,
    // Test-linked real-parent proof.  It crosses the same manager/bwrap
    // boundary but is never accepted by BootstrapMain or process launch.
    kRealParent = 1,
};

struct F284CStagingResult {
    UserManagerTransportStatus status{UserManagerTransportStatus::kRefused};
    std::string unit;
    std::string output;
    std::size_t descriptor_count{0};
    bool manager_admitted{false};
    bool client_reaped{false};
    bool output_closed{false};
    bool unit_collected{false};
};

struct UserManagerTransportResult {
    UserManagerTransportStatus status{UserManagerTransportStatus::kRefused};
    std::string unit;
    std::string output;
    std::size_t descriptor_count{0};
    bool manager_admitted{false};
    bool client_reaped{false};
    bool output_closed{false};
    bool unit_collected{false};
};

// Test-only malformed-map contract seam.  Production-shaped transport code
// never accepts caller-selected names or identities; this validator exists so
// the native test can exercise missing/duplicate/reordered/substituted maps
// without creating or touching a user unit.
bool ValidateAuthenticatedUserManagerTransportMapForTesting(
    int bwrap_fd, int manifest_fd, const int* component_fds, std::size_t component_count,
    int verifier_fd, std::uint64_t verifier_size,
    std::string_view verifier_sha256, const std::vector<std::string>& names);

// Test-only validator for the joined 23-descriptor contract.  It performs
// no manager I/O and uses the same native fixed map as the live executor.
bool ValidateAuthenticatedJoinedTransportMapForTesting(
    int bwrap_fd, int manifest_fd, const int* component_fds,
    std::size_t component_count, int verifier_fd, std::uint64_t verifier_size,
    std::string_view verifier_sha256, const std::vector<std::string>& names);

// Test-only F-284C snapshot/map seams.  The private-input snapshot uses the
// native fixed identity table and the ignored local source map; it returns
// sealed descriptors only, never source locators.  The validator is the same
// 35-slot authenticated map used before the live user-manager call.
std::vector<SnapshotResult> SnapshotAuthenticatedF284CPrivateInputsForTesting(
    std::string_view project_root);
bool ValidateAuthenticatedF284CStagingMapForTesting(
    int bwrap_fd, int manifest_fd, const int* component_fds,
    std::size_t component_count, int verifier_fd, std::uint64_t verifier_size,
    std::string_view verifier_sha256, const int* private_fds,
    std::size_t private_count, const std::vector<std::string>& names);

// Test-only grammar checks for the exact source/unit forms used by the live
// proof.  They perform no manager I/O and are not execution authority.
bool ValidateUserManagerOpenFileSourceForTesting(std::string_view source,
                                                 std::uint64_t caller_pid,
                                                 int caller_fd);
bool ValidateUserManagerUnitNameForTesting(std::string_view unit);

// Execute an inert verifier through an authenticated bwrap descriptor.  The
// verifier and every mount must already be sealed snapshots.  Ownership of
// descriptors remains with the caller; callers close them after the proof.
NamespaceProofResult ExecuteAuthenticatedPrivateNamespaceProof(
    int bwrap_fd, const std::vector<NamespaceMount>& mounts, int verifier_fd,
    std::uint64_t verifier_size, std::string_view verifier_sha256,
    const std::vector<std::string>& verifier_arguments);

// Execute the sealed fixture lifecycle from the fixed generated 20-component
// identity table.  The caller supplies descriptors in that exact table order;
// labels, destinations, sizes, hashes, and roles are not caller-controlled.
// This API is compiled only into the test-linked core.
SealedLifecycleResult ExecuteAuthenticatedSealedLifecycleProof(
    int bwrap_fd, int manifest_fd, const int* component_fds,
    std::size_t component_count);

// Execute the opt-in synthetic user-manager transport proof.  It snapshots
// the fixed project set, invokes the optional test barrier (which may mutate
// the synthetic public tree), then submits one uniquely named transient user
// service using only descriptor-backed OpenFile properties.  The service
// verifier and all identities are fixed native/test-linked inputs; no
// project-root pathname crosses the manager boundary.
UserManagerTransportResult ExecuteAuthenticatedUserManagerTransportProof(
    std::string_view project_root, SnapshotBarrierCallback callback = nullptr);

// Execute the fixed test-only descendant fixtures through the same manager
// transport and exact descriptor map.  kForkCompletion waits for a short-lived
// child; kForkTimeout leaves a child holding service output until the bounded
// parent cleanup kills and collects the exact proof unit.
UserManagerTransportResult ExecuteAuthenticatedUserManagerTransportDescendantProofForTesting(
    std::string_view project_root, UserManagerTransportVerifierMode mode,
    SnapshotBarrierCallback callback = nullptr);

// Execute the opt-in joined proof: native snapshots cross one transient
// user-manager service, which invokes bwrap through an authenticated held
// descriptor and runs the existing sealed fixture lifecycle in its private
// inert namespace.  This is test-linked only; BootstrapMain never calls it
// and production --launch remains the literal gate-0 refusal.
UserManagerTransportResult ExecuteAuthenticatedJoinedSealedLifecycleProofForTesting(
    std::string_view project_root, SnapshotBarrierCallback callback = nullptr);

// Same joined proof with a fixed in-namespace descendant behavior.  The
// completion and timeout cases execute only after the sealed lifecycle has
// reached its synthetic-prefix scan barrier, and remain opt-in/test-linked.
UserManagerTransportResult ExecuteAuthenticatedJoinedSealedLifecycleProofForTesting(
    std::string_view project_root, JoinedSealedLifecycleVerifierMode mode,
    SnapshotBarrierCallback callback = nullptr);

// Execute the opt-in F-284C staging-only boundary.  The native caller
// authenticates the fixed private runtime inputs before manager admission;
// the transient service executes the sealed lifecycle in the authenticated
// bwrap namespace and stops before Gamescope/Proton/Wine/Skyrim.  This API is
// test-linked only and is intentionally absent from BootstrapMain.
F284CStagingResult ExecuteAuthenticatedF284CStagingProofForTesting(
    std::string_view project_root, SnapshotBarrierCallback callback = nullptr,
    F284CStagingMode mode = F284CStagingMode::kNormal);

int BootstrapMainForTesting(int argc, char** argv,
                            SnapshotBarrierCallback callback,
                            SnapshotBarrierCallback after_close_callback = nullptr);
#endif

}  // namespace ogc::f284b
