#include "ogc/nif/NifBlockDirectory.h"

#include <limits>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::string_view kSseHeader =
            "Gamebryo File Format, Version 20.2.0.7\n";
        constexpr std::uint32_t kSseFileVersion = 0x14020007u;
        constexpr std::uint32_t kSseUserVersion = 12u;
        constexpr std::uint32_t kSseStreamVersion = 100u;
        constexpr std::uint32_t kFallout4StreamVersion = 130u;
        constexpr std::uint8_t kLittleEndian = 1u;
        constexpr std::uint32_t kMaximumBlocks = 1024u * 1024u;
        constexpr std::uint32_t kMaximumStrings = 1024u * 1024u;
        constexpr std::uint32_t kMaximumGroups = 1024u * 1024u;
        constexpr std::uint32_t kMaximumRoots = 1024u * 1024u;
        constexpr std::uint32_t kMaximumBlockTypeNameBytes = 1024u;

        NifBlockDirectoryResult Failure(
            NifBlockDirectoryStatus status,
            std::string error)
        {
            return { status, {}, std::move(error) };
        }

        bool AddChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (right > (std::numeric_limits<std::size_t>::max)() - left) {
                return false;
            }
            result = left + right;
            return true;
        }

        bool MultiplyChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left != 0u &&
                right > (std::numeric_limits<std::size_t>::max)() / left) {
                return false;
            }
            result = left * right;
            return true;
        }

        class Cursor
        {
        public:
            explicit Cursor(std::span<const std::byte> bytes) : bytes_(bytes) {}

            template <class T>
            bool Read(T& value) noexcept
            {
                static_assert(std::is_unsigned_v<T>);
                if (Remaining() < sizeof(T)) {
                    return false;
                }
                value = 0;
                for (std::size_t index = 0; index < sizeof(T); ++index) {
                    value |= static_cast<T>(
                        std::to_integer<unsigned char>(bytes_[position_ + index]))
                        << (index * 8u);
                }
                position_ += sizeof(T);
                return true;
            }

            bool Skip(std::size_t size) noexcept
            {
                if (Remaining() < size) {
                    return false;
                }
                position_ += size;
                return true;
            }

            bool ReadBytes(
                std::size_t size,
                std::span<const std::byte>& value) noexcept
            {
                if (Remaining() < size) {
                    return false;
                }
                value = bytes_.subspan(position_, size);
                position_ += size;
                return true;
            }

            std::size_t Position() const noexcept
            {
                return position_;
            }

            std::size_t Remaining() const noexcept
            {
                return bytes_.size() - position_;
            }

            bool AtEnd() const noexcept
            {
                return position_ == bytes_.size();
            }

        private:
            std::span<const std::byte> bytes_;
            std::size_t position_{};
        };

        bool SkipByteString(Cursor& cursor) noexcept
        {
            std::uint8_t size{};
            return cursor.Read(size) && cursor.Skip(size);
        }

        bool ReadSizedBytes(
            Cursor& cursor,
            std::span<const std::byte>& value) noexcept
        {
            std::uint32_t size{};
            return cursor.Read(size) && cursor.ReadBytes(size, value);
        }

        bool IsCanonicalTypeName(std::span<const std::byte> value) noexcept
        {
            if (value.empty() || value.size() > kMaximumBlockTypeNameBytes) {
                return false;
            }
            for (const auto byte : value) {
                const auto character = std::to_integer<unsigned char>(byte);
                if (character < 0x21u || character > 0x7Eu) {
                    return false;
                }
            }
            return true;
        }

        std::string ToString(std::span<const std::byte> value)
        {
            return std::string(
                reinterpret_cast<const char*>(value.data()),
                value.size());
        }
    }

    std::span<const std::string> NifBlockDirectory::BlockTypes() const noexcept
    {
        return blockTypes_;
    }

    std::span<const std::string> NifBlockDirectory::Strings() const noexcept
    {
        return strings_;
    }

    std::span<const NifBlockExtent> NifBlockDirectory::Blocks() const noexcept
    {
        return blocks_;
    }

    std::span<const std::uint32_t> NifBlockDirectory::GroupSizes() const noexcept
    {
        return groupSizes_;
    }

    std::span<const std::uint32_t> NifBlockDirectory::RootIndices() const noexcept
    {
        return rootIndices_;
    }

    std::optional<NifBlockView> NifBlockDirectory::Block(
        std::size_t index) const noexcept
    {
        if (index >= blocks_.size()) {
            return std::nullopt;
        }
        const auto& block = blocks_[index];
        return NifBlockView{
            static_cast<std::uint32_t>(index),
            block.typeIndex,
            blockTypes_[block.typeIndex],
            block.dataOffset,
            source_.subspan(block.dataOffset, block.dataSize),
        };
    }

    std::size_t NifBlockDirectory::StringCount() const noexcept
    {
        return strings_.size();
    }

    std::uint32_t NifBlockDirectory::MaximumStringLength() const noexcept
    {
        return maximumStringLength_;
    }

    std::size_t NifBlockDirectory::InputSize() const noexcept
    {
        return source_.size();
    }

    NifBlockDirectoryResult DecodeSseNifBlockDirectory(
        std::span<const std::byte> bytes)
    {
        std::uint32_t stream{};
        return DecodeSkyrimNifBlockDirectory(bytes, false, stream);
    }

    NifBlockDirectoryResult DecodeSkyrimNifBlockDirectory(
        std::span<const std::byte> bytes,
        bool allowLegacyStream83,
        std::uint32_t& streamVersionOut)
    {
        return DecodeNifBlockDirectory(bytes,
            allowLegacyStream83 ?
                [](std::uint32_t user, std::uint32_t stream) {
                    return user == kSseUserVersion &&
                        (stream == kSseStreamVersion || stream == 83u);
                } :
                [](std::uint32_t user, std::uint32_t stream) {
                    return user == kSseUserVersion && stream == kSseStreamVersion;
                },
            streamVersionOut);
    }

    NifBlockDirectoryResult DecodeFalloutNifBlockDirectory(
        std::span<const std::byte> bytes)
    {
        std::uint32_t stream{};
        auto result = DecodeNifBlockDirectory(bytes,
            [](std::uint32_t user, std::uint32_t version) {
                return user == 11u && version > 26u && version <= 34u;
            },
            stream);
        if (result.status == NifBlockDirectoryStatus::unsupportedVersion) {
            result.error = "not a Fallout 3 or New Vegas NIF (user 11, stream 27 to 34)";
        }
        return result;
    }

    NifBlockDirectoryResult DecodeFallout4NifBlockDirectory(
        std::span<const std::byte> bytes)
    {
        std::uint32_t stream{};
        auto result = DecodeNifBlockDirectory(bytes,
            [](std::uint32_t user, std::uint32_t version) {
                return user == kSseUserVersion && version == kFallout4StreamVersion;
            },
            stream);
        if (result.status == NifBlockDirectoryStatus::unsupportedVersion) {
            result.error = "not a Fallout 4 NIF (user 12, stream 130)";
        }
        return result;
    }

    NifBlockDirectoryResult DecodeNifBlockDirectory(
        std::span<const std::byte> bytes,
        NifVersionCheck accepted,
        std::uint32_t& streamVersionOut)
    {
        if (bytes.size() < kSseHeader.size()) {
            return Failure(
                NifBlockDirectoryStatus::truncated,
                "NIF is shorter than the canonical SSE header");
        }
        for (std::size_t index = 0; index < kSseHeader.size(); ++index) {
            if (std::to_integer<unsigned char>(bytes[index]) !=
                static_cast<unsigned char>(kSseHeader[index])) {
                return Failure(
                    NifBlockDirectoryStatus::invalidHeader,
                    "NIF does not begin with the canonical SSE header line");
            }
        }

        Cursor cursor(bytes.subspan(kSseHeader.size()));
        std::uint32_t fileVersion{};
        std::uint8_t endian{};
        std::uint32_t userVersion{};
        std::uint32_t blockCount{};
        std::uint32_t streamVersion{};
        if (!cursor.Read(fileVersion) || !cursor.Read(endian) ||
            !cursor.Read(userVersion) || !cursor.Read(blockCount) ||
            !cursor.Read(streamVersion)) {
            return Failure(
                NifBlockDirectoryStatus::truncated,
                "NIF version tuple is truncated");
        }
        streamVersionOut = streamVersion;
        if (fileVersion != kSseFileVersion || !accepted(userVersion, streamVersion)) {
            return Failure(
                NifBlockDirectoryStatus::unsupportedVersion,
                "only SSE NIF 20.2.0.7 user 12 stream 100 is supported");
        }
        if (endian != kLittleEndian) {
            return Failure(
                NifBlockDirectoryStatus::unsupportedEndian,
                "only little-endian SSE NIF input is supported");
        }
        if (blockCount > kMaximumBlocks) {
            return Failure(
                NifBlockDirectoryStatus::invalidBlockCount,
                "NIF block count exceeds the safety limit");
        }
        if (!SkipByteString(cursor) || !SkipByteString(cursor) ||
            !SkipByteString(cursor) ||
            // Fallout 4 has a fourth, the path the model was exported to.
            (streamVersion == kFallout4StreamVersion && !SkipByteString(cursor))) {
            return Failure(
                NifBlockDirectoryStatus::invalidBethesdaHeader,
                "NIF Bethesda header strings are truncated");
        }

        std::uint16_t blockTypeCount{};
        if (!cursor.Read(blockTypeCount)) {
            return Failure(
                NifBlockDirectoryStatus::truncated,
                "NIF block-type count is truncated");
        }
        if ((blockCount != 0u && blockTypeCount == 0u) ||
            blockTypeCount > blockCount) {
            return Failure(
                NifBlockDirectoryStatus::invalidBlockTypeTable,
                "NIF block-type count is inconsistent with block count");
        }

        NifBlockDirectory directory;
        directory.source_ = bytes;
        directory.blockTypes_.reserve(blockTypeCount);
        std::set<std::string> uniqueTypes;
        for (std::uint16_t index = 0; index < blockTypeCount; ++index) {
            std::span<const std::byte> encoded;
            if (!ReadSizedBytes(cursor, encoded)) {
                return Failure(
                    NifBlockDirectoryStatus::truncated,
                    "NIF block-type string is truncated");
            }
            if (!IsCanonicalTypeName(encoded)) {
                return Failure(
                    NifBlockDirectoryStatus::invalidBlockTypeTable,
                    "NIF block-type name is empty, oversized, or noncanonical");
            }
            auto type = ToString(encoded);
            if (!uniqueTypes.insert(type).second) {
                return Failure(
                    NifBlockDirectoryStatus::invalidBlockTypeTable,
                    "NIF block-type table contains a duplicate name");
            }
            directory.blockTypes_.push_back(std::move(type));
        }

        directory.blocks_.reserve(blockCount);
        for (std::uint32_t index = 0; index < blockCount; ++index) {
            std::uint16_t typeIndex{};
            if (!cursor.Read(typeIndex)) {
                return Failure(
                    NifBlockDirectoryStatus::truncated,
                    "NIF block-type index table is truncated");
            }
            if (typeIndex >= blockTypeCount) {
                return Failure(
                    NifBlockDirectoryStatus::invalidBlockTypeIndex,
                    "NIF block references an invalid block-type index");
            }
            directory.blocks_.push_back(NifBlockExtent{ typeIndex, 0u, 0u });
        }

        std::size_t totalBlockBytes{};
        for (auto& block : directory.blocks_) {
            if (!cursor.Read(block.dataSize)) {
                return Failure(
                    NifBlockDirectoryStatus::invalidBlockSizeTable,
                    "NIF block-size table is truncated");
            }
            if (!AddChecked(totalBlockBytes, block.dataSize, totalBlockBytes)) {
                return Failure(
                    NifBlockDirectoryStatus::invalidBlockExtent,
                    "NIF block sizes overflow the input address space");
            }
        }

        std::uint32_t stringCount{};
        if (!cursor.Read(stringCount) ||
            !cursor.Read(directory.maximumStringLength_)) {
            return Failure(
                NifBlockDirectoryStatus::truncated,
                "NIF string-table header is truncated");
        }
        if (stringCount > kMaximumStrings) {
            return Failure(
                NifBlockDirectoryStatus::invalidStringTable,
                "NIF string count exceeds the safety limit");
        }
        directory.strings_.reserve(stringCount);
        for (std::uint32_t index = 0; index < stringCount; ++index) {
            std::span<const std::byte> encoded;
            if (!ReadSizedBytes(cursor, encoded)) {
                return Failure(
                    NifBlockDirectoryStatus::truncated,
                    "NIF string-table entry is truncated");
            }
            if (encoded.size() > directory.maximumStringLength_) {
                return Failure(
                    NifBlockDirectoryStatus::invalidStringTable,
                    "NIF string exceeds its declared maximum length");
            }
            directory.strings_.push_back(ToString(encoded));
        }

        std::uint32_t groupCount{};
        if (!cursor.Read(groupCount)) {
            return Failure(
                NifBlockDirectoryStatus::truncated,
                "NIF group count is truncated");
        }
        if (groupCount > kMaximumGroups) {
            return Failure(
                NifBlockDirectoryStatus::invalidGroupTable,
                "NIF group count exceeds the safety limit");
        }
        directory.groupSizes_.reserve(groupCount);
        for (std::uint32_t index = 0; index < groupCount; ++index) {
            std::uint32_t groupSize{};
            if (!cursor.Read(groupSize)) {
                return Failure(
                    NifBlockDirectoryStatus::truncated,
                    "NIF group-size table is truncated");
            }
            directory.groupSizes_.push_back(groupSize);
        }

        const auto relativeBlockStart = cursor.Position();
        std::size_t relativeOffset{};
        for (auto& block : directory.blocks_) {
            std::size_t absoluteOffset{};
            if (!AddChecked(kSseHeader.size(), relativeBlockStart, absoluteOffset) ||
                !AddChecked(absoluteOffset, relativeOffset, absoluteOffset)) {
                return Failure(
                    NifBlockDirectoryStatus::invalidBlockExtent,
                    "NIF block offset overflows the input address space");
            }
            block.dataOffset = absoluteOffset;
            if (!AddChecked(relativeOffset, block.dataSize, relativeOffset)) {
                return Failure(
                    NifBlockDirectoryStatus::invalidBlockExtent,
                    "NIF block extent overflows the input address space");
            }
        }
        if (relativeOffset != totalBlockBytes ||
            totalBlockBytes > cursor.Remaining() ||
            !cursor.Skip(totalBlockBytes)) {
            return Failure(
                NifBlockDirectoryStatus::invalidBlockExtent,
                "NIF block extents exceed the input");
        }

        std::uint32_t rootCount{};
        if (!cursor.Read(rootCount)) {
            return Failure(
                NifBlockDirectoryStatus::truncated,
                "NIF footer root count is truncated");
        }
        if (rootCount > kMaximumRoots) {
            return Failure(
                NifBlockDirectoryStatus::invalidFooter,
                "NIF footer root count exceeds the safety limit");
        }
        std::size_t rootBytes{};
        if (!MultiplyChecked(rootCount, sizeof(std::uint32_t), rootBytes)) {
            return Failure(
                NifBlockDirectoryStatus::invalidFooter,
                "NIF footer root list overflows the input address space");
        }
        if (cursor.Remaining() < rootBytes) {
            return Failure(
                NifBlockDirectoryStatus::truncated,
                "NIF footer root list is truncated");
        }
        if (cursor.Remaining() != rootBytes) {
            return Failure(
                NifBlockDirectoryStatus::invalidFooter,
                "NIF contains bytes outside its exact footer root list");
        }
        directory.rootIndices_.reserve(rootCount);
        for (std::uint32_t index = 0; index < rootCount; ++index) {
            std::uint32_t rootIndex{};
            if (!cursor.Read(rootIndex) || rootIndex >= blockCount) {
                return Failure(
                    NifBlockDirectoryStatus::invalidFooter,
                    "NIF footer contains an invalid root index");
            }
            directory.rootIndices_.push_back(rootIndex);
        }
        if (!cursor.AtEnd()) {
            return Failure(
                NifBlockDirectoryStatus::invalidFooter,
                "NIF footer does not end at the input boundary");
        }
        return {
            NifBlockDirectoryStatus::ready,
            std::move(directory),
            {},
        };
    }
}
