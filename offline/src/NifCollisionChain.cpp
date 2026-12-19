#include "ogc/NifCollisionChain.h"
#include "ogc/NifSceneGraph.h"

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

            [[nodiscard]] bool ReadBytes(
                std::size_t size,
                std::vector<std::byte>& value)
            {
                if (Remaining() < size) {
                    return false;
                }
                value.assign(
                    bytes_.begin() + static_cast<std::ptrdiff_t>(position_),
                    bytes_.begin() + static_cast<std::ptrdiff_t>(position_ + size));
                position_ += size;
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

            [[nodiscard]] NifCollisionChainStatus Consume(
                std::size_t bytes) noexcept
            {
                if (used_ > maximum_ || bytes > maximum_ - used_) {
                    return NifCollisionChainStatus::decodedStorageLimit;
                }
                used_ += bytes;
                return NifCollisionChainStatus::serializedReady;
            }

        private:
            std::size_t maximum_{};
            std::size_t used_{};
        };

        [[nodiscard]] NifCollisionChainStatus ReadFloat(
            Cursor& cursor,
            float& value) noexcept
        {
            std::uint32_t bits{};
            if (!cursor.Read(bits)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            value = std::bit_cast<float>(bits);
            return std::isfinite(value) ?
                NifCollisionChainStatus::serializedReady :
                NifCollisionChainStatus::nonFiniteFloat;
        }

        [[nodiscard]] NifCollisionChainStatus ReadVector4(
            Cursor& cursor,
            NifCollisionVector4& value) noexcept
        {
            for (auto& component : value) {
                const auto status = ReadFloat(cursor, component);
                if (status != NifCollisionChainStatus::serializedReady) {
                    return status;
                }
            }
            return NifCollisionChainStatus::serializedReady;
        }

        [[nodiscard]] NifCollisionChainStatus ReadVector3(
            Cursor& cursor,
            NifCollisionVector3& value) noexcept
        {
            for (auto& component : value) {
                const auto status = ReadFloat(cursor, component);
                if (status != NifCollisionChainStatus::serializedReady) {
                    return status;
                }
            }
            return NifCollisionChainStatus::serializedReady;
        }

        [[nodiscard]] bool ReadFilter(
            Cursor& cursor,
            NifCollisionFilter& value) noexcept
        {
            return cursor.Read(value.layer) && cursor.Read(value.flagsAndParts) &&
                cursor.Read(value.group);
        }

        [[nodiscard]] NifCollisionChainStatus ValidateCount(
            std::uint32_t count,
            std::size_t minimumElementSize,
            std::size_t remaining) noexcept
        {
            if (count > kMaximumNifCollisionArrayElements) {
                return NifCollisionChainStatus::excessiveCount;
            }
            std::size_t required{};
            if (!MultiplyChecked(count, minimumElementSize, required)) {
                return NifCollisionChainStatus::arithmeticOverflow;
            }
            return required <= remaining ?
                NifCollisionChainStatus::serializedReady :
                NifCollisionChainStatus::truncatedBlock;
        }

        template <class T>
        [[nodiscard]] NifCollisionChainStatus ReadIntegerVector(
            Cursor& cursor,
            std::vector<T>& values,
            StorageBudget& budget,
            std::uint32_t maximumElements =
                kMaximumNifCollisionArrayElements)
        {
            static_assert(std::is_unsigned_v<T>);
            std::uint32_t count{};
            if (!cursor.Read(count)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            if (count > maximumElements) {
                return NifCollisionChainStatus::excessiveCount;
            }
            auto status = ValidateCount(count, sizeof(T), cursor.Remaining());
            if (status != NifCollisionChainStatus::serializedReady) {
                return status;
            }
            std::size_t ownedBytes{};
            if (!MultiplyChecked(count, sizeof(T), ownedBytes)) {
                return NifCollisionChainStatus::arithmeticOverflow;
            }
            status = budget.Consume(ownedBytes);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            values.clear();
            values.reserve(count);
            for (std::uint32_t index = 0; index < count; ++index) {
                T value{};
                if (!cursor.Read(value)) {
                    return NifCollisionChainStatus::truncatedBlock;
                }
                values.push_back(value);
            }
            return NifCollisionChainStatus::serializedReady;
        }

        [[nodiscard]] NifCollisionChainStatus Finish(Cursor& cursor) noexcept
        {
            return cursor.AtEnd() ?
                NifCollisionChainStatus::serializedReady :
                NifCollisionChainStatus::trailingBlockBytes;
        }

        [[nodiscard]] NifCollisionChainStatus ParseCollisionObject(
            const NifBlockView& view,
            NifCollisionObjectRecord& record) noexcept
        {
            record.blockIndex = view.index;
            Cursor cursor(view.bytes);
            if (!cursor.Read(record.targetPointerReference) ||
                !cursor.Read(record.flags) ||
                !cursor.Read(record.bodyChildReference)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            return Finish(cursor);
        }

        [[nodiscard]] NifCollisionChainStatus ParseRigidBody(
            const NifBlockView& view,
            NifRigidBodyRecord& record,
            StorageBudget& budget)
        {
            record.blockIndex = view.index;
            record.type = std::string(view.type);
            Cursor cursor(view.bytes);
            std::uint32_t signedBits{};
            if (!cursor.Read(record.shapeChildReference) ||
                !ReadFilter(cursor, record.collisionFilter) ||
                !cursor.Read(signedBits) || !cursor.Read(record.broadPhaseType)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            record.worldUnknownInteger = std::bit_cast<std::int32_t>(signedBits);
            for (auto& value : record.broadPhaseOpaque) {
                if (!cursor.Read(value)) return NifCollisionChainStatus::truncatedBlock;
            }
            for (auto& value : record.worldProperty.values) {
                if (!cursor.Read(value)) return NifCollisionChainStatus::truncatedBlock;
            }
            if (!cursor.Read(record.collisionResponse) ||
                !cursor.Read(record.unusedByte1) ||
                !cursor.Read(record.processContactCallbackDelay) ||
                !cursor.Read(record.rigidUnknownInteger) ||
                !ReadFilter(cursor, record.collisionFilterCopy)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            for (auto& value : record.opaqueShorts) {
                if (!cursor.Read(value)) return NifCollisionChainStatus::truncatedBlock;
            }
            for (auto* vector : { &record.translation, &record.rotation,
                                  &record.linearVelocity, &record.angularVelocity }) {
                const auto status = ReadVector4(cursor, *vector);
                if (status != NifCollisionChainStatus::serializedReady) return status;
            }
            for (auto& value : record.inertia) {
                const auto status = ReadFloat(cursor, value);
                if (status != NifCollisionChainStatus::serializedReady) return status;
            }
            auto status = ReadVector4(cursor, record.center);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            for (auto& value : record.scalarProperties) {
                status = ReadFloat(cursor, value);
                if (status != NifCollisionChainStatus::serializedReady) return status;
            }
            std::uint8_t forceCollide{};
            if (!cursor.Read(record.motionSystem) ||
                !cursor.Read(record.deactivatorType) ||
                !cursor.Read(record.solverDeactivation) ||
                !cursor.Read(record.qualityType) ||
                !cursor.Read(record.autoRemoveLevel) ||
                !cursor.Read(record.responseModifierFlag) ||
                !cursor.Read(record.shapeKeysInContactPointProperties) ||
                !cursor.Read(forceCollide)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            if (forceCollide > 1u) return NifCollisionChainStatus::invalidBoolean;
            record.forceCollideOntoPpu = forceCollide != 0u;
            for (auto& value : record.opaqueIntegers) {
                if (!cursor.Read(value)) return NifCollisionChainStatus::truncatedBlock;
            }
            status = ReadIntegerVector(
                cursor, record.constraintChildReferences, budget);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.Read(record.bodyFlags)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            return Finish(cursor);
        }

        [[nodiscard]] NifCollisionChainStatus ParseMopp(
            const NifBlockView& view,
            NifMoppRecord& record,
            StorageBudget& budget)
        {
            record.blockIndex = view.index;
            Cursor cursor(view.bytes);
            std::uint32_t dataSize{};
            if (!cursor.Read(record.shapeChildReference) ||
                !cursor.Read(record.userData) ||
                !cursor.Read(record.shapeCollection) ||
                !cursor.Read(record.code)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            auto status = ReadFloat(cursor, record.scale);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.Read(dataSize)) return NifCollisionChainStatus::truncatedBlock;
            status = ReadVector4(cursor, record.offset);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.Read(record.buildType)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            if (dataSize > kMaximumNifMoppBytes) {
                return NifCollisionChainStatus::excessiveCount;
            }
            status = budget.Consume(dataSize);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.ReadBytes(dataSize, record.opaqueData)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            return Finish(cursor);
        }

        [[nodiscard]] NifCollisionChainStatus ParseCompressedMeshShape(
            const NifBlockView& view,
            NifCompressedMeshShapeRecord& record) noexcept
        {
            record.blockIndex = view.index;
            Cursor cursor(view.bytes);
            if (!cursor.Read(record.targetPointerReference) ||
                !cursor.Read(record.userData)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            auto status = ReadFloat(cursor, record.radius);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.Read(record.unknownFloatBits)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            status = ReadVector4(cursor, record.scaling);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadFloat(cursor, record.radius2);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadVector4(cursor, record.scaling2);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.Read(record.dataChildReference)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            return Finish(cursor);
        }

        template <class Value, class ReadValue>
        [[nodiscard]] NifCollisionChainStatus ReadStructuredVector(
            Cursor& cursor,
            std::size_t minimumSize,
            std::vector<Value>& values,
            StorageBudget& budget,
            ReadValue readValue,
            std::uint32_t maximumElements =
                kMaximumNifCollisionArrayElements)
        {
            std::uint32_t count{};
            if (!cursor.Read(count)) return NifCollisionChainStatus::truncatedBlock;
            if (count > maximumElements) {
                return NifCollisionChainStatus::excessiveCount;
            }
            const auto status = ValidateCount(count, minimumSize, cursor.Remaining());
            if (status != NifCollisionChainStatus::serializedReady) return status;
            std::size_t ownedBytes{};
            if (!MultiplyChecked(count, sizeof(Value), ownedBytes)) {
                return NifCollisionChainStatus::arithmeticOverflow;
            }
            const auto budgetStatus = budget.Consume(ownedBytes);
            if (budgetStatus != NifCollisionChainStatus::serializedReady)
                return budgetStatus;
            values.clear();
            values.reserve(count);
            for (std::uint32_t index = 0; index < count; ++index) {
                Value value;
                const auto itemStatus = readValue(cursor, value);
                if (itemStatus != NifCollisionChainStatus::serializedReady) {
                    return itemStatus;
                }
                values.push_back(std::move(value));
            }
            return NifCollisionChainStatus::serializedReady;
        }

        [[nodiscard]] NifCollisionChainStatus ParsePrimitiveShape(
            const NifBlockView& view,
            NifPrimitiveShape& shape,
            StorageBudget& budget,
            std::uint32_t maximumVertexElements)
        {
            Cursor cursor(view.bytes);
            std::uint32_t material{};
            float radius{};
            if (!cursor.Read(material)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            auto status = ReadFloat(cursor, radius);
            if (status != NifCollisionChainStatus::serializedReady) {
                return status;
            }
            if (view.type == "bhkBoxShape") {
                NifBoxShapeRecord record;
                record.blockIndex = view.index;
                record.material = material;
                record.radius = radius;
                if (!cursor.Read(record.opaquePadding))
                    return NifCollisionChainStatus::truncatedBlock;
                status = ReadVector3(cursor, record.dimensions);
                if (status != NifCollisionChainStatus::serializedReady)
                    return status;
                status = ReadFloat(cursor, record.radius2);
                if (status != NifCollisionChainStatus::serializedReady)
                    return status;
                shape = std::move(record);
                return Finish(cursor);
            }
            if (view.type == "bhkSphereShape") {
                NifSphereShapeRecord record;
                record.blockIndex = view.index;
                record.material = material;
                record.radius = radius;
                shape = std::move(record);
                return Finish(cursor);
            }
            if (view.type == "bhkCapsuleShape") {
                NifCapsuleShapeRecord record;
                record.blockIndex = view.index;
                record.material = material;
                record.radius = radius;
                if (!cursor.Read(record.opaquePadding))
                    return NifCollisionChainStatus::truncatedBlock;
                status = ReadVector3(cursor, record.point1);
                if (status != NifCollisionChainStatus::serializedReady)
                    return status;
                status = ReadFloat(cursor, record.radius1);
                if (status != NifCollisionChainStatus::serializedReady)
                    return status;
                status = ReadVector3(cursor, record.point2);
                if (status != NifCollisionChainStatus::serializedReady)
                    return status;
                status = ReadFloat(cursor, record.radius2);
                if (status != NifCollisionChainStatus::serializedReady)
                    return status;
                shape = std::move(record);
                return Finish(cursor);
            }
            if (view.type == "bhkConvexVerticesShape") {
                NifConvexVerticesShapeRecord record;
                record.blockIndex = view.index;
                record.material = material;
                record.radius = radius;
                for (auto& value : record.vertsProperty) {
                    if (!cursor.Read(value))
                        return NifCollisionChainStatus::truncatedBlock;
                }
                for (auto& value : record.normalsProperty) {
                    if (!cursor.Read(value))
                        return NifCollisionChainStatus::truncatedBlock;
                }
                status = ReadStructuredVector(
                    cursor,
                    sizeof(NifCollisionVector4),
                    record.verts,
                    budget,
                    [](Cursor& input, NifCollisionVector4& value) {
                        return ReadVector4(input, value);
                    },
                    maximumVertexElements);
                if (status != NifCollisionChainStatus::serializedReady)
                    return status;
                status = ReadStructuredVector(
                    cursor,
                    sizeof(NifCollisionVector4),
                    record.normals,
                    budget,
                    [](Cursor& input, NifCollisionVector4& value) {
                        return ReadVector4(input, value);
                    },
                    maximumVertexElements);
                if (status != NifCollisionChainStatus::serializedReady)
                    return status;
                shape = std::move(record);
                return Finish(cursor);
            }
            return NifCollisionChainStatus::wrongBlockType;
        }

        [[nodiscard]] NifCollisionChainStatus ParseCompressedMeshData(
            const NifBlockView& view,
            NifCompressedMeshDataRecord& record,
            StorageBudget& budget)
        {
            record.blockIndex = view.index;
            Cursor cursor(view.bytes);
            for (auto& value : record.bitFields) {
                if (!cursor.Read(value)) return NifCollisionChainStatus::truncatedBlock;
            }
            auto status = ReadFloat(cursor, record.error);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadVector4(cursor, record.aabbMinimum);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadVector4(cursor, record.aabbMaximum);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.Read(record.weldingType) || !cursor.Read(record.materialType)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            status = ReadIntegerVector(cursor, record.materials32, budget);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadIntegerVector(cursor, record.materials16, budget);
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadIntegerVector(cursor, record.materials8, budget);
            if (status != NifCollisionChainStatus::serializedReady) return status;

            status = ReadStructuredVector(
                cursor, 8u, record.materials, budget,
                [](Cursor& input, NifCompressedMeshMaterial& value) {
                    if (!input.Read(value.material) ||
                        !ReadFilter(input, value.filter)) {
                        return NifCollisionChainStatus::truncatedBlock;
                    }
                    return NifCollisionChainStatus::serializedReady;
                });
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.Read(record.namedMaterialCount)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            status = ReadStructuredVector(
                cursor, 32u, record.transforms, budget,
                [](Cursor& input, NifCompressedMeshTransform& value) {
                    auto itemStatus = ReadVector4(input, value.translation);
                    if (itemStatus != NifCollisionChainStatus::serializedReady)
                        return itemStatus;
                    return ReadVector4(input, value.rotation);
                });
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadStructuredVector(
                cursor, 16u, record.bigVertices, budget,
                [](Cursor& input, NifCollisionVector4& value) {
                    return ReadVector4(input, value);
                });
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadStructuredVector(
                cursor, 12u, record.bigTriangles, budget,
                [](Cursor& input, NifCompressedMeshBigTriangle& value) {
                    for (auto& vertex : value.vertices) {
                        if (!input.Read(vertex))
                            return NifCollisionChainStatus::truncatedBlock;
                    }
                    if (!input.Read(value.material) ||
                        !input.Read(value.weldingInfo)) {
                        return NifCollisionChainStatus::truncatedBlock;
                    }
                    return NifCollisionChainStatus::serializedReady;
                });
            if (status != NifCollisionChainStatus::serializedReady) return status;
            status = ReadStructuredVector(
                cursor, 40u, record.chunks, budget,
                [&budget](Cursor& input, NifCompressedMeshChunk& value) {
                    auto itemStatus = ReadVector4(input, value.translation);
                    if (itemStatus != NifCollisionChainStatus::serializedReady)
                        return itemStatus;
                    if (!input.Read(value.materialIndex) ||
                        !input.Read(value.reference) ||
                        !input.Read(value.transformIndex)) {
                        return NifCollisionChainStatus::truncatedBlock;
                    }
                    itemStatus = ReadIntegerVector(
                        input, value.vertices, budget,
                        kMaximumNifCollisionChunkElements);
                    if (itemStatus != NifCollisionChainStatus::serializedReady)
                        return itemStatus;
                    itemStatus = ReadIntegerVector(
                        input, value.indices, budget,
                        kMaximumNifCollisionChunkElements);
                    if (itemStatus != NifCollisionChainStatus::serializedReady)
                        return itemStatus;
                    itemStatus = ReadIntegerVector(
                        input, value.strips, budget,
                        kMaximumNifCollisionChunkElements);
                    if (itemStatus != NifCollisionChainStatus::serializedReady)
                        return itemStatus;
                    return ReadIntegerVector(
                        input, value.weldingInformation, budget,
                        kMaximumNifCollisionChunkElements);
                });
            if (status != NifCollisionChainStatus::serializedReady) return status;
            if (!cursor.Read(record.convexPieceCount)) {
                return NifCollisionChainStatus::truncatedBlock;
            }
            return Finish(cursor);
        }

        [[nodiscard]] NifCollisionChainResult Failure(
            NifCollisionChainStatus status,
            std::string error,
            std::optional<NifSerializedCollisionChain> chain = std::nullopt)
        {
            return { status, std::move(chain), std::move(error) };
        }

        [[nodiscard]] NifCollisionChainStatus ResolveRequiredChild(
            const NifBlockDirectory& directory,
            std::uint32_t reference,
            std::span<const std::string_view> acceptedTypes,
            std::array<std::uint32_t, 6>& chainIndices,
            std::size_t& chainIndexCount,
            NifBlockView& view) noexcept
        {
            if (reference == kNifNoReference)
                return NifCollisionChainStatus::nullRequiredReference;
            if (reference >= directory.Blocks().size())
                return NifCollisionChainStatus::invalidBlockReference;
            for (std::size_t index = 0; index < chainIndexCount; ++index) {
                if (chainIndices[index] == reference)
                    return NifCollisionChainStatus::cyclicRequiredReference;
            }
            const auto candidate = directory.Block(reference);
            if (!candidate) return NifCollisionChainStatus::invalidDirectory;
            bool accepted = false;
            for (const auto type : acceptedTypes) {
                if (candidate->type == type) accepted = true;
            }
            if (!accepted) return NifCollisionChainStatus::wrongBlockType;
            view = *candidate;
            if (chainIndexCount >= chainIndices.size()) {
                return NifCollisionChainStatus::arithmeticOverflow;
            }
            chainIndices[chainIndexCount++] = reference;
            return NifCollisionChainStatus::serializedReady;
        }

        [[nodiscard]] NifCollisionChainStatus ValidateAvPointer(
            const NifSceneGraph& graph,
            std::uint32_t reference,
            bool* reachableAvObject = nullptr) noexcept
        {
            if (reachableAvObject != nullptr) *reachableAvObject = false;
            if (reference == kNifNoReference)
                return NifCollisionChainStatus::serializedReady;
            const auto* block = graph.Block(reference);
            if (!block) return NifCollisionChainStatus::invalidBlockReference;
            if (!block->avObject)
                return NifCollisionChainStatus::wrongBlockType;
            if (reachableAvObject != nullptr) {
                const auto reachable = graph.ReachableFromRoots();
                *reachableAvObject = reference < reachable.size() &&
                    reachable[reference] != 0u;
            }
            return NifCollisionChainStatus::serializedReady;
        }

        [[nodiscard]] std::string StatusError(
            NifCollisionChainStatus status,
            std::string_view stage)
        {
            return "serialized collision chain " + std::string(stage) +
                " failed with status " +
                std::to_string(static_cast<unsigned>(status));
        }

        [[nodiscard]] NifPrimitiveCollisionChainResult PrimitiveFailure(
            NifCollisionChainStatus status,
            std::string error,
            std::optional<NifSerializedPrimitiveCollisionChain> chain =
                std::nullopt)
        {
            return { status, std::move(chain), std::move(error) };
        }

        [[nodiscard]] NifCollisionChainStatus ResolvePrimitiveShape(
            const NifBlockDirectory& directory,
            std::uint32_t reference,
            std::array<std::uint32_t, 6>& chainIndices,
            std::size_t& chainIndexCount,
            NifBlockView& view) noexcept
        {
            if (reference == kNifNoReference)
                return NifCollisionChainStatus::nullRequiredReference;
            if (reference >= directory.Blocks().size())
                return NifCollisionChainStatus::invalidBlockReference;
            for (std::size_t index = 0; index < chainIndexCount; ++index) {
                if (chainIndices[index] == reference)
                    return NifCollisionChainStatus::cyclicRequiredReference;
            }
            const auto candidate = directory.Block(reference);
            if (!candidate) return NifCollisionChainStatus::invalidDirectory;
            constexpr std::array directTypes{
                std::string_view("bhkBoxShape"),
                std::string_view("bhkSphereShape"),
                std::string_view("bhkCapsuleShape"),
                std::string_view("bhkConvexVerticesShape") };
            for (const auto type : directTypes) {
                if (candidate->type == type) {
                    if (chainIndexCount >= chainIndices.size())
                        return NifCollisionChainStatus::arithmeticOverflow;
                    chainIndices[chainIndexCount++] = reference;
                    view = *candidate;
                    return NifCollisionChainStatus::serializedReady;
                }
            }
            // Known Havok shape topologies are deliberately not traversed in
            // this exact direct-leaf slice. Unknown non-Havok references stay
            // a regular wrong-type failure rather than being guessed as a
            // wrapper.
            if (candidate->type.starts_with("bhk")) {
                return NifCollisionChainStatus::unsupportedPrimitiveShapeTopology;
            }
            return NifCollisionChainStatus::wrongBlockType;
        }
    }

    NifCollisionChainResult DecodeSseSerializedCollisionChain(
        const NifBlockDirectory& directory,
        std::uint32_t ownerBlockIndex)
    {
        if (directory.InputSize() == 0u) {
            return Failure(
                NifCollisionChainStatus::invalidDirectory,
                "serialized collision chain requires a decoded NIF directory");
        }
        const auto relational = DecodeNifSceneGraph(directory);
        if (relational.status != NifSceneGraphStatus::ready &&
            relational.status !=
                NifSceneGraphStatus::incompleteUnsupportedTraversal) {
            return Failure(
                NifCollisionChainStatus::invalidSceneGraph,
                "serialized collision chain requires a relationally complete "
                "graph decoded from the same directory");
        }
        const auto& relationalGraph = relational.graph;
        const auto* owner = relationalGraph.Block(ownerBlockIndex);
        if (!owner || !owner->avObject) {
            return Failure(
                NifCollisionChainStatus::invalidOwner,
                "collision owner is not a decoded NiAVObject prefix");
        }
        if (relationalGraph.ReachableFromRoots()[ownerBlockIndex] == 0u) {
            return Failure(
                NifCollisionChainStatus::ownerNotReachable,
                "collision owner is not root-reachable through child references");
        }
        const auto collisionReference = owner->avObject->collisionReference;
        if (collisionReference == kNifNoReference) {
            return Failure(
                NifCollisionChainStatus::absentCollisionAttachment,
                "collision owner has no serialized collision attachment");
        }

        NifSerializedCollisionChain chain;
        chain.ownerBlockIndex = ownerBlockIndex;
        chain.semanticBlockers =
            NifCollisionSemanticBlocker::filterConversionUnknown |
            NifCollisionSemanticBlocker::rigidBodyUnitConversionUnknown |
            NifCollisionSemanticBlocker::moppExecutionUnknown |
            NifCollisionSemanticBlocker::compressedMeshReconstructionUnknown |
            NifCollisionSemanticBlocker::chunkConversionUnknown |
            NifCollisionSemanticBlocker::materialConversionUnknown |
            NifCollisionSemanticBlocker::worldTransformCompositionUnknown |
            NifCollisionSemanticBlocker::targetBodyAssociationUnknown;

        StorageBudget budget;
        auto status = budget.Consume(sizeof(chain));
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "fixed storage"));

        std::array<std::uint32_t, 6> chainIndices{};
        chainIndices[0] = ownerBlockIndex;
        std::size_t chainIndexCount = 1u;
        NifBlockView collisionView;
        constexpr std::array collisionTypes{ std::string_view("bhkCollisionObject") };
        status = ResolveRequiredChild(
            directory, collisionReference, collisionTypes, chainIndices,
            chainIndexCount, collisionView);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "collision reference"));
        status = ParseCollisionObject(collisionView, chain.collisionObject);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "bhkCollisionObject"));
        status = ValidateAvPointer(
            relationalGraph, chain.collisionObject.targetPointerReference,
            &chain.collisionObject.targetPointerReachableAvObject);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "collision target pointer"));

        NifBlockView rigidView;
        constexpr std::array rigidTypes{
            std::string_view("bhkRigidBody"), std::string_view("bhkRigidBodyT") };
        status = ResolveRequiredChild(
            directory, chain.collisionObject.bodyChildReference, rigidTypes,
            chainIndices, chainIndexCount, rigidView);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "rigid-body reference"));
        status = ParseRigidBody(rigidView, chain.rigidBody, budget);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "rigid body"));

        NifBlockView moppView;
        constexpr std::array moppTypes{ std::string_view("bhkMoppBvTreeShape") };
        status = ResolveRequiredChild(
            directory, chain.rigidBody.shapeChildReference, moppTypes,
            chainIndices, chainIndexCount, moppView);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "MOPP reference"));
        status = ParseMopp(moppView, chain.mopp, budget);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "MOPP"));

        NifBlockView shapeView;
        constexpr std::array shapeTypes{
            std::string_view("bhkCompressedMeshShape") };
        status = ResolveRequiredChild(
            directory, chain.mopp.shapeChildReference, shapeTypes,
            chainIndices, chainIndexCount, shapeView);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "compressed-shape reference"));
        status = ParseCompressedMeshShape(shapeView, chain.compressedMeshShape);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "compressed mesh shape"));
        status = ValidateAvPointer(
            relationalGraph, chain.compressedMeshShape.targetPointerReference);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "compressed-shape target pointer"));

        NifBlockView dataView;
        constexpr std::array dataTypes{
            std::string_view("bhkCompressedMeshShapeData") };
        status = ResolveRequiredChild(
            directory, chain.compressedMeshShape.dataChildReference, dataTypes,
            chainIndices, chainIndexCount, dataView);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "compressed-data reference"));
        status = ParseCompressedMeshData(
            dataView, chain.compressedMeshData, budget);
        if (status != NifCollisionChainStatus::serializedReady)
            return Failure(status, StatusError(status, "compressed mesh data"));

        if (!chain.rigidBody.constraintChildReferences.empty()) {
            return Failure(
                NifCollisionChainStatus::unsupportedConstraints,
                "rigid-body constraint conversion is unsupported",
                std::move(chain));
        }
        if (chain.compressedMeshData.namedMaterialCount != 0u) {
            return Failure(
                NifCollisionChainStatus::unsupportedNamedMaterials,
                "compressed-mesh named-material conversion is unsupported",
                std::move(chain));
        }
        if (chain.compressedMeshData.convexPieceCount != 0u) {
            return Failure(
                NifCollisionChainStatus::unsupportedConvexPieces,
                "compressed-mesh convex-piece conversion is unsupported",
                std::move(chain));
        }
        return {
            NifCollisionChainStatus::serializedReady,
            std::move(chain),
            {},
        };
    }

    bool IsValidSerializedPrimitiveCollisionResult(
        NifCollisionChainStatus status,
        bool hasChain) noexcept
    {
        if (hasChain) {
            return status == NifCollisionChainStatus::serializedReady ||
                status == NifCollisionChainStatus::unsupportedConstraints;
        }
        switch (status) {
        case NifCollisionChainStatus::invalidDirectory:
        case NifCollisionChainStatus::invalidSceneGraph:
        case NifCollisionChainStatus::invalidOwner:
        case NifCollisionChainStatus::ownerNotReachable:
        case NifCollisionChainStatus::absentCollisionAttachment:
        case NifCollisionChainStatus::nullRequiredReference:
        case NifCollisionChainStatus::invalidBlockReference:
        case NifCollisionChainStatus::cyclicRequiredReference:
        case NifCollisionChainStatus::wrongBlockType:
        case NifCollisionChainStatus::truncatedBlock:
        case NifCollisionChainStatus::excessiveCount:
        case NifCollisionChainStatus::decodedStorageLimit:
        case NifCollisionChainStatus::arithmeticOverflow:
        case NifCollisionChainStatus::nonFiniteFloat:
        case NifCollisionChainStatus::invalidBoolean:
        case NifCollisionChainStatus::trailingBlockBytes:
        case NifCollisionChainStatus::unsupportedPrimitiveShapeTopology:
            return true;
        case NifCollisionChainStatus::serializedReady:
        case NifCollisionChainStatus::unsupportedConstraints:
        case NifCollisionChainStatus::unsupportedNamedMaterials:
        case NifCollisionChainStatus::unsupportedConvexPieces:
        case NifCollisionChainStatus::unsupportedPrimitiveShape:
            return false;
        }
        return false;
    }

    NifPrimitiveCollisionChainResult
        DecodeSseSerializedPrimitiveCollisionChain(
            const NifBlockDirectory& directory,
            std::uint32_t ownerBlockIndex,
            const NifPrimitiveCollisionDecodeLimits& limits)
    {
        if (directory.InputSize() == 0u) {
            return PrimitiveFailure(
                NifCollisionChainStatus::invalidDirectory,
                "serialized primitive collision chain requires a decoded NIF directory");
        }
        if (limits.maximumOwnedBytes == 0u ||
            limits.maximumVertexElements == 0u) {
            return PrimitiveFailure(
                NifCollisionChainStatus::decodedStorageLimit,
                "serialized primitive collision chain limits are disabled");
        }
        const auto relational = DecodeNifSceneGraph(directory);
        if (relational.status != NifSceneGraphStatus::ready &&
            relational.status !=
                NifSceneGraphStatus::incompleteUnsupportedTraversal) {
            return PrimitiveFailure(
                NifCollisionChainStatus::invalidSceneGraph,
                "serialized primitive collision chain requires a relationally complete graph");
        }
        const auto& relationalGraph = relational.graph;
        const auto* owner = relationalGraph.Block(ownerBlockIndex);
        if (!owner || !owner->avObject) {
            return PrimitiveFailure(
                NifCollisionChainStatus::invalidOwner,
                "primitive collision owner is not a decoded NiAVObject prefix");
        }
        if (relationalGraph.ReachableFromRoots()[ownerBlockIndex] == 0u) {
            return PrimitiveFailure(
                NifCollisionChainStatus::ownerNotReachable,
                "primitive collision owner is not root-reachable through child references");
        }
        const auto collisionReference = owner->avObject->collisionReference;
        if (collisionReference == kNifNoReference) {
            return PrimitiveFailure(
                NifCollisionChainStatus::absentCollisionAttachment,
                "primitive collision owner has no serialized collision attachment");
        }

        NifSerializedPrimitiveCollisionChain chain;
        chain.ownerBlockIndex = ownerBlockIndex;
        chain.semanticBlockers =
            NifPrimitiveSemanticBlocker::filterConversionUnknown |
            NifPrimitiveSemanticBlocker::rigidBodyUnitConversionUnknown |
            NifPrimitiveSemanticBlocker::primitiveConversionUnknown |
            NifPrimitiveSemanticBlocker::materialConversionUnknown |
            NifPrimitiveSemanticBlocker::worldTransformCompositionUnknown |
            NifPrimitiveSemanticBlocker::targetBodyAssociationUnknown |
            NifPrimitiveSemanticBlocker::sceneMembershipUnknown |
            NifPrimitiveSemanticBlocker::querySemanticsUnknown |
            NifPrimitiveSemanticBlocker::nativeNumericEquivalenceUnknown;

        const auto maximumOwnedBytes = (std::min)(
            limits.maximumOwnedBytes, kMaximumNifCollisionOwnedBytes);
        StorageBudget budget(maximumOwnedBytes);
        auto status = budget.Consume(sizeof(chain));
        if (status != NifCollisionChainStatus::serializedReady)
            return PrimitiveFailure(status, StatusError(status, "fixed storage"));

        std::array<std::uint32_t, 6> chainIndices{};
        chainIndices[0] = ownerBlockIndex;
        std::size_t chainIndexCount = 1u;
        NifBlockView collisionView;
        constexpr std::array collisionTypes{
            std::string_view("bhkCollisionObject") };
        status = ResolveRequiredChild(
            directory, collisionReference, collisionTypes, chainIndices,
            chainIndexCount, collisionView);
        if (status != NifCollisionChainStatus::serializedReady)
            return PrimitiveFailure(status, StatusError(status, "collision reference"));
        status = ParseCollisionObject(collisionView, chain.collisionObject);
        if (status != NifCollisionChainStatus::serializedReady)
            return PrimitiveFailure(status, StatusError(status, "bhkCollisionObject"));
        status = ValidateAvPointer(
            relationalGraph, chain.collisionObject.targetPointerReference,
            &chain.collisionObject.targetPointerReachableAvObject);
        if (status != NifCollisionChainStatus::serializedReady)
            return PrimitiveFailure(status, StatusError(status, "collision target pointer"));

        NifBlockView rigidView;
        constexpr std::array rigidTypes{
            std::string_view("bhkRigidBody"), std::string_view("bhkRigidBodyT") };
        status = ResolveRequiredChild(
            directory, chain.collisionObject.bodyChildReference, rigidTypes,
            chainIndices, chainIndexCount, rigidView);
        if (status != NifCollisionChainStatus::serializedReady)
            return PrimitiveFailure(status, StatusError(status, "rigid-body reference"));
        status = ParseRigidBody(rigidView, chain.rigidBody, budget);
        if (status != NifCollisionChainStatus::serializedReady)
            return PrimitiveFailure(status, StatusError(status, "rigid body"));

        NifBlockView shapeView;
        status = ResolvePrimitiveShape(
            directory, chain.rigidBody.shapeChildReference, chainIndices,
            chainIndexCount, shapeView);
        if (status != NifCollisionChainStatus::serializedReady)
            return PrimitiveFailure(status, StatusError(status, "primitive shape reference"));
        status = ParsePrimitiveShape(
            shapeView, chain.shape, budget, limits.maximumVertexElements);
        if (status != NifCollisionChainStatus::serializedReady)
            return PrimitiveFailure(status, StatusError(status, "primitive shape"));

        if (!chain.rigidBody.constraintChildReferences.empty()) {
            return PrimitiveFailure(
                NifCollisionChainStatus::unsupportedConstraints,
                "rigid-body constraint conversion is unsupported",
                std::move(chain));
        }
        return {
            NifCollisionChainStatus::serializedReady,
            std::move(chain),
            {},
        };
    }

    NifCollisionChainStatus DecodeSseCompressedMeshDataBlock(
        const NifBlockDirectory& directory,
        std::uint32_t blockIndex,
        NifCompressedMeshDataRecord& record,
        std::size_t maximumOwnedBytes)
    {
        const auto view = directory.Block(blockIndex);
        if (!view) {
            return NifCollisionChainStatus::invalidBlockReference;
        }
        if (view->type != "bhkCompressedMeshShapeData") {
            return NifCollisionChainStatus::wrongBlockType;
        }
        StorageBudget budget(maximumOwnedBytes);
        return ParseCompressedMeshData(*view, record, budget);
    }
}
