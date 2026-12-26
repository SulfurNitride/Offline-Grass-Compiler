#include "ogc/assets/AssetProvider.h"
#include "ogc/assets/BsaWriter.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>

using namespace ogc;
namespace fs = std::filesystem;

namespace
{
    int failures = 0;

    void Check(bool good, const char* what)
    {
        if (!good) {
            std::fprintf(stderr, "FAILED: %s\n", what);
            ++failures;
        }
    }

    std::string Text(const fs::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        return { std::istreambuf_iterator<char>(in), {} };
    }

    std::vector<fs::path> Pack(const fs::path& root, const std::map<std::string, std::string>& files, unsigned threads, std::uint64_t most)
    {
        fs::remove_all(root);
        for (const auto& [path, data] : files) {
            fs::create_directories((root / "in" / path).parent_path());
            std::ofstream(root / "in" / path, std::ios::binary) << data;
        }
        return PackBsa(root / "in", root / "Far", 104, threads, [](const std::string& path) { return path == "meshes\\landscape\\lod\\world1\\kept.nif"; }, most);
    }
}

int main()
{
    // As in "Fallout - Textures2.bsa".

    Check(BsaHash("noisemap", ".dds") == 0x4FAA89C66E08E1F0u, "hash of a texture");

    const auto root = fs::temp_directory_path() / "ogc-bsa-writer-test";
    std::map<std::string, std::string> files;
    for (int i = 0; i < 40; ++i) {
        std::string data(std::size_t(1000 + i * 37), char('a' + i % 5));
        std::uint32_t random = std::uint32_t(i) + 1;
        for (auto& c : data) c = char((random = random * 1664525u + 1013904223u) >> 24);
        files["Meshes/Landscape/LOD/World" + std::to_string(i % 3) + "/Tile" + std::to_string(i) + ".NIF"] = data;
    }
    files["Textures/landscape/one.dds"] = std::string(5000, 'x');
    files["readme.txt"] = "not packed";
    files["Meshes/Landscape/LOD/World1/Kept.NIF"] = "stays loose";

    const auto archives = Pack(root, files, 1, 20'000);
    Check(archives.size() > 3 && archives.back().filename() == "Far - Textures.bsa" &&
        archives[1].filename() == "Far - Meshes 2.bsa", "several archives when they get too large");
    std::size_t found = 0;
    std::vector<std::string> bytes;
    for (const auto& path : archives) {
        Check(fs::file_size(path) < 25'000, "size of an archive");
        bytes.push_back(Text(path));
        const auto source = CreateFalloutBsaAssetSource(path.string(), path, 1 << 20, true);
        if (!source) std::fprintf(stderr, "%s\n", source.error.c_str());
        Check(bool(source), "readable");
        if (!source) continue;
        for (const auto& [name, data] : files) {
            const auto normal = NormalizeDataVirtualPath(name);
            const auto read = source.source->Read(normal.path);
            if (!read) continue;
            ++found;
            Check(std::string(reinterpret_cast<const char*>(read.bytes.data()), read.bytes.size()) == data, "same bytes");
        }
    }
    Check(bytes.back()[13] == 1 && bytes.back().find("\x1Atextures\\landscape\\one.dds") != std::string::npos,
        "a texture has its path before it");
    Check(found == files.size() - 2, "every other file in one archive");

    // An archive of version 103: New Vegas reads it and ignores the flag for names before the data.
    auto older = bytes.front();
    older[4] = 103;
    older[13] = char(older[13] | 1);
    const auto olderPath = root / "Older.bsa";
    std::ofstream(olderPath, std::ios::binary) << older;
    const auto olderSource = CreateFalloutBsaAssetSource("older", olderPath, 1 << 20, true);
    Check(bool(olderSource), "version 103 is readable");
    std::size_t inOlder = 0;
    for (const auto& [name, data] : files) {
        if (!olderSource) break;
        const auto read = olderSource.source->Read(NormalizeDataVirtualPath(name).path);
        if (!read) continue;
        ++inOlder;
        Check(std::string(reinterpret_cast<const char*>(read.bytes.data()), read.bytes.size()) == data, "same bytes, version 103");
    }
    Check(inOlder > 0, "files in the archive of version 103");
    Check(fs::exists(root / "in" / "readme.txt") && !fs::exists(root / "in" / "Textures/landscape/one.dds"), "packed files are gone, others stay");
    Check(fs::exists(root / "in" / "Meshes/Landscape/LOD/World1/Kept.NIF") && !fs::exists(root / "in" / "Textures") &&
        !fs::exists(root / "in" / "Meshes/Landscape/LOD/World2"), "and so do those to keep; empty folders go");
    const auto again = Pack(root, files, 5, 20'000);
    Check(again.size() == bytes.size(), "as many with 5 threads");
    for (std::size_t i = 0; i < again.size() && i < bytes.size(); ++i) Check(Text(again[i]) == bytes[i], "same bytes with 5 threads");
    fs::remove_all(root);
    if (failures == 0) std::puts("ok");
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
