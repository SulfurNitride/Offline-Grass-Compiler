#include "ogc/cgid/Cgid.h"

#include "ogc/grass/Half.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>

namespace ogc
{
    namespace
    {
        class Reader
        {
        public:
            explicit Reader(std::span<const std::byte> bytes) : bytes_(bytes) {}

            template <class T>
            bool Read(T& value)
            {
                static_assert(std::is_trivially_copyable_v<T>);
                if (sizeof(T) > bytes_.size() - offset_) {
                    return false;
                }
                std::memcpy(&value, bytes_.data() + offset_, sizeof(T));
                offset_ += sizeof(T);
                return true;
            }

            bool ReadBytes(std::span<const std::byte>& value, std::size_t size)
            {
                if (size > bytes_.size() - offset_) {
                    return false;
                }
                value = bytes_.subspan(offset_, size);
                offset_ += size;
                return true;
            }

            [[nodiscard]] std::size_t Offset() const noexcept { return offset_; }
            [[nodiscard]] std::size_t Remaining() const noexcept
            {
                return bytes_.size() - offset_;
            }

        private:
            std::span<const std::byte> bytes_;
            std::size_t offset_{};
        };

        template <class T>
        void Append(std::vector<std::byte>& bytes, const T& value)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            const auto* first = reinterpret_cast<const std::byte*>(&value);
            bytes.insert(bytes.end(), first, first + sizeof(T));
        }

        CgidResult<CgidFile> Failure(
            CgidFile file,
            const Reader& reader,
            std::string message)
        {
            return { std::move(file), std::move(message), reader.Offset() };
        }

        bool AddWouldOverflow(std::size_t left, std::size_t right)
        {
            return right > (std::numeric_limits<std::size_t>::max)() - left;
        }

        CgidResult<std::vector<CgidPatch>> PatchFailure(std::string message)
        {
            CgidResult<std::vector<CgidPatch>> result;
            result.error = std::move(message);
            return result;
        }

