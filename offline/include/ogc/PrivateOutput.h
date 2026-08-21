#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace ogc
{
    // Validates that optional private outputs do not resolve to the same
    // lexical, symlink, or hardlink target. Empty optional values are valid.
    [[nodiscard]] bool ValidatePrivateOutputPaths(
        const std::optional<std::filesystem::path>& legacy,
        const std::optional<std::filesystem::path>& references,
        std::string& error);

    [[nodiscard]] bool ValidatePrivateOutputPaths(
        const std::optional<std::filesystem::path>& legacy,
        const std::optional<std::filesystem::path>& references,
        const std::optional<std::filesystem::path>& placement,
        std::string& error);

    // Requires the caller to place `target` in a caller-controlled directory
    // that is not writable or namespace-mutated by untrusted concurrent
    // actors. The implementation cannot portably hold a directory handle
    // through replacement. Under that trust precondition, it writes bytes to
    // an exclusively-created sibling temporary file, flushes its file data,
    // closes it, then atomically replaces the requested target in the same
    // directory. Pre-existing collisions/symlinks cannot be opened; existing
    // targets remain untouched when temporary creation, writing, closing, or
    // replacement fails, absent external namespace mutation. POSIX uses
    // mode 0600 and fsync. Windows uses the process default/inherited DACL,
    // FlushFileBuffers, and WRITE_THROUGH; directory-entry durability and
    // post-create attacker-race resistance are not claimed.
    [[nodiscard]] bool WriteAtomicPrivateFile(
        const std::filesystem::path& target,
        std::string_view bytes,
        std::string& error);

    namespace detail
    {
        // Deterministic candidate-name seam used by synthetic filesystem
        // tests. Production callers use WriteAtomicPrivateFile; every
        // candidate is still opened exclusively and never prechecked.
        [[nodiscard]] bool WriteAtomicPrivateFileWithCandidates(
            const std::filesystem::path& target,
            std::string_view bytes,
            std::span<const std::filesystem::path> candidates,
            std::string& error);
    }
}
