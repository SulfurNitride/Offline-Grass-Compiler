#include "ogc/PrivateOutput.h"

#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    std::string Read(const std::filesystem::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        return { std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>() };
    }

    bool HasTemporary(const std::filesystem::path& directory)
    {
        for (const auto& entry : std::filesystem::directory_iterator(directory)) {
            if (entry.path().filename().string().find(".ogc-tmp-") !=
                std::string::npos) {
                return true;
            }
        }
        return false;
    }
}

int main()
{
    // These synthetic filesystem tests establish pre-existing collision and
    // normal same-directory replacement behavior. They do not claim that a
    // path-based writer can defeat concurrent namespace mutation; production
    // callers must control and trust the target directory.
    const auto root = std::filesystem::temp_directory_path() /
        ("ogc-private-output-tests-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    const auto first = root / "legacy.jsonl";
    const auto second = root / "references.jsonl";
    const auto placement = root / "placement.jsonl";
    std::string error;
    Require(
        !ogc::ValidatePrivateOutputPaths(
            first,
            root / "./legacy.jsonl",
            error),
        "lexical aliases are rejected");
    Require(
        !ogc::ValidatePrivateOutputPaths(first, first, error),
        "identical private outputs are rejected");

    {
        std::ofstream(first) << "old";
        std::filesystem::create_hard_link(first, root / "hardlink.jsonl");
        Require(
            !ogc::ValidatePrivateOutputPaths(
                first, root / "hardlink.jsonl", error),
            "hardlink aliases are rejected");
    }
    {
        std::error_code symlinkError;
        std::filesystem::create_symlink(
            first, root / "symlink.jsonl", symlinkError);
        if (!symlinkError) {
            Require(
                !ogc::ValidatePrivateOutputPaths(
                    first, root / "symlink.jsonl", error),
                "symlink aliases are rejected");
        }
    }

    Require(
        ogc::ValidatePrivateOutputPaths(first, second, error),
        "distinct private outputs are accepted");
    Require(
        ogc::ValidatePrivateOutputPaths(
            first, second, placement, error),
        "three distinct private outputs are accepted");
    Require(
        !ogc::ValidatePrivateOutputPaths(
            first, second, root / "./legacy.jsonl", error),
        "third private output lexical alias is rejected");
    {
        Require(
            !ogc::ValidatePrivateOutputPaths(
                first, second, root / "hardlink.jsonl", error),
            "third private output hardlink alias is rejected");
    }
    {
        std::error_code thirdSymlinkError;
        std::filesystem::create_symlink(
            first, root / "placement-symlink.jsonl", thirdSymlinkError);
        if (!thirdSymlinkError) {
            Require(
                !ogc::ValidatePrivateOutputPaths(
                    first, second, root / "placement-symlink.jsonl", error),
                "third private output symlink alias is rejected");
        }
    }
    Require(
        ogc::WriteAtomicPrivateFile(first, "new", error),
        "atomic private output succeeds");
    Require(Read(first) == "new" && !HasTemporary(root),
        "normal same-directory replacement leaves exact bytes and no temporary file");

    const auto collisionTarget = root / "collision-target.jsonl";
    const auto existingCandidate = root / "candidate-existing.tmp";
    const auto usableCandidate = root / "candidate-usable.tmp";
    std::ofstream(collisionTarget) << "preserve";
    std::ofstream(existingCandidate) << "candidate-preserve";
    const std::array collisionCandidates{
        existingCandidate, usableCandidate };
    Require(
        ogc::detail::WriteAtomicPrivateFileWithCandidates(
            collisionTarget, "replacement", collisionCandidates, error),
        "existing temporary collision retries without precheck truncation");
    Require(
        Read(existingCandidate) == "candidate-preserve" &&
            Read(collisionTarget) == "replacement" &&
            !std::filesystem::exists(usableCandidate) && !HasTemporary(root),
        "exclusive collision retry preserves colliding file and cleans candidate");

    const auto protectedTarget = root / "symlink-protected.jsonl";
    const auto symlinkCandidate = root / "candidate-symlink.tmp";
    const auto symlinkUsableCandidate = root / "candidate-symlink-usable.tmp";
    std::ofstream(protectedTarget) << "protected";
    std::error_code symlinkCollisionError;
    std::filesystem::create_symlink(
        protectedTarget, symlinkCandidate, symlinkCollisionError);
    if (!symlinkCollisionError) {
        std::ofstream(collisionTarget) << "preserve-symlink";
        const std::array symlinkCandidates{
            symlinkCandidate, symlinkUsableCandidate };
        Require(
            ogc::detail::WriteAtomicPrivateFileWithCandidates(
                collisionTarget, "replacement-symlink", symlinkCandidates,
                error),
            "symlink temporary collision retries without following it");
        Require(
            std::filesystem::is_symlink(symlinkCandidate) &&
                Read(protectedTarget) == "protected" &&
                Read(collisionTarget) == "replacement-symlink" &&
                !std::filesystem::exists(symlinkUsableCandidate) &&
                !HasTemporary(root),
            "exclusive symlink collision preserves link target and output");

        std::ofstream(collisionTarget) << "preserve-all-collisions";
        std::ofstream(symlinkUsableCandidate) << "second-candidate-preserve";
        Require(
            !ogc::detail::WriteAtomicPrivateFileWithCandidates(
                collisionTarget, "must-not-replace", symlinkCandidates, error),
            "all deterministic temporary collisions fail closed");
        Require(
            Read(collisionTarget) == "preserve-all-collisions" &&
                Read(protectedTarget) == "protected" &&
                std::filesystem::is_symlink(symlinkCandidate) &&
                !HasTemporary(root),
            "collision exhaustion preserves target, link, and no orphan temp");
    }

    const auto failureTarget = root / "failure-target";
    std::filesystem::create_directory(failureTarget);
    Require(
        !ogc::WriteAtomicPrivateFile(failureTarget, "must-not-replace", error),
        "replacement failure is reported");
    Require(
        std::filesystem::is_directory(failureTarget) && !HasTemporary(root),
        "replacement failure preserves target and cleans temporary output");

    std::error_code cleanupError;
    std::filesystem::remove_all(root, cleanupError);
    std::cout << "PrivateOutputTests: all tests passed\n";
}
