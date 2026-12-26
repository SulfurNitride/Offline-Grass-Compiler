#include "ogc/assets/AssetProvider.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <type_traits>
#include <utility>

#if defined(OGC_HAVE_LZ4_FRAME)
#include <lz4frame.h>
#endif

#include <zlib.h>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kBsaHeaderSize = 0x24u;
        constexpr std::size_t kSseFolderRecordSize = 0x18u;
        constexpr std::size_t kFileRecordSize = 0x10u;
        constexpr std::uint32_t kSseBsaVersion = 105u;
        constexpr std::uint32_t kFalloutBsaVersion = 104u;
        constexpr std::uint32_t kOblivionBsaVersion = 103u;
        constexpr std::size_t kFalloutFolderRecordSize = 0x10u;
        constexpr std::uint32_t kHasFolderNames = 1u << 0u;
        constexpr std::uint32_t kHasFileNames = 1u << 1u;
        constexpr std::uint32_t kDefaultCompressed = 1u << 2u;
        constexpr std::uint32_t kEmbeddedNames = 1u << 8u;
        constexpr std::uint32_t kCompressionFlip = 1u << 30u;
        constexpr std::uint32_t kStoredSizeMask = ~kCompressionFlip;
        constexpr std::uint64_t kMaximumMetadataBytes = 256u * 1024u * 1024u;

        struct BsaEntry
        {
            std::uint64_t offset{};
            std::uint32_t storedSize{};
            bool compressed{};
            std::string sourcePath;
        };

        struct FolderRecord
        {
            std::uint32_t fileCount{};
            std::uint64_t declaredOffset{};
        };

        [[nodiscard]] bool AddChecked(
            std::uint64_t left,
            std::uint64_t right,
            std::uint64_t& result) noexcept
        {
            if (right > (std::numeric_limits<std::uint64_t>::max)() - left) {
                return false;
            }
            result = left + right;
            return true;
        }

        [[nodiscard]] bool MultiplyChecked(
            std::uint64_t left,
            std::uint64_t right,
            std::uint64_t& result) noexcept
        {
            if (left != 0 &&
                right > (std::numeric_limits<std::uint64_t>::max)() / left) {
                return false;
            }
            result = left * right;
            return true;
        }

        template <class T>
        [[nodiscard]] bool ReadLittle(
            std::span<const std::byte> bytes,
            std::size_t offset,
            T& value) noexcept
        {
            static_assert(std::is_unsigned_v<T>);
            if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
                return false;
            }
            value = 0;
            for (std::size_t index = 0; index < sizeof(T); ++index) {
                value |= static_cast<T>(
                    std::to_integer<unsigned char>(bytes[offset + index]))
                    << (index * 8u);
            }
            return true;
        }

        [[nodiscard]] std::optional<std::vector<std::byte>> ReadRange(
            const std::filesystem::path& path,
            std::uint64_t offset,
            std::size_t size)
        {
            if (offset > static_cast<std::uint64_t>(
                    (std::numeric_limits<std::streamoff>::max)()) ||
                size > static_cast<std::size_t>(
                    (std::numeric_limits<std::streamsize>::max)())) {
                return std::nullopt;
            }
            std::ifstream stream(path, std::ios::binary);
            if (!stream) {
                return std::nullopt;
            }
            stream.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
            if (!stream) {
                return std::nullopt;
            }
            std::vector<std::byte> bytes(size);
            if (!bytes.empty()) {
                stream.read(
                    reinterpret_cast<char*>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size()));
            }
            if (!stream && !bytes.empty()) {
                return std::nullopt;
            }
            return bytes;
        }

        [[nodiscard]] AssetReadResult ReadError(
            std::string_view path,
            std::string error)
        {
            return {
                AssetReadStatus::error,
                std::string(path),
                {},
                {},
                std::move(error),
            };
        }