        std::array<float, 2> CenterAndHalfExtent(
            float minimum,
            float maximum) noexcept
        {
            minimum -= kCgidGroupBoundsPadding;
            maximum += kCgidGroupBoundsPadding;
            const auto halfSpan = (maximum - minimum) * 0.5F;
            const auto center = minimum + halfSpan;
            return { center, maximum - center };
        }
    }

    CgidResult<CgidFile> DecodeCgid(std::span<const std::byte> bytes)
    {
        CgidFile file;
        Reader reader(bytes);
        std::uint32_t typeCount{};
        if (!reader.Read(typeCount)) {
            return Failure(std::move(file), reader, "CGID has no type count");
        }
        if (typeCount > reader.Remaining() / 20u) {
            return Failure(
                std::move(file), reader, "CGID type count exceeds remaining data");
        }
        file.grassTypes.reserve(typeCount);
        for (std::uint32_t typeIndex = 0; typeIndex < typeCount; ++typeIndex) {
            CgidGrassType type;
            std::uint32_t pathLength{};
            if (!reader.Read(pathLength) || pathLength == 0) {
                return Failure(
                    std::move(file), reader,
                    "CGID model path length is missing or zero");
            }
            std::span<const std::byte> path;
            if (!reader.ReadBytes(path, pathLength)) {
                return Failure(
                    std::move(file), reader, "CGID model path is truncated");
            }
            if (path.back() != std::byte{ 0 }) {
                return Failure(
                    std::move(file), reader,
                    "CGID model path is not NUL terminated");
            }
            type.modelPath.assign(
                reinterpret_cast<const char*>(path.data()), path.size() - 1);

            std::uint32_t patchCount{};
            if (!reader.Read(type.wavePeriod) ||
                !reader.Read(type.runtimeFormId) ||
                !reader.Read(type.uniformScale) ||
                !reader.Read(type.fitToSlope) ||
                !reader.Read(type.vertexLighting) ||
                !reader.Read(patchCount)) {
                return Failure(
                    std::move(file), reader,
                    "CGID grass-type metadata is truncated");
            }
            if (patchCount > reader.Remaining() / 36u) {
                return Failure(
                    std::move(file), reader,
                    "CGID patch count exceeds remaining data");
            }
            type.patches.reserve(patchCount);
            for (std::uint32_t patchIndex = 0;
                 patchIndex < patchCount;
                 ++patchIndex) {
                CgidPatch patch;
                for (auto& value : patch.center) {
                    if (!reader.Read(value)) {
                        return Failure(
                            std::move(file), reader,
                            "CGID patch center is truncated");
                    }
                }
                for (auto& value : patch.halfExtent) {
                    if (!reader.Read(value)) {
                        return Failure(
                            std::move(file), reader,
                            "CGID patch half-extents are truncated");
                    }
                }
                std::uint32_t instanceCount{};
                if (!reader.Read(patch.instanceAux) ||
                    !reader.Read(instanceCount) ||
                    !reader.Read(patch.halfwordStride)) {
                    return Failure(
                        std::move(file), reader,
                        "CGID patch metadata is truncated");
                }
                if (patch.halfwordStride == 0 && instanceCount != 0) {
                    return Failure(
                        std::move(file), reader,
                        "CGID nonempty patch has a zero halfword stride");
                }
                const auto wordCount =
                    static_cast<std::uint64_t>(instanceCount) *
                    patch.halfwordStride;
                if (wordCount > reader.Remaining() / sizeof(std::uint16_t)) {
                    return Failure(
                        std::move(file), reader,
                        "CGID packed instances are truncated");
                }
                patch.packedWords.resize(static_cast<std::size_t>(wordCount));
                for (auto& word : patch.packedWords) {
                    if (!reader.Read(word)) {
                        return Failure(
                            std::move(file), reader,
                            "CGID packed instances are truncated");
                    }
                }
                type.patches.push_back(std::move(patch));
            }
            file.grassTypes.push_back(std::move(type));
        }
        if (reader.Remaining() != 0) {
            return Failure(
                std::move(file), reader, "CGID has trailing bytes");
        }
        return { std::move(file), {}, reader.Offset() };
    }

    CgidResult<std::uint32_t> ComputeCgidGroupCapacity(
        std::uint16_t triangleCount,
        std::uint16_t vertexCount)
    {
        CgidResult<std::uint32_t> result;
        if (triangleCount == 0) {
            result.error = "CGID group capacity requires a nonzero triangle count";
            return result;
        }
        if (vertexCount == 0) {
            result.error = "CGID group capacity requires a nonzero vertex count";
            return result;
        }
        constexpr std::uint32_t kMaximumIndex = 0xFFFFu;
        const auto triangleCapacity = kMaximumIndex /
            (static_cast<std::uint32_t>(triangleCount) * 3u);
        const auto vertexCapacity =
            kMaximumIndex / static_cast<std::uint32_t>(vertexCount);
        result.value = (std::min)(triangleCapacity, vertexCapacity);
        return result;
    }

    CgidResult<std::vector<CgidPatch>> BuildCgidPatchesForFlushedBatch(
        std::span<const std::uint16_t> packedWords,
        std::uint32_t halfwordStride,
        std::uint32_t maxInstancesPerGroup,
        std::array<float, 2> blockOrigin,
        std::uint32_t sourceGeometryAux)
    {
        CgidResult<std::vector<CgidPatch>> result;
        if (halfwordStride < 3) {
            return PatchFailure(
                "CGID patch bounds require at least three packed words per instance");
        }
        if (packedWords.size() % halfwordStride != 0) {
            return PatchFailure(
                "CGID flushed batch word count is not divisible by its stride");
        }
        if (maxInstancesPerGroup == 0) {
            return PatchFailure(
                "CGID flushed batch requires a nonzero group capacity");
        }
        if (!std::isfinite(blockOrigin[0]) ||
            !std::isfinite(blockOrigin[1])) {
            return PatchFailure("CGID block origin must be finite");
        }

        const auto instanceCount = packedWords.size() / halfwordStride;
        if (instanceCount == 0) {
            return result;
        }
        const auto patchCount =
            instanceCount / maxInstancesPerGroup +
            static_cast<std::size_t>(
                instanceCount % maxInstancesPerGroup != 0);
        result.value.reserve(patchCount);

        std::size_t firstInstance = 0;
        while (firstInstance < instanceCount) {
            const auto groupCount = (std::min)(
                instanceCount - firstInstance,
                static_cast<std::size_t>(maxInstancesPerGroup));
            std::array<float, 3> minimum{
                (std::numeric_limits<float>::max)(),
                (std::numeric_limits<float>::max)(),
                (std::numeric_limits<float>::max)(),
            };
            std::array<float, 3> maximum{
                -(std::numeric_limits<float>::max)(),
                -(std::numeric_limits<float>::max)(),
                -(std::numeric_limits<float>::max)(),
            };

            for (std::size_t index = 0; index < groupCount; ++index) {
                const auto wordOffset =
                    (firstInstance + index) * halfwordStride;
                const std::array coordinates{
                    DecodeBinary16(packedWords[wordOffset]) + blockOrigin[0],
                    DecodeBinary16(packedWords[wordOffset + 1u]) + blockOrigin[1],
                    DecodeBinary16(packedWords[wordOffset + 2u]),
                };
                if (!std::isfinite(coordinates[0]) ||
                    !std::isfinite(coordinates[1]) ||
                    !std::isfinite(coordinates[2])) {
                    return PatchFailure(
                        "CGID patch coordinates must decode to finite values");
                }
                for (std::size_t axis = 0; axis < coordinates.size(); ++axis) {
                    if (coordinates[axis] < minimum[axis]) {
                        minimum[axis] = coordinates[axis];
                    }
                    if (coordinates[axis] > maximum[axis]) {
                        maximum[axis] = coordinates[axis];
                    }
                }
            }

            CgidPatch patch;
            for (std::size_t axis = 0; axis < patch.center.size(); ++axis) {
                const auto bounds =
                    CenterAndHalfExtent(minimum[axis], maximum[axis]);
                patch.center[axis] = bounds[0];
                patch.halfExtent[axis] = bounds[1];
            }
            patch.instanceAux = ComputeCgidInstanceAux(
                sourceGeometryAux,
                static_cast<std::uint32_t>(groupCount));
            patch.halfwordStride = halfwordStride;
            const auto firstWord = firstInstance * halfwordStride;
            const auto wordCount = groupCount * halfwordStride;
            patch.packedWords.assign(
                packedWords.begin() + static_cast<std::ptrdiff_t>(firstWord),
                packedWords.begin() +
                    static_cast<std::ptrdiff_t>(firstWord + wordCount));
            result.value.push_back(std::move(patch));
            firstInstance += groupCount;
        }
        return result;
    }

    CgidGrassType BuildCgidGrassType(
        const GrassRecord& grass,
        std::uint32_t runtimeFormId)
    {
        return CgidGrassType{
            grass.model,
            grass.data.wavePeriod,
            runtimeFormId,
            static_cast<std::uint8_t>(
                (grass.data.flags & kGrassUniformScale) != 0),
            static_cast<std::uint8_t>(
                (grass.data.flags & kGrassFitToSlope) != 0),
            static_cast<std::uint8_t>(
                (grass.data.flags & kGrassVertexLighting) != 0),
            {},
        };
    }

    CgidResult<std::vector<std::byte>> EncodeCgid(const CgidFile& file)
    {
        CgidResult<std::vector<std::byte>> result;
        const auto measured = MeasureCgid(file);
        if (!measured) {
            result.error = measured.error;
            return result;
        }
        result.value.reserve(measured.value);
        Append(
            result.value,
            static_cast<std::uint32_t>(file.grassTypes.size()));
        for (const auto& type : file.grassTypes) {
            if (type.modelPath.size() >=
                (std::numeric_limits<std::uint32_t>::max)()) {
                result.error = "CGID model path is too long";
                return result;
            }
            const auto pathLength =
                static_cast<std::uint32_t>(type.modelPath.size() + 1u);
            Append(result.value, pathLength);
            const auto* path = reinterpret_cast<const std::byte*>(
                type.modelPath.data());
            result.value.insert(
                result.value.end(), path, path + type.modelPath.size());
            result.value.push_back(std::byte{ 0 });
            Append(result.value, type.wavePeriod);
            Append(result.value, type.runtimeFormId);
            Append(result.value, type.uniformScale);
            Append(result.value, type.fitToSlope);
            Append(result.value, type.vertexLighting);
            if (type.patches.size() >
                (std::numeric_limits<std::uint32_t>::max)()) {
                result.error = "CGID grass type has too many patches";
                return result;
            }
            Append(result.value, static_cast<std::uint32_t>(type.patches.size()));
            for (const auto& patch : type.patches) {
                if (patch.halfwordStride == 0) {
                    if (!patch.packedWords.empty()) {
                        result.error =
                            "CGID nonempty patch has a zero halfword stride";
                        return result;
                    }
                } else if (
                    patch.packedWords.size() % patch.halfwordStride != 0) {
                    result.error =
                        "CGID packed-word count is not divisible by its stride";
                    return result;
                }
                const auto instanceCount = patch.InstanceCount();
                if (instanceCount >
                    (std::numeric_limits<std::uint32_t>::max)()) {
                    result.error = "CGID patch has too many instances";
                    return result;
                }
                for (const auto value : patch.center) {
                    Append(result.value, value);
                }
                for (const auto value : patch.halfExtent) {
                    Append(result.value, value);
                }
                Append(result.value, patch.instanceAux);
                Append(result.value, static_cast<std::uint32_t>(instanceCount));
                Append(result.value, patch.halfwordStride);
                const auto byteCount =
                    patch.packedWords.size() * sizeof(std::uint16_t);
                if (AddWouldOverflow(result.value.size(), byteCount)) {
                    result.error = "CGID encoded size overflows address space";
                    return result;
                }
                for (const auto word : patch.packedWords) {
                    Append(result.value, word);
                }
            }
        }
        return result;
    }

    CgidResult<std::size_t> MeasureCgid(const CgidFile& file)
    {
        CgidResult<std::size_t> result;
        if (file.grassTypes.size() >
            (std::numeric_limits<std::uint32_t>::max)()) {
            result.error = "CGID has too many grass types";
            return result;
        }
        result.value = sizeof(std::uint32_t);
        for (const auto& type : file.grassTypes) {
            if (type.modelPath.size() >=
                (std::numeric_limits<std::uint32_t>::max)()) {
                result.error = "CGID model path is too long";
                return result;
            }
            constexpr std::size_t kTypeFixedBytes = 20;
            if (AddWouldOverflow(result.value, kTypeFixedBytes) ||
                AddWouldOverflow(
                    result.value + kTypeFixedBytes,
                    type.modelPath.size())) {
                result.error = "CGID encoded size overflows address space";
                return result;
            }
            result.value += kTypeFixedBytes + type.modelPath.size();
            if (type.patches.size() >
                (std::numeric_limits<std::uint32_t>::max)()) {
                result.error = "CGID grass type has too many patches";
                return result;
            }
            for (const auto& patch : type.patches) {
                if (patch.halfwordStride == 0) {
                    if (!patch.packedWords.empty()) {
                        result.error =
                            "CGID nonempty patch has a zero halfword stride";
                        return result;
                    }
                } else if (
                    patch.packedWords.size() % patch.halfwordStride != 0) {
                    result.error =
                        "CGID packed-word count is not divisible by its stride";
                    return result;
                }
                if (patch.InstanceCount() >
                    (std::numeric_limits<std::uint32_t>::max)()) {
                    result.error = "CGID patch has too many instances";
                    return result;
                }
                constexpr std::size_t kPatchHeaderBytes = 36;
                if (patch.packedWords.size() >
                    (std::numeric_limits<std::size_t>::max)() /
                        sizeof(std::uint16_t)) {
                    result.error = "CGID encoded size overflows address space";
                    return result;
                }
                const auto packedBytes =
                    patch.packedWords.size() * sizeof(std::uint16_t);
                if (AddWouldOverflow(result.value, kPatchHeaderBytes) ||
                    AddWouldOverflow(
                        result.value + kPatchHeaderBytes, packedBytes)) {
                    result.error = "CGID encoded size overflows address space";
                    return result;
                }
                result.value += kPatchHeaderBytes + packedBytes;
            }
        }
        return result;
    }
}
