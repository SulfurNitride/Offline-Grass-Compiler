#include "ogc/nif/NifBlockDirectory.h"
#include "ogc/nif/NifCompressedMeshData.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    constexpr std::string_view kHeader =
        "Gamebryo File Format, Version 20.2.0.7\n";

    using Status = ogc::NifMeshDataStatus;

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    template <class T>
    std::size_t Append(std::vector<std::byte>& bytes, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        const auto offset = bytes.size();
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (value >> (index * 8u)) & static_cast<T>(0xFFu)));
        }
        return offset;
    }

    template <class T>
    void Write(std::vector<std::byte>& bytes, std::size_t offset, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        Require(offset <= bytes.size() && sizeof(T) <= bytes.size() - offset,
            "synthetic write is in bounds");
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes[offset + index] = static_cast<std::byte>(
                (value >> (index * 8u)) & static_cast<T>(0xFFu));
        }
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view text)
    {
        for (const auto character : text)
            bytes.push_back(static_cast<std::byte>(character));
    }

    void AppendSizedText(std::vector<std::byte>& bytes, std::string_view text)
    {
        Append(bytes, static_cast<std::uint32_t>(text.size()));
        AppendText(bytes, text);
    }

    std::size_t AppendFloat(std::vector<std::byte>& bytes, float value)
    {
        return Append(bytes, std::bit_cast<std::uint32_t>(value));
    }

    void AppendVector4(
        std::vector<std::byte>& bytes,
        float first,
        std::vector<std::size_t>* offsets = nullptr)
    {
        for (std::uint32_t index = 0; index < 4u; ++index) {
            const auto offset = AppendFloat(bytes, first + static_cast<float>(index));
            if (offsets) offsets->push_back(offset);
        }
    }

    void AppendCountedU16(
        std::vector<std::byte>& bytes,
        std::initializer_list<std::uint16_t> values)
    {
        Append(bytes, static_cast<std::uint32_t>(values.size()));
        for (const auto value : values) Append(bytes, value);
    }

    struct Payload
    {
        std::vector<std::byte> bytes;
        std::size_t floatOffset{};
        std::size_t materials32CountOffset{};
        std::size_t chunkVerticesCountOffset{};
    };

    Payload BuildPayload()
    {
        Payload result;
        for (std::uint32_t value = 1u; value <= 4u; ++value)
            Append(result.bytes, value);
        result.floatOffset = AppendFloat(result.bytes, 0.25F);
        AppendVector4(result.bytes, -4.0F);
        AppendVector4(result.bytes, 4.0F);
        Append(result.bytes, std::uint8_t{ 5u });
        Append(result.bytes, std::uint8_t{ 6u });
        result.materials32CountOffset = Append(result.bytes, std::uint32_t{ 1u });
        Append(result.bytes, std::uint32_t{ 0x12345678u });
        Append(result.bytes, std::uint32_t{ 1u });
        Append(result.bytes, std::uint32_t{ 0x0001FFFFu });
        Append(result.bytes, std::uint32_t{ 1u });
        Append(result.bytes, std::uint32_t{ 0x000001FFu });
        Append(result.bytes, std::uint32_t{ 1u });
        Append(result.bytes, std::uint32_t{ 0xABCDEF01u });
        Append(result.bytes, std::uint8_t{ 7u });
        Append(result.bytes, std::uint8_t{ 8u });
        Append(result.bytes, std::uint16_t{ 9u });
        Append(result.bytes, std::uint32_t{ 0u });
        Append(result.bytes, std::uint32_t{ 1u });
        AppendVector4(result.bytes, 10.0F);
        AppendVector4(result.bytes, 14.0F);
        Append(result.bytes, std::uint32_t{ 1u });
        AppendVector4(result.bytes, 18.0F);
        Append(result.bytes, std::uint32_t{ 1u });
        Append(result.bytes, std::uint16_t{ 1u });
        Append(result.bytes, std::uint16_t{ 2u });
        Append(result.bytes, std::uint16_t{ 3u });
        Append(result.bytes, std::uint32_t{ 0x1234FEDCu });
        Append(result.bytes, std::uint16_t{ 4u });
        Append(result.bytes, std::uint32_t{ 1u });
        AppendVector4(result.bytes, 22.0F);
        Append(result.bytes, std::uint32_t{ 23u });
        Append(result.bytes, std::uint16_t{ 24u });
        Append(result.bytes, std::uint16_t{ 25u });
        result.chunkVerticesCountOffset = result.bytes.size();
        AppendCountedU16(result.bytes, { 26u });
        AppendCountedU16(result.bytes, { 27u, 28u });
        AppendCountedU16(result.bytes, { 29u, 30u, 31u });
        AppendCountedU16(result.bytes, { 32u, 33u, 34u, 35u });
        Append(result.bytes, std::uint32_t{ 0u });
        return result;
    }

    std::vector<std::byte> BuildNif(const std::vector<std::byte>& block, std::string_view type)
    {
        std::vector<std::byte> bytes;
        AppendText(bytes, kHeader);
        Append(bytes, std::uint32_t{ 0x14020007u });
        Append(bytes, std::uint8_t{ 1u });
        Append(bytes, std::uint32_t{ 12u });
        Append(bytes, std::uint32_t{ 1u });
        Append(bytes, std::uint32_t{ 100u });
        for (int text = 0; text < 3; ++text) Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint16_t{ 1u });
        AppendSizedText(bytes, type);
        Append(bytes, std::uint16_t{ 0u });
        Append(bytes, static_cast<std::uint32_t>(block.size()));
        for (int empty = 0; empty < 3; ++empty) Append(bytes, std::uint32_t{ 0u });
        bytes.insert(bytes.end(), block.begin(), block.end());
        Append(bytes, std::uint32_t{ 1u });
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    Status Decode(const std::vector<std::byte>& block, ogc::NifCompressedMeshDataRecord& record,
        std::string_view type = "bhkCompressedMeshShapeData", std::uint32_t index = 0u)
    {
        const auto bytes = BuildNif(block, type);
        const auto directory = ogc::DecodeSseNifBlockDirectory(bytes);
        Require(static_cast<bool>(directory), "synthetic directory decodes");
        return ogc::DecodeSseCompressedMeshDataBlock(directory.directory, index, record);
    }

    void RequireStatus(const std::vector<std::byte>& block, Status status, const char* message)
    {
        ogc::NifCompressedMeshDataRecord record;
        Require(Decode(block, record) == status, message);
    }

    void TestFields()
    {
        ogc::NifCompressedMeshDataRecord data;
        Require(Decode(BuildPayload().bytes, data) == Status::ready, "a complete block decodes");
        Require(data.error == 0.25F, "error");
        Require(
            data.materials16 == std::vector<std::uint32_t>{ 0x0001FFFFu } &&
                data.materials8 == std::vector<std::uint32_t>{ 0x000001FFu } &&
                data.materials.size() == 1u && data.transforms.size() == 1u &&
                data.bigVertices.size() == 1u && data.bigTriangles.size() == 1u &&
                data.chunks.size() == 1u,
            "material widths and all arrays are kept");
        Require(
            data.bigTriangles[0].material == 0x1234FEDCu &&
                data.chunks[0].vertices.size() == 1u &&
                data.chunks[0].indices.size() == 2u &&
                data.chunks[0].strips.size() == 3u &&
                data.chunks[0].weldingInformation.size() == 4u,
            "big triangles and chunk arrays are kept");
        Require(Decode(BuildPayload().bytes, data, "bhkMoppBvTreeShape") == Status::wrongBlockType,
            "another block type is refused");
        Require(Decode(BuildPayload().bytes, data, "bhkCompressedMeshShapeData", 7u) ==
            Status::invalidBlockReference, "a block index out of range is refused");
    }

    void TestMalformed()
    {
        const auto complete = BuildPayload();
        for (std::size_t size = 0; size < complete.bytes.size(); ++size) {
            auto truncated = complete.bytes;
            truncated.resize(size);
            RequireStatus(truncated, Status::truncatedBlock, "every shorter block is refused");
        }
        auto trailing = complete.bytes;
        trailing.push_back(std::byte{ 0 });
        RequireStatus(trailing, Status::trailingBlockBytes, "bytes left over are refused");

        auto nonFinite = complete.bytes;
        Write(nonFinite, complete.floatOffset,
            std::bit_cast<std::uint32_t>(std::numeric_limits<float>::infinity()));
        RequireStatus(nonFinite, Status::nonFiniteFloat, "a non-finite float is refused");

        auto excessive = complete.bytes;
        Write(excessive, complete.materials32CountOffset,
            std::uint32_t{ ogc::kMaximumNifCollisionArrayElements + 1u });
        RequireStatus(excessive, Status::excessiveCount, "a huge count fails before allocation");

        auto excessiveChunk = complete.bytes;
        Write(excessiveChunk, complete.chunkVerticesCountOffset,
            std::uint32_t{ ogc::kMaximumNifCollisionChunkElements + 1u });
        RequireStatus(excessiveChunk, Status::excessiveCount, "chunk arrays have a tighter limit");

        // One array within its own limit, but over the block's total.
        auto aggregate = complete.bytes;
        constexpr std::uint32_t kCount = ogc::kMaximumNifCollisionArrayElements;
        Write(aggregate, complete.materials32CountOffset, kCount);
        aggregate.insert(
            aggregate.begin() + static_cast<std::ptrdiff_t>(complete.materials32CountOffset + 8u),
            static_cast<std::size_t>(kCount - 1u) * 4u, std::byte{ 0 });
        RequireStatus(aggregate, Status::decodedStorageLimit, "the total size is limited");
    }
}

int main()
{
    TestFields();
    TestMalformed();
    return EXIT_SUCCESS;
}
