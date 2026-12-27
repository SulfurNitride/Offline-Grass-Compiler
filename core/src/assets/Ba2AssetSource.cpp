// Fallout 4's archives (BA2): with files as they are, "GNRL", and with textures in
// pieces, "DX10".
#include "ogc/assets/AssetProvider.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <fstream>
#include <map>
#include <span>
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
        constexpr std::size_t kTextureSize = 24, kPieceSize = 24;  // of DX10
        constexpr int kLargestTexture = 1024;

        struct Piece
        {
            std::uint64_t offset{};
            std::uint32_t packed{};  // 0: not compressed
            std::uint32_t size{};
        };

        struct Entry
        {
            std::vector<Piece> pieces;
            std::vector<std::byte> header;  // of a texture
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

        // A DDS file's header, with the format as its DXGI number.
        std::vector<std::byte> TextureHeader(std::uint32_t width, std::uint32_t height, std::uint32_t levels, std::uint32_t format)
        {
            std::array<std::uint32_t, 37> header{};
            header[0] = 0x20534444;  // "DDS "
            header[1] = 124;
            header[2] = 0x00021007;  // caps, height, width, format, levels
            header[3] = height;
            header[4] = width;
            header[7] = levels;
            header[19] = 32;
            header[20] = 4;
            header[21] = 0x30315844;  // "DX10"
            header[27] = 0x00401008;
            header[32] = format;
            header[33] = 3;  // two dimensions
            header[35] = 1;
            const auto bytes = std::as_bytes(std::span(header));
            return { bytes.begin(), bytes.end() };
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
                if (!stream) return failure("cannot open the BA2");
                auto bytes = entry.header;
                for (const auto& piece : entry.pieces) {
                    std::vector<std::byte> stored;
                    if (!ReadRange(stream, piece.offset, piece.packed != 0 ? piece.packed : piece.size, stored)) {
                        return failure("cannot read the file in the BA2");
                    }
                    if (piece.packed == 0 && bytes.empty()) {
                        bytes = std::move(stored);
                        continue;
                    }
                    const auto start = bytes.size();
                    bytes.resize(start + piece.size);
                    if (piece.packed == 0) {
                        std::copy(stored.begin(), stored.end(), bytes.begin() + std::ptrdiff_t(start));
                        continue;
                    }
                    auto actual = static_cast<uLongf>(piece.size);
                    if (uncompress(reinterpret_cast<Bytef*>(bytes.data() + start), &actual,
                            reinterpret_cast<const Bytef*>(stored.data()),
                            static_cast<uLong>(stored.size())) != Z_OK || actual != piece.size) {
                        return failure("BA2 zlib stream is damaged or has the wrong size");
                    }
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
        const std::filesystem::path& archivePath, std::size_t maximumAssetBytes, bool textures)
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
        const bool general = std::memcmp(bytes.data() + 8, "GNRL", 4) == 0;
        if (!general && std::memcmp(bytes.data() + 8, "DX10", 4) != 0) {
            return failure("BA2 of an unknown type");
        }
        std::map<std::string, Entry> entries;
        if (!general && !textures) {
            return { std::make_shared<Ba2AssetSource>(std::move(sourceName), archivePath, size, std::move(entries)), {} };
        }
        const auto count = Load<std::uint32_t>(bytes, 12);
        const auto names = Load<std::uint64_t>(bytes, 16);
        const std::uint64_t least = general ? kEntrySize : kTextureSize;
        if (count > kMaximumFiles || names > size || size - names > kMaximumNameBytes ||
            names < kHeaderSize + std::uint64_t(count) * least) {
            return failure("BA2 list lies outside the file");
        }
        std::vector<std::byte> list, text;
        if (!ReadRange(stream, names, std::size_t(size - names), text)) return failure("cannot read the list of the BA2");
        // The list of textures has no size of its own: each says how many pieces follow.
        stream.seekg(std::streamoff(kHeaderSize));
        const auto more = [&](std::size_t length) {
            const auto start = list.size();
            list.resize(start + length);
            stream.read(reinterpret_cast<char*>(list.data() + start), std::streamsize(length));
            return bool(stream);
        };
        if (general && !more(count * kEntrySize)) return failure("cannot read the list of the BA2");
        std::size_t cursor = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t at = general ? i * kEntrySize : 0;
            if (!general) {
                list.clear();
                if (!more(kTextureSize) || !more(Load<std::uint8_t>(list, 13) * kPieceSize)) {
                    return failure("cannot read the list of the BA2");
                }
            }
            if (text.size() - cursor < 2) return failure("BA2 names are cut off");
            const std::size_t length = Load<std::uint16_t>(text, cursor);
            cursor += 2;
            if (text.size() - cursor < length) return failure("BA2 names are cut off");
            const std::string path(reinterpret_cast<const char*>(text.data()) + cursor, length);
            cursor += length;
            std::string folder = path.substr(0, path.find_first_of("/\\"));
            for (char& c : folder) c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
            if (folder.size() == path.size() || (folder != "meshes" &&
                    !(textures && (folder == "textures" || folder == "materials" || folder == "lodsettings")))) {
                continue;
            }
            const auto normalized = NormalizeDataVirtualPath(path);
            if (!normalized) {
                return failure("bad path in the BA2 '" + path + "': " + normalized.error);
            }
            Entry entry;
            entry.sourcePath = path;
            if (general) {
                entry.pieces.push_back({ Load<std::uint64_t>(list, at + 16), Load<std::uint32_t>(list, at + 24),
                    Load<std::uint32_t>(list, at + 28) });
            } else {
                const std::size_t pieces = Load<std::uint8_t>(list, 13);
                std::uint32_t height = Load<std::uint16_t>(list, 16), width = Load<std::uint16_t>(list, 18);
                std::uint32_t levels = Load<std::uint8_t>(list, 20);
                for (std::size_t p = 0; p < pieces; ++p) {
                    const auto piece = kTextureSize + p * kPieceSize;
                    const std::uint32_t first = Load<std::uint16_t>(list, piece + 16), last = Load<std::uint16_t>(list, piece + 18);
                    if (entry.pieces.empty() && p + 1 < pieces && last >= first && last - first + 1 < levels &&
                        std::max(width, height) > std::uint32_t(kLargestTexture)) {
                        for (auto level = first; level <= last; ++level) {
                            width = std::max(width / 2, 1u);
                            height = std::max(height / 2, 1u);
                            --levels;
                        }
                        continue;
                    }
                    entry.pieces.push_back({ Load<std::uint64_t>(list, piece), Load<std::uint32_t>(list, piece + 8),
                        Load<std::uint32_t>(list, piece + 12) });
                }
                entry.header = TextureHeader(width, height, levels, Load<std::uint8_t>(list, 21));
            }
            std::uint64_t whole = 0;
            for (const auto& piece : entry.pieces) {
                const std::uint64_t stored = piece.packed != 0 ? piece.packed : piece.size;
                whole += piece.size;
                if (piece.offset > size || stored > size - piece.offset || whole > maximumAssetBytes) {
                    return failure("a file in the BA2 lies outside it or is too large: " + path);
                }
            }
            entries.emplace(normalized.path, std::move(entry));
        }
        return { std::make_shared<Ba2AssetSource>(
                     std::move(sourceName), archivePath, size, std::move(entries)), {} };
    }
}
