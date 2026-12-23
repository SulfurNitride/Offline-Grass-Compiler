#include "ogc/assets/AssetProvider.h"

#include <cstdio>
#include <cstring>
#include <fstream>

#include <zlib.h>

using namespace ogc;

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

    template <class T>
    void Put(std::string& bytes, T value)
    {
        char raw[sizeof(T)];
        std::memcpy(raw, &value, sizeof value);
        bytes.append(raw, sizeof raw);
    }

    struct File
    {
        std::string path, stored;
        std::uint32_t packed{}, size{};
    };

    std::string Archive(const char* type, std::uint32_t version, const std::vector<File>& files)
    {
        std::string list, data, names;
        const std::uint64_t first = 24 + 36 * files.size();
        for (const auto& file : files) {
            Put<std::uint32_t>(list, 0);
            list += std::string("nif\0", 4);
            Put<std::uint32_t>(list, 0);
            Put<std::uint32_t>(list, 0x00100100);
            Put<std::uint64_t>(list, first + data.size());
            Put(list, file.packed);
            Put(list, file.size);
            Put<std::uint32_t>(list, 0xBAADF00D);
            data += file.stored;
            Put(names, static_cast<std::uint16_t>(file.path.size()));
            names += file.path;
        }
        std::string result = "BTDX";
        Put(result, version);
        result += type;
        Put(result, static_cast<std::uint32_t>(files.size()));
        Put<std::uint64_t>(result, first + data.size());
        return result + list + data + names;
    }
}

int main()
{
    const auto path = std::filesystem::temp_directory_path() / "ogc-ba2-test.ba2";
    const auto open = [&](const std::string& bytes, std::size_t most = 1u << 20) {
        std::ofstream(path, std::ios::binary) << bytes;
        return CreateBa2AssetSource("test", path, most);
    };
    const std::string text(1000, 'a');
    std::string packed(compressBound(1000), '\0');
    auto length = static_cast<uLongf>(packed.size());
    compress(reinterpret_cast<Bytef*>(packed.data()), &length, reinterpret_cast<const Bytef*>(text.data()), 1000);
    packed.resize(length);
    const auto packedSize = static_cast<std::uint32_t>(length);
    const std::vector<File> files{ { "Meshes\\A.nif", "plain", 0, 5 },
        { "meshes/b/C.NIF", packed, packedSize, 1000 }, { "Sound\\x.wav", "no", 0, 2 } };

    for (const std::uint32_t version : { 1u, 7u, 8u }) {
        const auto made = open(Archive("GNRL", version, files));
        Check(bool(made), "versions 1, 7 and 8 open");
        if (!made) continue;
        const auto a = made.source->Read("meshes/a.nif"), c = made.source->Read("meshes/b/c.nif");
        Check(a && a.bytes.size() == 5 && std::memcmp(a.bytes.data(), "plain", 5) == 0, "a stored file");
        Check(c && c.bytes.size() == 1000 && std::memcmp(c.bytes.data(), text.data(), 1000) == 0, "a compressed file");
        Check(made.source->Read("meshes/none.nif").status == AssetReadStatus::notFound, "a missing file");
    }
    Check(!open(Archive("GNRL", 2, files)), "an unknown version is refused");
    Check(!open(Archive("WXYZ", 1, files)), "an unknown type is refused");
    Check(bool(open(Archive("DX10", 1, {}))), "an archive with textures opens");
    Check(!open(Archive("GNRL", 1, files), 999), "a file over the size limit is refused");
    auto cut = Archive("GNRL", 1, files);
    cut.resize(cut.size() - 1);
    Check(!open(cut), "names that are cut off are refused");
    Check(!open(Archive("GNRL", 1, { { "meshes\\a.nif", "x", 0, 5000 } })), "a file past the end is refused");
    const auto wrong = open(Archive("GNRL", 1, { { "meshes\\a.nif", packed, packedSize, 999 } }));
    Check(wrong && wrong.source->Read("meshes/a.nif").status == AssetReadStatus::error, "a wrong size is an error");
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    return failures != 0;
}
