#include "ogc/F284bBootstrap.h"
#include "ogc/F284bBootstrapIdentities.h"

#include <fcntl.h>
#include <openssl/sha.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <sstream>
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

    std::filesystem::path SourceRoot()
    {
#ifdef OGC_F284B_SOURCE_ROOT
        return std::filesystem::weakly_canonical(OGC_F284B_SOURCE_ROOT);
#else
        return std::filesystem::weakly_canonical(std::filesystem::current_path());
#endif
    }

    std::filesystem::path TemporaryDirectory()
    {
        std::string pattern = "/run/user/" + std::to_string(::getuid()) +
                              "/ogc-f284b-user-manager-XXXXXX";
        std::vector<char> name(pattern.begin(), pattern.end());
        name.push_back('\0');
        CHECK(::mkdtemp(name.data()) != nullptr);
        return name.data();
    }

    void WriteFile(const std::filesystem::path& path, std::string_view bytes,
                   const mode_t mode = 0644)
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        output.close();
        CHECK(::chmod(path.c_str(), mode) == 0);
    }

    bool CopySyntheticProjectTree(const std::filesystem::path& source_root,
                                  const std::filesystem::path& destination)
    {
        std::error_code error;
        for (const auto& identity : ogc::f284b::detail::kFixedSourceIdentities) {
            const auto source = source_root / std::string(identity.relative_path);
            const auto target = destination / std::string(identity.relative_path);
            std::filesystem::create_directories(target.parent_path(), error);
            if (error || !std::filesystem::copy_file(
                              source, target,
                              std::filesystem::copy_options::overwrite_existing, error) ||
                error || ::chmod(target.c_str(), static_cast<mode_t>(identity.mode)) != 0) {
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

    bool CopyStagingArtifact(const std::filesystem::path& source_root,
                             const std::filesystem::path& destination)
    {
        std::error_code error;
        const std::array<std::pair<const char*, mode_t>, 3> files{{
            {"build/validation-win-f284/GrassOracle.dll", 0755},
            {"Skyrim Special Edition/skse64_loader.exe", 0644},
            {"Skyrim Special Edition/SkyrimSE.exe", 0755},
        }};
        for (const auto& [relative, mode] : files) {
            const auto source = source_root / relative;
            const auto target = destination / relative;
            std::filesystem::create_directories(target.parent_path(), error);
            if (error || !std::filesystem::copy_file(
                              source, target,
                              std::filesystem::copy_options::overwrite_existing, error) ||
                error || ::chmod(target.c_str(), mode) != 0) {
                return false;
            }
        }
        const auto map_source = source_root / "runtime/private/f284c-source-map.json";
        const auto map_target = destination / "runtime/private/f284c-source-map.json";
        std::filesystem::create_directories(map_target.parent_path(), error);
        return !error && std::filesystem::copy_file(
                   map_source, map_target,
                   std::filesystem::copy_options::overwrite_existing, error) &&
               !error && ::chmod(map_target.c_str(), 0600) == 0;
    }

    std::vector<std::string> TransportNames()
    {
        std::vector<std::string> names{"manifest"};
        names.reserve(22U);
        for (const auto& identity : ogc::f284b::detail::kFixedSourceIdentities) {
            names.emplace_back(identity.label);
        }
        names.emplace_back("verifier");
        return names;
    }

    struct SnapshotSet {
        ogc::f284b::SnapshotResult manifest;
        std::vector<ogc::f284b::SnapshotResult> components;
        ogc::f284b::SnapshotResult verifier;
    };

    SnapshotSet SnapshotForMapTests(const std::filesystem::path& root,
                                    const std::filesystem::path& verifier_path,
                                    std::string_view verifier_bytes,
                                    std::string_view verifier_digest)
    {
        SnapshotSet snapshots;
        const auto manifest_path =
            root / "tools/loaded_code_attestation_launch_manifest_f284b.json";
        snapshots.manifest = ogc::f284b::SnapshotAuthenticatedFile(
            manifest_path.string(), ogc::f284b::detail::kFixedManifestSha256,
            ogc::f284b::detail::kFixedManifestSize, 0644,
            static_cast<std::uint32_t>(::getuid()));
        for (const auto& identity : ogc::f284b::detail::kFixedSourceIdentities) {
            const auto path = root / std::string(identity.relative_path);
            snapshots.components.push_back(ogc::f284b::SnapshotAuthenticatedFile(
                path.string(), identity.sha256, identity.size, identity.mode,
                static_cast<std::uint32_t>(::getuid())));
        }
        WriteFile(verifier_path, verifier_bytes);
        snapshots.verifier = ogc::f284b::SnapshotAuthenticatedFile(
            verifier_path.string(), verifier_digest, verifier_bytes.size(), 0644,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(::unlink(verifier_path.c_str()) == 0);
        return snapshots;
    }

    void CloseSnapshotSet(SnapshotSet& snapshots)
    {
        ogc::f284b::CloseSnapshot(snapshots.manifest);
        for (auto& snapshot : snapshots.components) {
            ogc::f284b::CloseSnapshot(snapshot);
        }
        ogc::f284b::CloseSnapshot(snapshots.verifier);
    }

    std::string Sha256(std::string_view bytes)
    {
        unsigned char digest[SHA256_DIGEST_LENGTH]{};
        SHA256(reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size(), digest);
        std::ostringstream output;
        output << std::hex;
        for (const unsigned char byte : digest) {
            output.width(2);
            output.fill('0');
            output << static_cast<unsigned int>(byte);
        }
        return output.str();
    }

    std::vector<std::string> F284CPrivateNames()
    {
        return {
            "input-address-library", "input-gamescope", "input-ntdll-unix",
            "input-ntdll-windows", "input-proton", "input-skse-loader",
            "input-skyrim-image", "input-steamclient32", "input-steamclient64",
            "input-wine64", "input-wineserver", "input-grassoracle"};
    }

    void TestTransportMapAttacks()
    {
        const auto root = TemporaryDirectory();
        CHECK(CopySyntheticProjectTree(SourceRoot(), root));
        constexpr std::string_view verifier_bytes = "print('verifier')\n";
        constexpr std::string_view verifier_digest =
            "bda4854ecbdd46a64bda24d564c4440706eda76a44bac7cbc7ab1f4dc0f0ffd9";
        SnapshotSet snapshots = SnapshotForMapTests(
            root, root / "verifier.py", verifier_bytes, verifier_digest);
        const int bwrap_fd = ::open(ogc::f284b::kBwrapPath.data(), O_RDONLY | O_CLOEXEC);
        CHECK(bwrap_fd >= 0);
        if (bwrap_fd >= 0) {
            CHECK(ogc::f284b::AuthenticateBwrapFd(bwrap_fd));
        }
        std::vector<int> components;
        for (const auto& snapshot : snapshots.components) {
            CHECK(snapshot.status == ogc::f284b::SnapshotStatus::kOk);
            components.push_back(snapshot.fd);
        }
        CHECK(snapshots.manifest.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(snapshots.verifier.status == ogc::f284b::SnapshotStatus::kOk);
        const std::vector<std::string> names = TransportNames();
        CHECK(ogc::f284b::ValidateAuthenticatedUserManagerTransportMapForTesting(
            bwrap_fd, snapshots.manifest.fd, components.data(), components.size(),
            snapshots.verifier.fd,
            snapshots.verifier.size, snapshots.verifier.sha256, names));

        // The joined contract adds exactly one authenticated host-tool role.
        // All malformed joined maps below reuse this valid bwrap descriptor,
        // so a failure is attributable to the descriptor/name contract and
        // cannot be masked by an invalid namespace helper.
        auto joined_names = names;
        joined_names.emplace_back("bwrap");
        CHECK(ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
            bwrap_fd, snapshots.manifest.fd, components.data(), components.size(),
            snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
            joined_names));
        auto joined_missing = joined_names;
        joined_missing.pop_back();
        CHECK(!ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
            bwrap_fd, snapshots.manifest.fd, components.data(), components.size(),
            snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
            joined_missing));
        auto joined_duplicate = joined_names;
        joined_duplicate.back() = joined_duplicate.front();
        CHECK(!ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
            bwrap_fd, snapshots.manifest.fd, components.data(), components.size(),
            snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
            joined_duplicate));
        auto joined_reordered = joined_names;
        std::swap(joined_reordered[0], joined_reordered.back());
        CHECK(!ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
            bwrap_fd, snapshots.manifest.fd, components.data(), components.size(),
            snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
            joined_reordered));
        auto joined_swapped = components;
        std::swap(joined_swapped[0], joined_swapped[1]);
        CHECK(!ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
            bwrap_fd, snapshots.manifest.fd, joined_swapped.data(), joined_swapped.size(),
            snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
            joined_names));
        CHECK(!ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
            bwrap_fd, snapshots.manifest.fd, components.data(), components.size(),
            snapshots.verifier.fd, snapshots.verifier.size + 1U, snapshots.verifier.sha256,
            joined_names));
        CHECK(!ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
            bwrap_fd, snapshots.manifest.fd, components.data(), components.size(),
            snapshots.verifier.fd, snapshots.verifier.size,
            "0000000000000000000000000000000000000000000000000000000000000000",
            joined_names));
        const int invalid_joined_bwrap = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        CHECK(invalid_joined_bwrap >= 0);
        if (invalid_joined_bwrap >= 0) {
            CHECK(!ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
                invalid_joined_bwrap, snapshots.manifest.fd, components.data(), components.size(),
                snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
                joined_names));
            ::close(invalid_joined_bwrap);
        }
        const int high_bwrap_fd = ::fcntl(bwrap_fd, F_DUPFD_CLOEXEC, 900);
        CHECK(high_bwrap_fd >= 900);
        if (high_bwrap_fd >= 900) {
            CHECK(ogc::f284b::ValidateAuthenticatedJoinedTransportMapForTesting(
                high_bwrap_fd, snapshots.manifest.fd, components.data(), components.size(),
                snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
                joined_names));
            ::close(high_bwrap_fd);
        }

        const auto check_refused = [&](const char* case_name, int manifest_fd,
                                       const std::vector<int>& fds, int verifier_fd,
                                       std::uint64_t verifier_size, std::string_view verifier_sha,
                                       const std::vector<std::string>& candidate_names) {
            (void)case_name;
            CHECK(!ogc::f284b::ValidateAuthenticatedUserManagerTransportMapForTesting(
                bwrap_fd, manifest_fd, fds.data(), fds.size(), verifier_fd, verifier_size,
                verifier_sha, candidate_names));
        };

        auto missing_names = names;
        missing_names.pop_back();
        check_refused("missing-name", snapshots.manifest.fd, components, snapshots.verifier.fd,
                      snapshots.verifier.size, snapshots.verifier.sha256, missing_names);
        auto duplicate_names = names;
        duplicate_names[2] = duplicate_names[1];
        check_refused("duplicate-name", snapshots.manifest.fd, components, snapshots.verifier.fd,
                      snapshots.verifier.size, snapshots.verifier.sha256, duplicate_names);
        auto reordered_names = names;
        std::swap(reordered_names[1], reordered_names[2]);
        check_refused("reordered-name", snapshots.manifest.fd, components, snapshots.verifier.fd,
                      snapshots.verifier.size, snapshots.verifier.sha256, reordered_names);
        auto extra_names = names;
        extra_names.emplace_back("unexpected");
        check_refused("extra-name", snapshots.manifest.fd, components, snapshots.verifier.fd,
                      snapshots.verifier.size, snapshots.verifier.sha256, extra_names);
        auto swapped_descriptors = components;
        std::swap(swapped_descriptors[0], swapped_descriptors[1]);
        check_refused("swapped-descriptor", snapshots.manifest.fd, swapped_descriptors,
                      snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
                      names);

        const int unsealed_fd = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        CHECK(unsealed_fd >= 0);
        if (unsealed_fd >= 0) {
            auto unsealed = components;
            unsealed[0] = unsealed_fd;
            check_refused("unsealed", snapshots.manifest.fd, unsealed, snapshots.verifier.fd,
                          snapshots.verifier.size, snapshots.verifier.sha256, names);
        }

        const auto& first = ogc::f284b::detail::kFixedSourceIdentities[0];
        const auto wrong_size_path = root / "wrong-size.bin";
        const std::string wrong_size_bytes(first.size + 1U, '\0');
        constexpr std::string_view wrong_size_digest =
            "63442d25329b61bccfffae2751f487e16892a85d5d2ced114477d5ffdade3f83";
        WriteFile(wrong_size_path, wrong_size_bytes, first.mode);
        auto wrong_size = ogc::f284b::SnapshotAuthenticatedFile(
            wrong_size_path.string(), wrong_size_digest, wrong_size_bytes.size(), first.mode,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(wrong_size.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(ogc::f284b::IsSealedSnapshot(wrong_size.fd, wrong_size.size, wrong_size.sha256));
        CHECK(::unlink(wrong_size_path.c_str()) == 0);
        if (wrong_size.status == ogc::f284b::SnapshotStatus::kOk) {
            auto wrong_size_map = components;
            wrong_size_map[0] = wrong_size.fd;
            check_refused("wrong-size-sealed", snapshots.manifest.fd, wrong_size_map,
                          snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
                          names);
        }
        ogc::f284b::CloseSnapshot(wrong_size);

        const auto wrong_digest_path = root / "wrong-digest.bin";
        const std::string wrong_digest_bytes(first.size, '\0');
        constexpr std::string_view wrong_digest =
            "e7f86c644c58528b89fa3023f7862b67b4acd9ebd07eafe1eb19d42b12f2ba8d";
        WriteFile(wrong_digest_path, wrong_digest_bytes, first.mode);
        auto wrong_hash = ogc::f284b::SnapshotAuthenticatedFile(
            wrong_digest_path.string(), wrong_digest, wrong_digest_bytes.size(), first.mode,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(wrong_hash.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(ogc::f284b::IsSealedSnapshot(wrong_hash.fd, wrong_hash.size, wrong_hash.sha256));
        CHECK(::unlink(wrong_digest_path.c_str()) == 0);
        if (wrong_hash.status == ogc::f284b::SnapshotStatus::kOk) {
            auto wrong_hash_map = components;
            wrong_hash_map[0] = wrong_hash.fd;
            check_refused("wrong-digest-sealed", snapshots.manifest.fd, wrong_hash_map,
                          snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
                          names);
        }
        ogc::f284b::CloseSnapshot(wrong_hash);

        const auto unregistered_path = root / "unregistered.bin";
        constexpr std::string_view unregistered_bytes = "VALID-SEALED-UNREGISTERED\n";
        constexpr std::string_view unregistered_digest =
            "d1c360bdd9b2e003fe335ed1baefd294b8ada623e5af387d69c55df3030b5151";
        WriteFile(unregistered_path, unregistered_bytes, first.mode);
        auto unregistered = ogc::f284b::SnapshotAuthenticatedFile(
            unregistered_path.string(), unregistered_digest, unregistered_bytes.size(), first.mode,
            static_cast<std::uint32_t>(::getuid()));
        CHECK(unregistered.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(ogc::f284b::IsSealedSnapshot(unregistered.fd, unregistered.size,
                                           unregistered.sha256));
        CHECK(::unlink(unregistered_path.c_str()) == 0);
        if (unregistered.status == ogc::f284b::SnapshotStatus::kOk) {
            auto unregistered_map = components;
            unregistered_map[0] = unregistered.fd;
            check_refused("valid-sealed-unregistered", snapshots.manifest.fd, unregistered_map,
                          snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256,
                          names);
        }
        ogc::f284b::CloseSnapshot(unregistered);

        const int high_fd = ::fcntl(components[0], F_DUPFD_CLOEXEC, 900);
        CHECK(high_fd >= 900);
        if (high_fd >= 900) {
            auto high_components = components;
            high_components[0] = high_fd;
            CHECK(ogc::f284b::ValidateAuthenticatedUserManagerTransportMapForTesting(
                bwrap_fd, snapshots.manifest.fd, high_components.data(), high_components.size(),
                snapshots.verifier.fd, snapshots.verifier.size, snapshots.verifier.sha256, names));
            ::close(high_fd);
        }
        if (unsealed_fd >= 0) {
            ::close(unsealed_fd);
        }
        if (bwrap_fd >= 0) {
            ::close(bwrap_fd);
        }
        const int stale_fd = components[0];
        const std::string current_source = "/proc/" + std::to_string(::getpid()) + "/fd/" +
                                            std::to_string(stale_fd);
        CHECK(ogc::f284b::ValidateUserManagerOpenFileSourceForTesting(
            current_source, static_cast<std::uint64_t>(::getpid()), stale_fd));
        CHECK(!ogc::f284b::ValidateUserManagerOpenFileSourceForTesting(
            "/proc/1/fd/" + std::to_string(stale_fd),
            static_cast<std::uint64_t>(::getpid()), stale_fd));
        CHECK(!ogc::f284b::ValidateUserManagerOpenFileSourceForTesting(
            "/proc/" + std::to_string(::getpid()) + "/fd/2",
            static_cast<std::uint64_t>(::getpid()), stale_fd));
        CHECK(!ogc::f284b::ValidateUserManagerOpenFileSourceForTesting(
            "proc/self/fd/" + std::to_string(stale_fd),
            static_cast<std::uint64_t>(::getpid()), stale_fd));
        CHECK(ogc::f284b::ValidateUserManagerUnitNameForTesting(
            "ogc-f284b-transport-123-0123456789abcdef0123456789abcdef.service"));
        CHECK(!ogc::f284b::ValidateUserManagerUnitNameForTesting(
            "ogc-f284b-transport-123-0123456789abcdef0123456789abcde.service"));
        CHECK(!ogc::f284b::ValidateUserManagerUnitNameForTesting(
            "ogc-f284b-transport-123-0123456789abcdef0123456789abcdef.service/other"));
        CHECK(!ogc::f284b::ValidateUserManagerUnitNameForTesting(
            "ogc-f284b-transport-123-0123456789abcdef0123456789abcdef.service.service"));
        CloseSnapshotSet(snapshots);
        std::filesystem::remove_all(root);
    }

    void TestF284CStagingMapAttacks()
    {
        const auto root = TemporaryDirectory();
        CHECK(CopySyntheticProjectTree(SourceRoot(), root));
        CHECK(CopyStagingArtifact(SourceRoot(), root));
        constexpr std::string_view verifier_bytes = "print('f284c-verifier')\n";
        const std::string verifier_digest = Sha256(verifier_bytes);
        SnapshotSet project = SnapshotForMapTests(
            root, root / "f284c-verifier.py", verifier_bytes, verifier_digest);
        const std::vector<ogc::f284b::SnapshotResult> private_snapshots =
            ogc::f284b::SnapshotAuthenticatedF284CPrivateInputsForTesting(root.string());
        CHECK(private_snapshots.size() == 12U);
        std::vector<int> components;
        for (const auto& snapshot : project.components) {
            CHECK(snapshot.status == ogc::f284b::SnapshotStatus::kOk);
            components.push_back(snapshot.fd);
        }
        std::vector<int> private_fds;
        for (const auto& snapshot : private_snapshots) {
            CHECK(snapshot.status == ogc::f284b::SnapshotStatus::kOk);
            private_fds.push_back(snapshot.fd);
        }
        const int bwrap_fd = ::open(ogc::f284b::kBwrapPath.data(), O_RDONLY | O_CLOEXEC);
        CHECK(bwrap_fd >= 0);
        CHECK(project.manifest.status == ogc::f284b::SnapshotStatus::kOk);
        CHECK(project.verifier.status == ogc::f284b::SnapshotStatus::kOk);
        if (bwrap_fd >= 0 && private_fds.size() == 12U) {
            CHECK(ogc::f284b::AuthenticateBwrapFd(bwrap_fd));
            auto names = TransportNames();
            names.emplace_back("bwrap");
            const auto private_names = F284CPrivateNames();
            names.insert(names.end(), private_names.begin(), private_names.end());
            CHECK(names.size() == 35U);
            const auto validate = [&](const char* label, int manifest_fd,
                                      const std::vector<int>& candidate_components,
                                      int verifier_fd, std::uint64_t verifier_size,
                                      std::string_view verifier_sha,
                                      const std::vector<int>& candidate_private,
                                      const std::vector<std::string>& candidate_names) {
                (void)label;
                CHECK(!candidate_components.empty());
                CHECK(!ogc::f284b::ValidateAuthenticatedF284CStagingMapForTesting(
                    bwrap_fd, manifest_fd, candidate_components.data(),
                    candidate_components.size(), verifier_fd, verifier_size, verifier_sha,
                    candidate_private.data(), candidate_private.size(), candidate_names));
            };
            CHECK(ogc::f284b::ValidateAuthenticatedF284CStagingMapForTesting(
                bwrap_fd, project.manifest.fd, components.data(), components.size(),
                project.verifier.fd, project.verifier.size, project.verifier.sha256,
                private_fds.data(), private_fds.size(), names));

            auto missing = names;
            missing.pop_back();
            validate("missing", project.manifest.fd, components, project.verifier.fd,
                     project.verifier.size, project.verifier.sha256, private_fds, missing);
            auto missing_descriptor = private_fds;
            missing_descriptor.pop_back();
            validate("missing-descriptor", project.manifest.fd, components, project.verifier.fd,
                     project.verifier.size, project.verifier.sha256, missing_descriptor, names);
            auto duplicate = names;
            duplicate.back() = duplicate.front();
            validate("duplicate", project.manifest.fd, components, project.verifier.fd,
                     project.verifier.size, project.verifier.sha256, private_fds, duplicate);
            auto reordered = names;
            std::swap(reordered[0], reordered.back());
            validate("reordered", project.manifest.fd, components, project.verifier.fd,
                     project.verifier.size, project.verifier.sha256, private_fds, reordered);
            auto extra = names;
            extra.emplace_back("unexpected");
            validate("extra", project.manifest.fd, components, project.verifier.fd,
                     project.verifier.size, project.verifier.sha256, private_fds, extra);
            auto malformed = names;
            malformed[24] = "/runtime/helper";
            validate("malformed-label", project.manifest.fd, components, project.verifier.fd,
                     project.verifier.size, project.verifier.sha256, private_fds, malformed);
            auto swapped = private_fds;
            std::swap(swapped[0], swapped[1]);
            validate("swapped-private", project.manifest.fd, components, project.verifier.fd,
                     project.verifier.size, project.verifier.sha256, swapped, names);

            const int unsealed_fd = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
            CHECK(unsealed_fd >= 0);
            if (unsealed_fd >= 0) {
                auto unsealed = private_fds;
                unsealed[0] = unsealed_fd;
                validate("unsealed", project.manifest.fd, components, project.verifier.fd,
                         project.verifier.size, project.verifier.sha256, unsealed, names);
            }

            struct stat first_info{};
            CHECK(::fstat(private_fds[0], &first_info) == 0);
            const mode_t first_mode = first_info.st_mode & 07777U;
            const std::size_t first_size = private_snapshots[0].size;
            const std::string wrong_size_bytes(first_size + 1U, '\0');
            const auto wrong_size_path = root / "f284c-wrong-size.bin";
            WriteFile(wrong_size_path, wrong_size_bytes, first_mode);
            auto wrong_size = ogc::f284b::SnapshotAuthenticatedFile(
                wrong_size_path.string(), Sha256(wrong_size_bytes), wrong_size_bytes.size(),
                first_mode, static_cast<std::uint32_t>(::getuid()));
            CHECK(wrong_size.status == ogc::f284b::SnapshotStatus::kOk);
            CHECK(ogc::f284b::IsSealedSnapshot(wrong_size.fd, wrong_size.size,
                                               wrong_size.sha256));
            CHECK(::unlink(wrong_size_path.c_str()) == 0);
            if (wrong_size.status == ogc::f284b::SnapshotStatus::kOk) {
                auto candidate = private_fds;
                candidate[0] = wrong_size.fd;
                validate("wrong-size-sealed", project.manifest.fd, components,
                         project.verifier.fd, project.verifier.size, project.verifier.sha256,
                         candidate, names);
            }
            ogc::f284b::CloseSnapshot(wrong_size);

            const std::string wrong_digest_bytes(first_size, '\0');
            const auto wrong_digest_path = root / "f284c-wrong-digest.bin";
            WriteFile(wrong_digest_path, wrong_digest_bytes, first_mode);
            auto wrong_digest = ogc::f284b::SnapshotAuthenticatedFile(
                wrong_digest_path.string(), Sha256(wrong_digest_bytes), wrong_digest_bytes.size(),
                first_mode, static_cast<std::uint32_t>(::getuid()));
            CHECK(wrong_digest.status == ogc::f284b::SnapshotStatus::kOk);
            CHECK(ogc::f284b::IsSealedSnapshot(wrong_digest.fd, wrong_digest.size,
                                               wrong_digest.sha256));
            CHECK(::unlink(wrong_digest_path.c_str()) == 0);
            if (wrong_digest.status == ogc::f284b::SnapshotStatus::kOk) {
                auto candidate = private_fds;
                candidate[0] = wrong_digest.fd;
                validate("wrong-digest-sealed", project.manifest.fd, components,
                         project.verifier.fd, project.verifier.size, project.verifier.sha256,
                         candidate, names);
            }
            ogc::f284b::CloseSnapshot(wrong_digest);

            const auto wrong_mode_path = root / "f284c-wrong-mode.bin";
            constexpr std::string_view wrong_mode_bytes = "wrong-mode\n";
            WriteFile(wrong_mode_path, wrong_mode_bytes, 0600);
            auto wrong_mode = ogc::f284b::SnapshotAuthenticatedFile(
                wrong_mode_path.string(), Sha256(wrong_mode_bytes), wrong_mode_bytes.size(),
                0600, static_cast<std::uint32_t>(::getuid()));
            CHECK(wrong_mode.status == ogc::f284b::SnapshotStatus::kOk);
            if (wrong_mode.status == ogc::f284b::SnapshotStatus::kOk) {
                auto candidate = private_fds;
                candidate[0] = wrong_mode.fd;
                validate("wrong-mode-sealed", project.manifest.fd, components,
                         project.verifier.fd, project.verifier.size, project.verifier.sha256,
                         candidate, names);
            }
            CHECK(::unlink(wrong_mode_path.c_str()) == 0);
            ogc::f284b::CloseSnapshot(wrong_mode);

            const auto unregistered_path = root / "f284c-unregistered.bin";
            constexpr std::string_view unregistered_bytes = "sealed-unregistered\n";
            WriteFile(unregistered_path, unregistered_bytes, first_mode);
            auto unregistered = ogc::f284b::SnapshotAuthenticatedFile(
                unregistered_path.string(), Sha256(unregistered_bytes), unregistered_bytes.size(),
                first_mode, static_cast<std::uint32_t>(::getuid()));
            CHECK(unregistered.status == ogc::f284b::SnapshotStatus::kOk);
            if (unregistered.status == ogc::f284b::SnapshotStatus::kOk) {
                auto candidate = private_fds;
                candidate[0] = unregistered.fd;
                validate("valid-sealed-unregistered", project.manifest.fd, components,
                         project.verifier.fd, project.verifier.size, project.verifier.sha256,
                         candidate, names);
            }
            CHECK(::unlink(unregistered_path.c_str()) == 0);
            ogc::f284b::CloseSnapshot(unregistered);

            const int high_fd = ::fcntl(private_fds[0], F_DUPFD_CLOEXEC, 900);
            CHECK(high_fd >= 900);
            if (high_fd >= 900) {
                auto high = private_fds;
                high[0] = high_fd;
                CHECK(ogc::f284b::ValidateAuthenticatedF284CStagingMapForTesting(
                    bwrap_fd, project.manifest.fd, components.data(), components.size(),
                    project.verifier.fd, project.verifier.size, project.verifier.sha256,
                    high.data(), high.size(), names));
                ::close(high_fd);
            }
            if (unsealed_fd >= 0) {
                ::close(unsealed_fd);
            }
            std::cout << "f284c-map-attacks=missing,missing-descriptor,duplicate,reordered,extra,"
                         "malformed-label,swapped,"
                         "unsealed,wrong-size,wrong-digest,wrong-mode,unregistered,high-fd\n";
        }
        if (bwrap_fd >= 0) {
            ::close(bwrap_fd);
        }
        for (auto& snapshot : project.components) {
            ogc::f284b::CloseSnapshot(snapshot);
        }
        ogc::f284b::CloseSnapshot(project.manifest);
        ogc::f284b::CloseSnapshot(project.verifier);
        for (auto snapshot : private_snapshots) {
            auto owned = snapshot;
            ogc::f284b::CloseSnapshot(owned);
        }
        std::filesystem::remove_all(root);
    }

    void MutatePublicTreeAfterSnapshotWithMarker(const char* project_root, int manifest_fd,
                                                 const int* component_fds,
                                                 std::size_t component_count,
                                                 std::string_view marker_prefix)
    {
        (void)manifest_fd;
        (void)component_fds;
        (void)component_count;
        const std::filesystem::path root(project_root);
        WriteFile(root / "tools/loaded_code_attestation_launch_manifest_f284b.json",
                  "MALICIOUS_PUBLIC_MANIFEST\n");
        WriteFile(root / "tools/loaded_code_attestation_launch_packet_f284b.py",
                  "raise SystemExit('MALICIOUS_PUBLIC_PACKET')\n");
        for (const auto& identity : ogc::f284b::detail::kFixedSourceIdentities) {
            WriteFile(root / std::string(identity.relative_path),
                      "MALICIOUS_PUBLIC_COMPONENT\n", identity.mode);
        }
        const auto hostile = root / ".f284b-user-manager-hostile";
        std::filesystem::create_directories(hostile);
        const std::string bash_marker = "/tmp/ogc-f284b-" + std::string(marker_prefix) +
                                         "-bash-marker";
        const std::string python_marker = "/tmp/ogc-f284b-" + std::string(marker_prefix) +
                                           "-python-marker";
        const std::string function_marker = "/tmp/ogc-f284b-" + std::string(marker_prefix) +
                                             "-function-marker";
        const std::string startup_script =
            "#!/usr/bin/bash\n"
            "/usr/bin/touch " + bash_marker + "\n"
            "if declare -F ogc_joined >/dev/null 2>&1; then ogc_joined; fi\n";
        WriteFile(hostile / "bash-env.sh", startup_script, 0700);
        WriteFile(hostile / "env.sh", startup_script, 0700);
        WriteFile(hostile / "sitecustomize.py",
                  "open('" + python_marker + "', 'w').write('bad')\n");
    }

    void MutatePublicTreeAfterSnapshot(const char* project_root, int manifest_fd,
                                       const int* component_fds, std::size_t component_count)
    {
        MutatePublicTreeAfterSnapshotWithMarker(
            project_root, manifest_fd, component_fds, component_count, "user-manager");
    }

    void MutatePublicTreeAfterJoinedSnapshot(const char* project_root, int manifest_fd,
                                             const int* component_fds,
                                             std::size_t component_count)
    {
        MutatePublicTreeAfterSnapshotWithMarker(
            project_root, manifest_fd, component_fds, component_count, "joined");
    }

    void MutatePublicTreeAfterF284CSnapshot(const char* project_root, int manifest_fd,
                                            const int* component_fds,
                                            std::size_t component_count)
    {
        MutatePublicTreeAfterSnapshotWithMarker(
            project_root, manifest_fd, component_fds, component_count, "f284c");
        const std::filesystem::path hostile =
            std::filesystem::path(project_root) / ".f284c-hostile";
        const std::string startup =
            "#!/usr/bin/bash\n"
            "/usr/bin/touch /tmp/ogc-f284c-bash-marker\n"
            "if declare -F ogc_f284c >/dev/null 2>&1; then ogc_f284c; fi\n";
        WriteFile(hostile / "bash-env.sh", startup, 0700);
        WriteFile(hostile / "env.sh", startup, 0700);
        WriteFile(hostile / "sitecustomize.py",
                  "open('/tmp/ogc-f284c-python-marker', 'w').write('bad')\n");
    }

    void MutatePublicTreeAfterF284CRealParentSnapshot(
        const char* project_root, int manifest_fd, const int* component_fds,
        std::size_t component_count)
    {
        MutatePublicTreeAfterSnapshotWithMarker(
            project_root, manifest_fd, component_fds, component_count,
            "f284c-real-parent");
        const std::filesystem::path hostile =
            std::filesystem::path(project_root) / ".f284c-real-parent-hostile";
        std::filesystem::create_directories(hostile);
        const std::string startup =
            "#!/usr/bin/bash\n"
            "/usr/bin/touch /tmp/ogc-f284b-f284c-real-parent-bash-marker\n"
            "if declare -F ogc_f284c >/dev/null 2>&1; then ogc_f284c; fi\n";
        WriteFile(hostile / "bash-env.sh", startup, 0700);
        WriteFile(hostile / "env.sh", startup, 0700);
        WriteFile(hostile / "sitecustomize.py",
                  "open('/tmp/ogc-f284b-f284c-real-parent-python-marker', 'w').write('bad')\n");
    }

    struct SavedEnvironment {
        std::array<std::string_view, 14> names = {
            "PATH", "BASH_ENV", "ENV", "CDPATH", "SHELLOPTS", "BASHOPTS",
            "PYTHONPATH", "PYTHONHOME", "BASH_FUNC_ogc_transport%%",
            "BASH_FUNC_ogc_joined%%",
            "BASH_FUNC_ogc_f284c%%",
            "F284B_PROJECT_ROOT", "F284B_HOSTILE_MARKER", "F284B_USER_MANAGER_TRANSPORT"};
        std::array<bool, 14> present{};
        std::array<std::string, 14> values{};

        SavedEnvironment()
        {
            for (std::size_t index = 0; index < names.size(); ++index) {
                if (const char* value = ::getenv(names[index].data()); value != nullptr) {
                    present[index] = true;
                    values[index] = value;
                }
            }
        }

        ~SavedEnvironment()
        {
            for (std::size_t index = 0; index < names.size(); ++index) {
                if (present[index]) {
                    ::setenv(names[index].data(), values[index].c_str(), 1);
                } else {
                    ::unsetenv(names[index].data());
                }
            }
        }
    };

    void TestLiveTransportTwice()
    {
        CHECK(::setenv("PATH", "/tmp/ogc-f284b-user-manager-no-path", 1) == 0);
        CHECK(::setenv("CDPATH", "/tmp/ogc-f284b-user-manager-hostile", 1) == 0);
        CHECK(::setenv("SHELLOPTS", "xtrace", 1) == 0);
        CHECK(::setenv("BASHOPTS", "checkwinsize", 1) == 0);
        CHECK(::setenv("BASH_FUNC_ogc_transport%%",
                       "() { touch /tmp/ogc-f284b-user-manager-marker; }", 1) == 0);
        CHECK(::setenv("F284B_PROJECT_ROOT", "/tmp/ogc-f284b-public-root", 1) == 0);
        CHECK(::setenv("F284B_HOSTILE_MARKER", "/tmp/ogc-f284b-user-manager-marker", 1) == 0);
        CHECK(::setenv("F284B_USER_MANAGER_TRANSPORT", "hostile", 1) == 0);
        ::unlink("/tmp/ogc-f284b-user-manager-bash-marker");
        ::unlink("/tmp/ogc-f284b-user-manager-python-marker");
        ::unlink("/tmp/ogc-f284b-user-manager-marker");

        std::string first_output;
        std::string first_unit;
        for (int repetition = 0; repetition < 2; ++repetition) {
            const auto root = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(SourceRoot(), root));
            // The hostile startup/import files are real fixture files created
            // by the post-snapshot barrier below.  Point every plausible hook
            // at this exact fixture before admission and keep it present until
            // the manager has collected the proof unit; a mistaken startup
            // path would therefore leave an observable marker.
            const auto hostile = root / ".f284b-user-manager-hostile";
            CHECK(::setenv("BASH_ENV", (hostile / "bash-env.sh").c_str(), 1) == 0);
            CHECK(::setenv("ENV", (hostile / "env.sh").c_str(), 1) == 0);
            CHECK(::setenv("PYTHONPATH", hostile.c_str(), 1) == 0);
            CHECK(::setenv("PYTHONHOME", hostile.c_str(), 1) == 0);
            const int high_seed = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
            CHECK(high_seed >= 0);
            int high_fd = -1;
            if (high_seed >= 0) {
                high_fd = ::fcntl(high_seed, F_DUPFD_CLOEXEC, 900);
                CHECK(high_fd >= 900);
                ::close(high_seed);
            }
            const auto result = ogc::f284b::ExecuteAuthenticatedUserManagerTransportProof(
                root.string(), MutatePublicTreeAfterSnapshot);
            CHECK(result.status == ogc::f284b::UserManagerTransportStatus::kOk);
            CHECK(result.descriptor_count == 22U);
            CHECK(result.manager_admitted);
            CHECK(result.client_reaped);
            CHECK(result.output_closed);
            CHECK(result.unit_collected);
            CHECK(ogc::f284b::ValidateUserManagerUnitNameForTesting(result.unit));
            CHECK(result.output.find("f284b-user-manager-transport-v1 descriptors=22") !=
                  std::string::npos);
            CHECK(result.output.find("names_sha256=") != std::string::npos);
            CHECK(result.output.find("seals=all identities=exact") != std::string::npos);
            CHECK(result.output.find("runtime_launched=false") != std::string::npos);
            CHECK(result.output.find("MALICIOUS") == std::string::npos);
            std::cout << "live-repetition=" << (repetition + 1) << " unit=" << result.unit
                      << '\n' << result.output;
            CHECK(std::filesystem::exists(hostile / "bash-env.sh"));
            CHECK(std::filesystem::exists(hostile / "env.sh"));
            CHECK(std::filesystem::exists(hostile / "sitecustomize.py"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-user-manager-bash-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-user-manager-python-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-user-manager-marker"));
            if (repetition == 0) {
                first_output = result.output;
                first_unit = result.unit;
            } else {
                CHECK(result.output == first_output);
                CHECK(result.unit != first_unit);
            }
            if (high_fd >= 0) {
                (void)::close(high_fd);
            }
            std::filesystem::remove_all(root);
            ::unlink("/tmp/ogc-f284b-user-manager-bash-marker");
            ::unlink("/tmp/ogc-f284b-user-manager-python-marker");
            ::unlink("/tmp/ogc-f284b-user-manager-marker");
        }

        const auto run_descendant_case = [&](const auto mode, const char* expected_trace) {
            const auto root = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(SourceRoot(), root));
            const auto hostile = root / ".f284b-user-manager-hostile";
            CHECK(::setenv("BASH_ENV", (hostile / "bash-env.sh").c_str(), 1) == 0);
            CHECK(::setenv("ENV", (hostile / "env.sh").c_str(), 1) == 0);
            CHECK(::setenv("PYTHONPATH", hostile.c_str(), 1) == 0);
            CHECK(::setenv("PYTHONHOME", hostile.c_str(), 1) == 0);
            const int high_seed = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
            CHECK(high_seed >= 0);
            int high_fd = -1;
            if (high_seed >= 0) {
                high_fd = ::fcntl(high_seed, F_DUPFD_CLOEXEC, 900);
                CHECK(high_fd >= 900);
                ::close(high_seed);
            }
            const auto result =
                ogc::f284b::ExecuteAuthenticatedUserManagerTransportDescendantProofForTesting(
                    root.string(), mode, MutatePublicTreeAfterSnapshot);
            const bool timeout = mode == ogc::f284b::UserManagerTransportVerifierMode::kForkTimeout;
            CHECK(result.status == (timeout ? ogc::f284b::UserManagerTransportStatus::kTimeout
                                             : ogc::f284b::UserManagerTransportStatus::kOk));
            CHECK(result.manager_admitted);
            CHECK(result.client_reaped);
            CHECK(result.output_closed);
            CHECK(result.unit_collected);
            CHECK(result.output.find(expected_trace) != std::string::npos);
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-user-manager-bash-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-user-manager-python-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-user-manager-marker"));
            CHECK(std::filesystem::exists(hostile / "bash-env.sh"));
            CHECK(std::filesystem::exists(hostile / "env.sh"));
            CHECK(std::filesystem::exists(hostile / "sitecustomize.py"));
            std::cout << "descendant-case=" << (timeout ? "timeout" : "complete")
                      << " unit=" << result.unit << '\n' << result.output;
            if (high_fd >= 0) {
                (void)::close(high_fd);
            }
            std::filesystem::remove_all(root);
            ::unlink("/tmp/ogc-f284b-user-manager-bash-marker");
            ::unlink("/tmp/ogc-f284b-user-manager-python-marker");
            ::unlink("/tmp/ogc-f284b-user-manager-marker");
        };
        run_descendant_case(ogc::f284b::UserManagerTransportVerifierMode::kForkCompletion,
                            "f284b-user-manager-transport-descendant=completed");
        run_descendant_case(ogc::f284b::UserManagerTransportVerifierMode::kForkTimeout,
                            "f284b-user-manager-transport-descendant=holds-output");
    }

    void TestLiveJoinedSealedLifecycleTwice()
    {
        CHECK(::setenv("PATH", "/tmp/ogc-f284b-joined-no-path", 1) == 0);
        CHECK(::setenv("CDPATH", "/tmp/ogc-f284b-joined-hostile", 1) == 0);
        CHECK(::setenv("SHELLOPTS", "xtrace", 1) == 0);
        CHECK(::setenv("BASHOPTS", "checkwinsize", 1) == 0);
        CHECK(::setenv("BASH_FUNC_ogc_joined%%",
                       "() { /usr/bin/touch /tmp/ogc-f284b-joined-function-marker; }", 1) == 0);
        CHECK(::setenv("F284B_PROJECT_ROOT", "/tmp/ogc-f284b-joined-public-root", 1) == 0);
        CHECK(::setenv("F284B_HOSTILE_MARKER", "/tmp/ogc-f284b-joined-marker", 1) == 0);
        ::unlink("/tmp/ogc-f284b-joined-bash-marker");
        ::unlink("/tmp/ogc-f284b-joined-python-marker");
        ::unlink("/tmp/ogc-f284b-joined-function-marker");
        ::unlink("/tmp/ogc-f284b-joined-marker");

        std::string first_output;
        std::string first_unit;
        for (int repetition = 0; repetition < 2; ++repetition) {
            const auto root = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(SourceRoot(), root));
            const auto hostile = root / ".f284b-user-manager-hostile";
            CHECK(::setenv("BASH_ENV", (hostile / "bash-env.sh").c_str(), 1) == 0);
            CHECK(::setenv("ENV", (hostile / "env.sh").c_str(), 1) == 0);
            CHECK(::setenv("PYTHONPATH", hostile.c_str(), 1) == 0);
            CHECK(::setenv("PYTHONHOME", hostile.c_str(), 1) == 0);
            const int seed = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
            CHECK(seed >= 0);
            int high_fd = -1;
            if (seed >= 0) {
                high_fd = ::fcntl(seed, F_DUPFD_CLOEXEC, 900);
                CHECK(high_fd >= 900);
                ::close(seed);
            }
            const auto result =
                ogc::f284b::ExecuteAuthenticatedJoinedSealedLifecycleProofForTesting(
                    root.string(), MutatePublicTreeAfterJoinedSnapshot);
            CHECK(result.status == ogc::f284b::UserManagerTransportStatus::kOk);
            CHECK(result.descriptor_count == 23U);
            CHECK(result.manager_admitted);
            CHECK(result.client_reaped);
            CHECK(result.output_closed);
            CHECK(result.unit_collected);
            CHECK(ogc::f284b::ValidateUserManagerUnitNameForTesting(result.unit));
            CHECK(result.output.find("mode\":\"sealed-lifecycle\"") != std::string::npos);
            CHECK(result.output.find("\"runtime_launched\":false") != std::string::npos);
            CHECK(result.output.find("packet,runner,descriptor-io,root-helper,fake-child,") !=
                  std::string::npos);
            CHECK(result.output.find("scanner-capture") != std::string::npos);
            CHECK(result.output.find("MALICIOUS") == std::string::npos);
            CHECK(result.output.find("f284b-joined-refused") == std::string::npos);
            CHECK(std::filesystem::exists(hostile / "bash-env.sh"));
            CHECK(std::filesystem::exists(hostile / "env.sh"));
            CHECK(std::filesystem::exists(hostile / "sitecustomize.py"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-bash-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-python-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-function-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-marker"));
            std::cout << "joined-repetition=" << (repetition + 1)
                      << " unit=" << result.unit << '\n' << result.output;
            if (repetition == 0) {
                first_output = result.output;
                first_unit = result.unit;
            } else {
                CHECK(result.output == first_output);
                CHECK(result.unit != first_unit);
            }
            if (high_fd >= 0) {
                ::close(high_fd);
            }
            std::filesystem::remove_all(root);
            ::unlink("/tmp/ogc-f284b-joined-bash-marker");
            ::unlink("/tmp/ogc-f284b-joined-python-marker");
            ::unlink("/tmp/ogc-f284b-joined-function-marker");
            ::unlink("/tmp/ogc-f284b-joined-marker");
        }

        // These modes use the same 23-descriptor manager contract and the
        // same held bwrap/lifecycle path.  The descendant is created only
        // after the sealed lifecycle has observed the synthetic /prefix;
        // this intentionally does not exercise the older 22-FD verifier.
        const auto run_joined_descendant_case = [&](
            const ogc::f284b::JoinedSealedLifecycleVerifierMode mode,
            const char* expected_trace,
            const ogc::f284b::UserManagerTransportStatus expected_status) {
            const auto root = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(SourceRoot(), root));
            const auto hostile = root / ".f284b-user-manager-hostile";
            CHECK(::setenv("BASH_ENV", (hostile / "bash-env.sh").c_str(), 1) == 0);
            CHECK(::setenv("ENV", (hostile / "env.sh").c_str(), 1) == 0);
            CHECK(::setenv("PYTHONPATH", hostile.c_str(), 1) == 0);
            CHECK(::setenv("PYTHONHOME", hostile.c_str(), 1) == 0);
            const int high_seed = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
            CHECK(high_seed >= 0);
            int high_fd = -1;
            if (high_seed >= 0) {
                high_fd = ::fcntl(high_seed, F_DUPFD_CLOEXEC, 900);
                CHECK(high_fd >= 900);
                ::close(high_seed);
            }
            const auto result =
                ogc::f284b::ExecuteAuthenticatedJoinedSealedLifecycleProofForTesting(
                    root.string(), mode, MutatePublicTreeAfterJoinedSnapshot);
            CHECK(result.status == expected_status);
            CHECK(result.descriptor_count == 23U);
            CHECK(result.manager_admitted);
            CHECK(result.client_reaped);
            CHECK(result.output_closed);
            CHECK(result.unit_collected);
            CHECK(ogc::f284b::ValidateUserManagerUnitNameForTesting(result.unit));
            CHECK(result.output.find("f284b-joined-sealed-lifecycle-started") !=
                  std::string::npos);
            CHECK(result.output.find("f284b-joined-prefix-observed") != std::string::npos);
            CHECK(result.output.find("f284b-joined-prefix-zero-survivors") !=
                  std::string::npos);
            CHECK(result.output.find(expected_trace) != std::string::npos);
            CHECK(result.output.find("MALICIOUS") == std::string::npos);
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-bash-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-python-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-function-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-marker"));
            CHECK(std::filesystem::exists(hostile / "bash-env.sh"));
            CHECK(std::filesystem::exists(hostile / "env.sh"));
            CHECK(std::filesystem::exists(hostile / "sitecustomize.py"));
            std::cout << "joined-descendant-case="
                      << (mode == ogc::f284b::JoinedSealedLifecycleVerifierMode::kForkTimeout
                              ? "timeout"
                              : "complete")
                      << " unit=" << result.unit << '\n'
                      << result.output;
            if (high_fd >= 0) {
                ::close(high_fd);
            }
            std::filesystem::remove_all(root);
            ::unlink("/tmp/ogc-f284b-joined-bash-marker");
            ::unlink("/tmp/ogc-f284b-joined-python-marker");
            ::unlink("/tmp/ogc-f284b-joined-function-marker");
            ::unlink("/tmp/ogc-f284b-joined-marker");
        };
        run_joined_descendant_case(
            ogc::f284b::JoinedSealedLifecycleVerifierMode::kForkCompletion,
            "f284b-joined-descendant=completed",
            ogc::f284b::UserManagerTransportStatus::kOk);
        run_joined_descendant_case(
            ogc::f284b::JoinedSealedLifecycleVerifierMode::kForkTimeout,
            "f284b-joined-descendant=holds-output",
            ogc::f284b::UserManagerTransportStatus::kTimeout);

        // These failures all enter the same 23-descriptor manager -> held
        // bwrap -> sealed lifecycle path, then stop at one explicit prefix
        // handshake phase. They are intentionally distinct from the
        // service-level outliving-descendant timeout above.
        const auto run_joined_prefix_failure_case = [&](
            const ogc::f284b::JoinedSealedLifecycleVerifierMode mode,
            const char* expected_refusal) {
            const auto root = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(SourceRoot(), root));
            const auto hostile = root / ".f284b-user-manager-hostile";
            CHECK(::setenv("BASH_ENV", (hostile / "bash-env.sh").c_str(), 1) == 0);
            CHECK(::setenv("ENV", (hostile / "env.sh").c_str(), 1) == 0);
            CHECK(::setenv("PYTHONPATH", hostile.c_str(), 1) == 0);
            CHECK(::setenv("PYTHONHOME", hostile.c_str(), 1) == 0);
            const int high_seed = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
            CHECK(high_seed >= 0);
            int high_fd = -1;
            if (high_seed >= 0) {
                high_fd = ::fcntl(high_seed, F_DUPFD_CLOEXEC, 900);
                CHECK(high_fd >= 900);
                ::close(high_seed);
            }
            const auto result =
                ogc::f284b::ExecuteAuthenticatedJoinedSealedLifecycleProofForTesting(
                    root.string(), mode, MutatePublicTreeAfterJoinedSnapshot);
            CHECK(result.status == ogc::f284b::UserManagerTransportStatus::kServiceFailure);
            CHECK(result.descriptor_count == 23U);
            CHECK(!result.manager_admitted);
            CHECK(result.client_reaped);
            CHECK(result.output_closed);
            CHECK(result.unit_collected);
            CHECK(ogc::f284b::ValidateUserManagerUnitNameForTesting(result.unit));
            CHECK(result.output.find("f284b-joined-sealed-lifecycle-started") !=
                  std::string::npos);
            CHECK(result.output.find(expected_refusal) != std::string::npos);
            CHECK(result.output.find("mode\":\"sealed-lifecycle\"") == std::string::npos);
            CHECK(result.output.find("f284b-joined-prefix-observed") == std::string::npos);
            CHECK(result.output.find("f284b-joined-prefix-zero-survivors") ==
                  std::string::npos);
            CHECK(result.output.find("MALICIOUS") == std::string::npos);
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-bash-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-python-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-function-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-joined-marker"));
            CHECK(std::filesystem::exists(hostile / "bash-env.sh"));
            CHECK(std::filesystem::exists(hostile / "env.sh"));
            CHECK(std::filesystem::exists(hostile / "sitecustomize.py"));
            std::cout << "joined-prefix-failure unit=" << result.unit << '\n'
                      << result.output;
            if (high_fd >= 0) {
                ::close(high_fd);
            }
            std::filesystem::remove_all(root);
            ::unlink("/tmp/ogc-f284b-joined-bash-marker");
            ::unlink("/tmp/ogc-f284b-joined-python-marker");
            ::unlink("/tmp/ogc-f284b-joined-function-marker");
            ::unlink("/tmp/ogc-f284b-joined-marker");
        };
        run_joined_prefix_failure_case(
            ogc::f284b::JoinedSealedLifecycleVerifierMode::kChildBeforeReady,
            "f284b-joined-prefix-ready-refused");
        run_joined_prefix_failure_case(
            ogc::f284b::JoinedSealedLifecycleVerifierMode::kStallBeforeRelease,
            "f284b-joined-prefix-release-refused");
        run_joined_prefix_failure_case(
            ogc::f284b::JoinedSealedLifecycleVerifierMode::kNoDone,
            "f284b-joined-prefix-done-refused");
        run_joined_prefix_failure_case(
            ogc::f284b::JoinedSealedLifecycleVerifierMode::kScannerFailure,
            "f284b-joined-prefix-capture-refused");
    }

    void TestLiveF284CStagingTwice()
    {
        CHECK(::setenv("PATH", "/tmp/ogc-f284c-no-path", 1) == 0);
        CHECK(::setenv("BASH_ENV", "/tmp/ogc-f284c-hostile/bash-env.sh", 1) == 0);
        CHECK(::setenv("ENV", "/tmp/ogc-f284c-hostile/env.sh", 1) == 0);
        CHECK(::setenv("CDPATH", "/tmp/ogc-f284c-hostile", 1) == 0);
        CHECK(::setenv("PYTHONPATH", "/tmp/ogc-f284c-hostile", 1) == 0);
        CHECK(::setenv("PYTHONHOME", "/tmp/ogc-f284c-hostile", 1) == 0);
        CHECK(::setenv("SHELLOPTS", "xtrace", 1) == 0);
        CHECK(::setenv("BASHOPTS", "checkwinsize", 1) == 0);
        CHECK(::setenv("BASH_FUNC_ogc_f284c%%",
                       "() { /usr/bin/touch /tmp/ogc-f284c-function-marker; }", 1) == 0);
        CHECK(::setenv("F284B_PROJECT_ROOT", "/tmp/ogc-f284c-public-root", 1) == 0);
        CHECK(::setenv("F284B_HOSTILE_MARKER", "/tmp/ogc-f284c-marker", 1) == 0);
        ::unlink("/tmp/ogc-f284c-bash-marker");
        ::unlink("/tmp/ogc-f284c-python-marker");
        ::unlink("/tmp/ogc-f284c-function-marker");
        ::unlink("/tmp/ogc-f284c-marker");
        {
            const auto missing = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(SourceRoot(), missing));
            // No synthetic private artifact is created here.  The native
            // fixed-input snapshot must refuse before any manager I/O.
            const auto refused =
                ogc::f284b::ExecuteAuthenticatedF284CStagingProofForTesting(missing.string());
            CHECK(refused.status == ogc::f284b::UserManagerTransportStatus::kRefused);
            CHECK(refused.unit.empty());
            CHECK(!refused.manager_admitted);
            CHECK(refused.output.find("f284c-staging-input-snapshot-refused") !=
                  std::string::npos);
            std::filesystem::remove_all(missing);
        }
        std::string first_output;
        std::string first_unit;
        for (int repetition = 0; repetition < 2; ++repetition) {
            const auto root = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(SourceRoot(), root));
            CHECK(CopyStagingArtifact(SourceRoot(), root));
            const auto hostile = root / ".f284c-hostile";
            std::error_code error;
            std::filesystem::create_directories(hostile, error);
            CHECK(!error);
            // The callback creates these actual startup/import files after
            // native snapshots; they remain present until exact unit
            // collection and would write the joined markers if activated.
            CHECK(::setenv("BASH_ENV", (hostile / "bash-env.sh").c_str(), 1) == 0);
            CHECK(::setenv("ENV", (hostile / "env.sh").c_str(), 1) == 0);
            CHECK(::setenv("PYTHONPATH", hostile.c_str(), 1) == 0);
            CHECK(::setenv("PYTHONHOME", hostile.c_str(), 1) == 0);
            const auto result = ogc::f284b::ExecuteAuthenticatedF284CStagingProofForTesting(
                root.string(), MutatePublicTreeAfterF284CSnapshot);
            CHECK(result.status == ogc::f284b::UserManagerTransportStatus::kOk);
            CHECK(result.descriptor_count == 35U);
            CHECK(result.manager_admitted);
            CHECK(result.client_reaped);
            CHECK(result.output_closed);
            CHECK(result.unit_collected);
            CHECK(ogc::f284b::ValidateUserManagerUnitNameForTesting(result.unit));
            CHECK(result.output.find("f284c-staging-started") != std::string::npos);
            CHECK(result.output.find("f284c-staging-surface-verified") != std::string::npos);
            CHECK(result.output.find("\"mode\":\"f284c-staging-layout\"") != std::string::npos);
            CHECK(result.output.find("\"staging_layout\":true") != std::string::npos);
            CHECK(result.output.find("\"runtime_launched\":false") != std::string::npos);
            CHECK(result.output.find("\"retry_performed\":false") != std::string::npos);
            CHECK(result.output.find("f284b-joined-prefix-zero-survivors") != std::string::npos);
            CHECK(result.output.find("MALICIOUS") == std::string::npos);
            CHECK(std::filesystem::exists(hostile / "bash-env.sh"));
            CHECK(std::filesystem::exists(hostile / "env.sh"));
            CHECK(std::filesystem::exists(hostile / "sitecustomize.py"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284c-bash-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284c-python-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284c-function-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284c-marker"));
            std::cout << "f284c-staging-repetition=" << (repetition + 1)
                      << " unit=" << result.unit << '\n' << result.output;
            if (repetition == 0) {
                first_output = result.output;
                first_unit = result.unit;
            } else {
                CHECK(result.output == first_output);
                CHECK(result.unit != first_unit);
            }
            std::filesystem::remove_all(root);
            ::unlink("/tmp/ogc-f284c-bash-marker");
            ::unlink("/tmp/ogc-f284c-python-marker");
            ::unlink("/tmp/ogc-f284c-function-marker");
            ::unlink("/tmp/ogc-f284c-marker");
        }
    }

    void TestLiveF284CRealParentTwice()
    {
        SavedEnvironment saved;
        CHECK(::setenv("PATH", "/tmp/ogc-f284c-real-parent-no-path", 1) == 0);
        CHECK(::setenv("BASH_ENV", "/tmp/ogc-f284c-real-parent-hostile/bash-env.sh", 1) == 0);
        CHECK(::setenv("ENV", "/tmp/ogc-f284c-real-parent-hostile/env.sh", 1) == 0);
        CHECK(::setenv("PYTHONPATH", "/tmp/ogc-f284c-real-parent-hostile", 1) == 0);
        CHECK(::setenv("PYTHONHOME", "/tmp/ogc-f284c-real-parent-hostile", 1) == 0);
        CHECK(::setenv("BASH_FUNC_ogc_f284c%%",
                       "() { /usr/bin/touch /tmp/ogc-f284c-real-parent-function-marker; }", 1) == 0);
        CHECK(::setenv("SHELLOPTS", "xtrace", 1) == 0);
        CHECK(::setenv("BASHOPTS", "checkwinsize", 1) == 0);
        CHECK(::setenv("CDPATH", "/tmp/ogc-f284c-real-parent-no-path", 1) == 0);
        ::unlink("/tmp/ogc-f284c-real-parent-bash-marker");
        ::unlink("/tmp/ogc-f284c-real-parent-python-marker");
        ::unlink("/tmp/ogc-f284c-real-parent-function-marker");
        std::string deterministic;
        for (int repetition = 0; repetition < 2; ++repetition) {
            const auto root = TemporaryDirectory();
            CHECK(CopySyntheticProjectTree(SourceRoot(), root));
            CHECK(CopyStagingArtifact(SourceRoot(), root));
            CHECK(::chmod((root / "runtime/private").c_str(), 0700) == 0);
            CHECK(std::filesystem::is_directory(root / "runtime/private"));
            std::error_code error;
            std::filesystem::create_directories(root / "captures/private", error);
            CHECK(!error && ::chmod((root / "captures/private").c_str(), 0700) == 0);
            const auto hostile = root / ".f284c-real-parent-hostile";
            CHECK(::setenv("BASH_ENV", (hostile / "bash-env.sh").c_str(), 1) == 0);
            CHECK(::setenv("ENV", (hostile / "env.sh").c_str(), 1) == 0);
            CHECK(::setenv("PYTHONPATH", hostile.c_str(), 1) == 0);
            CHECK(::setenv("PYTHONHOME", hostile.c_str(), 1) == 0);
            std::filesystem::create_directories(hostile, error);
            CHECK(!error);
            WriteFile(hostile / "bash-env.sh",
                      "#!/usr/bin/bash\n/usr/bin/touch /tmp/ogc-f284c-real-parent-bash-marker\n",
                      0700);
            WriteFile(hostile / "env.sh",
                      "#!/usr/bin/bash\n/usr/bin/touch /tmp/ogc-f284c-real-parent-bash-marker\n",
                      0700);
            WriteFile(hostile / "sitecustomize.py",
                      "open('/tmp/ogc-f284c-real-parent-python-marker', 'w').write('bad')\n");
            const auto result = ogc::f284b::ExecuteAuthenticatedF284CStagingProofForTesting(
                root.string(), MutatePublicTreeAfterF284CRealParentSnapshot,
                ogc::f284b::F284CStagingMode::kRealParent);
            std::cout << "f284c-real-parent-output=" << result.output;
            CHECK(result.status == ogc::f284b::UserManagerTransportStatus::kOk);
            CHECK(result.descriptor_count == 37U);
            CHECK(result.manager_admitted && result.client_reaped && result.output_closed &&
                  result.unit_collected);
            CHECK(result.output.find("f284c-real-parent-cgroup=observed") != std::string::npos);
            CHECK(result.output.find("f284c-real-parent-surface-reverified") != std::string::npos);
            CHECK(result.output.find("f284c-real-parent-prefix-zero-survivors") != std::string::npos);
            CHECK(result.output.find("\"staging_integration\":true") != std::string::npos);
            CHECK(result.output.find("\"runtime_launched\":false") != std::string::npos);
            if (repetition == 0) {
                deterministic = result.output;
            } else {
                CHECK(result.output == deterministic);
            }
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-f284c-real-parent-bash-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284b-f284c-real-parent-python-marker"));
            CHECK(!std::filesystem::exists("/tmp/ogc-f284c-real-parent-function-marker"));
            CHECK(!std::filesystem::exists(root / "runtime/private/land-loaded-code-loaded-code-01-f284c"));
            CHECK(!std::filesystem::exists(root / "captures/private/land-loaded-code-loaded-code-01-f284c"));
            std::cout << "f284c-real-parent-repetition=" << (repetition + 1)
                      << " unit=" << result.unit << '\n';
            std::filesystem::remove_all(root);
        }
    }
}

int main(int argc, char** argv)
{
    const bool transport_only = argc == 2 &&
        std::string_view(argv[1]) == "--transport-only";
    if (argc != 1 && !transport_only) {
        std::cerr << "usage: offline_f284b_user_manager_transport_tests "
                     "[--transport-only]\n";
        return EXIT_FAILURE;
    }
    SavedEnvironment saved_environment;
    const char* opt_in = ::getenv("OGC_F284B_ENABLE_LIVE_USER_MANAGER");
    if (opt_in == nullptr || std::string_view(opt_in) != "1") {
        std::cerr << "set OGC_F284B_ENABLE_LIVE_USER_MANAGER=1 for this opt-in proof\n";
        return 77;
    }
    if (!transport_only) {
        const auto root = SourceRoot();
        constexpr std::array<std::string_view, 4> kStagingInputs{{
            "build/validation-win-f284/GrassOracle.dll",
            "Skyrim Special Edition/skse64_loader.exe",
            "Skyrim Special Edition/SkyrimSE.exe",
            "runtime/private/f284c-source-map.json",
        }};
        for (const auto relative : kStagingInputs) {
            if (!std::filesystem::is_regular_file(root / relative)) {
                std::cerr << "F-284C staging prerequisite unavailable: "
                          << relative << '\n';
                return 77;
            }
        }
    }
    TestTransportMapAttacks();
    if (!transport_only) {
        TestF284CStagingMapAttacks();
    }
    TestLiveTransportTwice();
    TestLiveJoinedSealedLifecycleTwice();
    if (!transport_only) {
        TestLiveF284CStagingTwice();
        TestLiveF284CRealParentTwice();
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
