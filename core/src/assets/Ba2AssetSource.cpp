// Fallout 4's archives (BA2) with files as they are, "GNRL". The ones with
// textures, "DX10", are not read.
#include "ogc/assets/AssetProvider.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <fstream>
#include <map>
#include <utility>

#include <zlib.h>

namespace ogc
{
    namespace
    {
        static_assert(std::endian::native == std::endian::little);

        constexpr std::size_t kHeaderSize = 24;
        constexpr std::size_t kEntrySize = 36;
        constexpr std::uint32_t kMaximumFiles = 1u << 22;
        constexpr std::uint64_t kMaximumNameBytes = 256u * 1024u * 1024u;

        struct Entry
        {
            std::uint64_t offset{};
            std::uint32_t packed{};  // 0: not compressed
            std::uint32_t size{};
            std::string sourcePath;
        };

        template <class T>
        [[nodiscard]] T Load(const std::vector<std::byte>& bytes, std::size_t offset) noexcept
        {
            T value;
            std::memcpy(&value, bytes.data() + offset, sizeof value);
            return value;
        }

        // `offset + size` must lie within the file.
        [[nodiscard]] bool ReadRange(std::ifstream& stream, std::uint64_t offset,
            std::size_t size, std::vector<std::byte>& bytes)
        {
            bytes.resize(size);
            stream.seekg(static_cast<std::streamoff>(offset));
            stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
            return bool(stream);
        }

        class Ba2AssetSource final : public AssetSource
        {
        public:
            Ba2AssetSource(std::string name, std::filesystem::path path, std::uint64_t size,
                std::map<std::string, Entry> entries) :
                name_(std::move(name)), path_(std::move(path)), size_(size),
                entries_(std::move(entries))
            {}

            [[nodiscard]] AssetReadResult Read(std::string_view virtualPath) const override
            {
                const std::string key(virtualPath);
                const auto failure = [&](std::string error) {
                    return AssetReadResult{ AssetReadStatus::error, key, {}, {}, std::move(error) };
                };
                const auto found = entries_.find(key);
                if (found == entries_.end()) {
                    return { AssetReadStatus::notFound, key, {}, {}, {} };
                }
                const auto& entry = found->second;
                std::error_code error;
                if (std::filesystem::file_size(path_, error) != size_ || error) {
                    return failure("BA2 changed after its list was read");
                }
                std::ifstream stream(path_, std::ios::binary);
                std::vector<std::byte> bytes;
                if (!stream || !ReadRange(stream, entry.offset,
                        entry.packed != 0 ? entry.packed : entry.size, bytes)) {
                    return failure("cannot read the file in the BA2");
                }
                if (entry.packed != 0) {
                    std::vector<std::byte> decoded(entry.size);
                    auto actual = static_cast<uLongf>(entry.size);
                    if (uncompress(reinterpret_cast<Bytef*>(decoded.data()), &actual,
                            reinterpret_cast<const Bytef*>(bytes.data()),
                            static_cast<uLong>(bytes.size())) != Z_OK || actual != entry.size) {
                        return failure("BA2 zlib stream is damaged or has the wrong size");
                    }
                    bytes = std::move(decoded);
                }
                return { AssetReadStatus::found, key, std::move(bytes),
                    { AssetSourceKind::bsaArchive, name_,
                        path_.generic_string() + "::" + entry.sourcePath }, {} };
            }

        private:
            std::string name_;
            std::filesystem::path path_;
            std::uint64_t size_{};
            std::map<std::string, Entry> entries_;
        };
    }

    AssetSourceCreateResult CreateBa2AssetSource(std::string sourceName,
        const std::filesystem::path& archivePath, std::size_t maximumAssetBytes, bool)
    {
        const auto failure = [](std::string error) {
            return AssetSourceCreateResult{ {}, std::move(error) };
        };
        std::error_code error;
        const std::uint64_t size = std::filesystem::file_size(archivePath, error);
        std::ifstream stream(archivePath, std::ios::binary);
        std::vector<std::byte> bytes;
        if (error || !stream) return failure("cannot open the BA2");
        if (size < kHeaderSize || !ReadRange(stream, 0, kHeaderSize, bytes) ||
            std::memcmp(bytes.data(), "BTDX", 4) != 0) {
            return failure("not a BA2 archive");
        }
        const auto version = Load<std::uint32_t>(bytes, 4);
        // 7 and 8 came with the 2024 update; the layout is the one of 1.
        if (version != 1 && version != 7 && version != 8) {
            return failure("BA2 version " + std::to_string(version) + " is not supported");
        }
        std::map<std::string, Entry> entries;
        const bool general = std::memcmp(bytes.data() + 8, "GNRL", 4) == 0;
        if (!general && std::memcmp(bytes.data() + 8, "DX10", 4) != 0) {
            return failure("BA2 of an unknown type");
        }
        if (general) {
            const auto count = Load<std::uint32_t>(bytes, 12);
            const auto names = Load<std::uint64_t>(bytes, 16);
            if (count > kMaximumFiles || names > size || size - names > kMaximumNameBytes ||
                names < kHeaderSize + std::uint64_t(count) * kEntrySize) {
                return failure("BA2 list lies outside the file");
            }
            std::vector<std::byte> list, text;
            if (!ReadRange(stream, kHeaderSize, count * kEntrySize, list) ||
                !ReadRange(stream, names, std::size_t(size - names), text)) {
                return failure("cannot read the list of the BA2");
            }
            std::size_t cursor = 0;
            for (std::size_t i = 0; i < count; ++i) {
                if (text.size() - cursor < 2) return failure("BA2 names are cut off");
                const std::size_t length = Load<std::uint16_t>(text, cursor);
                cursor += 2;
                if (text.size() - cursor < length) return failure("BA2 names are cut off");
                const std::string path(reinterpret_cast<const char*>(text.data()) + cursor, length);
                cursor += length;
                const auto separator = path.find_first_of("/\\");
                if (separator != 6 || !std::equal(path.begin(), path.begin() + 6, "meshes",
                        [](char a, char b) { return (a >= 'A' && a <= 'Z' ? char(a + 32) : a) == b; })) {
                    continue;
                }
                const auto normalized = NormalizeDataVirtualPath(path);
                if (!normalized) {
                    return failure("bad path in the BA2 '" + path + "': " + normalized.error);
                }
                const std::size_t at = i * kEntrySize;
                Entry entry{ Load<std::uint64_t>(list, at + 16), Load<std::uint32_t>(list, at + 24),
                    Load<std::uint32_t>(list, at + 28), path };
                const std::uint64_t stored = entry.packed != 0 ? entry.packed : entry.size;
                if (entry.offset > size || stored > size - entry.offset ||
                    entry.size > maximumAssetBytes) {
                    return failure("a file in the BA2 lies outside it or is too large: " + path);
                }
                entries.emplace(normalized.path, std::move(entry));
            }
        }
        return { std::make_shared<Ba2AssetSource>(
                     std::move(sourceName), archivePath, size, std::move(entries)), {} };
    }
}
