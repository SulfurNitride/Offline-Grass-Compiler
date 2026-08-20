#include "ogc/NifGeometry.h"

#include <array>
#include <limits>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace ogc
{
    namespace
    {
        constexpr std::string_view kSseHeader =
            "Gamebryo File Format, Version 20.2.0.7\n";
        constexpr std::uint32_t kSseFileVersion = 0x14020007u;
        constexpr std::uint32_t kSseUserVersion = 12u;
        constexpr std::uint32_t kSseStreamVersion = 100u;
        constexpr std::uint8_t kLittleEndian = 1u;
        constexpr std::uint32_t kNoReference = 0xFFFFFFFFu;
        constexpr std::uint32_t kMaximumBlocks = 1024u * 1024u;
        constexpr std::uint32_t kMaximumStrings = 1024u * 1024u;

        [[nodiscard]] NifGeometryResult Failure(
            NifGeometryStatus status,
            std::string error)
        {
            return { status, {}, std::move(error) };
        }

        [[nodiscard]] bool AddChecked(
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

        [[nodiscard]] bool MultiplyChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left != 0 &&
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
            [[nodiscard]] bool Read(T& value) noexcept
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

            [[nodiscard]] bool Skip(std::size_t size) noexcept
            {
                if (Remaining() < size) {
                    return false;
                }
                position_ += size;
                return true;
            }

            [[nodiscard]] bool ReadBytes(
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

            [[nodiscard]] std::size_t Position() const noexcept
            {
                return position_;
            }

            [[nodiscard]] std::size_t Remaining() const noexcept
            {
                return bytes_.size() - position_;
            }

            [[nodiscard]] bool AtEnd() const noexcept
            {
                return position_ == bytes_.size();
            }

        private:
            std::span<const std::byte> bytes_;
            std::size_t position_{};
        };

        [[nodiscard]] bool IsBlockTypeName(
            std::span<const std::byte> bytes) noexcept
        {
            if (bytes.empty()) {
                return false;
            }
            for (const auto value : bytes) {
                const auto character = std::to_integer<unsigned char>(value);
                if (character < 0x21u || character > 0x7Eu) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool ReadSizedBytes(
            Cursor& cursor,
            std::span<const std::byte>& value) noexcept
        {
            std::uint32_t size{};
            return cursor.Read(size) && cursor.ReadBytes(size, value);
        }

        [[nodiscard]] bool SkipByteString(Cursor& cursor) noexcept
        {
            std::uint8_t size{};
            return cursor.Read(size) && cursor.Skip(size);
        }

        [[nodiscard]] bool ValidReference(
            std::uint32_t reference,
            std::uint32_t blockCount) noexcept
        {
            return reference == kNoReference || reference < blockCount;
        }

        [[nodiscard]] bool ReadReference(
            Cursor& cursor,
            std::uint32_t blockCount) noexcept
        {
            std::uint32_t reference{};
            return cursor.Read(reference) &&
                ValidReference(reference, blockCount);
        }

        [[nodiscard]] bool ReadReferenceArray(
            Cursor& cursor,
            std::uint32_t blockCount,
            std::vector<std::uint32_t>* values = nullptr) noexcept
        {
            std::uint32_t count{};
            if (!cursor.Read(count) || count > kMaximumBlocks) {
                return false;
            }
            std::size_t byteCount{};
            if (!MultiplyChecked(count, sizeof(std::uint32_t), byteCount) ||
                cursor.Remaining() < byteCount) {
                return false;
            }
            if (values != nullptr) {
                values->clear();
                values->reserve(count);
            }
            for (std::uint32_t index = 0; index < count; ++index) {
                std::uint32_t reference{};
                if (!cursor.Read(reference) ||
                    !ValidReference(reference, blockCount)) {
                    return false;
                }
                if (values != nullptr) {
                    values->push_back(reference);
                }
            }
            return true;
        }

        [[nodiscard]] bool ReadObjectNetPrefix(
            Cursor& cursor,
            std::uint32_t blockCount,
            std::uint32_t stringCount) noexcept
        {
            std::uint32_t nameIndex{};
            if (!cursor.Read(nameIndex) ||
                (nameIndex != kNoReference && nameIndex >= stringCount)) {
                return false;
            }
            return ReadReferenceArray(cursor, blockCount) &&
                ReadReference(cursor, blockCount);
        }

        [[nodiscard]] NifGeometryResult ParseRoot(
            std::span<const std::byte> block,
            std::uint32_t blockCount,
            std::uint32_t stringCount,
            std::uint32_t& childIndex)
        {
            Cursor cursor(block);
            if (!ReadObjectNetPrefix(cursor, blockCount, stringCount) ||
                !cursor.Skip(56u) ||
                !ReadReference(cursor, blockCount)) {
                return Failure(
                    NifGeometryStatus::invalidRoot,
                    "block zero NiNode prefix is malformed");
            }

            std::uint32_t childCount{};
            if (!cursor.Read(childCount) || childCount > kMaximumBlocks) {
                return Failure(
                    NifGeometryStatus::invalidRoot,
                    "block zero NiNode child array is malformed");
            }
            if (childCount == 0u) {
                return Failure(
                    NifGeometryStatus::missingRootChild,
                    "block zero NiNode has no childRefs[0]");
            }
            if (!cursor.Read(childIndex)) {
                return Failure(
                    NifGeometryStatus::invalidRoot,
                    "block zero NiNode childRefs[0] is truncated");
            }
            if (childIndex == kNoReference || childIndex == 0u ||
                childIndex >= blockCount) {
                return Failure(
                    NifGeometryStatus::invalidRootChild,
                    "block zero NiNode childRefs[0] is null, self-referential, or out of range");
            }
            for (std::uint32_t index = 1u; index < childCount; ++index) {
                if (!ReadReference(cursor, blockCount)) {
                    return Failure(
                        NifGeometryStatus::invalidRoot,
                        "block zero NiNode child array is malformed");
                }
            }
            if (!ReadReferenceArray(cursor, blockCount) || !cursor.AtEnd()) {
                return Failure(
                    NifGeometryStatus::invalidRoot,
                    "block zero NiNode arrays do not match its declared size");
            }
            return { NifGeometryStatus::ready, {}, {} };
        }

        [[nodiscard]] bool IsSupportedGeometryType(
            std::string_view type) noexcept
        {
            constexpr std::array supported{
                std::string_view("BSTriShape"),
                std::string_view("BSSubIndexTriShape"),
                std::string_view("BSMeshLODTriShape"),
                std::string_view("BSDynamicTriShape"),
            };
            for (const auto candidate : supported) {
                if (type == candidate) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] bool IsSupportedRootType(
            std::string_view type) noexcept
        {
            return type == "NiNode" || type == "BSFadeNode";
        }

        [[nodiscard]] NifGeometryResult ParseGeometry(
            std::span<const std::byte> block,
            std::string_view rootType,
            std::string_view type,
            std::uint32_t childIndex,
            std::uint32_t blockCount,
            std::uint32_t stringCount)
        {
            Cursor cursor(block);
            if (!ReadObjectNetPrefix(cursor, blockCount, stringCount) ||
                !cursor.Skip(56u) ||
                !ReadReference(cursor, blockCount) ||
                !cursor.Skip(16u) ||
                !ReadReference(cursor, blockCount) ||
                !ReadReference(cursor, blockCount) ||
                !ReadReference(cursor, blockCount)) {
                return Failure(
                    NifGeometryStatus::malformedGeometry,
                    "BSTriShape prefix is malformed");
            }

            std::uint64_t vertexDescription{};
            std::uint16_t triangleCount{};
            std::uint16_t vertexCount{};
            std::uint32_t dataSize{};
            if (!cursor.Read(vertexDescription) ||
                !cursor.Read(triangleCount) ||
                !cursor.Read(vertexCount) ||
                !cursor.Read(dataSize)) {
                return Failure(
                    NifGeometryStatus::malformedGeometry,
                    "BSTriShape geometry counts are truncated");
            }

            const auto vertexStride = static_cast<std::size_t>(
                vertexDescription & 0xFu) * 4u;
            std::size_t vertexBytes{};
            std::size_t triangleBytes{};
            std::size_t expectedDataSize{};
            if (!MultiplyChecked(vertexStride, vertexCount, vertexBytes) ||
                !MultiplyChecked(6u, triangleCount, triangleBytes) ||
                !AddChecked(vertexBytes, triangleBytes, expectedDataSize) ||
                expectedDataSize != dataSize || !cursor.Skip(dataSize)) {
                return Failure(
                    NifGeometryStatus::malformedGeometry,
                    "BSTriShape dataSize does not match its descriptor and counts");
            }

            std::uint32_t particleDataSize{};
            if (!cursor.Read(particleDataSize)) {
                return Failure(
                    NifGeometryStatus::malformedGeometry,
                    "BSTriShape particle-data size is truncated");
            }
            if (particleDataSize != 0u) {
                std::size_t expectedParticleUnits{};
                std::size_t vertexParticleUnits{};
                std::size_t triangleParticleUnits{};
                std::size_t particleBytes{};
                if (!MultiplyChecked(6u, vertexCount, vertexParticleUnits) ||
                    !MultiplyChecked(3u, triangleCount, triangleParticleUnits) ||
                    !AddChecked(
                        vertexParticleUnits,
                        triangleParticleUnits,
                        expectedParticleUnits) ||
                    expectedParticleUnits != particleDataSize ||
                    !MultiplyChecked(particleDataSize, 2u, particleBytes) ||
                    !cursor.Skip(particleBytes)) {
                    return Failure(
                        NifGeometryStatus::malformedGeometry,
                        "BSTriShape particle data is inconsistent");
                }
            }

            if (type == "BSSubIndexTriShape") {
                std::uint32_t segmentCount{};
                std::size_t segmentBytes{};
                if (!cursor.Read(segmentCount) ||
                    !MultiplyChecked(segmentCount, 9u, segmentBytes) ||
                    !cursor.Skip(segmentBytes)) {
                    return Failure(
                        NifGeometryStatus::malformedGeometry,
                        "BSSubIndexTriShape segment data is malformed");
                }
            }
            else if (type == "BSMeshLODTriShape") {
                if (!cursor.Skip(12u)) {
                    return Failure(
                        NifGeometryStatus::malformedGeometry,
                        "BSMeshLODTriShape LOD sizes are truncated");
                }
            }
            else if (type == "BSDynamicTriShape") {
                std::uint32_t dynamicDataSize{};
                std::size_t expectedDynamicSize{};
                if (!cursor.Read(dynamicDataSize) ||
                    !MultiplyChecked(16u, vertexCount, expectedDynamicSize) ||
                    dynamicDataSize != expectedDynamicSize ||
                    !cursor.Skip(expectedDynamicSize)) {
                    return Failure(
                        NifGeometryStatus::malformedGeometry,
                        "BSDynamicTriShape dynamic data is inconsistent");
                }
            }

            if (!cursor.AtEnd()) {
                return Failure(
                    NifGeometryStatus::malformedGeometry,
                    "geometry block has bytes outside the supported SSE layout");
            }
            NifGeometryMetadata metadata{
                triangleCount,
                vertexCount,
                childIndex,
                std::string(rootType),
                std::string(type),
            };
            if (triangleCount == 0u || vertexCount == 0u) {
                return {
                    NifGeometryStatus::emptyGeometry,
                    std::move(metadata),
                    "grass geometry has a zero triangle or vertex count",
                };
            }
            return {
                NifGeometryStatus::ready,
                std::move(metadata),
                {},
            };
        }
    }

    NifGeometryResult DecodeSseGrassNifGeometry(
        std::span<const std::byte> bytes)
    {
        if (bytes.size() < kSseHeader.size()) {
            return Failure(
                NifGeometryStatus::truncated,
                "NIF is shorter than the canonical SSE header");
        }
        for (std::size_t index = 0; index < kSseHeader.size(); ++index) {
            if (std::to_integer<unsigned char>(bytes[index]) !=
                static_cast<unsigned char>(kSseHeader[index])) {
                return Failure(
                    NifGeometryStatus::invalidHeader,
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
                NifGeometryStatus::truncated,
                "NIF version tuple is truncated");
        }
        if (fileVersion != kSseFileVersion ||
            userVersion != kSseUserVersion ||
            streamVersion != kSseStreamVersion) {
            return Failure(
                NifGeometryStatus::unsupportedVersion,
                "only SSE NIF 20.2.0.7 user 12 stream 100 is supported");
        }
        if (endian != kLittleEndian) {
            return Failure(
                NifGeometryStatus::unsupportedEndian,
                "only little-endian SSE NIF input is supported");
        }
        if (blockCount < 2u || blockCount > kMaximumBlocks ||
            !SkipByteString(cursor) || !SkipByteString(cursor) ||
            !SkipByteString(cursor)) {
            return Failure(
                NifGeometryStatus::invalidHeader,
                "NIF block count or Bethesda header strings are invalid");
        }

        std::uint16_t blockTypeCount{};
        if (!cursor.Read(blockTypeCount) || blockTypeCount == 0u ||
            blockTypeCount > blockCount) {
            return Failure(
                NifGeometryStatus::invalidBlockTable,
                "NIF block-type count is invalid");
        }
        std::vector<std::string> blockTypes;
        blockTypes.reserve(blockTypeCount);
        std::set<std::string> uniqueTypes;
        for (std::uint16_t index = 0; index < blockTypeCount; ++index) {
            std::span<const std::byte> encoded;
            if (!ReadSizedBytes(cursor, encoded) || !IsBlockTypeName(encoded)) {
                return Failure(
                    NifGeometryStatus::invalidBlockTable,
                    "NIF block-type string is truncated or noncanonical");
            }
            std::string type;
            type.reserve(encoded.size());
            for (const auto value : encoded) {
                type.push_back(static_cast<char>(
                    std::to_integer<unsigned char>(value)));
            }
            if (!uniqueTypes.insert(type).second) {
                return Failure(
                    NifGeometryStatus::invalidBlockTable,
                    "NIF block-type table contains a duplicate name");
            }
            blockTypes.push_back(std::move(type));
        }

        std::vector<std::uint16_t> blockTypeIndices;
        blockTypeIndices.reserve(blockCount);
        for (std::uint32_t index = 0; index < blockCount; ++index) {
            std::uint16_t typeIndex{};
            if (!cursor.Read(typeIndex) || typeIndex >= blockTypeCount) {
                return Failure(
                    NifGeometryStatus::invalidBlockTable,
                    "NIF block references an invalid block-type index");
            }
            blockTypeIndices.push_back(typeIndex);
        }

        std::vector<std::uint32_t> blockSizes;
        blockSizes.reserve(blockCount);
        for (std::uint32_t index = 0; index < blockCount; ++index) {
            std::uint32_t size{};
            if (!cursor.Read(size)) {
                return Failure(
                    NifGeometryStatus::invalidBlockTable,
                    "NIF block-size table is truncated");
            }
            blockSizes.push_back(size);
        }

        std::uint32_t stringCount{};
        std::uint32_t maximumStringLength{};
        if (!cursor.Read(stringCount) || !cursor.Read(maximumStringLength) ||
            stringCount > kMaximumStrings) {
            return Failure(
                NifGeometryStatus::invalidBlockTable,
                "NIF string-table header is invalid");
        }
        for (std::uint32_t index = 0; index < stringCount; ++index) {
            std::span<const std::byte> encoded;
            if (!ReadSizedBytes(cursor, encoded) ||
                encoded.size() > maximumStringLength) {
                return Failure(
                    NifGeometryStatus::invalidBlockTable,
                    "NIF string-table entry exceeds its declared maximum");
            }
        }

        std::uint32_t groupCount{};
        std::size_t groupBytes{};
        if (!cursor.Read(groupCount) || groupCount > kMaximumBlocks ||
            !MultiplyChecked(groupCount, sizeof(std::uint32_t), groupBytes) ||
            !cursor.Skip(groupBytes)) {
            return Failure(
                NifGeometryStatus::invalidBlockTable,
                "NIF group table is invalid");
        }

        const auto relativeBlockStart = cursor.Position();
        std::vector<std::size_t> blockOffsets;
        blockOffsets.reserve(blockCount);
        std::size_t totalBlockBytes{};
        for (const auto blockSize : blockSizes) {
            blockOffsets.push_back(totalBlockBytes);
            if (!AddChecked(totalBlockBytes, blockSize, totalBlockBytes)) {
                return Failure(
                    NifGeometryStatus::invalidBlockTable,
                    "NIF block sizes overflow the input address space");
            }
        }
        std::size_t blocksAndFooter{};
        if (!AddChecked(totalBlockBytes, 8u, blocksAndFooter) ||
            cursor.Remaining() != blocksAndFooter) {
            return Failure(
                NifGeometryStatus::invalidBlockTable,
                "NIF block sizes do not end at the canonical footer");
        }

        if (!cursor.Skip(totalBlockBytes)) {
            return Failure(
                NifGeometryStatus::invalidBlockTable,
                "NIF block data is truncated");
        }
        std::uint32_t rootCount{};
        std::uint32_t rootIndex{};
        if (!cursor.Read(rootCount) || !cursor.Read(rootIndex) ||
            !cursor.AtEnd() || rootCount != 1u || rootIndex != 0u) {
            return Failure(
                NifGeometryStatus::invalidFooter,
                "NIF footer must name block zero as its only root");
        }

        const auto blockDataStart = kSseHeader.size() + relativeBlockStart;
        const auto blockSpan = [&](std::uint32_t index) {
            return bytes.subspan(
                blockDataStart + blockOffsets[index],
                blockSizes[index]);
        };
        const auto& rootType = blockTypes[blockTypeIndices[0]];
        if (!IsSupportedRootType(rootType)) {
            return Failure(
                NifGeometryStatus::invalidRoot,
                "NIF block zero is not a supported NiNode-family root");
        }
        std::uint32_t childIndex{};
        const auto rootResult = ParseRoot(
            blockSpan(0u),
            blockCount,
            stringCount,
            childIndex);
        if (!rootResult) {
            return rootResult;
        }

        const auto& childType = blockTypes[blockTypeIndices[childIndex]];
        if (!IsSupportedGeometryType(childType)) {
            return Failure(
                NifGeometryStatus::unsupportedGeometryType,
                "NiNode childRefs[0] is not an inline BSTriShape-family block");
        }
        return ParseGeometry(
            blockSpan(childIndex),
            rootType,
            childType,
            childIndex,
            blockCount,
            stringCount);
    }
}
