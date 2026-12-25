// Writes archives of Fallout 3 and New Vegas (version 104) and of Oblivion (103).
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    // The number by which the games find a folder, or a file with its extension:
    // lower case, with backslashes.
    std::uint64_t BsaHash(std::string_view stem, std::string_view extension = {});

    // Packs all files below `folder` into `<name> - Meshes.bsa` and `<name> - Textures.bsa`,
    // compressed, and deletes them there, with the folders that get empty. Files of which
    // `keep` is true, with a path such as `meshes\\a.nif`, stay where they are. Above `most` bytes a second one is begun, with
    // " 2" before its extension: the games cannot read far into large ones. The same files
    // give the same bytes with any number of threads, and in the releases for Linux and Windows,
    // which have the same zlib. Another zlib, such as zlib-ng, packs otherwise. Returns the archives. Throws
    // std::runtime_error.
    std::vector<std::filesystem::path> PackBsa(const std::filesystem::path& folder, const std::filesystem::path& name,
        std::uint32_t version, unsigned threads, const std::function<bool(const std::string&)>& keep = {}, std::uint64_t most = 1'900'000'000);
}
