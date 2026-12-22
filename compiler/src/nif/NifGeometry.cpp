#include "ogc/nif/NifGeometry.h"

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
        // Skyrim LE (Oldrim) assets share version 20.2.0.7/user 12 but use
        // Bethesda stream 83 and legacy NiTriShape + NiTriShapeData geometry.
        constexpr std::uint32_t kLeStreamVersion = 83u;
        constexpr std::uint16_t kLeVectorHasUv = 0x0001u;
        constexpr std::uint16_t kLeVectorHasTangents = 0x1000u;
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
            // BSLeafAnimNode adds no serialized fields to NiNode; ParseRoot's
            // exact-size check still rejects any layout that differs.
            return type == "NiNode" || type == "BSFadeNode" ||
                type == "BSLeafAnimNode";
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

    namespace
    {
        [[nodiscard]] bool IsSupportedLegacyGeometryType(
            std::string_view type) noexcept
        {
            return type == "NiTriShape" || type == "BSLODTriShape";
        }

        // Stream-83 NiTriShape/BSLODTriShape: the NiAVObject prefix matches
        // stream 100, followed by data/skin references, the 20.2.0.7 material
        // arrays, and shader/alpha property references.
        [[nodiscard]] NifGeometryResult ParseLegacyShape(
            std::span<const std::byte> block,
            std::string_view type,
            std::uint32_t blockCount,
            std::uint32_t stringCount,
            std::uint32_t& dataIndex)
        {
            Cursor cursor(block);
            std::uint32_t skinIndex{};
            std::uint32_t materialCount{};
            std::size_t materialBytes{};
            std::uint8_t materialNeedsUpdate{};
            if (!ReadObjectNetPrefix(cursor, blockCount, stringCount) ||
                !cursor.Skip(56u) ||
                !ReadReference(cursor, blockCount) ||
                !cursor.Read(dataIndex) ||
                !cursor.Read(skinIndex) ||
                !cursor.Read(materialCount) ||
                materialCount > kMaximumBlocks ||
                !MultiplyChecked(materialCount, 8u, materialBytes) ||
                !cursor.Skip(materialBytes) ||
                !cursor.Skip(4u) ||
                !cursor.Read(materialNeedsUpdate) ||
                !ReadReference(cursor, blockCount) ||
                !ReadReference(cursor, blockCount) ||
                (type == "BSLODTriShape" && !cursor.Skip(12u)) ||
                !cursor.AtEnd()) {
                return Failure(
                    NifGeometryStatus::malformedGeometry,
                    "legacy NiTriShape block does not match its declared size");
            }
            if (dataIndex == kNoReference || dataIndex >= blockCount) {
                return Failure(
                    NifGeometryStatus::malformedGeometry,
                    "legacy NiTriShape has no NiTriShapeData reference");
            }
            if (skinIndex != kNoReference) {
                return Failure(
                    NifGeometryStatus::unsupportedGeometryType,
                    "skinned legacy NiTriShape grass is not supported");
            }
            return { NifGeometryStatus::ready, {}, {} };
        }

        [[nodiscard]] bool SkipElements(
            Cursor& cursor,
            std::size_t count,
            std::size_t elementBytes) noexcept
        {
            std::size_t bytes{};
            return MultiplyChecked(count, elementBytes, bytes) &&
                cursor.Skip(bytes);
        }

        // Stream-83 NiTriShapeData. Every field is walked so the parse must
        // end exactly at the block size; counts are not guessed from a tail.
        [[nodiscard]] NifGeometryResult ParseLegacyShapeData(
            std::span<const std::byte> block,
            std::uint16_t& triangleCount,
            std::uint16_t& vertexCount)
        {
            Cursor cursor(block);
            std::uint32_t groupId{};
            std::uint8_t keepFlags{};
            std::uint8_t compressFlags{};
            std::uint8_t hasVertices{};
            std::uint16_t vectorFlags{};
            std::uint32_t materialCrc{};
            std::uint8_t hasNormals{};
            std::uint8_t hasColors{};
            std::uint16_t consistency{};
            std::uint32_t additionalData{};
            std::uint32_t trianglePoints{};
            std::uint8_t hasTriangles{};
            std::uint16_t matchGroupCount{};
            const auto malformed = [] {
                return Failure(
                    NifGeometryStatus::malformedGeometry,
                    "legacy NiTriShapeData does not match its declared size");
            };
            if (!cursor.Read(groupId) || !cursor.Read(vertexCount) ||
                !cursor.Read(keepFlags) || !cursor.Read(compressFlags) ||
                !cursor.Read(hasVertices) || hasVertices > 1u ||
                (hasVertices && !SkipElements(cursor, vertexCount, 12u)) ||
                !cursor.Read(vectorFlags) || !cursor.Read(materialCrc) ||
                !cursor.Read(hasNormals) || hasNormals > 1u ||
                (hasNormals && !SkipElements(cursor, vertexCount, 12u)) ||
                (hasNormals && (vectorFlags & kLeVectorHasTangents) != 0u &&
                    !SkipElements(cursor, vertexCount, 24u)) ||
                !cursor.Skip(16u) ||
                !cursor.Read(hasColors) || hasColors > 1u ||
                (hasColors && !SkipElements(cursor, vertexCount, 16u)) ||
                ((vectorFlags & kLeVectorHasUv) != 0u &&
                    !SkipElements(cursor, vertexCount, 8u)) ||
                !cursor.Read(consistency) || !cursor.Read(additionalData) ||
                !cursor.Read(triangleCount) || !cursor.Read(trianglePoints) ||
                !cursor.Read(hasTriangles) || hasTriangles > 1u ||
                (hasTriangles && !SkipElements(cursor, triangleCount, 6u)) ||
                !cursor.Read(matchGroupCount)) {
                return malformed();
            }
            for (std::uint16_t group = 0; group < matchGroupCount; ++group) {
                std::uint16_t count{};
                if (!cursor.Read(count) || !SkipElements(cursor, count, 2u)) {
                    return malformed();
                }
            }
            if (!cursor.AtEnd() || hasVertices != 1u || hasTriangles != 1u ||
                trianglePoints != 3u * static_cast<std::uint32_t>(triangleCount)) {
                return malformed();
            }
            return { NifGeometryStatus::ready, {}, {} };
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
            (streamVersion != kSseStreamVersion &&
                streamVersion != kLeStreamVersion)) {
            return Failure(
                NifGeometryStatus::unsupportedVersion,
                "only NIF 20.2.0.7 user 12 stream 100 (SSE) or 83 (LE) is supported");
        }
        const bool legacy = streamVersion == kLeStreamVersion;
        if (endian != kLittleEndian) {
            return Failure(
                NifGeometryStatus::unsupportedEndian,
                "only little-endian SSE NIF input is supported");
        }
        // Say which check failed: a grass model needs a root node and at
        // least one shape, so one block is refused as well as none.
        if (blockCount < 2u) {
            return Failure(
                NifGeometryStatus::invalidHeader,
                "NIF has " + std::to_string(blockCount) +
                    " block(s); a grass model needs a root node and a shape");
        }
        if (blockCount > kMaximumBlocks) {
            return Failure(
                NifGeometryStatus::invalidHeader,
                "NIF claims " + std::to_string(blockCount) +
                    " blocks, more than any valid file; it is probably damaged");
        }
        if (!SkipByteString(cursor) || !SkipByteString(cursor) ||
            !SkipByteString(cursor)) {
            return Failure(
                NifGeometryStatus::truncated,
                "NIF ends inside its Bethesda header (the file is cut short)");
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
        if (legacy) {
            if (!IsSupportedLegacyGeometryType(childType)) {
                return Failure(
                    NifGeometryStatus::unsupportedGeometryType,
                    "LE NiNode childRefs[0] is not an NiTriShape or BSLODTriShape");
            }
            std::uint32_t dataIndex{};
            if (auto shape = ParseLegacyShape(
                    blockSpan(childIndex), childType, blockCount, stringCount,
                    dataIndex);
                !shape) {
                return shape;
            }
            if (blockTypes[blockTypeIndices[dataIndex]] != "NiTriShapeData") {
                return Failure(
                    NifGeometryStatus::unsupportedGeometryType,
                    "LE NiTriShape data block is not NiTriShapeData");
            }
            NifGeometryMetadata metadata{};
            if (auto data = ParseLegacyShapeData(
                    blockSpan(dataIndex), metadata.triangleCount,
                    metadata.vertexCount);
                !data) {
                return data;
            }
            metadata.childBlockIndex = childIndex;
            metadata.rootBlockType = rootType;
            metadata.blockType = childType;
            if (metadata.triangleCount == 0u || metadata.vertexCount == 0u) {
                return {
                    NifGeometryStatus::emptyGeometry,
                    std::move(metadata),
                    "grass geometry has a zero triangle or vertex count",
                };
            }
            return { NifGeometryStatus::ready, std::move(metadata), {} };
        }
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