#if defined(OGC_HAVE_LZ4_FRAME)
        [[nodiscard]] std::optional<std::vector<std::byte>> DecompressLz4Frame(
            std::span<const std::byte> source,
            std::size_t decodedSize)
        {
            LZ4F_dctx* context = nullptr;
            const auto createResult = LZ4F_createDecompressionContext(
                &context,
                LZ4F_VERSION);
            if (LZ4F_isError(createResult) != 0 || context == nullptr) {
                return std::nullopt;
            }

            std::vector<std::byte> decoded(decodedSize);
            std::byte dummy{};
            std::size_t sourceOffset = 0;
            std::size_t decodedOffset = 0;
            bool complete = false;
            while (!complete) {
                std::size_t sourceAvailable = source.size() - sourceOffset;
                std::size_t decodedAvailable = decoded.size() - decodedOffset;
                void* destination = decodedAvailable == 0 ?
                    static_cast<void*>(&dummy) :
                    static_cast<void*>(decoded.data() + decodedOffset);
                const auto result = LZ4F_decompress(
                    context,
                    destination,
                    &decodedAvailable,
                    source.data() + sourceOffset,
                    &sourceAvailable,
                    nullptr);
                if (LZ4F_isError(result) != 0) {
                    LZ4F_freeDecompressionContext(context);
                    return std::nullopt;
                }
                sourceOffset += sourceAvailable;
                decodedOffset += decodedAvailable;
                complete = result == 0;
                if (!complete && sourceAvailable == 0 && decodedAvailable == 0) {
                    LZ4F_freeDecompressionContext(context);
                    return std::nullopt;
                }
                if (!complete && decodedOffset == decoded.size()) {
                    LZ4F_freeDecompressionContext(context);
                    return std::nullopt;
                }
            }
            LZ4F_freeDecompressionContext(context);
            if (sourceOffset != source.size() || decodedOffset != decoded.size()) {
                return std::nullopt;
            }
            return decoded;
        }
