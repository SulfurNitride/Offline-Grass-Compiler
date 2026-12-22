#include "ogc/nif/NifCompressedMeshData.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace ogc
{
    namespace
    {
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

        [[nodiscard]] bool MultiplyChecked(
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

        class StorageBudget
        {
        public:
            explicit StorageBudget(
                std::size_t maximum = kMaximumNifCollisionOwnedBytes) noexcept
                : maximum_(maximum)
            {
            }

            [[nodiscard]] NifMeshDataStatus Consume(
                std::size_t bytes) noexcept
            {
                if (used_ > maximum_ || bytes > maximum_ - used_) {
                    return NifMeshDataStatus::decodedStorageLimit;
                }
                used_ += bytes;
                return NifMeshDataStatus::ready;
            }

        private:
            std::size_t maximum_{};
            std::size_t used_{};
        };

        [[nodiscard]] NifMeshDataStatus ReadFloat(
            Cursor& cursor,
            float& value) noexcept
        {
            std::uint32_t bits{};
            if (!cursor.Read(bits)) {
                return NifMeshDataStatus::truncatedBlock;
            }
            value = std::bit_cast<float>(bits);
            return std::isfinite(value) ?
                NifMeshDataStatus::ready :
                NifMeshDataStatus::nonFiniteFloat;
        }

        [[nodiscard]] NifMeshDataStatus ReadVector4(
            Cursor& cursor,
            NifCollisionVector4& value) noexcept
        {
            for (auto& component : value) {
                const auto status = ReadFloat(cursor, component);
                if (status != NifMeshDataStatus::ready) {
                    return status;
                }
            }
            return NifMeshDataStatus::ready;
        }

        [[nodiscard]] bool ReadFilter(
            Cursor& cursor,
            NifCollisionFilter& value) noexcept
        {
            return cursor.Read(value.layer) && cursor.Read(value.flagsAndParts) &&
                cursor.Read(value.group);
        }

        [[nodiscard]] NifMeshDataStatus ValidateCount(
            std::uint32_t count,
            std::size_t minimumElementSize,
            std::size_t remaining) noexcept
        {
            if (count > kMaximumNifCollisionArrayElements) {
                return NifMeshDataStatus::excessiveCount;
            }
            std::size_t required{};
            if (!MultiplyChecked(count, minimumElementSize, required)) {
                return NifMeshDataStatus::arithmeticOverflow;
            }
            return required <= remaining ?
                NifMeshDataStatus::ready :
                NifMeshDataStatus::truncatedBlock;
        }

        template <class T>
        [[nodiscard]] NifMeshDataStatus ReadIntegerVector(
            Cursor& cursor,
            std::vector<T>& values,
            StorageBudget& budget,
            std::uint32_t maximumElements =
                kMaximumNifCollisionArrayElements)
        {
            static_assert(std::is_unsigned_v<T>);
            std::uint32_t count{};
            if (!cursor.Read(count)) {
                return NifMeshDataStatus::truncatedBlock;
            }
            if (count > maximumElements) {
                return NifMeshDataStatus::excessiveCount;
            }
            auto status = ValidateCount(count, sizeof(T), cursor.Remaining());
            if (status != NifMeshDataStatus::ready) {
                return status;
            }
            std::size_t ownedBytes{};
            if (!MultiplyChecked(count, sizeof(T), ownedBytes)) {
                return NifMeshDataStatus::arithmeticOverflow;
            }
            status = budget.Consume(ownedBytes);
            if (status != NifMeshDataStatus::ready) return status;
            values.clear();
            values.reserve(count);
            for (std::uint32_t index = 0; index < count; ++index) {
                T value{};
                if (!cursor.Read(value)) {
                    return NifMeshDataStatus::truncatedBlock;
                }
                values.push_back(value);
            }
            return NifMeshDataStatus::ready;
        }

        [[nodiscard]] NifMeshDataStatus Finish(Cursor& cursor) noexcept
        {
            return cursor.AtEnd() ?
                NifMeshDataStatus::ready :
                NifMeshDataStatus::trailingBlockBytes;
        }

        template <class Value, class ReadValue>
        [[nodiscard]] NifMeshDataStatus ReadStructuredVector(
            Cursor& cursor,
            std::size_t minimumSize,
            std::vector<Value>& values,
            StorageBudget& budget,
            ReadValue readValue,
            std::uint32_t maximumElements =
                kMaximumNifCollisionArrayElements)
        {
            std::uint32_t count{};
            if (!cursor.Read(count)) return NifMeshDataStatus::truncatedBlock;
            if (count > maximumElements) {
                return NifMeshDataStatus::excessiveCount;
            }
            const auto status = ValidateCount(count, minimumSize, cursor.Remaining());
            if (status != NifMeshDataStatus::ready) return status;
            std::size_t ownedBytes{};
            if (!MultiplyChecked(count, sizeof(Value), ownedBytes)) {
                return NifMeshDataStatus::arithmeticOverflow;
            }
            const auto budgetStatus = budget.Consume(ownedBytes);
            if (budgetStatus != NifMeshDataStatus::ready)
                return budgetStatus;
            values.clear();
            values.reserve(count);
            for (std::uint32_t index = 0; index < count; ++index) {
                Value value;
                const auto itemStatus = readValue(cursor, value);
                if (itemStatus != NifMeshDataStatus::ready) {
                    return itemStatus;
                }
                values.push_back(std::move(value));
            }
            return NifMeshDataStatus::ready;
        }

        [[nodiscard]] NifMeshDataStatus ParseCompressedMeshData(
            const NifBlockView& view,
            NifCompressedMeshDataRecord& record,
            StorageBudget& budget)
        {
            record.blockIndex = view.index;
            Cursor cursor(view.bytes);
            for (auto& value : record.bitFields) {
                if (!cursor.Read(value)) return NifMeshDataStatus::truncatedBlock;
            }
            auto status = ReadFloat(cursor, record.error);
            if (status != NifMeshDataStatus::ready) return status;
            status = ReadVector4(cursor, record.aabbMinimum);
            if (status != NifMeshDataStatus::ready) return status;
            status = ReadVector4(cursor, record.aabbMaximum);
            if (status != NifMeshDataStatus::ready) return status;
            if (!cursor.Read(record.weldingType) || !cursor.Read(record.materialType)) {
                return NifMeshDataStatus::truncatedBlock;
            }
            status = ReadIntegerVector(cursor, record.materials32, budget);
            if (status != NifMeshDataStatus::ready) return status;
            status = ReadIntegerVector(cursor, record.materials16, budget);
            if (status != NifMeshDataStatus::ready) return status;
            status = ReadIntegerVector(cursor, record.materials8, budget);
            if (status != NifMeshDataStatus::ready) return status;

            status = ReadStructuredVector(
                cursor, 8u, record.materials, budget,
                [](Cursor& input, NifCompressedMeshMaterial& value) {
                    if (!input.Read(value.material) ||
                        !ReadFilter(input, value.filter)) {
                        return NifMeshDataStatus::truncatedBlock;
                    }
                    return NifMeshDataStatus::ready;
                });
            if (status != NifMeshDataStatus::ready) return status;
            if (!cursor.Read(record.namedMaterialCount)) {
                return NifMeshDataStatus::truncatedBlock;
            }
            status = ReadStructuredVector(
                cursor, 32u, record.transforms, budget,
                [](Cursor& input, NifCompressedMeshTransform& value) {
                    auto itemStatus = ReadVector4(input, value.translation);
                    if (itemStatus != NifMeshDataStatus::ready)
                        return itemStatus;
                    return ReadVector4(input, value.rotation);
                });
            if (status != NifMeshDataStatus::ready) return status;
            status = ReadStructuredVector(
                cursor, 16u, record.bigVertices, budget,
                [](Cursor& input, NifCollisionVector4& value) {
                    return ReadVector4(input, value);
                });
            if (status != NifMeshDataStatus::ready) return status;
            status = ReadStructuredVector(
                cursor, 12u, record.bigTriangles, budget,
                [](Cursor& input, NifCompressedMeshBigTriangle& value) {
                    for (auto& vertex : value.vertices) {
                        if (!input.Read(vertex))
                            return NifMeshDataStatus::truncatedBlock;
                    }
                    if (!input.Read(value.material) ||
                        !input.Read(value.weldingInfo)) {
                        return NifMeshDataStatus::truncatedBlock;
                    }
                    return NifMeshDataStatus::ready;
                });
            if (status != NifMeshDataStatus::ready) return status;
            status = ReadStructuredVector(
                cursor, 40u, record.chunks, budget,
                [&budget](Cursor& input, NifCompressedMeshChunk& value) {
                    auto itemStatus = ReadVector4(input, value.translation);
                    if (itemStatus != NifMeshDataStatus::ready)
                        return itemStatus;
                    if (!input.Read(value.materialIndex) ||
                        !input.Read(value.reference) ||
                        !input.Read(value.transformIndex)) {
                        return NifMeshDataStatus::truncatedBlock;
                    }
                    itemStatus = ReadIntegerVector(
                        input, value.vertices, budget,
                        kMaximumNifCollisionChunkElements);
                    if (itemStatus != NifMeshDataStatus::ready)
                        return itemStatus;
                    itemStatus = ReadIntegerVector(
                        input, value.indices, budget,
                        kMaximumNifCollisionChunkElements);
                    if (itemStatus != NifMeshDataStatus::ready)
                        return itemStatus;
                    itemStatus = ReadIntegerVector(
                        input, value.strips, budget,
                        kMaximumNifCollisionChunkElements);
                    if (itemStatus != NifMeshDataStatus::ready)
                        return itemStatus;
                    return ReadIntegerVector(
                        input, value.weldingInformation, budget,
                        kMaximumNifCollisionChunkElements);
                });
            if (status != NifMeshDataStatus::ready) return status;
            if (!cursor.Read(record.convexPieceCount)) {
                return NifMeshDataStatus::truncatedBlock;
            }
            return Finish(cursor);
        }

    }

    NifMeshDataStatus DecodeSseCompressedMeshDataBlock(
        const NifBlockDirectory& directory,
        std::uint32_t blockIndex,
        NifCompressedMeshDataRecord& record,
        std::size_t maximumOwnedBytes)
    {
        const auto view = directory.Block(blockIndex);
        if (!view) {
            return NifMeshDataStatus::invalidBlockReference;
        }
        if (view->type != "bhkCompressedMeshShapeData") {
            return NifMeshDataStatus::wrongBlockType;
        }
        StorageBudget budget(maximumOwnedBytes);
        return ParseCompressedMeshData(*view, record, budget);
    }
}