#endif

        class SseBsaAssetSource final : public AssetSource
        {
        public:
            SseBsaAssetSource(
                std::string sourceName,
                std::filesystem::path archivePath,
                std::uint64_t archiveSize,
                std::size_t maximumAssetBytes,
                bool embeddedNames,
                bool fallout,
                std::map<std::string, BsaEntry> entries) :
                sourceName_(std::move(sourceName)),
                archivePath_(std::move(archivePath)),
                archiveSize_(archiveSize),
                maximumAssetBytes_(maximumAssetBytes),
                embeddedNames_(embeddedNames),
                fallout_(fallout),
                entries_(std::move(entries))
            {}

            [[nodiscard]] AssetReadResult Read(
                std::string_view virtualPath) const override
            {
                const auto normalized = NormalizeDataVirtualPath(
                    virtualPath);
                if (!normalized || normalized.path != virtualPath) {
                    return ReadError(
                        virtualPath,
                        "BSA source received a noncanonical virtual path");
                }
                const auto found = entries_.find(std::string(virtualPath));
                if (found == entries_.end()) {
                    return {
                        AssetReadStatus::notFound,
                        std::string(virtualPath),
                        {},
                        {},
                        {},
                    };
                }

                std::error_code sizeError;
                const auto currentSize = std::filesystem::file_size(
                    archivePath_,
                    sizeError);
                if (sizeError || currentSize != archiveSize_) {
                    return ReadError(
                        virtualPath,
                        "indexed BSA changed after metadata was read");
                }
                const auto& entry = found->second;
                auto stored = ReadRange(
                    archivePath_,
                    entry.offset,
                    entry.storedSize);
                if (!stored) {
                    return ReadError(
                        virtualPath,
                        "failed to read complete BSA entry");
                }

                std::size_t cursor = 0;
                if (embeddedNames_) {
                    if (stored->empty()) {
                        return ReadError(
                            virtualPath,
                            "BSA embedded-name length is missing");
                    }
                    const auto nameSize = std::to_integer<unsigned char>(
                        (*stored)[0]);
                    cursor = 1u + static_cast<std::size_t>(nameSize);
                    if (cursor > stored->size()) {
                        return ReadError(
                            virtualPath,
                            "BSA embedded name exceeds stored entry size");
                    }
                    if (!fallout_ && (nameSize == 0 || (*stored)[cursor - 1u] != std::byte{ 0 })) {
                        return ReadError(
                            virtualPath,
                            "BSA embedded name is empty or not NUL terminated");
                    }
                }

                std::vector<std::byte> bytes;
                if (!entry.compressed) {
                    const auto decodedSize = stored->size() - cursor;
                    if (decodedSize > maximumAssetBytes_) {
                        return ReadError(
                            virtualPath,
                            "BSA entry exceeds configured decoded-size limit");
                    }
                    bytes.assign(
                        stored->begin() + static_cast<std::ptrdiff_t>(cursor),
                        stored->end());
                } else {
                    std::uint32_t decodedSize = 0;
                    if (!ReadLittle<std::uint32_t>(*stored, cursor, decodedSize)) {
                        return ReadError(
                            virtualPath,
                            "BSA compressed entry size is missing");
                    }
                    cursor += sizeof(std::uint32_t);
                    if (decodedSize == 0 || cursor == stored->size()) {
                        return ReadError(
                            virtualPath,
                            "BSA compressed entry has an empty decoded size or frame");
                    }
                    if (decodedSize > maximumAssetBytes_) {
                        return ReadError(
                            virtualPath,
                            "BSA compressed entry exceeds decoded-size limit");
                    }
                    if (fallout_) {
                        bytes.resize(decodedSize);
                        auto actual = static_cast<uLongf>(decodedSize);
                        if (uncompress(reinterpret_cast<Bytef*>(bytes.data()), &actual,
                                reinterpret_cast<const Bytef*>(stored->data() + cursor),
                                static_cast<uLong>(stored->size() - cursor)) != Z_OK ||
                            actual != decodedSize) {
                            return ReadError(virtualPath,
                                "BSA zlib stream is malformed or has the wrong size");
                        }
                    } else {
#if defined(OGC_HAVE_LZ4_FRAME)
                    const auto decoded = DecompressLz4Frame(
                        std::span(*stored).subspan(cursor),
                        decodedSize);
                    if (!decoded) {
                        return ReadError(
                            virtualPath,
                            "BSA LZ4 frame is malformed or has the wrong size");
                    }
                    bytes = *decoded;
#else
                    return ReadError(
                        virtualPath,
                        "BSA entry is compressed but reproducible liblz4 "
                        "support was not enabled");
#endif
                    }
                }

                return {
                    AssetReadStatus::found,
                    std::string(virtualPath),
                    std::move(bytes),
                    {
                        AssetSourceKind::bsaArchive,
                        sourceName_,
                        archivePath_.generic_string() + "::" +
                            entry.sourcePath,
                    },
                    {},
                };
            }

        private:
            std::string sourceName_;
            std::filesystem::path archivePath_;
            std::uint64_t archiveSize_{};
            std::size_t maximumAssetBytes_{};
            bool embeddedNames_{};
            bool fallout_{};
            std::map<std::string, BsaEntry> entries_;
        };

        [[nodiscard]] AssetSourceCreateResult CreateFailure(std::string error)
        {
            return { {}, std::move(error) };
        }

        [[nodiscard]] bool IsBelow(std::string_view path, std::string_view folder) noexcept
        {
            const auto separator = path.find_first_of("/\\");
            return separator == folder.size() &&
                std::ranges::equal(path.substr(0, separator), folder, [](char a, char b) {
                    return (a >= 'A' && a <= 'Z' ? char(a + ('a' - 'A')) : a) == b;
                });
        }
    }

    bool IsSseBsaLz4FrameSupported() noexcept
    {
#if defined(OGC_HAVE_LZ4_FRAME)
        return true;
#else
        return false;
#endif
    }

    static AssetSourceCreateResult CreateBsaAssetSource(
        std::string sourceName,
        const std::filesystem::path& archivePath,
        std::size_t maximumAssetBytes,
        std::uint32_t expectedVersion,
        bool textures)
    {
        // The layout and compression of 103 and 104 are the same.
        const bool fallout = expectedVersion != kSseBsaVersion;
        const std::size_t folderRecordSize =
            fallout ? kFalloutFolderRecordSize : kSseFolderRecordSize;
        if (sourceName.empty()) {
            return CreateFailure("asset source name is empty");
        }
        if (std::ranges::any_of(sourceName, [](char value) {
                const auto byte = static_cast<unsigned char>(value);
                return byte < 0x20u || byte == 0x7Fu;
            })) {
            return CreateFailure("asset source name contains a control byte");
        }
        if (maximumAssetBytes == 0) {
            return CreateFailure("BSA decoded-size limit is zero");
        }

        std::error_code statusError;
        const auto status = std::filesystem::status(
            archivePath,
            statusError);
        if (statusError || !std::filesystem::is_regular_file(status)) {
            return CreateFailure("BSA source is not a regular file");
        }
        const auto fileSize = std::filesystem::file_size(
            archivePath,
            statusError);
        if (statusError || fileSize < kBsaHeaderSize ||
            fileSize > (std::numeric_limits<std::uint64_t>::max)()) {
            return CreateFailure("BSA source has an invalid file size");
        }
        const auto archiveSize = static_cast<std::uint64_t>(fileSize);
        const auto header = ReadRange(archivePath, 0, kBsaHeaderSize);
        if (!header) {
            return CreateFailure("failed to read BSA header");
        }
        if ((*header)[0] != std::byte{ 'B' } ||
            (*header)[1] != std::byte{ 'S' } ||
            (*header)[2] != std::byte{ 'A' } ||
            (*header)[3] != std::byte{ 0 }) {
            return CreateFailure("asset archive is not a BSA");
        }

        std::uint32_t version = 0;
        std::uint32_t folderRecordOffset = 0;
        std::uint32_t archiveFlags = 0;
        std::uint32_t folderCount = 0;
        std::uint32_t fileCount = 0;
        std::uint32_t folderNameBytes = 0;
        std::uint32_t fileNameBytes = 0;
        if (!ReadLittle<std::uint32_t>(*header, 4, version) ||
            !ReadLittle<std::uint32_t>(*header, 8, folderRecordOffset) ||
            !ReadLittle<std::uint32_t>(*header, 12, archiveFlags) ||
            !ReadLittle<std::uint32_t>(*header, 16, folderCount) ||
            !ReadLittle<std::uint32_t>(*header, 20, fileCount) ||
            !ReadLittle<std::uint32_t>(*header, 24, folderNameBytes) ||
            !ReadLittle<std::uint32_t>(*header, 28, fileNameBytes)) {
            return CreateFailure("BSA header is truncated");
        }
        // New Vegas also opens v103 and takes the names before the data as not there (0x00AF81EE).
        const bool olderFallout = expectedVersion == kFalloutBsaVersion && version == kOblivionBsaVersion;
        if (version != expectedVersion && !olderFallout) {
            return CreateFailure(
                expectedVersion == kSseBsaVersion ? "BSA version is not Skyrim SE v105" :
                expectedVersion == kFalloutBsaVersion ? "BSA version is not Fallout's v103 or v104" :
                                                        "BSA version is not Oblivion's v103");
        }
        if ((archiveFlags & (kHasFolderNames | kHasFileNames)) !=
            (kHasFolderNames | kHasFileNames)) {
            return CreateFailure("BSA has no complete named-entry tables");
        }
        if (folderRecordOffset < kBsaHeaderSize) {
            return CreateFailure("BSA folder-record offset overlaps its header");
        }

        std::uint64_t folderRecordBytes = 0;
        std::uint64_t fileRecordBytes = 0;
        if (!MultiplyChecked(
                folderCount,
                folderRecordSize,
                folderRecordBytes) ||
            !MultiplyChecked(fileCount, kFileRecordSize, fileRecordBytes)) {
            return CreateFailure("BSA metadata count multiplication overflowed");
        }
        std::uint64_t metadataEnd = folderRecordOffset;
        for (const auto amount : std::array<std::uint64_t, 5>{
                 folderRecordBytes,
                 folderCount,
                 folderNameBytes,
                 fileRecordBytes,
                 fileNameBytes,
             }) {
            if (!AddChecked(metadataEnd, amount, metadataEnd)) {
                return CreateFailure("BSA metadata size overflowed");
            }
        }
        if (metadataEnd > archiveSize || metadataEnd > kMaximumMetadataBytes ||
            metadataEnd > (std::numeric_limits<std::size_t>::max)()) {
            return CreateFailure("BSA metadata exceeds strict archive bounds");
        }
        auto metadata = ReadRange(
            archivePath,
            0,
            static_cast<std::size_t>(metadataEnd));
        if (!metadata) {
            return CreateFailure("failed to read complete BSA metadata");
        }

        std::vector<FolderRecord> folders;
        folders.reserve(folderCount);
        std::uint64_t summedFiles = 0;
        std::size_t cursor = folderRecordOffset;
        const auto folderRecordsEnd = static_cast<std::uint64_t>(
            folderRecordOffset) + folderRecordBytes;
        for (std::uint32_t index = 0; index < folderCount; ++index) {
            FolderRecord folder;
            std::uint32_t shortOffset = 0;
            if (!ReadLittle<std::uint32_t>(*metadata, cursor + 8u, folder.fileCount) ||
                !(fallout ?
                    ReadLittle<std::uint32_t>(*metadata, cursor + 12u, shortOffset) :
                    ReadLittle<std::uint64_t>(
                        *metadata,
                        cursor + 16u,
                        folder.declaredOffset))) {
                return CreateFailure("BSA folder record is truncated");
            }
            if (fallout) {
                folder.declaredOffset = shortOffset;
            }
            if (folder.declaredOffset < folderRecordsEnd ||
                folder.declaredOffset >= archiveSize) {
                return CreateFailure("BSA folder record offset is out of bounds");
            }
            if (!AddChecked(summedFiles, folder.fileCount, summedFiles)) {
                return CreateFailure("BSA folder file counts overflowed");
            }
            folders.push_back(folder);
            cursor += folderRecordSize;
        }
        if (summedFiles != fileCount) {
            return CreateFailure("BSA folder file counts disagree with header");
        }

        struct PendingEntry
        {
            std::string folder;
            BsaEntry entry;
        };
        std::vector<PendingEntry> pending;
        pending.reserve(fileCount);
        std::uint64_t observedFolderNameBytes = 0;
        const bool defaultCompressed =
            (archiveFlags & kDefaultCompressed) != 0;
        for (const auto& folder : folders) {
            if (cursor >= metadata->size()) {
                return CreateFailure("BSA folder name length is missing");
            }
            const auto length = std::to_integer<unsigned char>((*metadata)[cursor]);
            ++cursor;
            if (length == 0 || cursor > metadata->size() ||
                metadata->size() - cursor < length) {
                return CreateFailure("BSA folder name is truncated or empty");
            }
            if ((*metadata)[cursor + length - 1u] != std::byte{ 0 }) {
                return CreateFailure("BSA folder name is not NUL terminated");
            }
            observedFolderNameBytes += length;
            std::string folderName(
                reinterpret_cast<const char*>(metadata->data() + cursor),
                length - 1u);
            cursor += length;

            for (std::uint32_t index = 0; index < folder.fileCount; ++index) {
                std::uint32_t sizeFlags = 0;
                std::uint32_t offset = 0;
                if (!ReadLittle<std::uint32_t>(
                        *metadata,
                        cursor + 8u,
                        sizeFlags) ||
                    !ReadLittle<std::uint32_t>(
                        *metadata,
                        cursor + 12u,
                        offset)) {
                    return CreateFailure("BSA file record is truncated");
                }
                const bool flip = (sizeFlags & kCompressionFlip) != 0;
                const auto storedSize = sizeFlags & kStoredSizeMask;
                pending.push_back({
                    folderName,
                    {
                        offset,
                        storedSize,
                        defaultCompressed != flip,
                        {},
                    },
                });
                cursor += kFileRecordSize;
            }
        }
        // Some packers declare more folder-name bytes than there are (Heart of the Dead:
        // 6,575 for 5,815). The names are read by their own lengths; the file data
        // starts that much earlier.
        if (observedFolderNameBytes > folderNameBytes) {
            return CreateFailure("BSA folder-name byte total disagrees with header");
        }
        metadataEnd -= folderNameBytes - observedFolderNameBytes;
        metadata->resize(static_cast<std::size_t>(metadataEnd));
        for (const auto& item : pending) {
            std::uint64_t entryEnd = 0;
            if (!AddChecked(item.entry.offset, item.entry.storedSize, entryEnd) ||
                item.entry.offset < metadataEnd || entryEnd > archiveSize) {
                return CreateFailure("BSA file data offset or size is out of bounds");
            }
        }

        const auto fileNamesEnd = cursor + static_cast<std::size_t>(fileNameBytes);
        if (fileNamesEnd != metadata->size()) {
            return CreateFailure("BSA file-name table offset is inconsistent");
        }
        std::map<std::string, BsaEntry> indexed;
        for (auto& pendingEntry : pending) {
            const auto terminator = std::find(
                metadata->begin() + static_cast<std::ptrdiff_t>(cursor),
                metadata->begin() + static_cast<std::ptrdiff_t>(fileNamesEnd),
                std::byte{ 0 });
            if (terminator ==
                metadata->begin() + static_cast<std::ptrdiff_t>(fileNamesEnd)) {
                return CreateFailure("BSA file name is not NUL terminated");
            }
            const auto filenameLength = static_cast<std::size_t>(
                terminator -
                (metadata->begin() + static_cast<std::ptrdiff_t>(cursor)));
            if (filenameLength == 0) {
                return CreateFailure("BSA file name is empty");
            }
            std::string filename(
                reinterpret_cast<const char*>(metadata->data() + cursor),
                filenameLength);
            cursor += filenameLength + 1u;
            std::string sourcePath = pendingEntry.folder;
            if (!sourcePath.empty()) {
                sourcePath.push_back('/');
            }
            sourcePath += filename;
            const bool texture = IsBelow(sourcePath, "textures") || IsBelow(sourcePath, "distantlod") ||
                IsBelow(sourcePath, "lodsettings");
            if (!(texture && textures) && !IsBelow(sourcePath, "meshes")) {
                continue;
            }
            const auto normalized = NormalizeDataVirtualPath(sourcePath);
            if (!normalized) {
                if (texture) continue;
                return CreateFailure(
                    "invalid named BSA asset path '" + sourcePath +
                    "': " + normalized.error);
            }
            pendingEntry.entry.sourcePath = sourcePath;
            const auto [existing, inserted] = indexed.emplace(
                normalized.path,
                std::move(pendingEntry.entry));
            if (!inserted && !texture) {
                return CreateFailure(
                    "case-insensitive BSA asset collision for '" +
                    normalized.path + "' between '" +
                    existing->second.sourcePath + "' and '" + sourcePath +
                    "'");
            }
        }
        // Some third-party packers declare a larger file-name block than the
        // names use (Frostbound's "UHDAP - MusicHQ.bsa": 7,657 of 11,632
        // bytes). The engine reads the names in sequence and ignores the
        // rest of the block, so unused trailing bytes are accepted. A name
        // that runs past the block is still rejected above.
        if (cursor > fileNamesEnd) {
            return CreateFailure("BSA file-name byte total disagrees with header");
        }

        return {
            std::make_shared<SseBsaAssetSource>(
                std::move(sourceName),
                archivePath,
                archiveSize,
                maximumAssetBytes,
                // The flag means something else in version 103.
                version != kOblivionBsaVersion && (archiveFlags & kEmbeddedNames) != 0,
                fallout,
                std::move(indexed)),
            {},
        };
    }

    AssetSourceCreateResult CreateSseBsaAssetSource(
        std::string sourceName,
        const std::filesystem::path& archivePath,
        std::size_t maximumAssetBytes)
    {
        return CreateBsaAssetSource(
            std::move(sourceName), archivePath, maximumAssetBytes, kSseBsaVersion, false);
    }

    AssetSourceCreateResult CreateFalloutBsaAssetSource(
        std::string sourceName,
        const std::filesystem::path& archivePath,
        std::size_t maximumAssetBytes,
        bool textures)
    {
        return CreateBsaAssetSource(
            std::move(sourceName), archivePath, maximumAssetBytes, kFalloutBsaVersion, textures);
    }

    AssetSourceCreateResult CreateOblivionBsaAssetSource(
        std::string sourceName,
        const std::filesystem::path& archivePath,
        std::size_t maximumAssetBytes,
        bool textures)
    {
        return CreateBsaAssetSource(
            std::move(sourceName), archivePath, maximumAssetBytes, kOblivionBsaVersion, textures);
    }
}
